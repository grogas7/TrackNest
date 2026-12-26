#include "Widgets.h"

#include "NativeTitleBar.h"

void widgets::style (juce::Label& label, const juce::FontOptions& font, Token colour)
{
    label.setFont (font);
    label.setBorderSize ({});
    theme::setTextToken (label, colour);
}

void widgets::keepFocusAway (juce::Component& component)
{
    component.setWantsKeyboardFocus (false);
    component.setMouseClickGrabsKeyboardFocus (false);
}

void widgets::drawSectionTitle (juce::Graphics& g, const juce::String& title, juce::Rectangle<int> area)
{
    g.setColour (palette::accent());
    g.setFont (fonts::section());
    g.drawText (title.toUpperCase(), area, juce::Justification::centredLeft);
}

void widgets::drawCard (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto bounds = area.toFloat().reduced (0.5f);
    g.setColour (palette::header());
    g.fillRoundedRectangle (bounds, metrics::cardCornerSize);
    g.setColour (palette::border());
    g.drawRoundedRectangle (bounds, metrics::cardCornerSize, 1.0f);
}

widgets::SideButton::SideButton (const juce::String& name, juce::Path p)
    : Button (name),
      icon (std::move (p))
{
    keepFocusAway (*this);
}

void widgets::SideButton::paintButton (juce::Graphics& g, bool isHighlighted, bool)
{
    auto area = getLocalBounds().reduced (0, 1);
    const auto isChosen = getToggleState();

    if (isChosen || isHighlighted)
    {
        g.setColour (isChosen ? palette::selection() : palette::hover());
        g.fillRoundedRectangle (area.toFloat(), metrics::cornerSize);
    }

    area.reduce (7, 0);
    g.setColour (isChosen ? palette::onSelection() : palette::secondaryText());
    icons::draw (g, icon, area.removeFromLeft (16).toFloat(), 14.0f);
    g.setColour (isChosen ? palette::onSelection() : palette::text());
    g.setFont (fonts::body());
    g.drawFittedText (getButtonText(), area.withTrimmedLeft (7), juce::Justification::centredLeft, 1);
}

juce::DialogWindow* widgets::showDialog (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* centreAround,
                                         bool isResizable)
{
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = title;
    options.dialogBackgroundColour = palette::panel();
    options.content.setOwned (content.release());
    options.componentToCentreAround = centreAround;
    options.resizable = isResizable;

    auto* window = options.launchAsync();

    if (auto* peer = window->getPeer())
        useDarkTitleBar (peer->getNativeHandle());

    return window;
}

juce::String widgets::describe (const juce::KeyPress& key)
{
    juce::StringArray parts;

    for (const auto& part : juce::StringArray::fromTokens (key.getTextDescription(), " ", {}))
        if (part.isNotEmpty() && (part != "+" || parts.isEmpty() || parts[parts.size() - 1] == "+"))
            parts.add (part.substring (0, 1).toUpperCase() + part.substring (1));

    return parts.joinIntoString ("+");
}

std::unique_ptr<juce::Drawable> widgets::createSwatch (juce::Colour colour)
{
    juce::Path shape;
    shape.addRoundedRectangle (0.0f, 0.0f, 14.0f, 14.0f, 3.0f);

    auto swatch = std::make_unique<juce::DrawablePath>();
    swatch->setPath (shape);
    swatch->setFill (colour);
    return swatch;
}
