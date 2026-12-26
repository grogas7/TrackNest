#pragma once

#include "AudioInputControl.h"
#include "Icons.h"
#include "ParameterSlider.h"

/** The left end of a track: its colour, name, inputs, gain and automation menu. It also has
    mute, solo and the plugin count while the strip at the other end is hidden.
*/
class TrackHeader final : public juce::Component
{
public:
    /** @param showPlugins  called after making this the current track */
    TrackHeader (EditCommands&, tracktion::AudioTrack&, std::function<void()> showPlugins);

    tracktion::AudioTrack& getTrack() const     { return *track; }

    /** Updates everything from the track. */
    void refresh();

    /** Whether the strip that has mute, solo and the plugins is there. */
    void setStripShown (bool);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    /** The colour at the very left. Click it to choose another. */
    struct ColourStrip final : public juce::Component,
                               public juce::SettableTooltipClient
    {
        explicit ColourStrip (TrackHeader& h) : header (h)      { setTitle ("Track colour"); setTooltip ("Click to change the track's colour"); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
        void mouseExit (const juce::MouseEvent&) override       { repaint(); }
        TrackHeader& header;
    };

    void showAutomationMenu();

    EditCommands& commands;
    tracktion::AudioTrack::Ptr track;
    bool isStripShown = true;

    ColourStrip colourStrip { *this };
    juce::Label name, gainText;
    juce::TextButton muteButton { "M" }, soloButton { "S" }, midiArmButton { "MIDI" }, pluginsButton;
    IconButton automationButton { "Automation", icons::automation(), IconButton::Style::flat },
               removeButton { "Remove track", icons::cross(), IconButton::Style::flat };
    AudioInputControl audioInput;
    ParameterSlider gain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackHeader)
};
