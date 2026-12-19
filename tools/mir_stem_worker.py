#!/usr/bin/env python3
"""MIR Stem Worker: offline four-stem separation using Demucs."""
from __future__ import annotations

import argparse
import json
import os
import shutil
import sys
import tempfile
import traceback
from pathlib import Path

# Keep the worker from overwhelming older desktop CPUs. Set these before
# importing PyTorch / numerical libraries so their thread pools obey the cap.
# Reserve at least one logical CPU for the DAW/Windows. Cap inference at
# two threads on old machines instead of letting PyTorch consume every core.
CPU_THREADS = min(2, max(1, (os.cpu_count() or 2) - 1))
for _thread_env in ("OMP_NUM_THREADS", "MKL_NUM_THREADS",
                    "OPENBLAS_NUM_THREADS", "NUMEXPR_NUM_THREADS"):
    os.environ[_thread_env] = str(CPU_THREADS)


def get_memory_info_gb() -> tuple[float, float]:
    """Return (total physical RAM, currently available RAM) in GiB."""
    try:
        if os.name == "nt":
            import ctypes

            class MEMORYSTATUSEX(ctypes.Structure):
                _fields_ = [
                    ("dwLength", ctypes.c_ulong),
                    ("dwMemoryLoad", ctypes.c_ulong),
                    ("ullTotalPhys", ctypes.c_ulonglong),
                    ("ullAvailPhys", ctypes.c_ulonglong),
                    ("ullTotalPageFile", ctypes.c_ulonglong),
                    ("ullAvailPageFile", ctypes.c_ulonglong),
                    ("ullTotalVirtual", ctypes.c_ulonglong),
                    ("ullAvailVirtual", ctypes.c_ulonglong),
                    ("ullAvailExtendedVirtual", ctypes.c_ulonglong),
                ]

            status = MEMORYSTATUSEX()
            status.dwLength = ctypes.sizeof(MEMORYSTATUSEX)
            if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
                scale = float(1024 ** 3)
                return status.ullTotalPhys / scale, status.ullAvailPhys / scale

        page_size = float(os.sysconf("SC_PAGE_SIZE"))
        total_pages = float(os.sysconf("SC_PHYS_PAGES"))
        available_pages = float(os.sysconf("SC_AVPHYS_PAGES"))
        scale = 1024 ** 3
        return total_pages * page_size / scale, available_pages * page_size / scale
    except Exception:
        return 0.0, 0.0


def choose_resource_quality(requested_quality: str,
                            total_ram_gb: float,
                            available_ram_gb: float) -> str:
    """Automatically reduce inference memory on older/low-memory systems."""
    effective = requested_quality
    low_total_ram = 0.0 < total_ram_gb < 12.0
    low_available_ram = 0.0 < available_ram_gb < 3.5

    if low_total_ram or low_available_ram:
        if effective == "maximum":
            effective = "balanced"
        if low_total_ram or (0.0 < available_ram_gb < 2.5):
            effective = "fast"
    return effective


def set_worker_priority() -> None:
    """Yield to the DAW and other foreground apps on Windows."""
    if os.name != "nt":
        return
    try:
        import ctypes
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        get_current_process = kernel32.GetCurrentProcess
        get_current_process.restype = ctypes.c_void_p
        set_priority_class = kernel32.SetPriorityClass
        set_priority_class.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
        set_priority_class(get_current_process(), 0x00004000)  # BELOW_NORMAL_PRIORITY_CLASS
    except Exception:
        # Priority tuning is best-effort; separation must still work.
        pass


STEMS = ("vocals", "drums", "bass", "other")
DISPLAY_NAMES = {
    "vocals": "Vocals.wav",
    "drums": "Drums.wav",
    "bass": "Bass.wav",
    "other": "Other.wav",
}


def key_filename_token(key: str) -> str:
    return (key.replace(" ", "-").replace("#", "sharp").replace("b", "flat")
            .replace("/", "-"))



def emit(message: str) -> None:
    print(f"MIR_STATUS: {message}", flush=True)


def configure_ffmpeg() -> tuple[str, str]:
    """Locate the paired FFmpeg and FFprobe tools required by Demucs."""
    if getattr(sys, "frozen", False):
        app_dir = Path(sys.executable).resolve().parent
    else:
        app_dir = Path(__file__).resolve().parent

    os.environ["PATH"] = str(app_dir) + os.pathsep + os.environ.get("PATH", "")
    ffmpeg = shutil.which("ffmpeg")
    ffprobe = shutil.which("ffprobe")
    if not ffmpeg or not ffprobe:
        raise FileNotFoundError(
            "MIR requires both ffmpeg.exe and ffprobe.exe. "
            f"Worker folder: {app_dir}. "
            f"Found ffmpeg={ffmpeg!r}, ffprobe={ffprobe!r}."
        )

    import subprocess
    subprocess.run([ffmpeg, "-version"], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    subprocess.run([ffprobe, "-version"], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    return ffmpeg, ffprobe


def test_wav_backend() -> str:
    """Exercise torchaudio WAV save/load before Demucs runs."""
    import torch
    import torchaudio
    import soundfile  # noqa: F401 - registers/provides the Windows audio backend

    with tempfile.TemporaryDirectory(prefix="MIR_AudioBackend_") as temp:
        test_path = Path(temp) / "backend-test.wav"
        sample = torch.zeros((2, 4410), dtype=torch.float32)
        torchaudio.save(str(test_path), sample, 44100)
        if not test_path.is_file() or test_path.stat().st_size <= 44:
            raise RuntimeError("Torchaudio WAV backend did not create a valid test file.")
        decoded, sample_rate = torchaudio.load(str(test_path))
        if sample_rate != 44100 or tuple(decoded.shape) != (2, 4410):
            raise RuntimeError(
                f"Torchaudio WAV backend round-trip failed: rate={sample_rate}, "
                f"shape={tuple(decoded.shape)}"
            )
    try:
        backends = ",".join(torchaudio.list_audio_backends())
    except Exception:
        backends = "not-reported"
    return backends


def estimate_bpm_and_key(input_file: Path, temp_dir: Path) -> dict:
    """Estimate tempo and musical key using lightweight NumPy spectral analysis."""
    import numpy as np
    import soundfile as sf
    import subprocess

    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise FileNotFoundError("FFmpeg is required for BPM/key analysis.")

    analysis_wav = temp_dir / "mir-analysis-mono.wav"
    subprocess.run(
        [ffmpeg, "-y", "-v", "error", "-i", str(input_file), "-vn",
         "-ac", "1", "-ar", "11025", "-c:a", "pcm_s16le", str(analysis_wav)],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE
    )
    audio, sample_rate = sf.read(str(analysis_wav), dtype="float32")
    if audio.ndim > 1:
        audio = np.mean(audio, axis=1)
    if len(audio) < sample_rate * 5:
        raise ValueError("Track is too short to estimate BPM and key reliably.")

    # Tempo estimate from positive changes in short-window RMS energy.
    hop = 256
    usable = audio[: (len(audio) // hop) * hop]
    blocks = usable.reshape(-1, hop)
    energy = np.sqrt(np.mean(blocks * blocks, axis=1) + 1.0e-12)
    onset = np.maximum(0.0, np.diff(energy))
    onset -= np.mean(onset)
    n = len(onset)
    fft_size = 1 << (2 * n - 1).bit_length()
    spectrum = np.fft.rfft(onset, n=fft_size)
    autocorr = np.fft.irfft(spectrum * np.conjugate(spectrum), n=fft_size)[:n]
    frames_per_second = sample_rate / hop
    bpm_candidates = np.arange(60, 201)
    lags = np.rint(frames_per_second * 60.0 / bpm_candidates).astype(int)
    valid = (lags > 0) & (lags < len(autocorr))
    scores = autocorr[lags[valid]]
    candidate_bpms = bpm_candidates[valid]
    bpm = int(candidate_bpms[int(np.argmax(scores))]) if len(scores) else 0
    # Dance music often has a half-time kick interpretation in onset
    # autocorrelation. Prefer the corresponding double-time grid for tracks
    # below 90 BPM, while keeping the estimate within a practical 60-200 BPM range.
    tempo_interpretation = "single-time"
    if 0 < bpm < 90 and bpm * 2 <= 200:
        bpm *= 2
        tempo_interpretation = "double-time"

    # Estimate chroma from averaged short-time spectra, then compare against
    # standard Krumhansl-Schmuckler major/minor tonal profiles.
    frame_size = 4096
    frame_hop = 2048
    sample_limit = min(len(audio), sample_rate * 180)
    segment = audio[:sample_limit]
    if len(segment) < frame_size:
        raise ValueError("Not enough audio for musical-key analysis.")
    frames = np.lib.stride_tricks.sliding_window_view(segment, frame_size)[::frame_hop]
    window = np.hanning(frame_size).astype(np.float32)
    magnitudes = np.abs(np.fft.rfft(frames * window[None, :], axis=1))
    frequencies = np.fft.rfftfreq(frame_size, 1.0 / sample_rate)
    midi = np.zeros_like(frequencies, dtype=np.int32)
    valid_freq = frequencies > 0
    midi[valid_freq] = np.rint(69.0 + 12.0 * np.log2(frequencies[valid_freq] / 440.0)).astype(np.int32)
    note_valid = valid_freq & (midi >= 36) & (midi <= 96)
    chroma = np.zeros(12, dtype=np.float64)
    for pitch_class in range(12):
        bins = note_valid & ((midi % 12) == pitch_class)
        if np.any(bins):
            chroma[pitch_class] = np.sum(magnitudes[:, bins])
    chroma /= max(float(np.sum(chroma)), 1.0e-12)

    major_profile = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
                              2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
    minor_profile = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
                              2.54, 4.75, 3.98, 2.69, 3.34, 3.17])
    note_names = ["C", "C#", "D", "D#", "E", "F",
                  "F#", "G", "G#", "A", "A#", "B"]
    candidates = []
    for mode, profile in (("major", major_profile), ("minor", minor_profile)):
        template = profile - np.mean(profile)
        for root in range(12):
            rotated = np.roll(template, root)
            corr = float(np.dot(chroma - np.mean(chroma), rotated)
                         / (np.linalg.norm(chroma - np.mean(chroma))
                            * np.linalg.norm(rotated) + 1.0e-12))
            candidates.append((corr, note_names[root] + (" major" if mode == "major" else " minor")))
    candidates.sort(reverse=True)
    key = candidates[0][1] if candidates else "Unknown"
    confidence = max(0.0, min(1.0, candidates[0][0])) if candidates else 0.0
    return {"bpm": bpm, "tempo_interpretation": tempo_interpretation,
            "key": key, "key_confidence": round(confidence, 3)}


def analyse_to_file(input_file: Path, output_dir: Path) -> dict:
    output_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="MIR_Analyse_") as temp:
        result = estimate_bpm_and_key(input_file, Path(temp))
    result["input"] = str(input_file)
    (output_dir / "MIR-analysis.json").write_text(
        json.dumps(result, indent=2), encoding="utf-8"
    )
    emit(f"ANALYSIS COMPLETE: {result['bpm']} BPM | {result['key']}")
    return result



def make_demucs_args(input_file: Path, work_dir: Path, device: str, quality: str) -> list[str]:
    if quality == "fast":
        # Lowest-resource option for older GPUs and smaller PCs.
        model, segment, shifts, overlap = "mdx_q", "6", "0", "0.05"
    elif quality == "maximum":
        # Fine-tuned ensemble for users who can accept the longest render.
        model, segment, shifts, overlap = "htdemucs_ft", "5", "1", "0.20"
    else:
        # Non-quantised model is a clear quality step up from mdx_q.
        # Shorter segments limit peak VRAM use on 4 GB graphics cards.
        model, segment, shifts, overlap = "htdemucs", "5", "0", "0.10"

    return [
        "-n", model, "-d", device, "--segment", segment, "--shifts", shifts,
        "--overlap", overlap, "--int24", "--clip-mode", "clamp",
        "--out", str(work_dir), str(input_file),
    ]


def run_demucs(input_file: Path, work_dir: Path, quality: str) -> tuple[str, str, str]:
    set_worker_priority()
    import torch
    import demucs.separate

    torch.set_num_threads(CPU_THREADS)
    try:
        torch.set_num_interop_threads(1)
    except RuntimeError:
        pass

    total_ram_gb, available_ram_gb = get_memory_info_gb()
    effective_quality = choose_resource_quality(quality, total_ram_gb, available_ram_gb)
    emit(f"System RAM: {total_ram_gb:.1f} GB total / {available_ram_gb:.1f} GB available")
    emit(f"CPU threads: {CPU_THREADS}; worker priority: below normal")
    if effective_quality != quality:
        emit(f"Low-memory profile: changing {quality} to {effective_quality}")

    requested_device = "cpu"
    if torch.cuda.is_available():
        try:
            free_bytes, total_bytes = torch.cuda.mem_get_info()
            free_gb = free_bytes / (1024 ** 3)
            total_gb = total_bytes / (1024 ** 3)
            emit(f"GPU memory: {free_gb:.2f} GB free / {total_gb:.2f} GB total")
            # Keep headroom for FL Studio, Windows and the display driver.
            if free_gb >= 2.5 and available_ram_gb >= 2.0:
                requested_device = "cuda"
            else:
                emit("Using CPU fallback to preserve GPU/RAM headroom for the DAW.")
        except Exception as exc:
            emit(f"GPU memory check failed; using CPU for stability ({exc})")

    if requested_device == "cuda":
        try:
            torch.backends.cudnn.benchmark = False
        except Exception:
            pass

    emit(f"Preparing Demucs ({effective_quality}) on {requested_device.upper()}")
    args = make_demucs_args(input_file, work_dir, requested_device, effective_quality)

    def invoke_demucs(cli_args: list[str]) -> None:
        previous_argv = sys.argv
        try:
            sys.argv = ["demucs", *cli_args]
            demucs.separate.main()
        finally:
            sys.argv = previous_argv

    try:
        invoke_demucs(args)
        return args[args.index("-n") + 1], requested_device, effective_quality
    except Exception as exc:
        if requested_device != "cuda":
            raise
        emit(f"GPU inference failed; retrying on CPU to protect the DAW ({exc})")
        try:
            torch.cuda.empty_cache()
        except Exception:
            pass
        shutil.rmtree(work_dir, ignore_errors=True)
        work_dir.mkdir(parents=True, exist_ok=True)

        cpu_quality = effective_quality
        if available_ram_gb > 0.0 and available_ram_gb < 6.0:
            cpu_quality = "fast"
            emit("Reducing to the low-memory model for CPU fallback.")
        cpu_args = make_demucs_args(input_file, work_dir, "cpu", cpu_quality)
        invoke_demucs(cpu_args)
        return cpu_args[cpu_args.index("-n") + 1], "cpu", cpu_quality


def main() -> int:
    set_worker_priority()
    parser = argparse.ArgumentParser(description="MIR offline four-stem separator")
    parser.add_argument("--input", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--quality", choices=("fast", "balanced", "maximum"), default="balanced")
    parser.add_argument("--start", type=float, default=0.0, help="Start time in seconds")
    parser.add_argument("--end", type=float, default=None, help="End time in seconds")
    parser.add_argument("--stems", default="vocals,drums,bass,other",
                        help="Comma-separated stems to export")
    parser.add_argument("--bpm", type=float, default=None)
    parser.add_argument("--key", default=None)
    parser.add_argument("--analyse-only", action="store_true")
    parser.add_argument("--log-file", type=Path, default=None,
                        help="Write worker diagnostics to this file instead of stdout")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    # Keep diagnostic output out of FL Studio's process pipes. The host polls
    # the child process handle and reads this log only after the worker exits.
    if args.log_file is not None:
        args.log_file = args.log_file.expanduser().resolve()
        args.log_file.parent.mkdir(parents=True, exist_ok=True)
        _mir_log = args.log_file.open("w", encoding="utf-8", buffering=1)
        sys.stdout = _mir_log
        sys.stderr = _mir_log

    if args.self_test:
        ffmpeg_path, ffprobe_path = configure_ffmpeg()
        import torch
        import demucs.separate
        torch.set_num_threads(CPU_THREADS)
        try:
            torch.set_num_interop_threads(1)
        except RuntimeError:
            pass
        audio_backends = test_wav_backend()
        print("MIR_WORKER_OK", flush=True)
        print("torch=" + torch.__version__, flush=True)
        print("cuda_available=" + str(torch.cuda.is_available()), flush=True)
        print("cpu_thread_limit=" + str(CPU_THREADS), flush=True)
        total_ram_gb, available_ram_gb = get_memory_info_gb()
        print(f"system_ram_gb={total_ram_gb:.2f}", flush=True)
        print(f"available_ram_gb={available_ram_gb:.2f}", flush=True)
        print("ffmpeg=" + ffmpeg_path, flush=True)
        print("ffprobe=" + ffprobe_path, flush=True)
        print("torchaudio_backends=" + audio_backends, flush=True)
        print("wav_backend_roundtrip=OK", flush=True)
        return 0

    if args.input is None or args.output is None:
        parser.error("--input and --output are required unless --self-test is used")

    input_file = args.input.expanduser().resolve()
    output_dir = args.output.expanduser().resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    error_log = output_dir / "MIR-separation-error.txt"

    if not input_file.is_file():
        emit(f"Input file not found: {input_file}")
        return 2

    try:
        ffmpeg_path, ffprobe_path = configure_ffmpeg()
        emit(f"Using FFmpeg: {ffmpeg_path}")
        emit(f"Using FFprobe: {ffprobe_path}")
        audio_backends = test_wav_backend()
        emit(f"Torchaudio WAV backend verified ({audio_backends})")

        if args.analyse_only:
            analyse_to_file(input_file, output_dir)
            return 0

        selected_stems = [s.strip().lower() for s in args.stems.split(",") if s.strip()]
        invalid_stems = [s for s in selected_stems if s not in STEMS]
        if invalid_stems:
            raise ValueError("Unknown stems requested: " + ", ".join(invalid_stems))
        if not selected_stems:
            raise ValueError("Select at least one stem to export.")

        analysis = {"bpm": args.bpm, "key": args.key}
        if analysis["bpm"] is None or not analysis["key"]:
            emit("Analysing BPM and key before separation")
            analysis = analyse_to_file(input_file, output_dir)

        key_token = key_filename_token(str(analysis.get("key") or "Unknown"))
        bpm_token = int(round(float(analysis.get("bpm") or 0)))
        export_names = {
            stem: f"{DISPLAY_NAMES[stem][:-4]}_{key_token}_{bpm_token}BPM.wav"
            for stem in selected_stems
        }
        # Remove stale exports from previous runs so deselected stems cannot
        # be mistaken for the current separation.
        for stem in STEMS:
            for old_file in output_dir.glob(f"{DISPLAY_NAMES[stem][:-4]}_*.wav"):
                old_file.unlink(missing_ok=True)
        if error_log.exists():
            error_log.unlink()

        with tempfile.TemporaryDirectory(prefix="MIR_Demucs_") as temp:
            temp_path = Path(temp)
            work_dir = temp_path / "separated"
            work_dir.mkdir(parents=True, exist_ok=True)
            demucs_input = input_file

            if args.start > 0.0 or args.end is not None:
                if args.start < 0.0 or (args.end is not None and args.end <= args.start):
                    raise ValueError("Selected range is invalid.")
                duration_args = []
                if args.end is not None:
                    duration_args = ["-t", str(args.end - args.start)]
                cropped = temp_path / (input_file.stem + "_selection.wav")
                import subprocess
                subprocess.run(
                    [ffmpeg_path, "-y", "-v", "error", "-ss", str(args.start),
                     "-i", str(input_file), *duration_args, "-vn", "-c:a", "pcm_s16le",
                     str(cropped)],
                    check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE
                )
                demucs_input = cropped
                emit(f"Separating selected range: {args.start:.2f}s to {args.end if args.end is not None else 'end'}")

            total_ram_gb, available_ram_gb = get_memory_info_gb()
            model, device, effective_quality = run_demucs(demucs_input, work_dir, args.quality)

            track_folder = work_dir / model / demucs_input.stem
            found = {
                wav.stem.lower(): wav
                for wav in track_folder.glob("*.wav")
                if wav.stem.lower() in STEMS
            }
            missing = [stem for stem in selected_stems if stem not in found]
            if missing:
                raise RuntimeError(
                    "Demucs completed but did not create requested stems: " + ", ".join(missing)
                )

            for stem in selected_stems:
                shutil.copy2(found[stem], output_dir / export_names[stem])

        metadata = {
            "input": str(input_file),
            "model": model,
            "device": device,
            "requested_quality": args.quality,
            "quality": effective_quality,
            "cpu_threads": CPU_THREADS,
            "system_ram_gb": round(total_ram_gb, 2),
            "available_ram_gb_at_start_gb": round(available_ram_gb, 2),
            "bpm": analysis.get("bpm"),
            "key": analysis.get("key"),
            "key_confidence": analysis.get("key_confidence"),
            "selection_start_seconds": args.start,
            "selection_end_seconds": args.end,
            "selected_stems": selected_stems,
            "stems": [str(output_dir / export_names[s]) for s in selected_stems],
        }
        (output_dir / "MIR-separation.json").write_text(
            json.dumps(metadata, indent=2), encoding="utf-8"
        )
        emit("COMPLETE: " + ", ".join(selected_stems) + " stems saved")
        return 0

    except Exception as exc:
        details = traceback.format_exc()
        error_log.write_text(details, encoding="utf-8", errors="replace")
        emit(f"ERROR: {exc}")
        emit(details)
        return 1


if __name__ == "__main__":
    sys.exit(main())
