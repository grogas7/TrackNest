#include "DarkLookAndFeel.h"

#include "Icons.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace
{

constexpr int kTooltipWidth = 320;

juce::TextLayout layOutTooltip (const juce::String& text, juce::Colour colour)
{
    juce::AttributedString string;
    string.setJustification (juce::Justification::centredLeft);
    string.append (text, juce::Font (fonts::caption()), colour);

    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (string, (float) kTooltipWidth);
    return layout;
}

} // namespace

DarkLookAndFeel::DarkLookAndFeel()
{
    setDefaultSansSerifTypefaceName (fonts::getSansName());
    refreshColours();
}

void DarkLookAndFeel::refreshColours()
{
    // Sets every colour of the standard widgets, so the ones below come after it.
    setColourScheme ({ palette::panel(),            // windowBackground
                       palette::raised(),           // widgetBackground
                       palette::panel(),            // menuBackground
                       palette::border(),           // outline
                       palette::text(),             // defaultText
                       palette::raised(),           // defaultFill
                       palette::onSelection(),      // highlightedText
                       palette::selection(),        // highlightedFill
                       palette::text() });          // menuText

    setColour (juce::ListBox::backgroundColourId, palette::well());
    setColour (juce::ComboBox::backgroundColourId, palette::well());
    setColour (juce::TextEditor::backgroundColourId, palette::well());
    setColour (juce::TextEditor::highlightColourId, palette::selection());
    setColour (juce::TextEditor::highlightedTextColourId, palette::onSelection());
    setColour (juce::TextEditor::focusedOutlineColourId, palette::accent());
    setColour (juce::CaretComponent::caretColourId, palette::accent());
    setColour (juce::Slider::trackColourId, palette::accent());
    setColour (juce::Slider::thumbColourId, palette::text());
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, palette::hover());
    setColour (juce::PopupMenu::headerTextColourId, palette::mutedText());
    setColour (juce::AlertWindow::backgroundColourId, palette::panel());
    setColour (juce::BubbleComponent::backgroundColourId, palette::raised());
    setColour (juce::TabbedComponent::backgroundColourId, palette::panel());
    setColour (juce::ColourSelector::backgroundColourId, palette::panel());
    setColour (juce::HyperlinkButton::textColourId, palette::accent());

    setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe4e5e8));
    setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff17181b));
    setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff6d7078));
    setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, palette::accent());
    setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, palette::accent().withAlpha (0.35f));
    setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
}

//==============================================================================
void DarkLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool isHighlighted, bool isDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto colour = button.getToggleState() ? theme::getOnColour (button) : palette::raised();

    if (isDown || isHighlighted)
        colour = button.getToggleState() ? colour.brighter (isDown ? 0.25f : 0.12f) : palette::hover();

    g.setColour (colour.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
    g.fillRoundedRectangle (bounds, metrics::cornerSize);

    if (! button.getToggleState())
    {
        g.setColour (palette::border().withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
        g.drawRoundedRectangle (bounds, metrics::cornerSize, 1.0f);
    }
}

juce::Font DarkLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return makeFont (juce::FontOptions (juce::jmin (14.0f, (float) buttonHeight * 0.68f)));
}

void DarkLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto font = getTextButtonFont (button, button.getHeight());
    const auto colour = button.getToggleState() ? theme::getContrasting (theme::getOnColour (button))
                                                : theme::getTextColour (button, palette::text());

    g.setFont (font);
    g.setColour (colour.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (juce::jmin (6, button.getWidth() / 8), 0),
                      juce::Justification::centred, 1, 0.85f);
}

void DarkLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool isHighlighted, bool)
{
    const auto alpha = button.isEnabled() ? 1.0f : 0.4f;
    auto area = button.getLocalBounds();
    const auto box = area.removeFromLeft (16).withSizeKeepingCentre (14, 14).toFloat().reduced (0.5f);

    if (button.getToggleState())
    {
        g.setColour (palette::accent().withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (box, metrics::cornerSize);

        const auto tick = icons::tick();
        g.setColour (palette::onAccent().withMultipliedAlpha (alpha));
        g.fillPath (tick, juce::AffineTransform::scale (box.getWidth()).translated (box.getPosition()));
    }
    else
    {
        g.setColour (palette::well().withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (box, metrics::cornerSize);
        g.setColour ((isHighlighted ? palette::accent() : palette::border()).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (box, metrics::cornerSize, 1.0f);
    }

    g.setColour (palette::text().withMultipliedAlpha (alpha));
    g.setFont (makeFont (fonts::body()));
    g.drawFittedText (button.getButtonText(), area.withTrimmedLeft (8), juce::Justification::centredLeft, 1);
}

//==============================================================================
void DarkLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    g.fillAll (label.findColour (juce::Label::backgroundColourId));

    if (label.isBeingEdited())
        return;

    const auto font = getLabelFont (label);
    const auto area = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());

    g.setColour (theme::getTextColour (label, label.findColour (juce::Label::textColourId)).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
    g.setFont (font);
    g.drawFittedText (label.getText(), area, label.getJustificationType(),
                      juce::jmax (1, (int) ((float) area.getHeight() / font.getHeight())), juce::jmax (0.85f, label.getMinimumHorizontalScale()));
}

void DarkLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    g.setColour (editor.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, metrics::cornerSize);
}

void DarkLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    const auto isFocused = editor.hasKeyboardFocus (true) && ! editor.isReadOnly();
    g.setColour (editor.findColour (isFocused ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId));
    g.drawRoundedRectangle (juce::Rectangle<int> (width, height).toFloat().reduced (0.5f), metrics::cornerSize, 1.0f);
}

//==============================================================================
void DarkLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat().reduced (0.5f);
    const auto alpha = box.isEnabled() ? 1.0f : 0.4f;

    g.setColour (palette::well().withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (bounds, metrics::cornerSize);
    g.setColour ((box.isMouseOver (true) && box.isEnabled() ? palette::accent() : palette::border()).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (bounds, metrics::cornerSize, 1.0f);

    juce::Path arrow;
    const auto x = (float) width - 13.0f, y = (float) height * 0.5f;
    arrow.addTriangle (x - 4.0f, y - 2.0f, x + 4.0f, y - 2.0f, x, y + 3.0f);
    g.setColour (palette::secondaryText().withMultipliedAlpha (alpha));
    g.fillPath (arrow);
}

juce::Font DarkLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return makeFont (juce::FontOptions (juce::jmin (14.5f, (float) box.getHeight() * 0.7f)));
}

void DarkLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (3, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

//==============================================================================
juce::Font DarkLookAndFeel::getPopupMenuFont()      { return makeFont (juce::FontOptions (15.0f)); }

void DarkLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (palette::panel());
    g.setColour (palette::border());
    g.drawRect (0, 0, width, height);
}

void DarkLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                         const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (palette::border());
        g.fillRect (area.reduced (8, 0).withSizeKeepingCentre (area.getWidth() - 16, 1));
        return;
    }

    auto row = area.reduced (3, 0);
    auto colour = textColour != nullptr ? *textColour : palette::text();

    if (isHighlighted && isActive)
    {
        g.setColour (palette::selection());
        g.fillRoundedRectangle (row.toFloat(), metrics::cornerSize);
        colour = palette::onSelection();
    }

    const auto alpha = isActive ? 1.0f : 0.4f;
    const auto mark = row.removeFromLeft (22).withSizeKeepingCentre (14, 14).toFloat();

    if (icon != nullptr)
    {
        icon->drawWithin (g, mark, juce::RectanglePlacement::centred, alpha);
    }
    else if (isTicked)
    {
        g.setColour ((isHighlighted ? colour : palette::accent()).withMultipliedAlpha (alpha));
        g.fillPath (icons::tick(), juce::AffineTransform::scale (mark.getWidth()).translated (mark.getPosition()));
    }

    g.setColour (colour.withMultipliedAlpha (alpha));

    if (hasSubMenu)
    {
        const auto arrow = row.removeFromRight (16).withSizeKeepingCentre (10, 10).toFloat();
        g.fillPath (icons::chevronRight(), juce::AffineTransform::scale (arrow.getWidth()).translated (arrow.getPosition()));
    }

    row.removeFromRight (6);
    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, row, juce::Justification::centredLeft, 1);

    if (shortcut.isNotEmpty())
    {
        g.setFont (makeFont (fonts::caption()));
        g.setColour (colour.withMultipliedAlpha (alpha * 0.6f));
        g.drawText (shortcut, row, juce::Justification::centredRight);
    }
}

void DarkLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setFont (makeFont (fonts::section()));
    g.setColour (palette::accent());
    g.drawFittedText (name.toUpperCase(), area.reduced (12, 0).withTrimmedBottom (3), juce::Justification::bottomLeft, 1);
}

//==============================================================================
void DarkLookAndFeel::drawMenuBarBackground (juce::Graphics& g, int, int, bool, juce::MenuBarComponent&)
{
    g.fillAll (palette::header());
}

juce::Font DarkLookAndFeel::getMenuBarFont (juce::MenuBarComponent&, int, const juce::String&)
{
    return makeFont (fonts::body());
}

int DarkLookAndFeel::getMenuBarItemWidth (juce::MenuBarComponent& bar, int index, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt (getMenuBarFont (bar, index, text), text) + 20;
}

void DarkLookAndFeel::drawMenuBarItem (juce::Graphics& g, int width, int height, int index, const juce::String& text,
                                       bool isMouseOverItem, bool isMenuOpen, bool, juce::MenuBarComponent& bar)
{
    const juce::Rectangle<int> area (width, height);

    if (isMenuOpen || isMouseOverItem)
    {
        g.setColour (isMenuOpen ? palette::selection() : palette::hover());
        g.fillRoundedRectangle (area.reduced (1, 5).toFloat(), metrics::cornerSize);
    }

    g.setColour (isMenuOpen ? palette::onSelection() : palette::text());
    g.setFont (getMenuBarFont (bar, index, text));
    g.drawText (text, area, juce::Justification::centred);
}

//==============================================================================
int DarkLookAndFeel::getSliderThumbRadius (juce::Slider& slider)
{
    return slider.isVertical() ? kFaderCapRadius : juce::jmin (6, slider.getHeight() / 2);
}

void DarkLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float position, float min, float max,
                                        juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, position, min, max, style, slider);
        return;
    }

    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto alpha = slider.isEnabled() ? 1.0f : 0.45f;
    const auto isActive = slider.isMouseOverOrDragging() && slider.isEnabled();

    if (style == juce::Slider::LinearHorizontal)
    {
        const auto track = area.withSizeKeepingCentre (area.getWidth(), 4.0f);
        g.setColour (palette::well());
        g.fillRoundedRectangle (track, 2.0f);
        g.setColour (palette::border());
        g.drawRoundedRectangle (track, 2.0f, 0.75f);
        g.setColour (palette::accent().withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (track.withRight (juce::jmax (track.getX() + 2.0f, position)), 2.0f);

        const auto thumbHeight = juce::jmin (14.0f, area.getHeight());
        const auto thumb = juce::Rectangle<float> (6.0f, thumbHeight).withCentre ({ position, area.getCentreY() });
        g.setColour ((isActive ? palette::text() : palette::text().interpolatedWith (palette::panel(), 0.15f)).withAlpha (1.0f));
        g.fillRoundedRectangle (thumb, 2.0f);
        g.setColour (palette::canvas());
        g.drawRoundedRectangle (thumb.expanded (0.5f), 2.5f, 1.0f);
        return;
    }

    // A fader: a groove with marks beside it, and a cap with a line across to read it by.
    const auto groove = area.withSizeKeepingCentre (4.0f, area.getHeight());

    for (int i = 0; i <= 10; ++i)
    {
        const auto markY = area.getBottom() - area.getHeight() * (float) i / 10.0f;
        const auto length = i % 5 == 0 ? 7.0f : 4.0f;
        g.setColour (palette::border());
        g.fillRect (groove.getX() - 5.0f - length, markY - 0.5f, length, 1.0f);
        g.fillRect (groove.getRight() + 5.0f, markY - 0.5f, length, 1.0f);
    }

    g.setColour (palette::well());
    g.fillRoundedRectangle (groove, 2.0f);
    g.setColour (palette::border());
    g.drawRoundedRectangle (groove, 2.0f, 0.75f);
    g.setColour (palette::accent().withMultipliedAlpha (alpha * 0.9f));
    g.fillRoundedRectangle (groove.withTop (position).reduced (0.75f, 0.0f), 1.5f);

    const auto cap = juce::Rectangle<float> (juce::jmin (26.0f, area.getWidth() - 4.0f), (float) kFaderCapRadius * 2.0f)
                         .withCentre ({ area.getCentreX(), position });
    const auto top = palette::raised().interpolatedWith (palette::text(), isActive ? 0.34f : 0.26f);

    g.setGradientFill ({ top, cap.getCentreX(), cap.getY(), top.darker (0.45f), cap.getCentreX(), cap.getBottom(), false });
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (palette::canvas());
    g.drawRoundedRectangle (cap, 3.0f, 1.0f);
    g.setColour (slider.isEnabled() ? palette::text() : palette::mutedText());
    g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() - 6.0f, 2.0f));
}

void DarkLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const auto angle = startAngle + position * (endAngle - startAngle);
    const auto alpha = slider.isEnabled() ? 1.0f : 0.45f;
    const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    const auto drawArc = [&] (float from, float to, juce::Colour colour)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0.0f, from, to, true);
        g.setColour (colour);
        g.strokePath (arc, stroke);
    };

    drawArc (startAngle, endAngle, palette::border());

    // From the middle, as both of the knobs in the app are for pan.
    const auto middle = (startAngle + endAngle) * 0.5f;

    if (std::abs (angle - middle) > 0.02f)
        drawArc (juce::jmin (middle, angle), juce::jmax (middle, angle), palette::accent().withMultipliedAlpha (alpha));

    const auto knob = juce::Rectangle<float> ((radius - 5.0f) * 2.0f, (radius - 5.0f) * 2.0f).withCentre (centre);
    g.setColour (slider.isMouseOverOrDragging() && slider.isEnabled() ? palette::hover() : palette::raised());
    g.fillEllipse (knob);
    g.setColour (palette::border());
    g.drawEllipse (knob, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.0f, -knob.getHeight() * 0.5f + 1.5f, 2.0f, knob.getHeight() * 0.32f, 1.0f);
    g.setColour (palette::text().withMultipliedAlpha (alpha));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

juce::Font DarkLookAndFeel::getSliderPopupFont (juce::Slider&)      { return makeFont (fonts::caption()); }

//==============================================================================
void DarkLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool isVertical,
                                     int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    if (thumbSize <= 0)
        return;

    const auto thumb = (isVertical ? juce::Rectangle<int> (x, thumbStart, width, thumbSize)
                                   : juce::Rectangle<int> (thumbStart, y, thumbSize, height)).toFloat().reduced (2.0f);

    g.setColour (isMouseOver || isMouseDown ? palette::mutedText() : palette::border().interpolatedWith (palette::mutedText(), 0.25f));
    g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

//==============================================================================
int DarkLookAndFeel::getTabButtonBestWidth (juce::TabBarButton& button, int)
{
    return juce::GlyphArrangement::getStringWidthInt (makeFont (fonts::body()), button.getButtonText()) + 26;
}

void DarkLookAndFeel::drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool)
{
    const auto area = button.getLocalBounds();
    const auto isFront = button.isFrontTab();

    if (isFront)
        g.fillAll (palette::panel());
    else if (isMouseOver)
        g.fillAll (palette::hover());

    if (isFront)
    {
        g.setColour (palette::accent());
        g.fillRect (area.withHeight (2));
    }

    g.setColour (palette::border());
    g.fillRect (area.withLeft (area.getRight() - 1));

    g.setColour (isFront ? palette::text() : palette::secondaryText());
    g.setFont (makeFont (fonts::body()));
    g.drawFittedText (button.getButtonText(), area.reduced (4, 0), juce::Justification::centred, 1);
}

void DarkLookAndFeel::drawTabbedButtonBarBackground (juce::TabbedButtonBar& bar, juce::Graphics& g)
{
    g.fillAll (palette::header());
    g.setColour (palette::border());
    g.fillRect (bar.getLocalBounds().removeFromBottom (1));
}

void DarkLookAndFeel::drawStretchableLayoutResizerBar (juce::Graphics& g, int width, int height, bool, bool isMouseOver, bool isDragging)
{
    g.fillAll (palette::canvas());

    if (isMouseOver || isDragging)
    {
        g.setColour (palette::accent());
        g.fillRect (juce::Rectangle<int> (width, height).withSizeKeepingCentre (juce::jmin (width, height) == width ? 2 : width,
                                                                                juce::jmin (width, height) == height ? 2 : height));
    }
}

//==============================================================================
juce::Rectangle<int> DarkLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> mouse, juce::Rectangle<int> parentArea)
{
    const auto layout = layOutTooltip (text, palette::text());
    const auto width = (int) std::ceil (layout.getWidth()) + 18, height = (int) std::ceil (layout.getHeight()) + 10;

    return juce::Rectangle<int> (mouse.x > parentArea.getCentreX() ? mouse.x - width - 12 : mouse.x + 20,
                                 mouse.y > parentArea.getCentreY() ? mouse.y - height - 6 : mouse.y + 12, width, height)
               .constrainedWithin (parentArea);
}

void DarkLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const juce::Rectangle<int> area (width, height);
    g.fillAll (palette::raised());
    g.setColour (palette::border());
    g.drawRect (area);
    layOutTooltip (text, palette::text()).draw (g, area.reduced (9, 5).toFloat());
}

void DarkLookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>&, juce::TextLayout& text)
{
    const auto bounds = alert.getLocalBounds();
    g.fillAll (palette::panel());
    g.setColour (palette::border());
    g.drawRect (bounds);

    // JUCE leaves this much room for an icon when it decides how large the window is.
    constexpr int iconSpace = 80;
    const auto type = alert.getAlertType();
    const auto hasIcon = type != juce::MessageBoxIconType::NoIcon;

    if (hasIcon)
    {
        const auto isWarning = type == juce::MessageBoxIconType::WarningIcon;
        const auto colour = isWarning ? palette::warning() : palette::accent();
        const auto circle = juce::Rectangle<float> (40.0f, 40.0f).withCentre ({ iconSpace * 0.5f, 46.0f });

        g.setColour (colour.withAlpha (0.18f));
        g.fillEllipse (circle);
        g.setColour (colour);
        g.drawEllipse (circle, 1.5f);
        g.setFont (makeFont (juce::FontOptions (26.0f).withStyle ("Semibold")));
        g.drawText (isWarning ? "!" : type == juce::MessageBoxIconType::InfoIcon ? "i" : "?", circle, juce::Justification::centred);
    }

    const auto left = hasIcon ? iconSpace : 0;
    text.draw (g, bounds.withLeft (left).withTop (30).withTrimmedBottom (getAlertWindowButtonHeight()).toFloat());
}

juce::Font DarkLookAndFeel::getAlertWindowTitleFont()       { return makeFont (fonts::title()); }
juce::Font DarkLookAndFeel::getAlertWindowMessageFont()     { return makeFont (juce::FontOptions (15.0f)); }
juce::Font DarkLookAndFeel::getAlertWindowFont()            { return makeFont (fonts::body()); }
