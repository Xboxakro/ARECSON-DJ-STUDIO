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

DSP foundation added on branch audio-engine:
- Added AudioMixerCore, a shared stereo-float mixer for two already-decoded deck buffers.
- Includes per-deck gain, three-band low/mid/high biquad EQ, variable low-pass/high-pass filter, master gain and constant-power crossfader.
- Controls are published through atomics; process() performs no allocation, file access, logging or explicit locking.
- Added the source to the native CMake target.
- Expanded automated regression tests for hard-left/hard-right crossfader behavior, master gain, disabled decks, low/high EQ frequency response, and low-pass attenuation.
- Updated the native CI workflow so pushes to `audio-engine` are included as well as `native-cpp`.
- This is a DSP core only: it is not yet connected to a live audio device or the deck decoders, and therefore does not yet change the sound of the application.
- Next: add offline decoding/buffer transport, connect a single audio output callback, add DSP tests, and validate both CI builds.

Important: sample rate must be configured before the audio callback starts. Do not call setSampleRate concurrently with process().

## Backend dependency decision (research checked 2026-12-31)

Selected backend: miniaudio v0.11.26. Pin the exact upstream source commit `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6` (release commit for tag `0.11.26`); do not use a moving branch or tag-only dependency for release builds.
- Official project documentation describes a low-level device callback suitable for a single output device and application-owned mixing.
- Version 0.11.26 includes the upstream fixes published on 2026-10-31; pinning this release also avoids the WAV decoder issue fixed in this release (CVE-2026-150624).
- Built-in file decoders include WAV, MP3 and FLAC; other formats can use custom decoders.
- Desktop backends include WASAPI on Windows and ALSA, PulseAudio and JACK on Linux.
- The project offers public-domain or MIT No Attribution licensing.
- Official sources: https://miniaud.io/docs/manual/index.html, https://github.com/mackron/miniaudio/releases/tag/0.11.26, https://github.com/mackron/miniaudio/commit/877ea4a7c2601c7b0f2a44e83dfac42e6470fea6 and https://github.com/mackron/miniaudio/blob/master/LICENSE

Integration rule: keep decoding and file access off the device callback. Decode on worker threads into bounded/preallocated buffers; the callback only consumes available PCM, calls AudioMixerCore, and writes silence for underruns. Do not fetch an unpinned moving branch in release builds.
