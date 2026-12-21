# Lox Studio

A Windows desktop DAW written in C++17 with JUCE and CMake. Independent project,
own visual identity: nothing here is taken from Image-Line or any other DAW.

This repository is **phase 1**: a real, working audio engine and a real editor
shell. Everything listed under "Working" has been run and verified; everything
under "Not built yet" simply does not exist in the UI, so there are no dead
buttons.

## Working (phase 1)

- **Audio engine** (`Source/Audio`): multitrack playback from a lock-free,
  allocation-free audio callback. Project data reaches the audio thread as an
  immutable snapshot; clip audio is decoded once and shared.
- **Import and playback**: WAV, AIFF, FLAC and MP3 clips, resampled on the fly,
  5 ms fades at clip edges, per-clip and per-track gain, constant-power pan,
  mute, solo.
- **Transport**: play/stop, position in bars:beats:ticks, tempo (20-300 BPM),
  time signature (4/4, 3/4, 6/8, 5/4, 7/8, 12/8), loop region, metronome click.
- **Playlist**: real waveforms, drag clips to move them, snap to 1/4 beat,
  zoom, delete, duplicate, add/rename/delete tracks, per-track mute and solo.
- **Mixer**: channel strip per track (fader, pan, mute, solo, peak meter) and a
  master strip with stereo metering.
- **Projects**: save/load `.lox` JSON projects (versioned format), relative
  media paths, missing-file detection on open.
- **Export**: offline render of the arrangement to 24-bit WAV.
- **Audio devices**: device, sample rate and buffer size selection (WASAPI /
  DirectSound on Windows) through the standard JUCE device panel.
- **Instrument channels (phase 2)**: a polyphonic subtractive synth per channel
  (saw/square/sine/triangle with PolyBLEP anti-aliasing, resonant TPT low-pass
  filter, ADSR, level), a channel rack with a 16/32/64 step sequencer, per-channel
  mute/solo/meter, and a piano roll with note drawing, dragging, deleting and a
  velocity lane. Pattern notes play in sync with the audio clips.
- **Tests**: `tests/engine_tests.cpp` (77 headless checks: mix level, gain,
  pan, mute, solo, transport, loop, metronome, project round trip, missing
  files, timeline maths, synth pitch/velocity/filter, pattern timing, channel
  save/load) plus `Lox Studio.exe --selftest` which exercises the app itself
  (export, save, reopen, UI render) on Windows.

## Not built yet

MIDI input/export, automation, VST3 hosting, built-in effects (reverb, delay,
EQ...), drum sampler channels, recording, Arabic maqam tools, MP3/FLAC export,
undo/redo, dockable panels, themes, extension API. The engine and the project
format are structured so these can be added without touching the audio
callback.

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

JUCE 7.0.12 is fetched automatically by CMake. The build produces
`build/LoxStudio_artefacts/Release/Lox Studio.exe` (portable, no installer yet)
and `LoxEngineTests.exe`.

## Command line

- `Lox Studio.exe --selftest <folder>` runs the app self test and writes
  `report.txt`, `mix.wav` and `ui.png`.
- `Lox Studio.exe --screenshot <file.png>` renders the full window layout to a
  PNG without opening a window (used by CI).

## Keyboard

| Key | Action |
| --- | --- |
| Space | Play / stop |
| Delete | Delete the selected clip |
| Ctrl+N / Ctrl+O / Ctrl+S | New / open / save project |
| Ctrl+Shift+S | Save as |
| Ctrl+E | Export mix to WAV |
| Ctrl+I | Import audio |
| Ctrl+D | Duplicate the selected clip |
| Tab bar | Switch between MIXER, CHANNEL RACK and PIANO ROLL |

## Licence

JUCE is dual licensed: AGPLv3 or a commercial licence. This project is
distributed under the **AGPLv3**, which is why the source lives in a public
repository. If it is ever shipped as a closed-source product, a JUCE commercial
licence is required.
