#!/usr/bin/env python3
"""MIR Stem Worker: offline four-stem separation using Demucs.

This process is launched by the MIR VST3. It keeps heavy ML dependencies out
of the DAW's audio process and writes four 24-bit WAV files to the chosen
output directory.
"""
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


def configure_ffmpeg() -> str:
    """Expose imageio-ffmpeg's versioned binary as ffmpeg.exe on Windows.

    Demucs locates FFmpeg by executable name. imageio-ffmpeg ships the same
    executable under a versioned filename, which is not discoverable as
    'ffmpeg' through PATH. Copy it to a writable temp runtime folder.
    """
    import imageio_ffmpeg

    bundled_exe = Path(imageio_ffmpeg.get_ffmpeg_exe())
    if not bundled_exe.is_file():
        raise FileNotFoundError(f"Bundled FFmpeg executable not found: {bundled_exe}")

    runtime_dir = Path(tempfile.gettempdir()) / "MIR_StemSplitter_Runtime"
    runtime_dir.mkdir(parents=True, exist_ok=True)
    ffmpeg_exe = runtime_dir / "ffmpeg.exe"

    if (
        not ffmpeg_exe.is_file()
        or ffmpeg_exe.stat().st_size != bundled_exe.stat().st_size
        or ffmpeg_exe.stat().st_mtime < bundled_exe.stat().st_mtime
    ):
        shutil.copy2(bundled_exe, ffmpeg_exe)

    os.environ["PATH"] = str(runtime_dir) + os.pathsep + os.environ.get("PATH", "")
    resolved = shutil.which("ffmpeg")
    if not resolved:
        raise RuntimeError(f"FFmpeg was copied but is not discoverable on PATH: {ffmpeg_exe}")
    return resolved


def make_demucs_args(input_file: Path, work_dir: Path, device: str, quality: str) -> list[str]:
    if quality == "fast":
        model, segment, shifts, overlap = "mdx_q", "8", "0", "0.10"
    elif quality == "maximum":
        model, segment, shifts, overlap = "htdemucs", "6", "1", "0.25"
    else:
        # Quantized MDX is the lower-memory four-stem model recommended for
        # smaller systems. A segmented run reduces the GTX 1050 Ti VRAM load.
        model, segment, shifts, overlap = "mdx_q", "8", "1", "0.20"

    return [
        "-n", model,
        "-d", device,
        "--segment", segment,
        "--shifts", shifts,
        "--overlap", overlap,
        "--int24",
        "--clip-mode", "clamp",
        "--out", str(work_dir),
        str(input_file),
    ]


def run_demucs(input_file: Path, work_dir: Path, quality: str) -> tuple[str, str]:
    import torch
    import demucs.separate

    # Keep CPU use reasonable on 16 GB consumer systems.
    torch.set_num_threads(max(1, min(4, (os.cpu_count() or 2) - 1)))

    requested_device = "cuda" if torch.cuda.is_available() else "cpu"
    emit(f"Preparing Demucs ({quality}) on {requested_device.upper()}")

    args = make_demucs_args(input_file, work_dir, requested_device, quality)

    def invoke_demucs(cli_args: list[str]) -> None:
        # Demucs 4.0.1 exposes its CLI through main() and parses sys.argv.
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
        # Old GPUs and small VRAM can fail at runtime even when CUDA is visible.
        # Retry on CPU rather than failing the entire separation.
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
        import torch
        import demucs.separate
        ffmpeg_path = configure_ffmpeg()
        print("MIR_WORKER_OK", flush=True)
        print("torch=" + torch.__version__, flush=True)
        print("cuda_available=" + str(torch.cuda.is_available()), flush=True)
        print("ffmpeg=" + ffmpeg_path, flush=True)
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
        # Ensure the bundled FFmpeg executable is discoverable before Demucs
        # attempts to decode the user's audio file.
        ffmpeg_path = configure_ffmpeg()
        emit(f"Using bundled FFmpeg: {ffmpeg_path}")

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
            # Demucs writes <output>/<model>/<track>/<stem>.wav by default.
            found = {}
            for wav in track_folder.glob("*.wav"):
                if wav.stem.lower() in STEMS:
                    found[wav.stem.lower()] = wav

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
