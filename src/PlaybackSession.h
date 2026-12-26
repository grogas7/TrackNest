#pragma once

#include "AudioDeviceSettings.h"
#include "MidiInputs.h"
#include "PluginScanner.h"
#include "Recorder.h"

#include <tracktion_engine/tracktion_engine.h>

#include <memory>

/** Owns the engine and the Edit, which starts with two empty tracks.

    Message thread only. Nothing here runs on the audio thread: the transport and
    Edit are Tracktion's, and Tracktion passes changes to its audio callback.
*/
class PlaybackSession final : private juce::ChangeListener
{
public:
    /** Opens the audio device last chosen, or the system default, and builds the Edit. */
    PlaybackSession();
    ~PlaybackSession() override;

    void togglePlayback();

    /** Starts recording on the armed tracks, or stops it and keeps playing. */
    juce::Result toggleRecording();

    /** Loads a plugin and puts it at the end of the track's chain, or at the start if it
        is an instrument. If it fails to load, the track is left alone. Blocks while the
        plugin starts up.
    */
    juce::Result addPlugin (tracktion::AudioTrack&, const juce::PluginDescription&);

    /** Tracktion's own synth, so that MIDI can be heard without any plugins installed. */
    void addBuiltInSynth (tracktion::AudioTrack&);

    /** A 440 Hz WAV for quick checks, written the first time it is asked for. */
    juce::Result getTestTone (juce::File& result) const;

    /** The delay the plugins add, which Tracktion compensates for between tracks. */
    int getPluginLatencySamples() const;
    void logPluginLatency() const;

    tracktion::Edit& getEdit()                  { return *edit; }
    AudioDeviceSettings& getAudioDevice()       { return audioDevice; }
    PluginScanner& getPluginScanner()           { return pluginScanner; }
    Recorder& getRecorder()                     { return *recorder; }

private:
    void insertPlugin (tracktion::AudioTrack&, tracktion::Plugin::Ptr, bool isInstrument);
    void leaveWindowsSynthClosed();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    // The others refer to the engine, so it must be declared first.
    tracktion::Engine engine;
    AudioDeviceSettings audioDevice { engine };
    PluginScanner pluginScanner { engine };
    std::unique_ptr<tracktion::Edit> edit;
    std::unique_ptr<Recorder> recorder;
    std::unique_ptr<MidiDeviceWatcher> midiDeviceWatcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaybackSession)
};
