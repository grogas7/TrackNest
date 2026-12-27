#pragma once

#include "TimelineScale.h"

#include <juce_gui_basics/juce_gui_basics.h>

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
        tracktion::TimePosition time;
        bool isMajor = false;       // These have a label.
        juce::String label;
    };

    /** The lines between two positions. How far apart they are depends on the scale alone, so
        parts of the view that are drawn separately fit together.
    */
    std::vector<Line> getLines (const TimelineScale&, tracktion::TempoSequence&, Unit, juce::Range<int> x);

    /** The nearest line that is drawn, so zooming in makes it finer. The time itself if snapping
        is off, or while Alt is held down.
    */
    tracktion::TimePosition snap (const TimelineScale&, tracktion::TempoSequence&, tracktion::TimePosition, juce::ModifierKeys);

    /** The unit the user has chosen. */
    Unit getUnit();
}
