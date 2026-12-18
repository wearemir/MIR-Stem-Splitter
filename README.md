# MIR Stem Splitter (VST3)

MIR-branded JUCE VST3 project for FL Studio on Windows x64.

## Current prototype status

This repository currently builds a **VST3 interface shell**. It passes audio through transparently and displays the MIR sunset-themed interface with four stem lanes.

**AI separation is not implemented yet.** The Load Audio control selects a file for display only; Separate and Export currently show status messages. Do not treat this build as a working stem separator.

## Build

A GitHub Actions workflow in `.github/workflows/windows-build.yml` builds the VST3 on a Windows Server 2022 runner and uploads a ZIP artifact.

- Open the repository's **Actions** tab.
- Select **MIR Stem Splitter Windows Build**.
- Open a successful run.
- Download the `MIR-Stem-Splitter-VST3-Windows` artifact.

## Local build (optional)

Requires CMake, a C++17 compiler, and internet access for JUCE FetchContent.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

## Planned AI integration

The intended next stage is offline four-stem inference (Vocals, Drums, Bass, Other), WAV export, model/runtime packaging, and low-memory settings for GTX 1050 Ti / 16 GB RAM systems. These capabilities are not part of the current prototype.

## Identity

- Product: MIR Stem Splitter
- UI direction: dark interface with magenta/orange/purple sunset palette
- Host target: FL Studio 64-bit
- Format: VST3
