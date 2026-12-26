#pragma once

#include "EditCommands.h"
#include "Icons.h"

/** A track's name, mute, solo, gain and plugin count. */
class TrackHeader final : public juce::Component,
                          private tracktion::AutomatableParameter::Listener
{
public:
    /** @param showPlugins  called after making this the current track */
    TrackHeader (EditCommands&, tracktion::AudioTrack&, std::function<void()> showPlugins);
    ~TrackHeader() override;

    tracktion::AudioTrack& getTrack() const     { return *track; }

    /** Updates everything from the track. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void currentValueChanged (tracktion::AutomatableParameter&) override    { refreshGain(); }
    void curveHasChanged (tracktion::AutomatableParameter&) override        {}
    void refreshGain();

    EditCommands& commands;
    tracktion::AudioTrack::Ptr track;
    tracktion::AutomatableParameter::Ptr volume;

    juce::Label name, gainText;
    juce::TextButton muteButton { "M" }, soloButton { "S" }, pluginsButton;
    IconButton removeButton { "Remove track", icons::cross() };
    juce::Slider gain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackHeader)
};
