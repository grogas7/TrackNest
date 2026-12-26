#pragma once

#include "Icons.h"
#include "PlaybackSession.h"
#include "PluginCatalogue.h"

#include <optional>
#include <set>

/** Finds a plugin by name, maker, kind or star, and adds it to the current track. */
class PluginBrowser final : public juce::Component,
                            private juce::ListBoxModel,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    PluginBrowser (PlaybackSession&, Preferences&);
    ~PluginBrowser() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    using Category = pluginCatalogue::Category;

    /** A plugin, or the maker above its plugins. */
    struct Row
    {
        juce::String maker;
        std::optional<pluginCatalogue::Entry> entry;
        int numPlugins = 0;
    };

    int getNumRows() override                                   { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool isSelected) override;
    juce::String getNameForRow (int row) override;
    juce::String getTooltipForRow (int row) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override                     { refreshAddButton(); }

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refresh();
    void refreshScanStatus();
    void refreshAddButton();
    void showStatus (const juce::String&, bool isProblem);
    void addSelected();

    PlaybackSession& session;
    Preferences& preferences;
    PluginScanner& scanner;

    std::vector<pluginCatalogue::Entry> entries;
    std::vector<Row> rows;
    juce::StringArray favourites;
    std::set<juce::String> closedMakers;
    Category category = Category::all;
    bool wasScanning = false;

    juce::TextEditor search;
    juce::OwnedArray<juce::Button> categoryButtons;
    juce::ListBox list { {}, this };
    juce::TextButton addButton, scanButton { "Rescan" };
    juce::Label status;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginBrowser)
};
