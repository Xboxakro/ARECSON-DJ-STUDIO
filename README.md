# ARECSON DJ STUDIO

**Native DJ desktop application for Windows 10/11 and Linux 64-bit.**

ARECSON DJ STUDIO is a two-deck DJ application built with C++20 and Qt 6. It is being developed around the Numark Party Mix Live, with the goal of matching its two-deck layout and learning workflow.

## Implemented in this development build

- Two independent decks with local audio-file loading.
- CANCIONES menu: load a track into Deck A or Deck B; shortcuts `Ctrl+1` and `Ctrl+2`.
- Drag and drop local audio files onto the application.
- Play, pause, stop, set/return CUE, seek, track time and waveform display.
- Per-deck channel volume, master volume and software crossfader.
- Per-deck pitch control (±8%).
- Per-deck LOW/MID/HIGH EQ and filter controls.
- Hot cues and beat/manual loop controls in the software interface.
- MIDI input via RtMidi on Linux and WinMM on Windows.
- MIDI device selection, event monitor, MIDI Learn and persistent mappings for transport, jog touch/relative jog, pads, pitch, EQ, filter, channel faders, crossfader and master.
- Fractional audio cursor with interpolation and signed jog-rate handling while jog touch is active, forming the software basis for forward/reverse scratching.
- Keyboard menu for basic practice without a controller.
- Spanish beginner guide integrated into the application.

## Manual para aprender a pinchar

Use **GUÍA PARA APRENDER** in the application menu. The Spanish guide explains the Party Mix Live-style controls, loading songs, PLAY/CUE, pre-listening, mixing two tracks, tempo, EQ, loops, hot cues, scratch concepts and practice exercises.

The standalone manual is at [docs/party-mix-live-guide.html](docs/party-mix-live-guide.html) and can be opened in a web browser.

## Download the latest CI packages

[Open the successful build run for commit 48905fa](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/actions/runs/52969412817).

In its **Artifacts** section, download:

| Artifact | Platform | Contents |
|---|---|---|
| `arecson-dj-studio-windows-x64` | Windows 10/11, x64 | ZIP containing `arecson-dj.exe` and deployed Qt runtime libraries. |
| `arecson-dj-studio-linux-x86_64` | Linux x86_64 | DEB package and TAR.GZ archive containing the application. |

Direct artifact pages:
- [Windows x64 package](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/actions/runs/52969412817/artifacts/18332380366)
- [Linux x86_64 package](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/actions/runs/52969412817/artifacts/18331851727)

### Windows

1. Download the Windows artifact and extract its ZIP.
2. Keep the extracted application files together in the same folder.
3. Run `arecson-dj.exe`.

### Linux Mint, Debian or Ubuntu

1. Download and extract the Linux artifact.
2. Install the included `.deb` package (for example, open it with the software installer, or run `sudo apt install ./package-name.deb`).

**Artifact retention:** GitHub Actions keeps these downloads for 30 days. These are CI development packages, not signed installers or a stable release. If they expire, use the latest successful workflow run.

## Numark Party Mix Live: validation status

The project targets the Numark Party Mix Live, but a successful build is not proof of full physical-controller compatibility. The latest CI run completed configuration, compilation, DSP tests and packaging successfully on Windows x64 and Linux x86_64.

The following still require a physical Party Mix Live and listening tests:

- MIDI Learn mapping of every physical button, knob, fader, jog-touch sensor and jog encoder.
- Audible, sustained scratching, including buffer stability, latency and correct recovery when the jog is released. The current engine contains signed jog-rate cursor handling, but this has not been certified on the controller.
- MIDI OUT and hardware LED feedback, only if the controller exposes a supported output protocol. MIDI OUT is not currently implemented.
- Independent headphone CUE, which requires an audio device exposing a suitable multichannel output.
- Visual comparison of every control's position and proportions against the physical Party Mix Live. The current interface is a functional development layout, not yet certified as an exact 1:1 replica.

Other limitations:
- Automatic BPM detection and beatgrid analysis are not yet implemented.
- DSP CI tests currently cover the audio mixer core; they do not simulate the physical controller or certify real-world audio output.

## Build from source

See [native/README.md](native/README.md) for Linux Mint and Windows build requirements and commands.

## Project status

Active development build. Please report issues with the operating system, audio device, controller model and reproduction steps.
