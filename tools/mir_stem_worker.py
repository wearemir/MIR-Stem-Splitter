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

STEMS = ("vocals", "drums", "bass", "other")
DISPLAY_NAMES = {
    "vocals": "Vocals.wav",
    "drums": "Drums.wav",
    "bass": "Bass.wav",
    "other": "Other.wav",
}


def emit(message: str) -> None:
    print(f"MIR_STATUS: {message}", flush=True)


def configure_ffmpeg() -> tuple[str, str]:
    """Locate the paired FFmpeg and FFprobe tools required by Demucs.

    Demucs calls ffprobe to inspect the input and ffmpeg to decode it.
    imageio-ffmpeg only ships the ffmpeg executable, so the installer now
    bundles the complete LGPL shared build beside MIRStemWorker.exe.
    """
    if getattr(sys, "frozen", False):
        app_dir = Path(sys.executable).resolve().parent
    else:
        app_dir = Path(__file__).resolve().parent

    # Prefer the self-contained tools shipped beside the worker.
    os.environ["PATH"] = str(app_dir) + os.pathsep + os.environ.get("PATH", "")
    ffmpeg = shutil.which("ffmpeg")
    ffprobe = shutil.which("ffprobe")

    if not ffmpeg or not ffprobe:
        raise FileNotFoundError(
            "MIR requires both ffmpeg.exe and ffprobe.exe. "
            f"Worker folder: {app_dir}. "
            f"Found ffmpeg={ffmpeg!r}, ffprobe={ffprobe!r}."
        )

    # Verify both executables can actually start before launching Demucs.
    import subprocess
    subprocess.run([ffmpeg, "-version"], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    subprocess.run([ffprobe, "-version"], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    return ffmpeg, ffprobe


def make_demucs_args(input_file: Path, work_dir: Path, device: str, quality: str) -> list[str]:
    if quality == "fast":
        model, segment, shifts, overlap = "mdx_q", "8", "0", "0.10"
    elif quality == "maximum":
        model, segment, shifts, overlap = "htdemucs", "6", "1", "0.25"
    else:
        model, segment, shifts, overlap = "mdx_q", "8", "1", "0.20"

    return [
        "-n", model, "-d", device, "--segment", segment, "--shifts", shifts,
        "--overlap", overlap, "--int24", "--clip-mode", "clamp",
        "--out", str(work_dir), str(input_file),
    ]


def run_demucs(input_file: Path, work_dir: Path, quality: str) -> tuple[str, str]:
    import torch
    import demucs.separate

    torch.set_num_threads(max(1, min(4, (os.cpu_count() or 2) - 1)))
    requested_device = "cuda" if torch.cuda.is_available() else "cpu"
    emit(f"Preparing Demucs ({quality}) on {requested_device.upper()}")
    args = make_demucs_args(input_file, work_dir, requested_device, quality)

    def invoke_demucs(cli_args: list[str]) -> None:
        previous_argv = sys.argv
        try:
            sys.argv = ["demucs", *cli_args]
            demucs.separate.main()
        finally:
            sys.argv = previous_argv

    try:
        invoke_demucs(args)
        return args[args.index("-n") + 1], requested_device
    except RuntimeError as exc:
        if requested_device != "cuda":
            raise
        emit(f"GPU memory/compatibility issue; retrying on CPU ({exc})")
        try:
            torch.cuda.empty_cache()
        except Exception:
            pass
        shutil.rmtree(work_dir, ignore_errors=True)
        work_dir.mkdir(parents=True, exist_ok=True)
        cpu_args = make_demucs_args(input_file, work_dir, "cpu", quality)
        invoke_demucs(cpu_args)
        return cpu_args[cpu_args.index("-n") + 1], "cpu"


def main() -> int:
    parser = argparse.ArgumentParser(description="MIR offline four-stem separator")
    parser.add_argument("--input", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--quality", choices=("fast", "balanced", "maximum"), default="balanced")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        ffmpeg_path, ffprobe_path = configure_ffmpeg()
        import torch
        import demucs.separate
        print("MIR_WORKER_OK", flush=True)
        print("torch=" + torch.__version__, flush=True)
        print("cuda_available=" + str(torch.cuda.is_available()), flush=True)
        print("ffmpeg=" + ffmpeg_path, flush=True)
        print("ffprobe=" + ffprobe_path, flush=True)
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

        for name in DISPLAY_NAMES.values():
            old_file = output_dir / name
            if old_file.exists():
                old_file.unlink()
        if error_log.exists():
            error_log.unlink()

        with tempfile.TemporaryDirectory(prefix="MIR_Demucs_") as temp:
            work_dir = Path(temp) / "separated"
            work_dir.mkdir(parents=True, exist_ok=True)
            model, device = run_demucs(input_file, work_dir, args.quality)

            track_folder = work_dir / model / input_file.stem
            found = {
                wav.stem.lower(): wav
                for wav in track_folder.glob("*.wav")
                if wav.stem.lower() in STEMS
            }
            missing = [stem for stem in STEMS if stem not in found]
            if missing:
                raise RuntimeError(
                    "Demucs completed but did not create all four stems: " + ", ".join(missing)
                )

            for stem in STEMS:
                shutil.copy2(found[stem], output_dir / DISPLAY_NAMES[stem])

        metadata = {
            "input": str(input_file),
            "model": model,
            "device": device,
            "quality": args.quality,
            "stems": [str(output_dir / DISPLAY_NAMES[s]) for s in STEMS],
        }
        (output_dir / "MIR-separation.json").write_text(
            json.dumps(metadata, indent=2), encoding="utf-8"
        )
        emit("COMPLETE: Vocals, Drums, Bass and Other WAV files saved")
        return 0

    except Exception as exc:
        details = traceback.format_exc()
        error_log.write_text(details, encoding="utf-8", errors="replace")
        emit(f"ERROR: {exc}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
