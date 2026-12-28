#pragma once

#include "PlaybackSession.h"
#include "SettingsPage.h"
#include "ThemeManager.h"
#include "UpdateChecker.h"

/** How the app looks. Everything applies at once. */
class AppearancePage final : public SettingsPage,
                             private juce::ChangeListener
{
public:
    AppearancePage (ThemeManager&, Preferences&);
    ~AppearancePage() override;

private:
    class Swatches;

    void changeListenerCallback (juce::ChangeBroadcaster*) override     { refresh(); }
    void refresh();
    void change (const std::function<void (Appearance&)>&);
    void setScale (double);

    ThemeManager& themes;
    Preferences& preferences;
    juce::ComboBox* presets = nullptr;
    juce::TextButton* resetButton = nullptr;
    juce::Component::SafePointer<juce::DialogWindow> editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppearancePage)
};

/** The same controls as in the main window's Audio device tab. */
class AudioPage final : public SettingsPage
{
public:
    explicit AudioPage (AudioDeviceSettings&);
};

/** Where plugins are looked for. */
class PluginsPage final : public SettingsPage
{
public:
    PluginsPage (Preferences&, PluginScanner&);

private:
    class Folders;
};

struct Shortcut
{
    juce::String category, name, keys;
};

class ShortcutsPage final : public SettingsPage
{
public:
    explicit ShortcutsPage (const std::vector<Shortcut>&);
};

class FilesPage final : public SettingsPage
{
public:
    FilesPage (Preferences&, PlaybackSession&);

private:
    /** A folder with a button to change it or to look inside. */
    class FolderRow;

    void cleanUpRecordings();

    Preferences& preferences;
    PlaybackSession& session;
};

class GeneralPage final : public SettingsPage
{
public:
    GeneralPage (Preferences&, UpdateChecker&);

private:
    /** Looks for a newer version, and says how that went. */
    class UpdateStatus;
};
