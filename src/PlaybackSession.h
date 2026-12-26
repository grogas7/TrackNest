#pragma once

#include "AudioDeviceSettings.h"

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

    tracktion::Edit& getEdit()                  { return *edit; }
    tracktion::AudioTrack& getTrack()           { return *tracktion::getAudioTracks (*edit).getFirst(); }
    AudioDeviceSettings& getAudioDevice()       { return audioDevice; }

private:
    void leaveWindowsSynthClosed();
    void addTestTone();

    // The others refer to the engine, so it must be declared first.
    tracktion::Engine engine;
    AudioDeviceSettings audioDevice { engine };
    std::unique_ptr<tracktion::Edit> edit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaybackSession)
};
