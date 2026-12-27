#pragma once

#include "AudioInputControl.h"
#include "ParameterSlider.h"
#include "SendList.h"

/** A fader with its level meter, a pan knob and the level as text. Tracks and the master
    share it.
*/
class FaderSection final : public juce::Component
{
public:
    FaderSection (EditCommands&, tracktion::VolumeAndPanPlugin*, std::function<tracktion::LevelMeasurer*()> findMeasurer);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ParameterSlider fader, pan;
    LevelMeter meter;
    juce::Label level;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FaderSection)
};

/** One track in the mixer. */
class ChannelStrip final : public juce::Component
{
public:
    /** @param showPlugins  called after making this the current track */
    ChannelStrip (EditCommands&, tracktion::AudioTrack&, std::function<void()> showPlugins);

    tracktion::AudioTrack& getTrack() const     { return *track; }

    /** Updates everything from the track. */
    void refresh();

    /** Has a button say which plugins a track has, which can be the master. */
    static void describePlugins (tracktion::Track&, juce::TextButton&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void showMidiInputMenu();
    void showOutputMenu();

    EditCommands& commands;
    tracktion::AudioTrack::Ptr track;

    juce::Label name;
    juce::TextButton pluginsButton, midiInputButton, outputButton, muteButton { "M" }, soloButton { "S" }, midiArmButton { "MIDI" };
    AudioInputControl audioInput;
    SendList sends;
    FaderSection fader;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStrip)
};
