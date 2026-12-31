# ARECSON DJ STUDIO — Native Edition

Native C++ desktop application for Linux and Windows. The earlier HTML/Electron prototypes are separate and are not the product target.

## Technology
- C++20 and Qt 6 Widgets.
- Qt Multimedia for the current two-deck playback foundation.
- RtMidi on Linux and Windows WinMM for MIDI input.
- CMake for cross-platform builds.

## Implemented foundation
- Two independent audio players with file loading, play, pause and stop.
- Cue set/return, seeking and track time.
- Channel levels, master level and software crossfader.
- MIDI device discovery, event monitor and MIDI Learn.
- Learnable Play/Cue, crossfader, channel level, pitch and eight hot-cue pad actions.
- Per-deck pitch control (±8%) and four hot-cue slots per deck.
- MIDI mappings persist in application settings.

## Party Mix Live status
The application is tailored toward the Numark Party Mix Live, but its exact hardware mapping still needs to be captured and validated on the physical controller. Jog scratching, hardware LED feedback and some controller-specific functions are not implemented yet.

## Build on Linux Mint
Install:
```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev librtmidi-dev
```
Build and run:
```bash
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/arecson-dj
```

## Windows
Build with CMake, Qt 6.8.3 and MSVC 2022 x64. MIDI input uses the Windows Multimedia API (WinMM), so RtMidi is not required on Windows.

## Automated packages
GitHub Actions builds both platforms. It produces a Linux x86_64 DEB and tar.gz, plus a Windows x64 ZIP containing the executable and deployed Qt runtime. Workflow artifacts are temporary CI test packages, not yet signed installers.

## Audio-engine limitation — important
The current version uses two Qt Multimedia players. This is a working starting point for playback, but it is not yet a professional shared DJ audio engine. Proper per-deck EQ, filter DSP, scratch/jog processing, beat synchronization and master/headphone cue routing must be implemented and tested before calling the application complete.

## Validation
A successful CI compile proves that the source builds; it does not prove that the Party Mix Live hardware mapping or audio behavior works. Those require physical testing on Windows and Linux.
