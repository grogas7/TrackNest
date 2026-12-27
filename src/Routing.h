#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Where the sound of each track goes.

    Tracktion has no separate kind of track for a bus. A return track is an audio track
    that starts with a plugin picking up a numbered bus. Tracks reach it with a send
    plugin of the same number, or by using it as their output.
*/
namespace routing
{
    /** The plugin that makes a track a return, or null for any other track. */
    tracktion::AuxReturnPlugin* getBusInput (tracktion::AudioTrack&);
    bool isReturn (tracktion::AudioTrack&);

    juce::Array<tracktion::AudioTrack*> getReturns (tracktion::Edit&);
    tracktion::AudioTrack* findReturn (tracktion::Edit&, int busNumber);
    int getFreeBusNumber (tracktion::Edit&);

    juce::Array<tracktion::AuxSendPlugin*> getSends (tracktion::AudioTrack&);
    tracktion::AuxSendPlugin* findSend (tracktion::AudioTrack& from, tracktion::AudioTrack& toReturn);

    /** Whether the send ignores the track's fader and pan. */
    bool isPreFader (tracktion::AudioTrack&, const tracktion::AuxSendPlugin&);

    /** False if sound could then find its way back to where it came from. Tracktion only
        checks this for outputs, not for sends.
    */
    bool canFeed (tracktion::AudioTrack& from, tracktion::AudioTrack& to);

    /** Tracktion stores an output as a track number, and does not notice when undoing
        changes which track has that number.
    */
    void refreshOutputs (tracktion::Edit&);

    /** Whether a send has to be heard although its track is not: another track is soloed, and this
        one leads to it. Not if the track itself is muted.
    */
    bool isNeededForSolo (tracktion::AuxSendPlugin&);

    /** Call when what is muted, soloed or sent has changed. A soloed return plays what is sent to
        it, without the tracks that send it.
    */
    void updateSolo (tracktion::Edit&);
}
