#pragma once

#include "EditCommands.h"
#include "Icons.h"
#include "LevelMeter.h"

/** The right end of a track in the timeline: its plugins, level, mute and solo. */
class TrackStrip final : public juce::Component
{
public:
    TrackStrip (EditCommands&, tracktion::AudioTrack&);
    ~TrackStrip() override;

    tracktion::AudioTrack& getTrack() const     { return *track; }

    /** Called after making this the current track. */
    std::function<void()> onShowPlugins, onAddPlugin;

    /** Updates everything from the track. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    class Slot;

    void callForThisTrack (const std::function<void()>&);

    EditCommands& commands;
    tracktion::AudioTrack::Ptr track;

    juce::OwnedArray<Slot> slots;
    IconButton addButton { "Add a plugin", icons::plus(), IconButton::Style::flat };
    juce::TextButton moreButton;
    LevelMeter meter;
    juce::TextButton muteButton { "M" }, soloButton { "S" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackStrip)
};
