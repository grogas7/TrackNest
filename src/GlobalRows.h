#pragma once

#include "EditCommands.h"
#include "Icons.h"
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

    /** Called when the user wants to change the tempo. */
    std::function<void()> onEditTempo;

    /** Called when the user asks for the master's plugins, after making it the current channel. */
    std::function<void()> onShowPlugins;

    /** Updates everything from the master. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void selectMaster();

    EditCommands& commands;
    tracktion::Edit& edit;
    const TimelineScale& scale;
    bool isStripShown = true;

    ParameterSlider volume;
    juce::Label volumeText;
    LevelMeter meter;
    IconButton automationButton { "Automation of the master", icons::automation(), IconButton::Style::flat };
    juce::TextButton pluginsButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlobalRows)
};
