#include "KeyboardPanel.h"

#include "MidiInputs.h"
#include "Widgets.h"

namespace
{

// Six octaves, C1 to C7, which have 43 white keys.
constexpr int kLowestKey = 24, kHighestKey = 96;
constexpr int kNumWhiteKeys = 43;

} // namespace

void KeyboardPanel::Keys::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour)
{
    auto colour = findColour (whiteNoteColourId);

    if (isDown)         colour = findColour (keyDownOverlayColourId);
    else if (isOver)    colour = colour.overlaidWith (findColour (mouseOverKeyOverlayColourId));

    // JUCE fills everything behind the keys with their own colour, and does not let that be
    // changed. This shows between them.
    g.setColour (palette::canvas());
    g.fillRect (area);

    const auto key = area.reduced (0.75f, 0.0f).withTrimmedBottom (1.0f);
    juce::Path shape;
    shape.addRoundedRectangle (key.getX(), key.getY(), key.getWidth(), key.getHeight(), 3.5f, 3.5f, false, false, true, true);
    g.setColour (colour);
    g.fillPath (shape);

    if (note % 12 == 0)
    {
        g.setColour (isDown ? theme::getContrasting (colour) : findColour (textLabelColourId));
        g.setFont (juce::FontOptions (juce::jmin (13.0f, area.getWidth() * 0.55f)));
        g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, getOctaveForMiddleC()), key.withTrimmedBottom (5.0f),
                    juce::Justification::centredBottom, false);
    }
}

void KeyboardPanel::Keys::drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour)
{
    auto colour = findColour (blackNoteColourId);

    if (isDown)         colour = findColour (keyDownOverlayColourId);
    else if (isOver)    colour = colour.overlaidWith (findColour (mouseOverKeyOverlayColourId));

    juce::Path shape;
    shape.addRoundedRectangle (area.getX(), area.getY(), area.getWidth(), area.getHeight(), 3.0f, 3.0f, false, false, true, true);
    g.setColour (colour);
    g.fillPath (shape);

    // The front edge, which goes down with the key.
    if (! isDown)
    {
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.fillRoundedRectangle (area.reduced (2.0f, 0.0f).withTrimmedTop (area.getHeight() * 0.86f).withTrimmedBottom (3.0f), 1.5f);
    }
}

KeyboardPanel::KeyboardPanel (EditCommands& c)
    : commands (c)
{
    widgets::style (hint, fonts::body(), Token::secondaryText);
    addAndMakeVisible (hint);

    keyboard.setAvailableRange (kLowestKey, kHighestKey);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setKeyPressBaseOctave (5);
    keyboard.setVelocity (0.8f, true);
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
    g.fillAll (palette::panel());

    // A dark bed for the keys, which shows between them.
    g.setColour (palette::canvas());
    g.fillRoundedRectangle (keyboard.getBounds().expanded (3, 3).toFloat(), 4.0f);
}

void KeyboardPanel::resized()
{
    auto area = getLocalBounds().reduced (metrics::padding, 8);
    hint.setBounds (area.removeFromTop (24));
    area.removeFromTop (4);
    keyboard.setKeyWidth (juce::jmax (12.0f, (float) area.getWidth() / (float) kNumWhiteKeys));
    keyboard.setBounds (area.withHeight (juce::jmin (area.getHeight(), 200)));
}
