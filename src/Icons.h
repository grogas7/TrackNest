#pragma once

#include "Theme.h"

/** Vector icons drawn for this app, each in a 1 x 1 box. */
namespace icons
{
    // Transport.
    juce::Path play();
    juce::Path stop();
    juce::Path record();
    juce::Path loop();
    juce::Path toStart();
    juce::Path metronome();

    // Editing.
    juce::Path undo();
    juce::Path redo();
    juce::Path plus();
    juce::Path minus();
    juce::Path cross();
    juce::Path tick();
    juce::Path cut();
    juce::Path copy();
    juce::Path paste();
    juce::Path duplicate();
    juce::Path split();
    juce::Path bin();
    juce::Path magnet();

    // Things.
    juce::Path plug();
    juce::Path mixer();
    juce::Path pianoRoll();
    juce::Path keyboard();
    juce::Path settings();
    juce::Path search();
    juce::Path star();
    juce::Path folder();
    juce::Path file();
    juce::Path save();
    juce::Path waveform();
    juce::Path tone();
    juce::Path notes();
    juce::Path track();
    juce::Path returnTrack();
    juce::Path speaker();
    juce::Path automation();
    juce::Path eye();
    juce::Path power();
    juce::Path brush();
    juce::Path clock();
    juce::Path exit();

    // Layout.
    juce::Path chevronRight();
    juce::Path chevronDown();
    juce::Path leftPanel();
    juce::Path rightPanel();
    juce::Path bottomPanel();

    /** Fills the middle of an area with an icon of this size. */
    void draw (juce::Graphics&, const juce::Path&, juce::Rectangle<float> area, float size);
}

/** A button that shows an icon. Its name is used as the tooltip and by screen readers. */
class IconButton final : public juce::Button
{
public:
    enum class Style
    {
        framed,     /**< Looks like a button. */
        flat        /**< Just the icon, until the mouse is over it. */
    };

    IconButton (const juce::String& name, juce::Path, Style = Style::framed);

    /** The colour while switched on. */
    void setOnToken (Token token)                   { onToken = token; }

    /** The colour of the icon while switched off. */
    void setIconToken (Token token)                 { iconToken = token; repaint(); }

    void setIcon (juce::Path path)                  { icon = std::move (path); repaint(); }

    /** How much of the button the icon takes up. */
    void setIconProportion (float proportion)       { iconProportion = proportion; }

private:
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

    juce::Path icon;
    Style style;
    Token onToken = Token::accent, iconToken = Token::text;
    float iconProportion = 0.56f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IconButton)
};
