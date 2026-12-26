#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <optional>

/** What audio and MIDI inputs have in common: which one a track listens to, and whether it
    is armed. A track can have one of each. Tracktion keeps this in the Edit, but not in the
    undo history.
*/
namespace trackInputs
{
    enum class Kind { audio, midi };

    struct Input
    {
        juce::String id, name;
    };

    /** The track's connections. Tracktion replaces these objects when devices change, so
        never keep one.
    */
    juce::Array<tracktion::InputDeviceInstance*> getInstances (tracktion::AudioTrack&, Kind);

    /** Empty if the track has none, or if its device has gone. */
    juce::String getInputID (tracktion::AudioTrack&, Kind);

    /** Replaces the track's input of this kind, which stays armed if it was. Null for none.
        Does nothing while recording.
    */
    void connect (tracktion::AudioTrack&, Kind, tracktion::InputDevice*);

    bool isArmed (tracktion::AudioTrack&, Kind);
    void setArmed (tracktion::AudioTrack&, Kind, bool);
    bool isAnyArmed (tracktion::Edit&, Kind);

    /** Whether something is being recorded from the track's input at this moment. */
    bool isRecording (tracktion::AudioTrack&, Kind);

    /** When recording onto the track began, of either kind, if it is being recorded. */
    std::optional<tracktion::TimePosition> getRecordingStart (tracktion::AudioTrack&);
}
