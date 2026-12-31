# ARECSON DJ STUDIO for Android

## Android port

The Android edition is being developed on the dedicated `android` branch, based on the native C++ desktop audio engine. It is intended to be a real Qt/C++ Android application, not an Electron or browser wrapper.

## Planned application features

- Two decks with local audio-file loading, play/pause, cue, seek and track time.
- Channel gain, three-band EQ, filter, pitch and crossfader.
- Touch-friendly layout for phones and tablets.
- USB-MIDI controller support, with MIDI Learn for supported controls.
- USB audio output selection where Android exposes the device.
- Independent headphone cue only when the connected USB audio device and Android audio stack expose a suitable multichannel output.

## Android platform requirements

- Qt 6 for Android and the Android SDK/NDK.
- Android USB host / USB OTG support on the phone or tablet.
- USB permission handling for connected controllers.
- Android-compatible low-latency audio using AAudio or OpenSL ES through miniaudio.
- A dedicated Android MIDI implementation. The desktop RtMidi and Windows WinMM backends are not Android MIDI backends and must not be assumed to work on Android.

## Numark Party Mix Live compatibility

The Party Mix Live is the intended controller, but compatibility is not yet certified. USB-MIDI detection, jog messages, touch sensing, audio device exposure, power requirements and headphone routing must all be tested on a real Android device. A powered USB-C OTG hub may be required.

A two-channel stereo output can play the mix, but cannot provide independent headphone cue. Four-channel USB audio is required for separate master and cue outputs, and Android devices do not all expose those channels.

## Build and release status

This branch is the Android port work area. No APK or AAB is published yet. Do not treat the desktop Windows/Linux packages as Android installers. An Android package will be published only after the Android target builds successfully and its basic playback and permission flow have been checked.

## Hardware test checklist

1. Confirm Android USB-host support and grant USB device permission.
2. Detect the controller and receive MIDI messages reliably.
3. Validate play, cue, faders, knobs, jog and jog-touch mapping.
4. Play audio without dropouts at supported sample rates.
5. Check USB audio channel count and master/headphone routing.
6. Test disconnect/reconnect, screen rotation, backgrounding and audio focus.
