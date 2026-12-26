# ROADMAP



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

Status: built and tested on Windows (2026-12-27), waiting to be checked by eye. macOS is not
verified.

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

Goal: Signed, installable releases.

Tasks:

- Stress-test with heavy plugin chains; monitor CPU / dropouts.

- Tune audio thread priority (MMCSS on Windows, SCHED_FIFO on Linux).

- Verify plugin-crash resilience (out-of-process hosting if used).

- Installers: Windows (MSI/Inno Setup), macOS (DMG, notarized).

Done when:

- Signed installers for Windows and macOS are produced.

- A 10-minute stress session shows no dropouts or crashes.

