# ARECSON DJ STUDIO for Android

## Project status

The dedicated `android` branch contains the first native Qt/C++ Android port work. It is not a web page or Electron wrapper. The Android target is configured for ARM64 and has a dedicated GitHub Actions APK build workflow.

The Android interface now switches to a vertically stacked, scrollable touch layout on phones. The same two-deck engine and mixer UI are shared with the desktop target.

## Current application code

- Two decks with local audio-file selection, play/pause, cue, seek and track time.
- Channel gain, three-band EQ, filter, pitch and crossfader.
- Four hot-cue slots per deck.
- Android-specific Qt application sizing and touch-friendly scrolling.
- miniaudio configured to use Android AAudio/OpenSL ES backends.
- Android manifest and ARM64 build configuration.

## Not implemented yet

- Android USB-MIDI input is bridged through Android's `android.media.midi` API. USB MIDI device discovery and connect/disconnect callbacks are implemented in the Java activity and forwarded to the C++ MIDI manager. This path has compiled successfully, but physical controller input still needs testing.
- The app currently targets class-compliant USB MIDI devices; vendor-specific USB protocols are not implemented.
- Android audio-device selection and independent headphone-CUE routing have not been verified on a real device.
- The APK workflow builds an ARM64 package. The workflow now signs the output with Android `apksigner` (v1/v2/v3) and verifies the signature before publishing it. A phone install and hardware test are still required.

Do not describe Party Mix Live hardware compatibility as certified until it has been tested on a real Android phone/tablet.

## Build target

The workflow `.github/workflows/android-build.yml` targets Android ARM64 (arm64-v8a), Android API 23 minimum, Qt 6.8.3 and Android NDK 26.1.10909125. A successful workflow run will publish a signed ARM64 APK artifact named `ARECSON-DJ-STUDIO-Android-APK`.

## Numark Party Mix Live compatibility

The Party Mix Live remains the target controller, but compatibility is not certified. Before calling the Android edition complete, it must be tested on a real Android phone/tablet for:

1. USB OTG connection, permission grant, disconnect and reconnect.
2. MIDI detection and reliable input from buttons, knobs, faders, jog wheels and jog touch.
3. Audio playback without dropouts.
4. USB audio output channel count and separate master/headphone routing.
5. Audio focus, screen rotation, backgrounding and return to the app.

A powered USB-C OTG hub may be required. A stereo-only output cannot provide independent headphone cue; separate master and cue require a compatible multichannel USB audio device and Android audio routing support.
