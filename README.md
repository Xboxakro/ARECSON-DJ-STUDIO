# ARECSON DJ STUDIO

**Native DJ desktop application for Windows 10/11 and Linux 64-bit.**

ARECSON DJ STUDIO is a two-deck DJ application built with C++20 and Qt 6. It is designed for mixing local audio files and learning MIDI controls, with a focus on the Numark Party Mix Live.

## Features currently implemented

- Two independent decks for loading local audio files.
- Play, pause, stop, cue set/return, track seeking and time display.
- Per-deck channel volume, master volume and software crossfader.
- Per-deck pitch control (±8%).
- Three-band EQ (low, mid, high) and low-pass/high-pass filter controls per deck.
- MIDI device input and MIDI Learn for assigning controller actions.
- Learnable play/cue, crossfader, channel volume, pitch, jog and jog-touch actions.
- Four hot-cue slots per deck (eight total).
- Saved MIDI mappings and audio output device selection.
- Audio engine with buffered playback and DSP mixer core.

## Manual para aprender a pinchar

El programa incluye un acceso **GUÍA PARA APRENDER** en la barra superior. Abre una guía en español para principiantes sobre la Numark Party Mix Live: función de cada control, carga de canciones, PLAY/CUE, preescucha, mezcla de dos temas, tempo, EQ, loops, hot cues, scratch y ejercicios prácticos. El documento independiente está en `docs/party-mix-live-guide.html` y puede abrirse en cualquier navegador. La guía distingue las funciones del hardware de las que ya están verificadas en la versión actual del software.

## Download the application

Open [GitHub Actions — Native C++ build and packages](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/actions/workflows/native-build.yml), select the latest successful run, and find the **Artifacts** section at the bottom.

| Artifact | Platform | Contents |
|---|---|---|
| `arecson-dj-studio-windows-x64` | Windows 10/11, x64 | ZIP containing `arecson-dj.exe` and the deployed Qt runtime libraries. |
| `arecson-dj-studio-linux-x86_64` | Linux x86_64 | DEB package and TAR.GZ archive containing the application. |

### Windows

1. Download `arecson-dj-studio-windows-x64`.
2. Extract the ZIP to a folder.
3. Run `arecson-dj.exe`.

### Linux Mint, Debian or Ubuntu

1. Download `arecson-dj-studio-linux-x86_64`.
2. Extract the downloaded artifact.
3. Install the included `.deb` package (for example, open it with the software installer, or run `sudo apt install ./package-name.deb`).

**Artifact retention:** GitHub Actions keeps these downloads for 30 days. They are CI test builds, not signed installers or stable releases. If an artifact has expired, use the latest successful workflow run.

## Numark Party Mix Live status and limitations

The application is being developed with the Numark Party Mix Live as a target controller. MIDI Learn is available, but the exact mapping and operation must still be validated on the physical controller.

- Jog input currently provides relative track seeking; it is **not yet authentic audible forward/reverse scratching**.
- Hardware LED feedback is not confirmed.
- Independent headphone CUE requires an audio device and operating-system configuration exposing a suitable multichannel output. A normal stereo-only output cannot provide an independent headphone mix.
- Automatic BPM analysis, beatgrid and waveform display are not implemented.
- A successful CI build and DSP test do not prove physical controller compatibility or audio behavior on every computer.

## Build from source

See [native/README.md](native/README.md) for Linux Mint and Windows build requirements and commands.

## Project status

This is an early development build. Please report bugs with your operating system, audio device, controller model and steps to reproduce the issue.
