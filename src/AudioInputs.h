#pragma once

#include "TrackInputs.h"

/** The audio input of each track, such as a microphone.

    The inputs offered are the channels of the one input device that is open, which is
    chosen in the Audio device tab.
*/
namespace audioInputs
{
    using trackInputs::Input;

    /** Pairs of channels first, then single ones. Empty if no input device is open. */
    juce::Array<Input> getAll (tracktion::Engine&);

    juce::String getInputID (tracktion::AudioTrack&);

    /** An empty ID disconnects the track. Does nothing while recording. */
    void setInput (tracktion::AudioTrack&, const juce::String& id);

    bool isArmed (tracktion::AudioTrack&);

    /** Connects a track without an input to the first one. */
    void setArmed (tracktion::AudioTrack&, bool);
    bool isAnyArmed (tracktion::Edit&);

    /** The level coming in, which is measured whether or not anything is recorded. Null if
        the track has no audio input.
    */
    tracktion::LevelMeasurer* getLevelMeasurer (tracktion::AudioTrack&);

    /** Whether armed tracks play their input as well as recording it. Off unless the user
        switches it on: a microphone near the speakers would feed back.
    */
    bool isMonitoring (tracktion::Engine&);
    void setMonitoring (tracktion::Engine&, bool);

    /** What keeps the input silent although it is open, for the user to read, or empty. Windows'
        privacy settings do, but a driver for ASIO goes past them.
    */
    juce::String findAccessProblem (tracktion::Engine&);

    /** Sets every input to follow isMonitoring(), and to record straight away instead of
        waiting for a sound. Call this when the list of devices has changed.
    */
    void applySettings (tracktion::Engine&);
}
