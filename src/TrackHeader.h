#pragma once

#include "Icons.h"
#include "ParameterSlider.h"

/** A track's name, mute, solo, record arm, gain, plugin count and automation menu. */
class TrackHeader final : public juce::Component
{
public:
    /** @param showPlugins  called after making this the current track */
    TrackHeader (EditCommands&, tracktion::AudioTrack&, std::function<void()> showPlugins);

    tracktion::AudioTrack& getTrack() const     { return *track; }

    /** Updates everything from the track. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void showAutomationMenu();

    EditCommands& commands;
    tracktion::AudioTrack::Ptr track;

    juce::Label name, gainText;
    juce::TextButton muteButton { "M" }, soloButton { "S" }, armButton { "R" }, automationButton { "A" }, pluginsButton;
    IconButton removeButton { "Remove track", icons::cross() };
    ParameterSlider gain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackHeader)
};
