# EXODUS Stem Splitter (VST3)

EXODUS-branded JUCE VST3 and offline AI companion worker for FL Studio on Windows x64.

## Brand direction

The interface uses the EXODUS 1970s pulp-horror and retro sci-fi identity: soot-black panels, blood-orange and ember highlights, a distressed vintage serif wordmark, and warm screen-print colours. The working controls and waveforms stay clean and readable.

## Current development state

The project contains:
- A JUCE VST3 plugin with the EXODUS wordmark and dark orange/red interface.
- Source playback, waveform scrubbing and section selection.
- Four stem lanes (Vocals, Drums, Bass and Other) with independent mute/solo audition and stem export controls.
- BPM/key analysis and range-aware AI separation.
- A separate Demucs worker process, keeping AI inference out of FL Studio's audio callback.
- A Windows GitHub Actions workflow that builds the VST3 and a one-click installer.

## AI engine and performance

The worker supports Fast, Balanced and Maximum quality profiles, adaptive resource choices for lower-memory PCs, and CUDA-to-CPU fallback. The first use of a Demucs model may require an internet connection to download it; subsequent separation can run offline once the model is cached.

## Stems produced

The worker exports 24-bit WAV files: Vocals, Drums, Bass and Other. Export names include detected BPM and key where available. The plugin opens the output folder after a successful separation.

## Installing and updating

The installer keeps the same installer identity and VST3 plugin identifier as the previous MIR-branded build. Running a new setup package over an existing installation upgrades the plugin and worker in place, removes the old MIR VST3 bundle, and leaves user projects and exported audio untouched. Close FL Studio before updating so Windows can replace the loaded VST3.

## Build

The workflow in `.github/workflows/windows-build.yml` builds on a hosted Windows runner, packages the worker, compiles the installer and uploads the `EXODUS-Stem-Splitter-Setup-Windows-x64` artifact.

## Licensing note

JUCE is distributed under its open-source/commercial licensing terms. Confirm that the applicable JUCE licence is suitable before commercial distribution of EXODUS.
