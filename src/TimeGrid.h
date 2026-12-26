#pragma once

#include "TimelineScale.h"

#include <vector>

/** The lines that divide the timeline, as far apart as the zoom allows. The ruler and the
    tracks share them, so that they always line up.
*/
namespace timeGrid
{
    enum class Unit { bars, seconds };

    struct Line
    {
        int x = 0;
        bool isMajor = false;       // These have a label.
        juce::String label;
    };

    /** The lines between two positions. How far apart they are depends on the scale alone, so
        parts of the view that are drawn separately fit together.
    */
    std::vector<Line> getLines (const TimelineScale&, tracktion::TempoSequence&, Unit, juce::Range<int> x);

    /** The unit the user has chosen. */
    Unit getUnit();
}
