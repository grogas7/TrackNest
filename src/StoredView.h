#pragma once

#include "TimelineScale.h"

#include <optional>

/** Which part of the timeline was on screen, kept with the project. Not in its undo history, and
    moving around is not a change to save: it is only written along with everything else.
*/
struct StoredView
{
    static inline const juce::Identifier kType { "TRACKNESTVIEW" };

    double pixelsPerSecond = TimelineScale().pixelsPerSecond, firstVisibleSecond = 0.0;
    int top = 0;        // How far down the tracks are scrolled.

    static std::optional<StoredView> load (const tracktion::Edit& edit)
    {
        const auto tree = edit.state.getChildWithName (kType);

        if (! tree.isValid())
            return {};

        return StoredView { juce::jlimit (TimelineScale::kMinPixelsPerSecond, TimelineScale::kMaxPixelsPerSecond,
                                          (double) tree.getProperty (kZoom, TimelineScale().pixelsPerSecond)),
                            juce::jmax (0.0, (double) tree[kStart]), juce::jmax (0, (int) tree[kTop]) };
    }

    void store (tracktion::Edit& edit) const
    {
        auto tree = edit.state.getOrCreateChildWithName (kType, nullptr);
        tree.setProperty (kZoom, pixelsPerSecond, nullptr);
        tree.setProperty (kStart, firstVisibleSecond, nullptr);
        tree.setProperty (kTop, top, nullptr);
    }

private:
    static inline const juce::Identifier kZoom { "pixelsPerSecond" }, kStart { "firstVisibleSecond" }, kTop { "top" };
};
