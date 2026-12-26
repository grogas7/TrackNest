#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

/** Vector icons, each drawn in a 1 x 1 box. */
namespace icons
{
    juce::Path play();
    juce::Path stop();
    juce::Path record();
    juce::Path loop();
    juce::Path undo();
    juce::Path redo();
    juce::Path plus();
    juce::Path minus();
    juce::Path cross();
    juce::Path leftPanel();
    juce::Path rightPanel();
    juce::Path bottomPanel();
}

/** A button that shows an icon. Its name is used as the tooltip and by screen readers. */
class IconButton final : public juce::Button
{
public:
    IconButton (const juce::String& name, juce::Path);

    void setOnColour (juce::Colour colour)      { onColour = colour; }

private:
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

    juce::Path icon;
    std::optional<juce::Colour> onColour;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IconButton)
};
