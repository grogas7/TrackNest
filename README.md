# DAW

A low-latency desktop DAW for Windows 10/11 and macOS 13+, built on JUCE and
Tracktion Engine (C++20, CMake).

**Status: Milestone 4.** Import audio, arrange it on several tracks, and edit it with
undo, with VST3 effects on each track. Projects cannot be saved yet. See
[docs/ROADMAP.md](docs/ROADMAP.md).

## Requirements

- CMake 3.22+, Ninja and Git
- Windows: Visual Studio with the "Desktop development with C++" workload, which
  includes CMake and Ninja
- macOS: Xcode, plus `brew install cmake ninja`

JUCE and Tracktion Engine are downloaded on the first configure, so that step
needs a network connection. Their versions are pinned in
[cmake/Dependencies.cmake](cmake/Dependencies.cmake).

## Build and run

On Windows, use **Developer PowerShell for VS** from the Start menu. A normal
terminal does not have the compiler on its PATH.

```
cmake --preset debug
cmake --build --preset debug
```

Run it on Windows:

```
.\build\debug\DAW_artefacts\Debug\DAW.exe
```

Run it on macOS:

```
open build/debug/DAW_artefacts/Debug/DAW.app
```

Use the `release` preset for an optimised build.

## Using it

Drop audio files on a track, or use File > Import audio. WAV, AIFF, FLAC and OGG work
everywhere; MP3 works where the operating system can read it, as Windows can.
File > Insert test tone adds a 440 Hz tone for quick checks.

| To | Do this |
| --- | --- |
| Play or stop | Space |
| Move the playhead | Click the ruler, or Home for the start |
| Set the loop region | Drag along the strip above the ruler's numbers |
| Select more clips | Shift-click |
| Move a clip | Drag it, to another track if you like |
| Trim a clip | Drag either edge |
| Split, delete, duplicate | S, Delete, Ctrl+D |
| Cut, copy, paste at the playhead | Ctrl+X, Ctrl+C, Ctrl+V |
| Undo, redo | Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y |
| Zoom, scroll sideways | Ctrl+wheel, Shift+wheel |

On macOS, use Cmd instead of Ctrl.

The panel on the right has the current track's VST3 effects, with their editors and
parameters, and a tab for the audio device. New plugins are found at launch; Rescan
checks every one again, including any that failed before. Buffer sizes the device
refuses are greyed out, and your choice of device is kept for the next launch.

The device and latency are also logged on every change and each time playback starts:

- Windows: `%APPDATA%\DAW\DAW.log`
- macOS: `~/Library/Logs/DAW/DAW.log`

## Tests

`ctest --preset debug` runs the unit tests, which cover editing, undo and the mouse on
the timeline. They are part of the debug app, so build that first.

## Audio input

The app opens the default microphone as well as the output, because input latency
is half of the round trip. Nothing is recorded or played back from it.

## Known issues

- **macOS is not verified.** The project has only been built and run on Windows. CI
  passes on Windows, but GitHub cancelled the macOS jobs because it had no macOS runner
  available.
- **Tracktion Engine is pinned to an untagged commit.** Tracktion v3.2.0 with
  JUCE 8.0.6 was replaced by commit `9d622faa` with JUCE 8.0.18, because 8.0.6
  lacks JUCE's security fixes for malformed audio files and bad plugin data, and
  v3.2.0 does not compile with 8.0.18.
- **The 10 ms round-trip target is out of reach on the development PC.** Shared mode
  allows only 480 samples (20 ms). In exclusive mode Windows reports a 3 ms minimum
  period for the device, which counts twice in each direction, so 12 ms is the floor
  (144 samples at 48 kHz). The target stays as a goal for better audio interfaces and
  ASIO. It is not a hard requirement for M2 or M3.
- **Exclusive mode silences other apps on that device**, and some microphones refuse
  it. If so, choose another input, or None.
- **Changing the mode freezes the window for about 1.5 s.** JUCE waits that long
  between closing one driver and opening the next.
- **Windows' built-in MIDI synth is kept off.** It plays through the default audio
  device, which blocks exclusive mode.
- **A plugin that crashes during playback takes the app down with it.** Plugins run
  inside the app; only scanning happens in a separate process. Hosting plugins
  outside the app is deferred.
- **Loading a plugin freezes the window until it is ready**, about 2.6 s for
  AmpliTube 5. VST3 plugins have to be created on the message thread.
- **Space may not reach the transport while a plugin's window has focus.** Not tested.
- **Nothing is kept after closing the app**, because there is no project saving yet.
  VST3 instruments are not listed, because there is no MIDI yet.
- **Some changes cannot be undone:** plugin parameter moves, the playhead and loop, and
  the audio device settings.
- **There is no grid snapping.**
- **Overlapping clips on one track play together.**
- **Clips cannot be selected by dragging a box around them.** Shift-click instead.
- **The ruler shows seconds only**, not bars and beats.
- **Clips refer to the imported files where they are**, so the files have to stay
  there.
- **Debug builds report a 64-byte leak on exit** if a plugin's editor was opened: one
  accessibility object. Minor, cause not found.
- **Connecting or removing a MIDI device can stop playback.** Tracktion rebuilds
  its playback graph when the MIDI device list changes.

## License

DAW is licensed under the GNU Affero General Public License, version 3. See
[LICENSE](LICENSE). That license also satisfies the open-source terms of both
dependencies:

| Dependency       | Used under | Also available under   |
| ---------------- | ---------- | ---------------------- |
| JUCE 8           | AGPLv3     | JUCE commercial        |
| Tracktion Engine | GPLv3      | Tracktion commercial   |
