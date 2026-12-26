# DAW

A low-latency desktop DAW for Windows 10/11 and macOS 13+, built on JUCE and
Tracktion Engine (C++20, CMake).

**Status: Milestone 1.** The app loops a generated 440 Hz test tone through
Tracktion Engine on the default output device. The window is still blank. See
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

Press **Space** to play or stop the tone. The device, sample rate, buffer size and
latency are logged each time playback starts:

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
- **Latency is above the 10 ms target with default settings.** The Windows default
  (WASAPI shared, 480 samples) reports 20 ms for the round trip. Choosing the
  device type and buffer size comes in Milestone 2.
- **Connecting or removing a MIDI device can stop playback.** Tracktion rebuilds
  its playback graph when the MIDI device list changes.
- **The license decision is pending.** See below.

## License

Not chosen yet; see [LICENSE](LICENSE). Do not publish this repository or
distribute binaries until it is.

| Dependency       | License                          |
| ---------------- | -------------------------------- |
| JUCE 8           | AGPLv3 or commercial             |
| Tracktion Engine | GPLv3 or commercial              |
