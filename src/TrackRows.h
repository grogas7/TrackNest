#pragma once

#include "Automation.h"
#include "Theme.h"

#include <vector>

/** Where each track is in the timeline: a row for the track itself, then one for each of
    its automation lanes. The master's lanes come first, below its row that is always in view.
    Worked out afresh when needed, so it cannot be out of date.
*/
class TrackRows final
{
public:
    explicit TrackRows (const juce::Array<tracktion::AudioTrack*>& tracks)
    {
        if (auto* first = tracks.getFirst())
            if (auto* master = first->edit.getMasterTrack())
                totalHeight += automation::getShownLanes (*master).size() * metrics::automationLaneHeight;

        for (auto* track : tracks)
        {
            tops.push_back (totalHeight);
            totalHeight += metrics::trackHeight
                         + automation::getShownLanes (*track).size() * metrics::automationLaneHeight;
        }
    }

    int getTotalHeight() const          { return totalHeight; }

    /** An index past the last track gives where another track would go. */
    int getTop (int index) const
    {
        const auto size = (int) tops.size();
        return index < size ? tops[(size_t) index]
                            : totalHeight + (index - size) * metrics::trackHeight;
    }

    int getIndexAt (int y) const
    {
        for (int i = (int) tops.size(); --i >= 0;)
            if (y >= getTop (i) && y < totalHeight)
                return i;

        return y < getTop (0) ? 0 : (int) tops.size() + (y - totalHeight) / metrics::trackHeight;
    }

private:
    std::vector<int> tops;
    int totalHeight = 0;
};
