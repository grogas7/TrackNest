#include "ColourEditor.h"

#include "Widgets.h"

ColourEditor::ColourEditor (ThemeManager& t)
    : themes (t),
      edited (t.get())
{
    widgets::style (title, fonts::title(), Token::text);
    title.setText ("Colours of " + edited.preset, juce::dontSendNotification);
    widgets::style (hint, fonts::caption(), Token::secondaryText);
    hint.setText ("Text, borders and buttons follow the panel colour, so that they can always be read.", juce::dontSendNotification);
    addAndMakeVisible (title);
    addAndMakeVisible (hint);

    list.setTitle ("Colours");
    list.setRowHeight (30);
    addAndMakeVisible (list);

    // JUCE leaves its sliders without a name, which a screen reader needs.
    int numSliders = 0;

    for (auto* child : selector.getChildren())
        if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && numSliders < 3)
            slider->setTitle (juce::StringArray { "Red", "Green", "Blue" }[numSliders++]);

    selector.addChangeListener (this);
    addAndMakeVisible (selector);

    resetButton.onClick = [this]
    {
        auto changes = edited.getChanges();
        changes.erase (getSelectedID());
        apply (changes);
        refresh();
    };

    resetAllButton.setTooltip ("Back to the colours this scheme came with");
    resetAllButton.onClick = [this]
    {
        apply ({});
        refresh();
    };

    cancelButton.onClick = [this] { close(); };
    saveButton.onClick = [this]
    {
        isSaved = true;
        themes.set (edited);
        close();
    };

    for (auto* button : { &resetButton, &resetAllButton, &cancelButton, &saveButton })
        addAndMakeVisible (button);

    // Stands out as what to press when done.
    saveButton.setToggleState (true, juce::dontSendNotification);

    setSize (640, 500);
    list.selectRow (2);
    refresh();
}

ColourEditor::~ColourEditor()
{
    selector.removeChangeListener (this);

    // However it was closed.
    if (! isSaved)
        themes.endPreview();
}

void ColourEditor::close()
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState (0);
}

juce::String ColourEditor::getSelectedID() const
{
    const auto& colours = theme::getEditableColours();
    const auto row = list.getSelectedRow();
    return juce::isPositiveAndBelow (row, (int) colours.size()) ? colours[(size_t) row].id : juce::String();
}

void ColourEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto id = getSelectedID();
    const auto colour = selector.getCurrentColour().withAlpha (1.0f);

    if (id.isEmpty() || colour == theme::getColour (theme::getScheme (edited), id))
        return;

    auto changes = edited.getChanges();
    changes[id] = colour;
    apply (changes);
    resetButton.setEnabled (true);
    resetAllButton.setEnabled (true);
}

void ColourEditor::apply (const Appearance::Changes& changes)
{
    edited.setChanges (changes);
    themes.preview (edited);
}

void ColourEditor::refresh()
{
    const auto id = getSelectedID();
    const auto& changes = edited.getChanges();

    if (id.isNotEmpty())
        selector.setCurrentColour (theme::getColour (theme::getScheme (edited), id), juce::dontSendNotification);

    selector.setEnabled (id.isNotEmpty());
    resetButton.setEnabled (changes.count (id) > 0);
    resetAllButton.setEnabled (! changes.empty());
    list.repaint();
}

//==============================================================================
juce::String ColourEditor::getNameForRow (int row)
{
    const auto& colours = theme::getEditableColours();
    return juce::isPositiveAndBelow (row, (int) colours.size()) ? colours[(size_t) row].name : juce::String();
}

void ColourEditor::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    const auto& colours = theme::getEditableColours();

    if (! juce::isPositiveAndBelow (row, (int) colours.size()))
        return;

    const auto& item = colours[(size_t) row];
    const auto colour = theme::getColour (theme::getScheme (edited), item.id);
    auto area = juce::Rectangle<int> (width, height).reduced (3, 1);

    if (isSelected)
    {
        g.setColour (palette::selection());
        g.fillRoundedRectangle (area.toFloat(), metrics::cornerSize);
    }

    area.reduce (6, 0);
    const auto swatch = area.removeFromLeft (30).withSizeKeepingCentre (30, 18).toFloat();
    g.setColour (colour);
    g.fillRoundedRectangle (swatch, metrics::cornerSize);
    g.setColour (palette::mutedText());
    g.drawRoundedRectangle (swatch.reduced (0.5f), metrics::cornerSize, 1.0f);
    area.removeFromLeft (10);

    const auto textColour = isSelected ? palette::onSelection() : palette::text();
    g.setColour (textColour.withAlpha (0.7f));
    g.setFont (fonts::digits (12.0f));
    g.drawText (colour.toDisplayString (false), area.removeFromRight (54), juce::Justification::centredRight);

    // Marks the ones that differ from the preset.
    if (const auto mark = area.removeFromRight (14).toFloat(); edited.getChanges().count (item.id) > 0)
    {
        g.setColour (isSelected ? textColour : palette::accent());
        g.fillEllipse (mark.withSizeKeepingCentre (6.0f, 6.0f));
    }

    g.setColour (textColour);
    g.setFont (fonts::body());
    g.drawText (item.name, area, juce::Justification::centredLeft);
}

void ColourEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
}

void ColourEditor::resized()
{
    auto area = getLocalBounds().reduced (16, 12);
    title.setBounds (area.removeFromTop (24));
    hint.setBounds (area.removeFromTop (20));
    area.removeFromTop (8);

    auto buttons = area.removeFromBottom (28);
    saveButton.setBounds (buttons.removeFromRight (96));
    buttons.removeFromRight (8);
    cancelButton.setBounds (buttons.removeFromRight (96));
    resetAllButton.setBounds (buttons.removeFromLeft (96));
    area.removeFromBottom (12);

    list.setBounds (area.removeFromLeft (270));
    area.removeFromLeft (14);
    resetButton.setBounds (area.removeFromBottom (metrics::controlHeight).removeFromLeft (150));
    area.removeFromBottom (8);
    selector.setBounds (area);
}
