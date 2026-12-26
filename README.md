# DAW

A low-latency desktop DAW for Windows 10/11 and macOS 13+, built on JUCE and
Tracktion Engine (C++20, CMake).

**Status: Milestone 3.** The app plays a generated 440 Hz test tone through VST3
effects on one track, with a transport bar, an audio device panel, and the plugins'
own windows and parameters. See [docs/ROADMAP.md](docs/ROADMAP.md).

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

Press **Space** to play or stop the tone. Pressing Stop while stopped returns to
the start. The panel on the right changes the audio device and shows the latency
the driver reports; sizes the device refuses are greyed out. Your choice is kept for
the next launch.

The panel under the track adds VST3 effects from the standard folders, opens their
editors, bypasses or removes them, and lists their parameters. New plugins are found
at launch; Rescan checks every one again, including any that failed before.

The device and latency are also logged on every change and each time playback starts:

- Windows: `%APPDATA%\DAW\DAW.log`
- macOS: `~/Library/Logs/DAW/DAW.log`

The app opens the default microphone as well as the output, because input latency
is half of the round trip. Nothing is recorded or played back from it.

## Known issues

- **macOS is not verified.** The project has only been built and run on Windows.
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
- **Plugins are not remembered after closing the app**, because there is no project
  saving yet. VST3 instruments are not listed, because there is no MIDI yet.
- **Moving a parameter cannot be undone.** `Edit::UndoManager` records adding,
  removing and bypassing a plugin, but not parameter changes. There is no undo
  button yet either.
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
