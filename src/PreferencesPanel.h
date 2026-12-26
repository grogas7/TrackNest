#pragma once

#include "PluginScanner.h"
#include "Preferences.h"

/** The content of the preferences window. Every change applies at once.

    The audio device has a tab of its own in the main window, where its latency can be
    watched while playing.
*/
class PreferencesPanel final : public juce::Component,
                               private juce::ListBoxModel,
                               private juce::ChangeListener,
                               private juce::Timer
{
public:
    PreferencesPanel (Preferences&, PluginScanner&);
    ~PreferencesPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    int getNumRows() override                                   { return folders.getNumPaths(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool isSelected) override;
    juce::String getNameForRow (int row) override               { return folders[row].getFullPathName(); }
    void selectedRowsChanged (int) override                     { refreshButtons(); }
    void deleteKeyPressed (int) override                        { removeFolder(); }

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override                               { refreshButtons(); }
    void refresh();
    void refreshButtons();
    void addFolder();
    void removeFolder();
    void chooseProjectFolder();

    Preferences& preferences;
    PluginScanner& scanner;
    juce::FileSearchPath folders;

    juce::Label pluginTitle, pluginHint, scanStatus, projectTitle, projectFolderLabel, projectFolder, autosaveLabel,
                autosaveHint, displayTitle, scaleLabel, audioHint;
    juce::ListBox folderList { {}, this };
    juce::TextButton addButton { "Add folder..." }, removeButton { "Remove" }, defaultsButton { "Use the usual folders" },
                     scanButton { "Rescan" }, chooseButton { "Choose..." };
    juce::ComboBox autosave, scale;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreferencesPanel)
};
