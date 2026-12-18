#!/usr/bin/env python3
"""Create a deterministic stereo WAV fixture for MIR's Windows CI smoke test."""
from __future__ import annotations

import argparse
import math
import struct
import wave
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("--seconds", type=float, default=8.0)
    args = parser.parse_args()

    sample_rate = 44100
    frames = max(1, int(sample_rate * args.seconds))
    args.output.parent.mkdir(parents=True, exist_ok=True)

    with wave.open(str(args.output), "wb") as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(sample_rate)

        block = bytearray()
        for n in range(frames):
            t = n / sample_rate
            # Low-frequency bed, mid-frequency tone and periodic transients
            # create a small deterministic musical mix for model inference.
            kick = 0.55 * math.exp(-((t % 0.5) / 0.045) ** 2) * math.sin(2 * math.pi * (55 + 25 * math.exp(-((t % 0.5) / 0.03) ** 2)) * t)
            bass = 0.16 * math.sin(2 * math.pi * 110 * t)
            mid = 0.11 * math.sin(2 * math.pi * 440 * t)
            high = 0.035 * math.sin(2 * math.pi * 1760 * t)
            left = max(-0.95, min(0.95, kick + bass + mid + high))
            right = max(-0.95, min(0.95, kick + bass * 0.97 + mid * 1.02 + high * 0.94))
            block.extend(struct.pack("<hh", int(left * 32767), int(right * 32767)))

            if len(block) >= 65536:
                wav.writeframesraw(block)
                block.clear()

        if block:
            wav.writeframesraw(block)

    print(f"Created {args.output} ({frames} frames, {sample_rate} Hz stereo)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
