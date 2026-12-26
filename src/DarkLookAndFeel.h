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
    inline const juce::Colour record      { 0xffd9534f };
    inline const juce::Colour bus         { 0xff9a87d8 };
    inline const juce::Colour meter       { 0xff5bb974 };
}

/** Sizes shared between components, in pixels. */
namespace metrics
{
    inline constexpr int padding            = 14;
    inline constexpr int gap                = 8;
    inline constexpr int controlHeight      = 28;
    inline constexpr int splitterWidth      = 5;
    inline constexpr int trackHeight        = 97;
    inline constexpr int trackHeaderWidth   = 200;
    inline constexpr int channelStripWidth  = 112;
    inline constexpr int automationLaneHeight = 60;
    inline constexpr float cornerSize       = 4.0f;
}

namespace fonts
{
    inline juce::FontOptions caption()      { return juce::FontOptions (12.0f); }
    inline juce::FontOptions body()         { return juce::FontOptions (13.5f); }
    inline juce::FontOptions title()        { return juce::FontOptions (16.0f); }
    inline juce::FontOptions display()      { return juce::FontOptions (28.0f); }

    /** Every digit is the same width, so numbers do not jitter as they change. */
    inline juce::FontOptions digits()
    {
        return juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 26.0f, juce::Font::plain);
    }
}

class DarkLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    DarkLookAndFeel();

private:
    static ColourScheme createColourScheme();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DarkLookAndFeel)
};
