#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** The colour of each track.

    A track keeps a place in the scheme's list of track colours, rather than a colour, so that
    it follows when the scheme changes. One picked by hand is kept as it is. Both are stored in
    the Edit with the track.
*/
namespace trackColours
{
    juce::Colour get (tracktion::Track&);

    /** The colour of the clip's track, or the accent if clips are not to follow their track. */
    juce::Colour getForClip (tracktion::Clip&);

    /** Gives a new track the colour used least so far, unless the user has switched that off. */
    void assign (tracktion::AudioTrack&, juce::UndoManager*);

    void setPlace (tracktion::AudioTrack&, int, juce::UndoManager*);
    void setColour (tracktion::AudioTrack&, juce::Colour, juce::UndoManager*);

    /** Which of the scheme's colours it has, or -1 for one picked by hand or none. */
    int getPlace (tracktion::Track&);
}
