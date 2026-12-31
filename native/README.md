# ARECSON DJ STUDIO — Native Edition

This is the beginning of the real desktop application, separate from the earlier HTML prototype.

## Technology
- C++20 and Qt 6 Widgets for a native desktop interface.
- Qt Multimedia for two independent audio decks.
- RtMidi (optional at build time) for MIDI input discovery.
- CMake for Linux Mint and Windows builds.

## Current foundation
- Two independent players with load, play, pause and stop.
- Cue point set/return.
- Position seeking and track time.
- Channel levels, master level and software crossfader.
- MIDI input discovery when RtMidi is installed.

## Numark Party Mix Live
The project is being tailored to the Party Mix Live. The exact button, jog, pad, LED and encoder assignments must be captured from the physical controller before they are hard-coded. The first hardware stage is device discovery and MIDI event capture; no unverified mapping is claimed.

## Build on Linux Mint
Install dependencies:
```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev qtmultimedia6-dev librtmidi-dev
```
Build:
```bash
cmake -S native -B build
cmake --build build -j"$(nproc)"
./build/arecson-dj
```

If RtMidi is unavailable, the application still builds but MIDI device discovery is disabled.

## Status
Early native foundation. EQ, filters, jog-wheel behavior, waveform analysis, beat grids, MIDI learning/mapping and audio-device routing are planned next. Physical controller validation is required.
