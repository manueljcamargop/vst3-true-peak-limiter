# Don - Key Limiter — True Peak Brickwall VST3 Limiter

A mastering-grade **VST3** (and Standalone) True Peak Brickwall Limiter with **ITU-R BS.1770-4 / EBU R128 LUFS** metering and an **AUTO** 30-second loudness calibration mode for streaming & broadcast targets.

## Features

### 1. Limiter Tab (`LIMITER`)
- **Input Gain**: `-12.0 dB` to `+24.0 dB`
- **Output Ceiling**: `-24.0 dBTP` to `0.0 dBTP` (brickwall lookahead limiting)
- **Lookahead**: `0.5 ms` to `10.0 ms` (monotonic sliding-window peak detector with DAW latency compensation)
- **Release**: `10 ms` to `1000 ms` + **Auto Release** (program-dependent crest factor adaptation)
- **Stereo Link**: `0%` (Dual Mono) to `100%` (Stereo Linked)
- **Oversampling**: `1x (Off)`, `2x`, `4x (True Peak)` polyphase IIR oversampling
- **Meters**:
  - Stereo **IN** & **OUT** peak meters with peak hold
  - **GR** (Gain Reduction) meter
  - **ITU-R BS.1770-4** Loudness Panel: **Momentary (400 ms)**, **Short-Term (3 s)**, **Integrated (Gated)**, **LRA (EBU Tech 3342)**, and **True Peak Max (dBTP)** with **Reset**

### 2. Auto Calibration Tab (`AUTO`)
- **30-Second Signal Analyzer**: Measures pre-limiter input loudness (Integrated LUFS) and peak level over 30 seconds.
- **Platform Presets**:
  - **YouTube**: `-14.0 LUFS` | `-1.0 dBTP`
  - **Spotify**: `-14.0 LUFS` | `-1.0 dBTP`
  - **Netflix**: `-27.0 LUFS` | `-2.0 dBTP`
  - **Apple Music**: `-16.0 LUFS` | `-1.0 dBTP`
- **Automatic Calibration**: Automatically sets `Input Gain`, `Output Ceiling`, `Release`, `Auto Release`, and `4x Oversampling` when the 30-second scan completes.

## Building from Source

Requires **CMake 3.22+** and a **C++17** compiler. JUCE 8 is fetched automatically via CMake `FetchContent`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The compiled VST3 plugin will be located at:
`build/ApexLimiter_artefacts/Release/VST3/Don - Key Limiter.vst3`

## Pre-built Binaries

Every push to `main` triggers GitHub Actions to build `.vst3` bundles for **Windows**, **macOS**, and **Linux** under the **Actions** tab.
