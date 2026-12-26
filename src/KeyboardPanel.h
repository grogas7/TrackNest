#pragma once

#include "EditCommands.h"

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
    juce::MidiKeyboardComponent keyboard { state, juce::MidiKeyboardComponent::horizontalKeyboard };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyboardPanel)
};
