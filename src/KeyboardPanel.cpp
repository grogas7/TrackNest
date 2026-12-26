#include "KeyboardPanel.h"

#include "DarkLookAndFeel.h"
#include "MidiInputs.h"

namespace
{

// Six octaves, C1 to C7, which have 43 white keys.
constexpr int kLowestKey = 24, kHighestKey = 96;
constexpr int kNumWhiteKeys = 43;

} // namespace

KeyboardPanel::KeyboardPanel (EditCommands& c)
    : commands (c)
{
    hint.setFont (fonts::body());
    hint.setColour (juce::Label::textColourId, palette::mutedText);
    addAndMakeVisible (hint);

    keyboard.setAvailableRange (kLowestKey, kHighestKey);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setKeyPressBaseOctave (5);
    keyboard.setVelocity (0.8f, true);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, palette::text);
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, palette::background);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, palette::accent);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, palette::accent.withAlpha (0.35f));
    keyboard.setTitle ("On-screen keyboard");
    addAndMakeVisible (keyboard);

    state.addListener (this);
    timerCallback();
    startTimerHz (4);
}

KeyboardPanel::~KeyboardPanel()
{
    state.removeListener (this);
}

void KeyboardPanel::handleNoteOn (juce::MidiKeyboardState*, int channel, int note, float velocity)
{
    midiInputs::sendMessage (commands.getEdit().engine, juce::MidiMessage::noteOn (channel, note, velocity));
}

void KeyboardPanel::handleNoteOff (juce::MidiKeyboardState*, int channel, int note, float velocity)
{
    midiInputs::sendMessage (commands.getEdit().engine, juce::MidiMessage::noteOff (channel, note, velocity));
}

void KeyboardPanel::visibilityChanged()
{
    // A key still held when another tab is chosen would never be let go.
    if (! isVisible())
        state.allNotesOff (0);
}

void KeyboardPanel::timerCallback()
{
    hint.setText (midiInputs::isAnyArmed (commands.getEdit())
                      ? "Click the keys, or click once and play with A W S E D F T G Y H U J K."
                      : "Press MIDI on a track with an instrument to hear and record this keyboard.",
                  juce::dontSendNotification);
}

void KeyboardPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
}

void KeyboardPanel::resized()
{
    auto area = getLocalBounds().reduced (metrics::padding, 8);
    hint.setBounds (area.removeFromTop (24));
    area.removeFromTop (4);
    keyboard.setKeyWidth (juce::jmax (12.0f, (float) area.getWidth() / (float) kNumWhiteKeys));
    keyboard.setBounds (area.withHeight (juce::jmin (area.getHeight(), 180)));
}
