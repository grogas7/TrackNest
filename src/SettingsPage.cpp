#include "SettingsPage.h"

namespace
{

constexpr int kNameWidth = 220;
constexpr int kSectionHeight = 32;
constexpr int kRowPadding = 5;

} // namespace

void SettingsPage::addItem (Item item)
{
    if (item.control != nullptr)
        addAndMakeVisible (*item.control);

    items.push_back (std::move (item));
}

void SettingsPage::addSection (const juce::String& title)       { addItem ({ Kind::section, title, nullptr, 0, kSectionHeight }); }
void SettingsPage::addNote (const juce::String& text)           { addItem ({ Kind::note, text }); }

void SettingsPage::addComingLater (const juce::String& name, const juce::String& now)
{
    Item item { Kind::later, name, nullptr, 0, metrics::controlHeight };
    item.detail = now;
    addItem (std::move (item));
}

juce::ToggleButton& SettingsPage::addSwitch (const juce::String& name, const juce::String& help, bool isOn, std::function<void (bool)> onChange)
{
    auto button = std::make_unique<juce::ToggleButton> (name);
    button->setTooltip (help);
    button->setToggleState (isOn, juce::dontSendNotification);
    button->onClick = [b = button.get(), onChange = std::move (onChange)] { onChange (b->getToggleState()); };
    return addWide (std::move (button), 22);
}

juce::ComboBox& SettingsPage::addChoice (const juce::String& name, const juce::StringArray& choices, int chosen, std::function<void (int)> onChange)
{
    auto box = std::make_unique<juce::ComboBox>();
    box->setTitle (name);
    box->addItemList (choices, 1);
    box->setSelectedItemIndex (chosen, juce::dontSendNotification);
    box->onChange = [b = box.get(), onChange = std::move (onChange)] { onChange (b->getSelectedItemIndex()); };
    return addRow (name, std::move (box));
}

//==============================================================================
void SettingsPage::setWidth (int width)
{
    auto area = juce::Rectangle<int> (width, 100000).reduced (20, 0).withTrimmedTop (4);
    auto isFirst = true;

    for (auto& item : items)
    {
        if (item.kind == Kind::section && ! std::exchange (isFirst, false))
            area.removeFromTop (14);

        if (item.kind == Kind::note)
        {
            juce::AttributedString text;
            text.append (item.text, juce::Font (fonts::caption()));
            juce::TextLayout layout;
            layout.createLayout (text, (float) area.getWidth());
            item.height = (int) std::ceil (layout.getHeight()) + 2;
        }

        item.area = area.removeFromTop (item.height + (item.kind == Kind::section ? 6 : 2 * kRowPadding));

        if (item.control == nullptr)
            continue;

        auto controlArea = item.area.reduced (0, kRowPadding);

        if (item.kind == Kind::row)
        {
            controlArea.removeFromLeft (juce::jmin (kNameWidth, controlArea.getWidth() / 3));

            if (item.width > 0)
                controlArea = controlArea.removeFromLeft (item.width);
        }

        item.control->setBounds (controlArea);
    }

    setSize (width, area.getY() + 20);
    repaint();
}

void SettingsPage::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());

    for (const auto& item : items)
    {
        const auto inner = item.area.reduced (0, kRowPadding);

        switch (item.kind)
        {
            case Kind::section:
                widgets::drawSectionTitle (g, item.text, item.area.withTrimmedBottom (6));
                g.setColour (palette::accent().withAlpha (0.8f));
                g.fillRect (item.area.withTop (item.area.getBottom() - 6).withHeight (1));
                break;

            case Kind::row:
            case Kind::later:
                g.setColour (item.kind == Kind::later ? palette::secondaryText() : palette::text());
                g.setFont (fonts::body());
                g.drawFittedText (item.text, inner.withWidth (juce::jmin (kNameWidth, inner.getWidth() / 3) - 8), juce::Justification::centredLeft, 1);
                break;

            case Kind::note:
            {
                juce::AttributedString text;
                text.append (item.text, juce::Font (fonts::caption()), palette::secondaryText());
                text.draw (g, inner.toFloat());
                break;
            }

            case Kind::wide:
                break;
        }

        if (item.kind == Kind::later)
        {
            auto detail = inner.withTrimmedLeft (juce::jmin (kNameWidth, inner.getWidth() / 3));
            g.setColour (palette::secondaryText());
            g.drawText (item.detail, detail, juce::Justification::centredLeft);

            const juce::String badge ("Coming later");
            g.setFont (fonts::caption());
            const auto width = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), badge) + 16;
            const auto box = detail.removeFromRight (width).withSizeKeepingCentre (width, 20).toFloat().reduced (0.5f);
            g.setColour (palette::border());
            g.drawRoundedRectangle (box, 10.0f, 1.0f);
            g.setColour (palette::mutedText());
            g.drawText (badge, box, juce::Justification::centred);
        }

        if (item.kind == Kind::row || item.kind == Kind::wide || item.kind == Kind::later)
        {
            g.setColour (palette::border().withAlpha (0.5f));
            g.fillRect (item.area.withTop (item.area.getBottom() - 1));
        }
    }
}
