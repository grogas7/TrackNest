# TrackNest

A low-latency desktop DAW for Windows 10/11 and macOS 13+, built on JUCE and
Tracktion Engine (C++20, CMake).

**Status: Milestone 6.5.** Arrange audio and MIDI on several tracks, with VST3 plugins on
each, and mix them with sends, return tracks and automation. Audio and MIDI can be
recorded, and MIDI edited in a piano roll. Projects can be saved and opened again. The look
of the app can be changed, down to single colours. See [docs/ROADMAP.md](docs/ROADMAP.md).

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
.\build\debug\TrackNest_artefacts\Debug\TrackNest.exe
```

Run it on macOS:

```
open build/debug/TrackNest_artefacts/Debug/TrackNest.app
```

Use the `release` preset for an optimised build.

## Using it

Drop audio files on a track, or use File > Import audio. WAV, AIFF, FLAC and OGG work
everywhere; MP3 works where the operating system can read it, as Windows can.
File > Insert test tone adds a 440 Hz tone for quick checks.

| To | Do this |
| --- | --- |
| Start, open, save a project | Ctrl+N, Ctrl+O, Ctrl+S, and Ctrl+Shift+S for Save as |
| Change the settings and the colours | Ctrl+comma |
| Quit | Ctrl+Q |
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
| Record audio | Press the R button on the track, then the R key. The same key stops |
| Record MIDI | Press the MIDI button on the track, then the R key |
| Show the mixer, piano roll, on-screen keyboard | F3, F4, F5 |
| Show the actions panel, the browser | F6, F7 |
| Change a track's colour | Click the colour at its left, or right-click its name |
| Count bars or seconds | Right-click the ruler |

On macOS, use Cmd instead of Ctrl.

**The window.** The actions panel at the left has the most useful commands with their
shortcuts. Each track has its name, inputs and gain at the left, and its plugins, level, mute
and solo at the right. The browser at the right finds plugins by name, maker or kind: click a
star to keep one in Favourites, and double-click to add one to the current track. Its other
tabs have the current track's plugins, with their editors and parameters, and the audio
device. The transport is along the bottom, with the time, the bar and beat, and the tempo.

**Mixer.** Each track has a strip with its plugins, sends, pan, fader, level meter, MIDI
input and output. A return track collects what other tracks send to it, or have as their
output, so that they can share an effect or a fader. Add one with + Return, then use
+ Send on a track, or the button marked with an arrow to change where the track goes.
Click a send's name to put it before or after the fader. Routes that would feed back are
greyed out.

**Automation.** Press the curve icon on a track to choose what to automate: volume, pan, sends or any
plugin parameter. In the lane that appears, click to add a point, drag to move it, and
right-click or double-click to delete it. While two or more points control a fader, it
follows them and cannot be moved; On in the lane's header switches them off.

**MIDI.** Add an instrument from the browser. The 4OSC synth is built in, so this
works with no plugins installed. Press MIDI on the track to arm it: it then plays whatever
comes from your MIDI keyboard, or from the on-screen one. In the piano roll, click to
draw a note, drag to move it, drag its right edge to change its length, and right-click
or press Delete to remove it. Shift-drag selects several, and the arrow keys move them.

New plugins are found at launch; Rescan checks every one again, including any that failed
before. Buffer sizes the device refuses are greyed out, and your choice of device is kept
for the next launch.

The device and latency are also logged on every change and each time playback starts:

- Windows: `%APPDATA%\TrackNest\TrackNest.log`
- macOS: `~/Library/Logs/TrackNest/TrackNest.log`

## Tests

`ctest --preset debug` runs the unit tests, which cover editing, undo, the mouse on the
timeline, automation lanes and piano roll, audio and MIDI recording, what mixing and
routing do to the sound, saving and opening projects, and colour schemes. They are part of the debug app, so build that
first. `TrackNest --run-tests=Projects` runs one group on its own.

## Projects

A project is one `.tracktionedit` file, in Tracktion Engine's own XML format. It holds the
tracks, clips, notes, plugins with their settings, sends, outputs, automation, the mix, the
tempo and the loop. New ones are offered a place in `Documents/TrackNest Projects`, which you can
change in the settings.

- **Audio is not inside the file**, only the paths to it. Audio in the project's folder, or
  in a folder below it, is found again if you move or copy the whole folder.
- **Recordings** made before the first save are copied to `<project name> Recordings` beside
  the project. Later ones go there directly.
- **If audio is missing** when a project opens, the app lists it and asks where it is. Find
  one file and the others in the same folder are found too. You can also leave the clips
  offline: they stay in place, silent, until you use File > Find missing audio.
- **If a plugin is missing**, the project keeps its settings, and it comes back once the
  plugin is installed and scanned.
- **A star in the title** means there are unsaved changes. The app asks about them before it
  closes the project. Undo starts afresh in each project you open.
- **Autosave** keeps a backup of unsaved changes, every 5 minutes unless you change that. It
  never touches your project file. If the app or the computer crashes, the app offers to
  recover the backup the next time it starts.

## Appearance

File > Settings > Appearance changes how the app looks. Everything applies at once and is kept
for the next launch.

- **Schemes:** Default Dark, Midnight Blue, Charcoal, High Contrast and Mauve.
- **Your own colours:** Show editor lets you change the background, panels, accent, selection,
  playhead, waveforms and the eight track colours. The whole app follows while you choose, and
  Cancel puts everything back. Text, borders and buttons are worked out from the panel colour,
  so that they stay readable. Each scheme keeps its own changes.
- **Track colours:** a new track gets the scheme's colour that is used least. It is saved with
  the project as a place in the scheme's list, so it changes along with the scheme. A colour
  you pick yourself with "Another colour" stays as it is.
- **Switches** for waveforms, clip names, clips that follow their track's colour, colours for
  new tracks, moving panels, a simplified interface, bars or seconds on the ruler, and which
  side the browser is on.

In the code, [src/Theme.h](src/Theme.h) has the colours by purpose. Apart from the black and
white of piano keys, nothing else names one. All icons are drawn in
[src/Icons.cpp](src/Icons.cpp). The logo is [assets/logo.svg](assets/logo.svg): the build makes
the app's icon from it, and the app draws it in the window and in File > Settings > General.

## Settings and files the app keeps

File > Settings also has the audio device, the folders searched for VST3 plugins, a list of
the shortcuts, the project folder, and how often to autosave. The app keeps its files in
`%APPDATA%\TrackNest` on Windows and `~/Library/TrackNest` on macOS:

| File | Has |
| --- | --- |
| `Preferences.xml` | The settings above, the appearance, favourite plugins and recent projects |
| `Settings.xml` | Tracktion's settings: the audio device, inputs, and plugins found |
| `Autosave` | The backup of unsaved changes, and the last one you chose not to recover |
| `Recordings` | Audio recorded in projects that were not saved yet |
| `TrackNest.log` | What happened, for finding problems |

### If you used the app when it was called DAW

TrackNest was first called DAW, and kept its files in `%APPDATA%\DAW` (`~/Library/DAW` on
macOS). It does not move, change or delete that folder, and starts with settings of its own.

- **Choose the audio device again**, along with any other settings. Plugins are found again by
  themselves.
- **Projects open as before.** Their files have not changed, and saved ones have their own
  copies of their recordings.
- **Recordings from projects you never saved** are still in the old folder's `Recordings`.
- To bring everything along, close the app and copy what is in the old folder to the new one.

## Recording audio

Choose the microphone in the Audio device tab. Then press R on a track, which arms it and
shows the level coming in. The button beside R chooses the channels: a pair is recorded in
stereo, a single input in mono. The R key starts and stops recording, from stop or during
playback, and what was playing lines up with what was recorded. A track can be armed for
MIDI at the same time.

- Recordings are 24-bit WAV files named after the time they were made. They go to
  `<project name> Recordings` beside the project, or to the app's own `Recordings` folder if
  the project was never saved. Undoing a recording removes the clip but keeps the file, so
  that it can be redone.
- You do not hear the input while recording, so that a microphone near speakers cannot feed
  back. With headphones on, you can switch on "Hear armed inputs" in the Audio device tab.
- In a loop, the clip gets the last complete pass. The other passes stay in the folder.
- If nothing but silence came in, the app says so. On Windows, check Settings > Privacy &
  security > Microphone > Let desktop apps access your microphone.

The microphone is open even when no track is armed, because input latency is half of the
round trip that the app shows.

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
  it, such as the ME6S on the development PC. The input and output always share a mode, so
  the app then names the input that was refused and keeps the previous settings. Choose
  another input, or None.
- **Changing the mode freezes the window for about 1.5 s.** JUCE waits that long
  between closing one driver and opening the next.
- **Windows' built-in MIDI synth is kept off.** It plays through the default audio
  device, which blocks exclusive mode.
- **A plugin that crashes during playback takes the app down with it.** Plugins run
  inside the app; only scanning happens in a separate process. Hosting plugins
  outside the app is deferred.
- **Loading a plugin freezes the window until it is ready**, about 2.6 s for
  AmpliTube 5. VST3 plugins have to be created on the message thread.
- **Space plays from a plugin's window only if the plugin does not want the key.** In Guitar
  Rig 7 it works until you click inside the plugin, and AmpliTube 5 keeps every key. Click
  the main window first. There, the shortcuts always work.
- **Opening a project closes the one before it**, and freezes the window while its plugins
  load: about 5 s with AmpliTube 5, under 1 s with Guitar Rig 7.
- **Opening some plugins' windows counts as a change.** Plugins announce changes without
  saying what they were. The app ignores that while the plugin's window is closed, but not
  while it is open, as with Guitar Rig 7.
- **Which tracks are armed is saved too**, so a project can open with its microphone armed.
- **Clips cannot be pasted into another project**, as opening it empties the clipboard.
- **Zoom and scroll position are not saved** with a project.
- **Some changes cannot be undone:** moving a VST3 plugin's parameter by hand, which
  inputs a track has and whether it is armed, the playhead and loop, and the audio device
  settings. Undo is off while recording.
- **Recordings are never deleted by the app.** Saving a project copies the ones it uses and
  leaves the originals in `%APPDATA%\TrackNest\Recordings`, because undo may still need them. The
  folder grows until you clear it.
- **Audio is recorded from inputs 1 + 2, in stereo, unless you choose otherwise.** With a
  single microphone on an audio interface, choose Input 1 on the track, or it is heard on
  one side only.
- **The ME6S microphone has a noise gate in its hardware**, so in a quiet room it sends
  complete silence. The app warns when a recording contains nothing but silence.
- **Monitoring is off by default and has not been checked by ear.** "Hear armed inputs" is
  covered by the unit tests only.
- **What happens when Windows blocks the microphone is not tested.** The privacy setting is
  mentioned in the warning about silence, but it was never switched off to try it.
- **Only one input device can be used at a time**, and earlier passes of a loop cannot be
  chosen between in the app.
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
- **The tempo can be seen but not changed.** It is 120 BPM in 4/4, unless a project says
  otherwise.
- **Shortcuts cannot be changed, and English is the only language.** The settings mark both as
  coming later.
- **Which panels are open is not remembered** when the app closes.
- **Clips refer to the imported files where they are.** Only recordings are copied into a
  project. If you move or delete an imported file, its clips go offline.
- **Debug builds report a 64-byte leak on exit** if a plugin's editor was opened: one
  accessibility object. Minor, cause not found.
- **Fixed in M5b: the first undo could appear to do nothing** after a clip was imported,
  moved or recorded. Tracktion sorts a track's contents a moment later, which had become an
  undo step of its own. It is now part of the step that caused it.
- **A MIDI device connected during playback appears once playback stops.** Tracktion
  rebuilds its playback graph to use it, which would stop playback or lose a recording.

## License

TrackNest is licensed under the GNU Affero General Public License, version 3. See
[LICENSE](LICENSE). That license also satisfies the open-source terms of both
dependencies:

| Dependency       | Used under | Also available under   |
| ---------------- | ---------- | ---------------------- |
| JUCE 8           | AGPLv3     | JUCE commercial        |
| Tracktion Engine | GPLv3      | Tracktion commercial   |
