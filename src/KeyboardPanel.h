#pragma once

#include "EditCommands.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** A keyboard on screen, for playing and recording without a real one. Its notes arrive as
    if from a connected keyboard, so the armed tracks play and record them.
*/
class KeyboardPanel final : public juce::Component,
                            private juce::MidiKeyboardState::Listener,
                            private juce::Timer
{
public:
    explicit KeyboardPanel (EditCommands&);
    ~KeyboardPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void handleNoteOn (juce::MidiKeyboardState*, int channel, int note, float velocity) override;
    void handleNoteOff (juce::MidiKeyboardState*, int channel, int note, float velocity) override;
    void timerCallback() override;

    EditCommands& commands;
    juce::Label hint;
    juce::MidiKeyboardState state;

    /** Flat keys with round ends, instead of JUCE's shaded ones. */
    struct Keys final : public juce::MidiKeyboardComponent
    {
        using MidiKeyboardComponent::MidiKeyboardComponent;

        void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float>, bool isDown, bool isOver, juce::Colour, juce::Colour) override;
        void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float>, bool isDown, bool isOver, juce::Colour) override;
    };

    Keys keyboard { state, juce::MidiKeyboardComponent::horizontalKeyboard };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyboardPanel)
};
