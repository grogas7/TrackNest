#pragma once

#include <juce_core/juce_core.h>

/** How fast the timeline scrolls while something is held near its left or right edge: faster
    the closer the mouse is, and faster still beyond the edge.

    What is picked up near an edge is not always meant to go past it. So at first the mouse has to
    come closer to that edge than where it was pressed.
*/
class EdgeScroll final
{
public:
    static constexpr double kZoneWidth = 28.0;
    static constexpr double kSpeedPerPixel = 20.0;      // For each pixel into the zone.
    static constexpr double kMaxSpeed = 1500.0;

    /** Call when the mouse is pressed. */
    void start()                                        { leftZone = rightZone = 0.0; }

    /** The speed for this position of the mouse, in pixels per second. Negative goes to the left. */
    double moveTo (double x, double viewWidth)
    {
        // Leaves something in the middle of a view that is narrow.
        const auto widest = juce::jmin (kZoneWidth, viewWidth / 4.0);
        leftZone = juce::jlimit (leftZone, juce::jmax (leftZone, widest), x);
        rightZone = juce::jlimit (rightZone, juce::jmax (rightZone, widest), viewWidth - x);

        const auto intoLeft = juce::jmax (0.0, leftZone - x);
        const auto intoRight = juce::jmax (0.0, rightZone - (viewWidth - x));
        return juce::jlimit (-kMaxSpeed, kMaxSpeed, (intoRight - intoLeft) * kSpeedPerPixel);
    }

private:
    double leftZone = 0.0, rightZone = 0.0;
};
