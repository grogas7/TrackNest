#pragma once

#include "TimelineScale.h"

/** Bars or seconds along the top of the timeline. Click or drag the numbers to move the
    playhead. Drag along the strip above them to set the loop region, or drag one of
    its ends to adjust it.
*/
class TimeRuler final : public juce::Component,
                        public juce::SettableTooltipClient,
                        private juce::Timer
{
public:
    TimeRuler (tracktion::TransportControl&, const TimelineScale&);

    /** Called when the user chooses between bars and seconds. */
    std::function<void (bool showBars)> onUnitChange;
    void showUnitMenu();

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    enum class Edge { none, start, end };

    void timerCallback() override;
    Edge findLoopEdge (juce::Point<int>) const;
    juce::Range<double> getLoopX() const;

    tracktion::TransportControl& transport;
    const TimelineScale& scale;

    bool isSettingLoop = false, isShowingMenu = false;
    tracktion::TimePosition loopAnchor;

    tracktion::TimeRange shownLoop;
    bool shownLooping = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeRuler)
};
