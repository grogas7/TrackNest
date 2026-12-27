#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <vector>

/** What was copied last, in any project. It belongs to the app, so that it can be pasted into
    another project than it came from.

    Times are in beats, as another project can have another tempo.
*/
struct Clipboard
{
    struct Clip
    {
        juce::ValueTree state;          // Refers to audio by its full path.
        tracktion::TrackItem::Type type;
        juce::String name;
        tracktion::BeatPosition start;
        tracktion::BeatDuration length, offset;
        tracktion::TimeDuration audioLength, audioOffset;       // Audio keeps its speed.
        int trackIndex = 0;
    };

    struct Note
    {
        double start = 0, length = 0;       // Counted from the first of them.
        int pitch = 0, velocity = 0;
    };

    std::vector<Clip> clips;
    std::vector<Note> notes;
};
