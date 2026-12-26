#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <memory>

/** Owns the engine and one Edit that loops a generated test tone.

    Message thread only. Nothing here runs on the audio thread: the transport and
    Edit are Tracktion's, and Tracktion passes changes to its audio callback.
*/
class PlaybackSession final
{
public:
    /** Opens the system default audio device and builds the Edit. */
    PlaybackSession();
    ~PlaybackSession();

    void togglePlayback();

private:
    void createEdit();
    void logDevice() const;
    void logLatency() const;

    // The Edit refers to the engine, so it must be declared after it.
    tracktion::engine::Engine engine;
    std::unique_ptr<tracktion::engine::Edit> edit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaybackSession)
};
