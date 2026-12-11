# GainZero2

GainZero2 is a clean, independent JUCE-based VST3 project.

## Project goals

- Transparent gain-reference and peak-metering utility.
- Manual Intelligent and external Sidechain reference modes.
- Compare All and Individual Focus display modes.
- No intentional alteration of the incoming audio.
- Real-time safe audio-thread implementation.

## Status

**Bootstrap stage.** The initial repository structure is being established. No release or tested VST3 binary is claimed yet.

## Requirements

- CMake 3.22+
- C++17 compiler
- Git
- Internet access on first configure (JUCE is fetched at configure time)

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GainZero2_VST3
```

The generated VST3 bundle is normally located under
`build/GainZero2_artefacts/Release/VST3/` (multi-configuration generators).

## Design principles

- No heap allocation, blocking locks, file I/O, or logging in `processBlock`.
- Metering only; the audio signal is passed through unchanged.
- GUI reads published meter snapshots and never blocks the audio thread.
- Features are added incrementally and validated by CI before release.
