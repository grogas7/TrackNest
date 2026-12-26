#include "DarkLookAndFeel.h"

DarkLookAndFeel::DarkLookAndFeel()
    : LookAndFeel_V4 (createColourScheme())
{
    // The scheme has no slot for "switched on" text, and white on the accent
    // colour is too low in contrast.
    setColour (juce::TextButton::buttonOnColourId, palette::accent);
    setColour (juce::TextButton::textColourOnId, palette::onAccent);

    setColour (juce::TabbedComponent::outlineColourId, palette::outline);
    setColour (juce::TabbedComponent::backgroundColourId, palette::panel);
    setColour (juce::TabbedButtonBar::frontTextColourId, palette::text);
    setColour (juce::TabbedButtonBar::tabTextColourId, palette::mutedText);

    // The scheme draws a slider's thumb in the same grey as its track.
    setColour (juce::Slider::thumbColourId, palette::accent);
    setColour (juce::Slider::trackColourId, palette::accent);
}

juce::LookAndFeel_V4::ColourScheme DarkLookAndFeel::createColourScheme()
{
    return { palette::background,   // windowBackground
             palette::control,      // widgetBackground
             palette::panel,        // menuBackground
             palette::outline,      // outline
             palette::text,         // defaultText
             palette::control,      // defaultFill
             palette::onAccent,     // highlightedText
             palette::accent,       // highlightedFill
             palette::text };       // menuText
}
