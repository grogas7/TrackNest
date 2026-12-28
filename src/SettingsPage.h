#pragma once

#include "Widgets.h"

#include <functional>
#include <memory>
#include <vector>

/** A page of the settings: named groups of rows, each with a control beside its name. */
class SettingsPage : public juce::Component
{
public:
    SettingsPage() = default;

    /** Lays it out for this width, as high as it needs to be. */
    void setWidth (int);

    void paint (juce::Graphics&) override;
    void lookAndFeelChanged() override          { setWidth (getWidth()); }

protected:
    void addSection (const juce::String& title);

    /** The page keeps the control. A width of 0 takes all there is. */
    template <typename Control>
    Control& addRow (const juce::String& name, std::unique_ptr<Control> control, int width = kControlWidth, int height = metrics::controlHeight)
    {
        auto& added = *control;
        addItem ({ Kind::row, name, std::move (control), width, height });
        return added;
    }

    /** A control without a name beside it. */
    template <typename Control>
    Control& addWide (std::unique_ptr<Control> control, int height)
    {
        auto& added = *control;
        addItem ({ Kind::wide, {}, std::move (control), 0, height });
        return added;
    }

    juce::ToggleButton& addSwitch (const juce::String& name, const juce::String& help, bool isOn, std::function<void (bool)> onChange);
    juce::ComboBox& addChoice (const juce::String& name, const juce::StringArray& choices, int chosen, std::function<void (int)> onChange);
    void addNote (const juce::String&);

    /** For something the app cannot do yet, so that nobody looks for it in vain. */
    void addComingLater (const juce::String& name, const juce::String& now);

    static constexpr int kControlWidth = 210;

private:
    enum class Kind { section, row, wide, note, later };

    struct Item
    {
        // Most items leave some of these out. Without the braces, Clang warns about each one.
        Kind kind;
        juce::String text;
        std::unique_ptr<juce::Component> control {};
        int width = 0, height = 0;
        juce::String detail {};
        juce::Rectangle<int> area {};
    };

    void addItem (Item);

    std::vector<Item> items;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPage)
};
