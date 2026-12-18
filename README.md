# MIR Stem Splitter (VST3)

MIR-branded JUCE VST3 and offline AI companion worker for FL Studio on Windows x64.

## Current development state

The repository now contains:
- A JUCE VST3 plugin with the MIR sunset interface and embedded MIR logo.
- A VST3 **Separate** action that launches a separate worker process, keeping AI inference out of FL Studio's audio callback.
- A Python worker that calls Demucs for four-stem separation and exports 24-bit WAV files.
- CUDA-first execution with automatic CPU retry if the GPU path fails.
- A Windows GitHub Actions workflow that builds a VST3 and a one-click Inno Setup installer.

**This integration is still under build/test.** Do not treat it as a released product until the latest GitHub Actions run has passed all packaging steps and the resulting installer has been tested in FL Studio.

## AI engine and GTX 1050 Ti profile

The worker defaults to the quantized `mdx_q` four-stem model for lower memory use. The maximum-quality preset uses `htdemucs`. The worker attempts CUDA when available and retries on CPU after a CUDA runtime failure. The worker downloads the selected Demucs model the first time it is used, so first-run internet access is required.

Demucs documents `mdx_q` as a smaller quantized model with a slight quality trade-off, and notes that GPU memory pressure can be reduced by processing shorter segments. The GTX 1050 Ti profile therefore uses segmented inference and CPU fallback.

## Stems produced

The worker writes these files into a folder beside the source track:
- `Vocals.wav`
- `Drums.wav`
- `Bass.wav`
- `Other.wav`

The VST3's **Open Stem Folder** button opens the output folder after a successful separation.

## Build

The workflow in `.github/workflows/windows-build.yml` builds on a hosted Windows runner, packages the worker, and compiles an installer.

- Open the repository's **Actions** tab.
- Open the latest successful **MIR Stem Splitter Windows Build** run.
- Download the `MIR-Stem-Splitter-Setup-Windows-x64` artifact.

## Licensing note

JUCE is distributed under its open-source/commercial licensing terms. Confirm that the applicable JUCE licence is suitable before commercial distribution of MIR.
