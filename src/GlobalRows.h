#pragma once

#include "EditCommands.h"
#include "LevelMeter.h"
#include "ParameterSlider.h"
#include "Theme.h"
#include "TimelineScale.h"

/** Above the tracks, and always in view: the tempo, and the level of everything together. */
class GlobalRows final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    static constexpr int kHeight = 2 * metrics::globalRowHeight;

    GlobalRows (EditCommands&, const TimelineScale&);

    void setStripShown (bool);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    tracktion::Edit& edit;
    const TimelineScale& scale;
    bool isStripShown = true;

    ParameterSlider volume;
    juce::Label volumeText;
    LevelMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlobalRows)
};
