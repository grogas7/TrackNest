#pragma once

#include "AudioDeviceSettings.h"
#include "ChangeTracker.h"
#include "EditCommands.h"
#include "MidiInputs.h"
#include "PluginScanner.h"
#include "PluginWindow.h"
#include "Recorder.h"

#include <tracktion_engine/tracktion_engine.h>

#include <functional>
#include <memory>

/** Owns the engine and the Edit, which is the project that is open.

    Message thread only. Nothing here runs on the audio thread: the transport and
    Edit are Tracktion's, and Tracktion passes changes to its audio callback.
*/
class PlaybackSession final : private juce::ChangeListener
{
public:
    /** Opens the audio device last chosen, or the system default, and starts a new project.
        @param dataFolder  where Tracktion keeps its settings, among them that device
    */
    PlaybackSession (Preferences&, const juce::File& dataFolder);
    ~PlaybackSession() override;

    //==============================================================================
    // Opening a project replaces the Edit and everything that belongs to it.

    /** Called before the Edit goes, to let go of it, and when there is a new one. */
    std::function<void()> onEditClosing, onEditOpened;

    /** Called before the project is saved, for what is only written to it then. */
    std::function<void()> onSaving;

    /** These do not ask about unsaved changes. ProjectCommands does. */
    void newProject();
    juce::Result openProject (const juce::File&);

    /** Opens a backup as the project it was made from, with unsaved changes. */
    juce::Result recoverProject (const juce::File& backup);

    juce::Result saveProject (const juce::File&);
    juce::Result writeBackup (const juce::File&);

    /** No file if the project was never saved. */
    const juce::File& getProjectFile() const    { return currentFile; }
    juce::String getProjectName() const;

    /** Whether there are changes that were not saved. Settings of the transport, such as the
        loop, are saved but do not count.
    */
    bool isModified() const;

    //==============================================================================
    /** Plugins the project uses that could not be loaded. They keep their settings. */
    juce::Array<tracktion::ExternalPlugin*> getMissingPlugins() const;

    /** Loads those that a scan has found since. */
    void loadFoundPlugins();

    /** Keys that a plugin's window has no use for go here. Pass null before it is deleted. */
    void setShortcuts (juce::KeyListener*);

    //==============================================================================
    void togglePlayback();

    /** Starts recording on the armed tracks, or stops it and keeps playing. */
    juce::Result toggleRecording();

    /** Recordings that no project uses, as far as this app knows of them. */
    juce::Array<juce::File> findUnusedRecordings (const juce::Array<juce::File>& otherProjects, const juce::File& projectFolder) const;

    /** Loads a plugin and puts it at the end of the chain of a track or the master, or at the start
        if it is an instrument. If it fails to load, the track is left alone. Blocks while the
        plugin starts up.
    */
    juce::Result addPlugin (tracktion::Track&, const juce::PluginDescription&);

    /** Tracktion's own synth, so that MIDI can be heard without any plugins installed. */
    void addBuiltInSynth (tracktion::AudioTrack&);

    /** A 440 Hz WAV for quick checks, written the first time it is asked for. */
    juce::Result getTestTone (juce::File& result) const;

    /** The delay the plugins add, which Tracktion compensates for between tracks. */
    int getPluginLatencySamples() const;
    void logPluginLatency() const;

    tracktion::Edit& getEdit()                  { return *edit; }
    EditCommands& getCommands()                 { return *commands; }
    AudioDeviceSettings& getAudioDevice()       { return audioDevice; }
    PluginScanner& getPluginScanner()           { return pluginScanner; }
    Recorder& getRecorder()                     { return *recorder; }

private:
    using EditCreator = std::function<std::unique_ptr<tracktion::Edit>()>;

    bool replaceEdit (const EditCreator&, const juce::File& newProjectFile);
    void openEdit (std::unique_ptr<tracktion::Edit>);
    void closeEdit();
    juce::String describePlugins() const;
    void setProjectFile (const juce::File&);
    juce::Result open (const juce::File& toRead, bool isBackup);
    void insertPlugin (tracktion::Track&, tracktion::Plugin::Ptr, bool isInstrument);
    PluginWindowProvider& getPluginWindows();
    void leaveWindowsSynthClosed();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    // The others refer to the engine, so it must be declared first.
    tracktion::Engine engine;
    AudioDeviceSettings audioDevice { engine };
    PluginScanner pluginScanner;
    const std::shared_ptr<Clipboard> clipboard = std::make_shared<Clipboard>();
    std::unique_ptr<tracktion::Edit> edit;
    std::unique_ptr<ChangeTracker> changes;
    std::unique_ptr<EditCommands> commands;
    std::unique_ptr<Recorder> recorder;
    std::unique_ptr<MidiDeviceWatcher> midiDeviceWatcher;

    const juce::Time sessionStart = juce::Time::getCurrentTime();
    juce::File currentFile;
    bool isRecovered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaybackSession)
};
