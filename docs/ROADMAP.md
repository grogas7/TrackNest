# TrackNest Roadmap



Milestones are ordered so that the riskiest pieces (audio output, plugin

hosting) are validated early. Each milestone must end with a buildable,

runnable app and a short manual test checklist.



## M0 — Foundation & Licensing

Goal: A repo that builds and links Tracktion Engine.

Tasks:

- Decide license path (GPLv3 public vs commercial private).

- Add LICENSE, .gitignore, README, CLAUDE.md, docs/ROADMAP.md.

- Set up CMake + JUCE + Tracktion Engine (CPM or FetchContent).

- Verify build on Windows and macOS with a minimal JUCE app.

Done when:

- `cmake --build` succeeds on both platforms.

- App opens a blank window.



## M1 — Hello World Playback

Goal: Play a bundled WAV through Tracktion with measurable latency.

Tasks:

- Create a `tracktion::Engine`.

- Build an `Edit` programmatically with one audio clip.

- Configure audio device via `DeviceManager`.

- Implement play / stop / loop.

- Log reported round-trip latency.

Done when:

- Audio plays from the app.

- Latency is visible and below 10 ms on a supported device.



## M2 — Minimal GUI Shell

Goal: A usable window that controls the Edit.

Tasks:

- Transport bar (play/stop/loop/position).

- Audio device settings panel (device, sample rate, buffer size).

- Single track view showing the clip.

- All GUI → Edit communication via ValueTree / Edit API, never directly

  to the audio thread.

Done when:

- User can start/stop playback from the GUI.

- Changing buffer size in settings takes effect and latency updates.



## M3 — VST3 Plugin Hosting

Status: done on Windows (2026-12-26), tested with AmpliTube 5 and Guitar Rig 7.

macOS is not verified.

Goal: Load a VST3 and process audio through it in real time.

Tasks:

- Initialize Tracktion `PluginManager` and scan plugin folders.

- Insert an `ExternalPlugin` (VST3) onto a track.

- Open the plugin editor window from the app.

- Expose plugin parameters and allow editing from GUI.

Done when:

- A known VST3 loads, processes audio, and its UI opens.

- Latency stays within target with the plugin inserted.



## M4 — Timeline & Editing UI

Status: done on Windows (2026-12-26). macOS is not verified.

Goal: A working arrangement view.

Tasks:

- Waveform rendering on the timeline.

- Clip selection, drag, trim, split, copy/paste.

- Undo/redo via `Edit::UndoManager`.

- Import audio files via drag-and-drop or file dialog.

Done when:

- User can import, arrange, and play back multiple clips.



## M5 — Mixer, Routing & Automation

Status: done on Windows (2026-12-27). macOS is not verified.

Goal: Full mix workflow.

Tasks:

- Channel strips: volume, pan, mute, solo, master.

- Sends/returns via Tracktion's aux send and return plugins (it has no separate bus
  track class).

- Automation curves for mixer and plugin parameters.

- MIDI recording + piano roll (Tracktion MIDI support).

Done when:

- User can build a multi-track mix with automation and MIDI.



## M5b — Audio Recording

Status: done on Windows (2026-12-27). macOS is not verified.

Goal: Record a microphone or instrument onto a track.

Tasks:

- Audio input and arming per track, separate from MIDI, with an input level meter.

- Record into clips from stop, during playback and in a loop, as one undo step.

- Recordings go to `Recordings` in the app's data folder until projects have their own.

- Monitoring that is off by default.

Done when:

- Arming an input and pressing Record makes a clip with a waveform that plays back.



## M6 — Project Persistence

Status: done on Windows (2026-12-27). macOS is not verified.

Goal: Save, reopen, and resume projects.

Tasks:

- Save/load `Edit` via Tracktion's native XML format.

- Copy recordings into the project's folder.

- Report missing audio and plugins, and find moved audio again.

- Autosave, and recovery after a crash.

- Recent files, app preferences, keyboard shortcuts.

Done when:

- A project saved and reopened restores full state.



## M6.5 — UI Polish

Status: done on Windows (2026-12-27). macOS is not verified.

Goal: A cohesive, modern dark interface whose colours can be changed.

Tasks:

- Colours by purpose, five schemes, and a colour editor with live preview.

- Original vector icons, drawn in code.

- New layout: top bar, actions panel, track strips, browser and bottom transport.

- Mixer, piano roll, keyboard, menus and messages in the same style.

- Settings window: appearance, audio, plugins, shortcuts, files, general.

Done when:

- Colour changes apply at once and are kept.

- Everything from M2 to M6 still works, and all unit tests pass.



## M7 — Performance, Stability, Packaging

Status: done on Windows (2026-12-27) as version 0.1.0. The installer was installed, started and
uninstalled, and the portable ZIP was started. macOS is not verified: only CI builds and tests it.
The tag `v0.1.0` made the first release on GitHub, with the installer, the portable ZIP and the ZIP for
macOS. Version 0.1.1 replaces it.

Goal: Installable releases.

Tasks:

- Stress-test with a large project and heavy plugins. The app shows and logs the audio load and
  the dropouts, and the debug app can write the project for it.

- Audio thread priority. On Windows, JUCE runs the device's thread under MMCSS as "Pro Audio", and
  Tracktion's other audio threads have the highest priority of an ordinary program.

- Installer for Windows with Inno Setup, a portable ZIP, and a ZIP for macOS.

- Release workflow: a tag builds, tests and publishes that version.

- What the licences ask for: the About page, links to the source code, and the notices of all the
  software inside.

Done when:

- A tag makes a release on GitHub with an installer that works.

- A 10-minute stress session shows no dropouts or crashes.

Measured on the development PC (Ryzen 5 5500, six cores) with the stress project: 11 tracks, 176
audio and 84 MIDI clips, AmpliTube 5, Guitar Rig 7, automation on every track and 10 sends.

| Situation | Audio load, average and highest | Dropouts |
| --- | --- | --- |
| 10 minutes at 480 samples, recording, with the window in use | 10.5 %, 62 % | 0 |
| 40 seconds while compilers kept the whole computer 99 % busy | 14.4 %, 28 % | 0 |
| 17 seconds in exclusive mode at 144 samples (3 ms) | 13.1 %, 41 % | 0 |

In the 10 minutes, the app used 68 % of one core, its memory stayed the same, and the window
answered within 50 ms.



## M7.1 — Stabilization after 0.1.0

Status: done on Windows (2026-12-27) as version 0.1.1. macOS is not verified.

Goal: Nothing gets lost, and the everyday work goes smoothly.

What was wrong, and is not any more:

- **VST3 plugins seemed to vanish.** They were saved, but the app started with an empty project that had
  the same name, "Untitled". It now starts with the last project. A new one is called "New project" and
  is never offered the name of a file that is there.
- **AmpliTube's settings could be lost without a question**, as it does not tell the app that its knobs
  were turned. Using its window now counts as a change.
- **Bypassing AmpliTube before any sound had played crashed the app**, as with no audio device.
- **Settings that were taken back stayed in effect until the next start**, such as folders for plugins.

New:

- Projects: opened with no track armed, clean until something is really changed, at the zoom and place
  where they were left. The window and its panels are remembered.
- Tempo and beats per bar, a metronome, and a count-in.
- The master has plugins and automation. Automation can be written by moving controls while playing. A
  soloed return is heard.
- Space works in plugins' windows. A VST3 plugin's sliders can be undone.
- Snapping, box selection, clips that make room for each other, a clipboard for notes and across projects.
- Unused recordings can be cleaned up. A blocked microphone is explained. A notice shows while plugins load.

To try by hand, as the tests cannot:

1. **Plugins:** add AmpliTube 5, change its sound, close its window, save, quit, start the app. The
   project opens by itself, with the same sound. Again with the plugin bypassed.
2. **Unsaved changes:** open a saved project and a plugin's window. No star. Turn a knob. A star.
3. **Space** in both plugins' windows plays and stops. In a search box it types a space.
4. **Master:** put a plugin on it and hear it on every track. Bypass it.
5. **Metronome and count-in:** record with one bar of count-in. The click is in time, and not in the
   recording.
6. **Writing automation:** press W, play, and move a fader, a send, the master and a plugin's slider.
   Play it again.
7. **Clips:** drag and trim with the magnet on and off, and with Alt. Drag a box. Put one clip on another
   and undo. Copy one, open another project, and paste.
8. **Monitoring:** with headphones on, arm a track, and tick "Hear armed inputs" in the Audio device tab.
   You hear yourself, a little late, through the track's plugins. Untick it, and you do not.
9. **Return:** solo a return that has a reverb. You hear the reverb alone.

## M7.2 — Moving around the timeline

Status: done on Windows (2026-12-28) as version 0.1.2. macOS is not verified.

- **A clip dragged to the left went out of sight.** The lanes cut off what is outside them, and nothing
  scrolled during a drag. Now holding a clip or an edge near either side scrolls the timeline, and it
  stays under the mouse. It ends at zero: Tracktion moves every clip that would start earlier to there.
- **Dragging with the middle mouse button moves the view**, also up and down over the tracks. It does
  nothing to what is under it.
- **Scrolling away from the playhead while playing jumped back to it** if it was in view. It does not any
  more, and the view does not turn the page in the middle of a drag.

To try by hand, stopped and again while playing:

1. Scroll to bar 5 or later, take a clip in its middle, and hold it at the left edge of the tracks. The
   timeline runs to bar 1 and the clip stops there. Let go. Ctrl+Z once puts it back.
2. Hold a clip at the right edge, and over the plugins. It goes on until you let go.
3. The same with both edges of a clip. They stop where the audio ends, with the edge in view.
4. With the magnet on, the clip lands on a line. With Alt it does not.
5. Middle-drag over a clip, an empty part of a track, an automation lane and the ruler. The view moves,
   the mouse is a hand, and nothing is selected, moved or added.
6. Ctrl+wheel and Shift+wheel, also in the middle of a drag.

## M7.3 — Newer versions

Status: done on Windows (2026-12-28) as version 0.1.3. macOS is not verified.

- **The app asks GitHub for the latest release** when it starts, at most once a day, and shows a notice in the
  top bar if there is a newer one. A thread of its own does the waiting. Without a network, nothing happens
  but a line in the log, and the next start tries again.
- **A dismissed version is not mentioned again.** The next one is.
- **File > Settings > General** has a switch for it, a button to check now, and how the last check went.
- It opens the page of the release in the browser. It does not download or install anything, which would need a
  signed installer to be safe.

To try by hand, with the made-up answer from [RELEASING.md](RELEASING.md) where a newer version is needed:

1. **No network:** disconnect, and start the app with an empty data folder. It starts as fast as ever, and there is
   no notice. Check now says that GitHub could not be reached. The log has one line for each check.
2. **Up to date:** connect again, and press Check now. It says that this is the latest version. No notice.
3. **Newer:** the notice is there soon after the window. Download opens the browser. Dismiss hides it, also after
   the next start. The settings still offer it.
4. **While playing:** press Check now. The sound goes on without a gap.
5. **Switched off:** start the app. There is no notice, and no new line about it in the log.

## M7.4 — ASIO

Status: done on Windows (2026-12-28) as version 0.1.4. Playback and the settings were tried by ear with
ASIO4ALL. macOS has no ASIO, and nothing changes there.

- **ASIO is one of the modes** in the Audio device tab on Windows. JUCE comes with the three headers of
  Steinberg's SDK that it takes, under the GPL, version 3, so nothing has to be downloaded or agreed to.
- **One box for the driver**, as it is one device for input and output, and a button for its own window.
- **It is never chosen by itself**, and Windows' own audio stays the default. A driver runs inside the app
  and can crash it, and some take the device away from every other program.
- **If the driver is missing, fails or stops**, Windows' own audio takes over and the panel says why. The
  choice is kept for the next start, unless the driver crashed the app.
- **What changes in the driver's window is kept**, such as the buffer size. Playback goes on when a driver
  asks to be opened again, as ASIO4ALL does half a second after most changes.
- **Below 10 ms for the first time** on the development PC: ASIO4ALL reports 9.1 ms at 128 samples and 6.8 ms
  at 64, without dropouts in a few seconds of an empty project.

To try by hand, with a driver installed. With ASIO4ALL, first press ASIO control panel and switch on the
headphones and the microphone, which no other program may be using:

1. Choose ASIO while the project plays. After a moment it plays on. The latency is the driver's.
2. Change the sample rate and the buffer size. Sizes the driver refuses are greyed out.
3. Press ASIO control panel, change the buffer size there, and close it. The panel shows the new size.
4. Arm a track, record, and play it back. It is in time with what was playing. The same with "Hear armed
   inputs", with headphones on.
5. Quit and start the app. It opens the same driver with the same settings.
6. Unplug the interface and start the app. It uses Windows Audio and says why. Plug it in and start again.
7. Go back to Windows Audio, and to exclusive mode. Both work as before, with the devices you had.

## M7.5 — macOS builds again

Status: done (2026-12-28) as version 0.1.5. GitHub builds and tests it for macOS. Nobody has used it on a Mac.

- **The tests did not compile for macOS.** Two of them used `JUCE_WINDOWS` as a value, but JUCE only defines
  it on Windows. It belongs in an `#if`.
- **The tests did not start** when the runner was a Mac with an Intel processor, as they were built for
  Apple's. They are now built for the processor of the runner. The app that people download has both.
- **Clang's warnings are gone:** fields that were left out of initializers, and one that nothing used.
- **CI checks that the licence and the notices are in both ZIPs.**

## Later

- Sign the installer, and sign and notarize the app for macOS. Both need certificates.

- Host plugins in a process of their own, so that one that crashes does not take the app with it.
  Deferred, as the known issues in the README say.

- Keep a microphone and an output of different devices together, by resampling one of them.

- Choose between the takes of a loop.

- Other languages, and shortcuts that can be changed.

- Find the 64-byte leak that debug builds report after a plugin's window was open.
