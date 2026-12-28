#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Which part of the Edit is on screen, and how large. x = 0 is the left of the lanes. */
struct TimelineScale
{
    static constexpr double kMinPixelsPerSecond = 2.0;
    static constexpr double kMaxPixelsPerSecond = 4000.0;

    double pixelsPerSecond = 100.0;
    double firstVisibleSecond = 0.0;

    /** Whether things that are dragged stop at the lines of the grid. */
    bool isSnapping = false;

    double timeToX (tracktion::TimePosition time) const
    {
        return (time.inSeconds() - firstVisibleSecond) * pixelsPerSecond;
    }

    /** Never before the start, as Tracktion has no time there. */
    tracktion::TimePosition xToTime (double x) const
    {
        return tracktion::TimePosition::fromSeconds (juce::jmax (0.0, xToSecond (x)));
    }

    /** The same without the limit, to see how far the mouse has gone. */
    double xToSecond (double x) const
    {
        return firstVisibleSecond + x / pixelsPerSecond;
    }

    /** What the first visible second has to be for a second to be at x. */
    double getFirstSecondFor (double second, double x) const
    {
        return second - x / pixelsPerSecond;
    }

    tracktion::TimeDuration widthToDuration (double width) const
    {
        return tracktion::TimeDuration::fromSeconds (width / pixelsPerSecond);
    }
};
