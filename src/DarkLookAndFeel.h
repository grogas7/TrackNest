#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Colours for custom painting. Standard widgets get theirs from DarkLookAndFeel. */
namespace palette
{
    inline const juce::Colour background  { 0xff17191c };
    inline const juce::Colour panel       { 0xff202327 };
    inline const juce::Colour control     { 0xff2c3036 };
    inline const juce::Colour outline     { 0xff3a3f46 };
    inline const juce::Colour text        { 0xffe6e8eb };
    inline const juce::Colour mutedText   { 0xff9aa1aa };
    inline const juce::Colour accent      { 0xff3fa7b5 };
    inline const juce::Colour onAccent    { 0xff0d1416 };
    inline const juce::Colour warning     { 0xffe0a458 };
}

class DarkLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    DarkLookAndFeel();

private:
    static ColourScheme createColourScheme();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DarkLookAndFeel)
};
