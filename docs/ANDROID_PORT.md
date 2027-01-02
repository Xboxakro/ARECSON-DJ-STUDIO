# Android port feasibility — ARECSON DJ STUDIO

## Goal
A native Android build that can use a phone/tablet as the host and connect a Numark Party Mix Live over USB OTG.

## Feasibility
The shared C++ audio/DSP layer is reusable, but Android is a separate platform port, not a repackaged desktop build.

- Build the Qt 6 application with the Android NDK and an Android deployment package (APK/AAB).
- Enable miniaudio's Android audio backends (AAudio/OpenSL ES); the current desktop CMake configuration only enables WASAPI, ALSA and PulseAudio.
- Add an Android USB-host permission/device layer. Android's USB host support and USB-MIDI support depend on the Android version and the phone's USB-host implementation.
- Implement MIDI through Android's USB-MIDI/MIDI APIs (with JNI where needed), then map the Party Mix Live controls using MIDI Learn.
- Verify multichannel USB audio separately. Independent master and headphone cue require the controller to expose at least four playback channels to Android and the Android audio stack to open them. This is not guaranteed by OTG alone.
- Keep a stereo fallback for phones/controllers that expose only two output channels; in that mode, independent cue monitoring is unavailable.

## Hardware acceptance tests
1. Phone supports USB host/OTG and supplies enough power, or use a powered USB-C hub.
2. Android detects the controller and grants USB/MIDI access.
3. All required MIDI controls are received reliably, including jog touch and jog movement.
4. Audio playback is stable at 44.1/48 kHz with no underruns.
5. The controller exposes four output channels; master is routed to channels 1/2 and cue to 3/4.
6. Confirm headphone output, latency and disconnect/reconnect behaviour on the actual phone and controller.

## Current status
This document is a technical feasibility plan, not an Android build. Desktop Windows/Linux remains the first target. Android should be a dedicated follow-up milestone after the desktop audio routing and hardware tests are complete.
