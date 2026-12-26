#pragma once

#include "AudioDeviceSettings.h"
#include "PluginScanner.h"

#include <tracktion_engine/tracktion_engine.h>

#include <memory>

/** Owns the engine and one Edit that loops a generated test tone.

    Message thread only. Nothing here runs on the audio thread: the transport and
    Edit are Tracktion's, and Tracktion passes changes to its audio callback.
*/
class PlaybackSession final
{
public:
    /** Opens the audio device last chosen, or the system default, and builds the Edit. */
    PlaybackSession();
    ~PlaybackSession();

    void togglePlayback();

    /** Loads a plugin and puts it at the end of the track's chain. If it fails to
        load, the track is left alone. Blocks while the plugin starts up.
    */
    juce::Result addPlugin (const juce::PluginDescription&);

    /** The delay the plugins add, which Tracktion compensates for between tracks. */
    int getPluginLatencySamples() const;
    void logPluginLatency() const;

    tracktion::Edit& getEdit()                  { return *edit; }
    tracktion::AudioTrack& getTrack()           { return *tracktion::getAudioTracks (*edit).getFirst(); }
    AudioDeviceSettings& getAudioDevice()       { return audioDevice; }
    PluginScanner& getPluginScanner()           { return pluginScanner; }

private:
    void leaveWindowsSynthClosed();
    void addTestTone();

    // The others refer to the engine, so it must be declared first.
    tracktion::Engine engine;
    AudioDeviceSettings audioDevice { engine };
    PluginScanner pluginScanner { engine };
    std::unique_ptr<tracktion::Edit> edit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaybackSession)
};
