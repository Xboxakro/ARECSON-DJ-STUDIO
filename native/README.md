# ARECSON DJ STUDIO — Native Edition

Native C++ desktop DJ application for Linux and Windows. The earlier HTML/Electron prototype is separate from this native application.

## What is it for?

The program lets you load and mix two local audio tracks. Each deck has its own transport and controls, while the central mixer provides channel levels and crossfading. MIDI Learn lets you assign supported actions to a connected MIDI controller without hard-coding every controller layout.

## Current functionality

- Two audio decks with local file loading, play, pause and stop.
- Cue point set/return, seeking and track time display.
- Independent channel levels, master level and software crossfader.
- Per-deck pitch adjustment (±8%).
- Per-deck low/mid/high EQ and low-pass/high-pass filter.
- MIDI device discovery, event monitor and MIDI Learn.
- Learnable Play/Cue, crossfader, channel level, pitch, jog and jog-touch actions.
- Four hot-cue slots per deck.
- Saved MIDI mappings and selectable audio output device.
- Audio engine and DSP mixer core with buffered playback.

## Download packages

Download the latest successful run from [GitHub Actions](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/actions/workflows/native-build.yml). The **Artifacts** section contains:

- **Windows x64 ZIP:** extract it and run `arecson-dj.exe`. The archive includes the Qt runtime files deployed by the build.
- **Linux x86_64 artifact:** includes a Debian `.deb` package and a `.tar.gz` archive. Install the DEB on compatible Debian-based distributions such as Linux Mint, Debian or Ubuntu.

Artifacts are temporary CI builds retained for 30 days. They are not signed installers or stable releases.

## Build on Linux Mint

Install the build dependencies:

```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev librtmidi-dev
```

Configure, build and run:

```bash
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/arecson-dj
```

## Build on Windows

Use CMake, Qt 6.8.3 and the MSVC 2022 x64 toolchain. Configure and build from a Visual Studio Developer PowerShell:

```powershell
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The Windows build uses the Windows Multimedia API (WinMM) for MIDI input.

## Numark Party Mix Live: compatibility status

The Party Mix Live is the target controller, but its complete physical mapping has not yet been validated. MIDI Learn supports mapping actions from available MIDI messages.

Important limitations:
- Jog currently performs relative track seeking; it is **not authentic audible scratch playback**.
- Hardware LED feedback is not confirmed.
- Independent headphone CUE requires an audio interface and OS output exposing suitable multichannel channels. A stereo-only output cannot provide an independent headphone mix.
- Automatic BPM analysis, beatgrid and waveform display are not implemented.
- Physical tests with the Party Mix Live are still required on both Windows and Linux.

A successful CI build and DSP test confirm that the code compiles and the tested DSP core passes automated tests. They do not certify every audio device or controller.

## Project status

Early development/testing build. Please include OS version, audio interface/controller model and reproduction steps when reporting bugs.


### ARECSON RGB fullscreen mode

The ARECSON RGB switch opens a full-screen three-column light scene driven by
the post-mix master spectrum (bass, mids and highs). The scene is audio-reactive,
not a free-running colour animation. Use **APAGAR RGB** or close the window to
return to the controller; closing it also resets the RGB switch. This is an
on-screen visual mode and does not claim to control external physical LEDs.

## Grabación de sesiones

El menú **PROGRAMA** ofrece dos destinos para grabar la salida estéreo MASTER:

- **WAV**: PCM estéreo, 48 kHz y 16 bits, sin compresión.
- **MP3**: codificación a 320 kbps mediante FFmpeg y libmp3lame. La aplicación graba primero un WAV temporal y lo convierte al detener la sesión; el WAV temporal se elimina únicamente si la conversión termina correctamente.

Para usar la opción MP3, FFmpeg debe estar instalado y disponible en el PATH del sistema. Si no está disponible o falla la conversión, el WAV temporal se conserva para no perder la sesión. La grabación incluye la mezcla procesada por el motor MASTER (ambos decks y su mezcla).
