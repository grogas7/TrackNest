# DAW

A low-latency desktop DAW for Windows 10/11 and macOS 13+, built on JUCE and
Tracktion Engine (C++20, CMake).

**Status: Milestone 5.** Arrange audio and MIDI on several tracks, with VST3 plugins on
each, and mix them with sends, return tracks and automation. MIDI can be recorded and
edited in a piano roll. Projects cannot be saved yet. See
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
| Add a track, or a return track | Ctrl+T, Ctrl+Shift+T |
| Make a MIDI clip | Double-click an empty part of a track, or Ctrl+M |
| Record MIDI | Press R on the track, then the R key. The same key stops |
| Show the mixer, piano roll, on-screen keyboard | F3, F4, F5 |

On macOS, use Cmd instead of Ctrl.

**Mixer.** Each track has a strip with its plugins, sends, pan, fader, level meter, MIDI
input and output. A return track collects what other tracks send to it, or have as their
output, so that they can share an effect or a fader. Add one with + Return, then use
+ Send on a track, or the button marked with an arrow to change where the track goes.
Click a send's name to put it before or after the fader. Routes that would feed back are
greyed out.

**Automation.** Press A on a track to choose what to automate: volume, pan, sends or any
plugin parameter. In the lane that appears, click to add a point, drag to move it, and
right-click or double-click to delete it. While two or more points control a fader, it
follows them and cannot be moved; On in the lane's header switches them off.

**MIDI.** Add an instrument from the Plugins tab. The 4OSC synth is built in, so this
works with no plugins installed. Press R on the track to arm it: it then plays whatever
comes from your MIDI keyboard, or from the on-screen one. In the piano roll, click to
draw a note, drag to move it, drag its right edge to change its length, and right-click
or press Delete to remove it. Shift-drag selects several, and the arrow keys move them.

The panel on the right has the current track's plugins, with their editors and
parameters, and a tab for the audio device. New plugins are found at launch; Rescan
checks every one again, including any that failed before. Buffer sizes the device
refuses are greyed out, and your choice of device is kept for the next launch.

The device and latency are also logged on every change and each time playback starts:

- Windows: `%APPDATA%\DAW\DAW.log`
- macOS: `~/Library/Logs/DAW/DAW.log`

## Tests

`ctest --preset debug` runs the unit tests, which cover editing, undo, the mouse on the
timeline, automation lanes and piano roll, MIDI recording, and what mixing and routing do
to the sound. They are part of the debug app, so build that first.

## Audio input

The app opens the default microphone as well as the output, because input latency
is half of the round trip. Nothing is recorded or played back from it: audio recording
is not implemented yet.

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
- **Some changes cannot be undone:** moving a VST3 plugin's parameter by hand, which MIDI
  input a track has and whether it is armed, the playhead and loop, and the audio device
  settings. Undo is off while recording.
- **Audio cannot be recorded.** Recording from a microphone is not implemented; only MIDI
  recording exists. The R buttons and Record are for MIDI, and the input chosen in the
  Audio device tab is only used to measure latency.
- **VST3 instruments and real MIDI keyboards are not tested.** The development PC has
  neither. MIDI was tested with the built-in synth and the on-screen keyboard.
- **There is no metronome or count-in** to record against.
- **Soloing a return track on its own is silent**, because the tracks feeding it are not
  soloed. Solo those instead: returns keep sounding.
- **The master has no plugins and no automation**, and automation cannot be recorded by
  moving a fader.
- **Only the piano roll snaps to a grid.** The timeline does not, for clips or automation.
- **Notes cannot be copied and pasted** in the piano roll.
- **Overlapping clips on one track play together.**
- **Clips cannot be selected by dragging a box around them.** Shift-click instead.
- **The timeline's ruler shows seconds only.** The piano roll shows bars and beats.
- **Clips refer to the imported files where they are**, so the files have to stay
  there.
- **Debug builds report a 64-byte leak on exit** if a plugin's editor was opened: one
  accessibility object. Minor, cause not found.
- **A MIDI device connected during playback appears once playback stops.** Tracktion
  rebuilds its playback graph to use it, which would stop playback or lose a recording.

## License

DAW is licensed under the GNU Affero General Public License, version 3. See
[LICENSE](LICENSE). That license also satisfies the open-source terms of both
dependencies:

| Dependency       | Used under | Also available under   |
| ---------------- | ---------- | ---------------------- |
| JUCE 8           | AGPLv3     | JUCE commercial        |
| Tracktion Engine | GPLv3      | Tracktion commercial   |
