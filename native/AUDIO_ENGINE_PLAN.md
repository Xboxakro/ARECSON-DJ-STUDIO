# ARECSON DJ STUDIO — Shared audio engine plan

This branch is the native audio-engine workstream. It is intentionally separate from `native-cpp` until the replacement engine builds on both Windows and Linux.

## Product requirements

- Native C++ desktop application; no HTML/Electron runtime.
- One shared audio output/mixer for both decks.
- Per-deck transport, cue point, four hot cues, pitch, channel gain, three-band EQ and filter.
- Master crossfader and a separate headphone cue bus when the selected audio device exposes a usable output route.
- MIDI learn and persistent mappings for the Numark Party Mix Live.
- Windows x64 and Linux x86_64 builds from the same source.

## Engineering sequence

1. Introduce a shared audio engine behind a narrow interface; keep UI and MIDI code independent of the audio backend.
2. Decode supported files off the real-time audio thread. Never access files, allocate memory, log, or take blocking locks inside the audio callback.
3. Mix both decks in one callback, with independent play state, seek/cue state, pitch resampling, gain and crossfader.
4. Add per-deck three-band biquad EQ and a resonant filter; controls must alter the PCM signal, not just the UI.
5. Add jog position/scratch control and validate latency/stability.
6. Add headphone cue routing where the audio backend/device supports separate output channels.
7. Build and package Windows and Linux, then validate with automated tests and report hardware-dependent checks for the user's physical controller.

## Safety and correctness constraints

- Do not claim controller compatibility, scratch, EQ, filter or headphone cue works until implemented and tested.
- Do not replace the current application branch until the new engine compiles on both CI platforms.
- Audio callback must remain real-time safe.
- Unsupported codecs and audio-routing limitations must be clearly reported in the UI/documentation.
- The existing Qt Multimedia deck implementation is a prototype and is not considered a finished DJ engine.

## Current status

Planning baseline only. No shared engine has been implemented in this commit.
