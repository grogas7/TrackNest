# TrackNest

A low-latency desktop DAW for Windows 10/11 and macOS 13+, built on JUCE and
Tracktion Engine (C++20, CMake).

**Version 0.1.5: milestones 0 to 7.5 are done on Windows.** Arrange audio and MIDI on several tracks,
with VST3 plugins on each, and mix them with sends, return tracks and automation. Audio and MIDI can be
recorded, and MIDI edited in a piano roll. Projects can be saved and opened again. The look
of the app can be changed, down to single colours. [docs/ROADMAP.md](docs/ROADMAP.md) has what
was done when, and [Known issues](#known-issues) what is missing.

## What is new in 0.1.5

- **The app builds for macOS again**, and releases get their ZIP for it again. Versions 0.1.2 to 0.1.4 have
  none, as their builds or tests failed there. The tests for the timeline, updates and audio devices now
  pass on macOS as well.
- **The code compiles without warnings on both systems**, with Clang as well as Visual C++.
- **A new entry in the [known issues](#known-issues):** closing the app while it scans plugins can leave a
  process behind.
- On Windows the app works as it did in 0.1.4.

## What is new in 0.1.4

- **ASIO on Windows**, for less delay between playing something and hearing it. If your audio interface has an
  ASIO driver, choose ASIO as the mode in the Audio device tab. Windows' own audio stays the default.
- **A button for the driver's own window**, the ASIO control panel.
- **If the driver is missing, does not open or stops**, the app goes on with Windows' own audio and says why. The
  next start tries the driver again.
- **Less delay:** below 10 ms there and back on the development PC, by the driver's own figures. Through
  Windows it is 20 ms, or 12 ms in exclusive mode.

## What is new in 0.1.3

- **The app says when there is a newer version.** It asks GitHub in the background when it starts, so
  nothing has to wait for the answer.
- **The notice is in the top bar**, with buttons to open the download page and to dismiss that version.
- **File > Settings > General** has a switch for it, a button to check now, and when it last checked.
- **It asks at most once a day.** Without a network nothing happens, and the next start tries again.

## What is new in 0.1.2

- **The timeline scrolls by itself** when you move or trim a clip and hold it at the left or right edge.
- **Dragging with the middle mouse button moves the view**, over clips, empty tracks and the ruler, also
  in empty and short projects.
- **Fixed:** scrolling left while playing jumped back to the playhead.

## Install

The [Releases](https://github.com/grogas7/TrackNest/releases) page has the downloads.

- **Windows 10 and 11, 64-bit:** `TrackNest-Setup-….exe` installs the app, with a Start menu
  entry and, if you like, a desktop icon. It can also add itself to what Explorer offers for
  opening your projects. The portable ZIP only has to be unpacked.
- **macOS 13 and later:** a ZIP with the app, for Macs with Apple and Intel processors. It is
  there when the build on GitHub succeeded. Nobody has used it on a Mac yet.

**The files are not signed yet.** Windows may say that it protected your PC: choose More info,
then Run anyway. On macOS, try to open the app once, then choose Open Anyway under System Settings >
Privacy & Security.

**If you have an earlier version**, close the app and run the 0.1.5 installer, which replaces it. There is
no need to uninstall first. Projects saved with 0.1.0 open with their plugins: those only seemed to be
gone, as the app did not open the project again when it started.

**The app says when there is a newer version.** When it starts, at most once a day, it asks GitHub for the
latest release, and shows a notice at the top of the window if you do not have it. **Download** opens its page
in your browser, and nothing is downloaded or installed by itself. **Dismiss** hides the notice until the version
after that. GitHub is told which version of TrackNest is asking, and sees your network address, as with
every page you visit. Nothing about you, your computer or your projects is sent. File > Settings > General
has a switch for it, and a button to check at any time.

Uninstalling leaves your projects, recordings and settings alone. They are in the folders
[listed below](#settings-and-files-the-app-keeps), also with the portable version.

## Requirements for building it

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

Use the `release` preset for an optimised build. [docs/RELEASING.md](docs/RELEASING.md) explains
how to make the installer and the ZIP, and how a release is published.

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
| Change the tempo | Click it in the transport bar, or the 4/4 below it for the beats in a bar |
| Switch the metronome on or off | C. Right-click its button for a count-in and the volume |
| Write automation while playing | W, then move faders, knobs or plugins. Right-click its button for touch or latch |
| Select several clips | Shift-click, or drag a box over empty space |
| Snap to the grid, or not | G, or the magnet above the tracks. Hold Alt for once not to |
| Move a clip | Drag it, to another track if you like |
| Trim a clip | Drag either edge |
| Split, delete, duplicate | S, Delete, Ctrl+D |
| Cut, copy, paste at the playhead | Ctrl+X, Ctrl+C, Ctrl+V |
| Undo, redo | Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y |
| Zoom, scroll sideways | Ctrl+wheel, Shift+wheel |
| Move the view with the mouse | Hold the middle button and drag, over the tracks, clips or ruler |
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
device, with the latency, how hard the computer works, and whether the sound broke up. The
transport is along the bottom, with the time, the bar and beat, and the tempo.

**The audio device.** On Windows, the Mode box offers Windows' own audio, which is called WASAPI, and ASIO:

- **Windows Audio** shares the device with other programs. The low latency mode does so with less delay.
- **Exclusive mode** takes the device for itself, with less delay again.
- **ASIO** goes past Windows, straight to the driver from the maker of your audio interface. It has the least
  delay, if the driver is good. Install the driver first: without one, ASIO is greyed out and the app says that
  it uses WASAPI. The driver is one device for input and output, so there is one box for both. The **ASIO control
  panel** button opens the driver's own window. When you change the buffer size there, the app follows.
- **ASIO4ALL** is for hardware without such a driver. Press ASIO control panel and switch on the devices you
  want, as it starts with the sound chip of the computer. It cannot use what another program is using.

If the ASIO driver you chose does not open the next time, because the interface is not connected or the driver
was removed, the app uses Windows Audio, says why in the Audio device tab, and tries the driver again when it
next starts. How low the delay gets depends on the interface and its driver.

**The grid.** While the magnet is on, clips, their edges, automation points, dropped files and the
loop stop at the lines you see. Zoom in for finer ones. The piano roll has a grid of its own.

**Dragging past the edge.** Hold a clip, or an edge that you trim, near the left or right side of the
tracks and the timeline scrolls that way, faster the further you go. The clip stays under the mouse. At
the left it ends at zero, as nothing can start before that.

**Clips on top of each other.** A clip that you move, paste, trim or record over another one takes
its place: the one below is cut back, or split around it. Undo brings it back. Audio and MIDI clips
do not cut each other, as a track can play both.

**Copying.** Clips can be pasted into another project: copy, open the other one, paste. Notes keep
their place in the beat there, and audio its speed. In the piano roll, the same shortcuts copy, cut,
paste and duplicate notes.

**Mixer.** Each track has a strip with its plugins, sends, pan, fader, level meter, MIDI
input and output. A return track collects what other tracks send to it, or have as their
output, so that they can share an effect or a fader. Add one with + Return, then use
+ Send on a track, or the button marked with an arrow to change where the track goes.
Click a send's name to put it before or after the fader. Routes that would feed back are
greyed out. Solo a return track to hear just what is sent to it, without the tracks that send it.

**The master** has plugins too, which everything goes through. Click "No plugins" on its strip, or
FX in the Master row above the tracks, then add them as for a track. The curve icon in that row
shows lanes for its fader, pan and plugins.

**Automation.** Press the curve icon on a track to choose what to automate: volume, pan, sends or any
plugin parameter. In the lane that appears, click to add a point, drag to move it, and
right-click or double-click to delete it. While two or more points control a fader, it
follows them and cannot be moved; On in the lane's header switches them off.

You can also play it in: press W, start playback, and move a fader, a knob, or a control in a
plugin's window. Touch, the usual way, writes while you hold the control and then goes back to the
curve that was there, if any. Latch goes on with the last value until playback stops. It is always off in a project
that was just opened.

**MIDI.** Add an instrument from the browser. The 4OSC synth is built in, so this
works with no plugins installed. Press MIDI on the track to arm it: it then plays whatever
comes from your MIDI keyboard, or from the on-screen one. In the piano roll, click to
draw a note, drag to move it, drag its right edge to change its length, and right-click
or press Delete to remove it. Shift-drag selects several, and the arrow keys move them.

In a plugin's window, Space plays and stops too, unless you are typing in one of its text boxes.

New plugins are found at launch; Rescan checks every one again, including any that failed
before. Buffer sizes the device refuses are greyed out, and your choice of device is kept
for the next launch.

The device and latency are also logged on every change and each time playback starts, and the
audio load and dropouts each time it stops:

- Windows: `%APPDATA%\TrackNest\TrackNest.log`
- macOS: `~/Library/Logs/TrackNest/TrackNest.log`

## Tests

`ctest --preset debug` runs the unit tests, which cover editing, undo, the mouse on the
timeline, automation lanes and piano roll, audio and MIDI recording, what mixing and
routing do to the sound, saving and opening projects with their plugins, writing automation, colour
schemes, and a large project. They use a made-up plugin in place of VST3 ones, and also try the ones
that TrackNest has found on your computer, if any. They are part of the debug app, so build that first.
`TrackNest --run-tests=Projects` runs one group on its own.

## Projects

The app starts with the project you had open last. File > Settings > General can change that to a new
one. If the app stopped while it was opening a project, it asks before it tries again.

A project is one `.tracktionedit` file, in Tracktion Engine's own XML format. It holds the
tracks, clips, notes, plugins with their settings, sends, outputs, automation, the mix, the
tempo, the loop, the metronome, and which part of the timeline you were looking at. New ones are
offered a place in `Documents/TrackNest Projects`, which you can change in the settings.

- **Audio is not inside the file**, only the paths to it. Audio in the project's folder, or
  in a folder below it, is found again if you move or copy the whole folder.
- **Recordings** made before the first save are copied to `<project name> Recordings` beside
  the project. Later ones go there directly. File > Settings > File Locations > Clean up finds the ones
  that no project uses any more, shows them, and moves them to the recycle bin if you agree.
- **If audio is missing** when a project opens, the app lists it and asks where it is. Find
  one file and the others in the same folder are found too. You can also leave the clips
  offline: they stay in place, silent, until you use File > Find missing audio.
- **If a plugin is missing**, the project keeps its settings, and it comes back once the
  plugin is installed and scanned.
- **A star in the title** means there are unsaved changes. The app asks about them before it
  closes the project. Undo starts afresh in each project you open. Opening a plugin's window is not a
  change. AmpliTube does not say when you turn its knobs, so using its window counts as one.
- **No track is armed** when a project opens, so a microphone is never on by surprise.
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
the app's icon from it, and the app draws it in the window and in Help > About TrackNest.

## Settings and files the app keeps

File > Settings also has the audio device, the folders searched for VST3 plugins, a list of
the shortcuts, the project folder, and how often to autosave. The window's size and place and the
panels that are open are remembered by themselves. The app keeps its files in
`%APPDATA%\TrackNest` on Windows and `~/Library/TrackNest` on macOS. To keep them somewhere else, start
it with `--data-folder=` and the full path of a folder.

| File | Has |
| --- | --- |
| `Preferences.xml` | The settings above, the appearance, the window, favourite plugins, recent projects, and what the last check for a newer version found |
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
- For a count-in of one or two bars, right-click the metronome button. It is heard even with the
  metronome off, and the recording starts where the playhead was.
- If Windows' privacy settings block audio inputs, the app says so before it records, and opens the
  right page. If nothing but silence came in, it says so afterwards.

The microphone is open even when no track is armed, because input latency is half of the
round trip that the app shows.

## Known issues

- **Nobody has used the app on a Mac.** GitHub builds it for macOS and runs the unit tests there,
  and they pass. Audio devices, plugins and how it looks are not verified. The code also suggests
  that Tracktion gives the app's main thread real-time priority on macOS, which would have to be
  checked.
- **CI for macOS is best effort.** When GitHub has no Mac free, or the build fails there, a release goes
  without its ZIP for macOS. The one for Windows does not depend on it.
- **The Windows installer and app are not signed**, as that needs a certificate. SmartScreen warns
  before it runs them, and Windows names no publisher when it asks for an administrator. The
  publisher in the list of installed apps, "TrackNest", is a placeholder.
- **The macOS app is not signed with a developer certificate, and not notarized.** macOS blocks it
  until you allow it in its settings.
- **ASIO was only tried with ASIO4ALL**, which stands in for a real driver. The development PC has no
  audio interface with a driver from its maker, so those are not tested. Recording through ASIO works, but
  was only tried with an input that nothing was connected to. The unit tests cover drivers that are missing,
  fail or change by themselves.
- **ASIO4ALL can be a step behind** with the buffer size of its own window: it sometimes tells the app the
  size from before. The Audio device tab shows the size that is really used. Change it there instead.
- **An ASIO driver runs inside the app**, so one that crashes takes the app down with it. If that
  happens while the app starts, the next start uses Windows' own audio.
- **A newly installed ASIO driver** shows up when the app is started again.
- **Tracktion Engine is pinned to an untagged commit.** Tracktion v3.2.0 with
  JUCE 8.0.6 was replaced by commit `9d622faa` with JUCE 8.0.18, because 8.0.6
  lacks JUCE's security fixes for malformed audio files and bad plugin data, and
  v3.2.0 does not compile with 8.0.18.
- **The 10 ms round-trip target is out of reach through Windows on the development PC.** Shared mode
  allows only 480 samples (20 ms). In exclusive mode Windows reports a 3 ms minimum
  period for the device, which counts twice in each direction, so 12 ms is the floor
  (144 samples at 48 kHz). With ASIO it can be reached: ASIO4ALL reports 9.1 ms at 128 samples and 6.8 ms
  at 64 on the same PC. How low it gets elsewhere depends on the audio interface and its driver. These are
  the drivers' own figures, and were not measured with a cable.
- **Exclusive mode silences other apps on that device**, and some microphones refuse
  it, such as the ME6S on the development PC. The input and output always share a mode, so
  the app then names the input that was refused and keeps the previous settings. Choose
  another input, or None.
- **Changing the mode freezes the window for about 1.5 s.** JUCE waits that long
  between closing one driver and opening the next. ASIO drivers can take longer.
- **Windows' built-in MIDI synth is kept off.** It plays through the default audio
  device, which blocks exclusive mode, and ASIO drivers like ASIO4ALL.
- **A plugin that crashes during playback takes the app down with it.** Plugins run
  inside the app; only scanning happens in a separate process. Hosting plugins
  outside the app (out of process) is deferred. The autosave limits what is lost, and a project
  whose plugin crashes while it opens is not opened by itself the next time.
- **Closing the app while it scans plugins can leave a process behind.** Scanning happens in a second,
  hidden `TrackNest.exe`, which can hang if the app closes while it is loading a plugin. It was seen with
  Guitar Rig 7. New plugins are scanned when the app starts, so this is most likely in the first seconds
  after the first start. The process keeps `TrackNest.exe` in use, and an update cannot be installed until
  it is gone: end it in the Task Manager, or restart Windows if that does not help. To avoid it, let the
  scan finish before you close the app.
- **Every VST3 plugin has an Editor button**, even one that has no window of its own. The app says
  so when you press it. Asking the plugin beforehand can take most of a second, and crashes some.
- **Loading a plugin freezes the window until it is ready**, about 3 s for AmpliTube 5, and so does
  opening a project that has it. VST3 plugins have to be created on the message thread. A notice says
  which one is being loaded.
- **Only Space goes past a plugin's window**, and only on Windows. Guitar Rig 7 and AmpliTube 5 keep
  the other keys, so click the main window before you use them. On macOS, a plugin that wants Space
  gets it. For four seconds after you type a letter in a plugin, Space goes to the plugin too.
- **Some plugins keep memory when they are closed.** With AmpliTube 5 it is about 50 MB for each of the
  first projects opened after another.
- **Some changes cannot be undone:** what you do in the window of a plugin that does not report it, such
  as AmpliTube 5; which inputs a track has and whether it is armed; the playhead and the loop; the
  metronome; and the audio device settings. Sliders in the Plugins tab can be undone for every plugin.
  Undo is off while recording.
- **Clicking in AmpliTube 5's window counts as a change**, even if the click changes nothing, and so it
  is with every plugin that reports nothing. The app cannot tell, and asking once too often is better
  than losing a sound.
- **Clean up does not know every project.** It looks at the open one, the recent ones and those in the
  project folder. Its list says so, and what it removes can be got back from the recycle bin.
- **Audio is recorded from inputs 1 + 2, in stereo, unless you choose otherwise.** With a
  single microphone on an audio interface, choose Input 1 on the track, or it is heard on
  one side only.
- **The ME6S microphone has a noise gate in its hardware**, so in a quiet room it sends
  complete silence. The app warns when a recording contains nothing but silence.
- **Monitoring is off by default and has not been checked by ear.** "Hear armed inputs" is
  covered by the unit tests only. The steps to try it are in [docs/ROADMAP.md](docs/ROADMAP.md).
- **A microphone and an output that are separate devices do not stay together.** Each has a clock
  of its own, and no two run at quite the same speed. On the development PC, the ME6S is 0.03 %
  faster than the headphones, so about once a minute a few hundredths of a second of the recording
  are lost. The Audio device tab counts it as an input gap. Use one device for both, such as an
  audio interface, when it matters. Correcting for it while recording is deferred.
- **What happens when Windows blocks the microphone is not tested for real.** The app reads the privacy
  setting and explains it, but it was never switched off to try it.
- **Only one input device can be used at a time**, and earlier passes of a loop cannot be
  chosen between in the app.
- **VST3 instruments and real MIDI keyboards are not tested.** The development PC has
  neither. MIDI was tested with the built-in synth, the on-screen keyboard, and in the unit tests a
  made-up plugin instrument.
- **There is one tempo for the whole project**, and a beat is always a quarter note. Recorded audio does
  not speed up or slow down with it: its clips stay on their beats, at their own speed.
- **Clips that already overlap** in a project from before version 0.1.1 still play together. Move one of
  them to sort it out.
- **There are no crossfades** between clips that touch.
- **Shortcuts cannot be changed, and English is the only language.** The settings mark both as
  coming later.
- **Clips refer to the imported files where they are.** Only recordings are copied into a
  project. If you move or delete an imported file, its clips go offline.
- **Debug builds report a 64-byte leak on exit** if a plugin's editor was opened: one
  accessibility object. Minor, cause not found.
- **A MIDI device connected during playback appears once playback stops.** Tracktion
  rebuilds its playback graph to use it, which would stop playback or lose a recording.

## License

Copyright (C) 2026 TrackNest contributors. The source code is at
<https://github.com/grogas7/TrackNest>. Help > About TrackNest links to it too. If you publish a
version of your own, that link has to lead to your source code:
[docs/RELEASING.md](docs/RELEASING.md#1-set-the-version) says where to change it.

TrackNest is licensed under the GNU Affero General Public License, version 3. See
[LICENSE](LICENSE). It comes with no warranty. If you pass on the app, changed or not, you have
to offer its source code too, also when people only use your version over a network.

That license also satisfies the open-source terms of both dependencies:

| Dependency       | Used under | Also available under   |
| ---------------- | ---------- | ---------------------- |
| JUCE 8           | AGPLv3     | JUCE commercial        |
| Tracktion Engine | GPLv3      | Tracktion commercial   |

They contain other software, whose licenses are in
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt). That file and the license go along with every
release.
