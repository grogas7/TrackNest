#pragma once

#include "Icons.h"

/** Small things that most of the panels need. */
namespace widgets
{
    /** Gives a label its font and a colour that follows the scheme, without a border. */
    void style (juce::Label&, const juce::FontOptions&, Token);

    /** Keeps the spacebar with the transport rather than the last thing clicked. */
    void keepFocusAway (juce::Component&);

    /** A heading above a group of things. */
    void drawSectionTitle (juce::Graphics&, const juce::String&, juce::Rectangle<int>);

    /** A raised box to group things in. */
    void drawCard (juce::Graphics&, juce::Rectangle<int>);

    /** One of a list of choices down the side of a panel. It does not switch itself on. */
    class SideButton final : public juce::Button
    {
    public:
        SideButton (const juce::String& name, juce::Path);
        void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

    private:
        juce::Path icon;
    };

    /** Opens a window that has to be closed before the others can be used. It deletes itself. */
    juce::DialogWindow* showDialog (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* centreAround,
                                    bool isResizable);

    /** A shortcut as people write it, such as Ctrl+Shift+S. */
    juce::String describe (const juce::KeyPress&);

    /** A square of colour for use in a menu. */
    std::unique_ptr<juce::Drawable> createSwatch (juce::Colour);
}
