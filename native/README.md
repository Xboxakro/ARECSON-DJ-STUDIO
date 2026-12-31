# ARECSON DJ STUDIO — Native Edition

This is the beginning of the real desktop application, separate from the earlier HTML prototype.

## Technology
- C++20 and Qt 6 Widgets for a native desktop interface.
- Qt Multimedia for two independent audio decks.
- RtMidi on Linux and the native Windows Multimedia API for MIDI input discovery and events.
- CMake for Linux Mint and Windows builds.

## Current foundation
- Two independent players with load, play, pause and stop.
- Cue point set/return.
- Position seeking and track time.
- Channel levels, master level and software crossfader.
- MIDI input discovery and live MIDI event monitor when RtMidi is installed.
- MIDI Learn for Play/Cue on both decks, crossfader, channel levels, pitch and eight hot-cue pads.
- Per-deck pitch control (±8%) and four software hot-cue slots.
- Learned mappings are stored in the user's application settings and restored on next launch.

## Numark Party Mix Live
The project is being tailored to the Party Mix Live. The exact button, jog, pad, LED and encoder assignments must be captured from the physical controller. MIDI Learn now supports Play/Cue, crossfader, channel levels, pitch and eight hot-cue pad actions. The first press on an unassigned hot-cue slot stores its position; subsequent presses jump to it. Mappings are saved in application settings. Jog-wheel scratching, EQ, filters, beat matching and LED feedback still require further development and hardware capture.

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

On Linux, install RtMidi with the package above. On Windows, MIDI input uses the built-in WinMM API and does not require RtMidi.

## Status
Early native foundation. The expanded MIDI Learn and hot-cue functions must be tested with the actual Party Mix Live. EQ, filters, jog-wheel/scratch behavior, waveform analysis, beat grids, proper master/cue audio routing and LED feedback remain planned. Physical controller validation is required.
