#pragma once

#include "ThemeManager.h"

#include <juce_gui_extra/juce_gui_extra.h>

/** Changes the colours of the scheme in use. Everything on screen follows at once, but the
    changes are only kept with Save.
*/
class ColourEditor final : public juce::Component,
                           private juce::ListBoxModel,
                           private juce::ChangeListener
{
public:
    explicit ColourEditor (ThemeManager&);
    ~ColourEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    int getNumRows() override                                   { return (int) theme::getEditableColours().size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool isSelected) override;
    juce::String getNameForRow (int row) override;
    void selectedRowsChanged (int) override                     { refresh(); }

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refresh();
    void apply (const Appearance::Changes&);
    juce::String getSelectedID() const;
    void close();

    ThemeManager& themes;
    Appearance edited;
    bool isSaved = false;

    juce::ListBox list { {}, this };
    juce::ColourSelector selector { juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour
                                    | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace, 6, 6 };
    juce::Label title, hint;
    juce::TextButton resetButton { "Reset this colour" }, resetAllButton { "Reset all" }, cancelButton { "Cancel" }, saveButton { "Save" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColourEditor)
};
