#pragma once

#include "TrackInputs.h"

/** The MIDI input of each track. An armed track plays what comes in, and records it when
    recording is on.
*/
namespace midiInputs
{
    using trackInputs::Input;

    /** The first is every input at once, and is there even with nothing connected. The
        on-screen keyboard plays into that one.
    */
    juce::Array<Input> getAll (tracktion::Engine&);

    /** Empty if the track has none, or if its device was unplugged. */
    juce::String getInputID (tracktion::AudioTrack&);

    /** An empty ID disconnects the track. Does nothing while recording. */
    void setInput (tracktion::AudioTrack&, const juce::String& id);

    bool isArmed (tracktion::AudioTrack&);

    /** Connects a track without an input to all of them. */
    void setArmed (tracktion::AudioTrack&, bool);
    bool isAnyArmed (tracktion::Edit&);

    /** Plays a note as if it came from a connected keyboard. */
    void sendMessage (tracktion::Engine&, const juce::MidiMessage&);
}

/** Notices MIDI devices being connected and removed.

    Tracktion has to rebuild playback to use a new list of devices, which stops it and
    throws away a recording in progress. So this waits for the transport to stop, where
    Tracktion's own check, every few seconds, does not.
*/
class MidiDeviceWatcher final : private juce::Timer
{
public:
    explicit MidiDeviceWatcher (tracktion::Edit&);

private:
    void timerCallback() override;

    tracktion::Edit& edit;
    juce::MidiDeviceListConnection connection;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiDeviceWatcher)
};
