#pragma once

#include "Theme.h"
#include "Workspace.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

/** What the user has chosen for the app as a whole, and the projects opened lately.

    Kept in Preferences.xml. Tracktion writes the audio device, MIDI and plugin list to a
    Settings.xml of its own in the same folder; two objects writing to one file would undo
    each other's changes.

    Each change is written to disk at once, and sends a change message.
*/
class Preferences final : public juce::ChangeBroadcaster
{
public:
    explicit Preferences (const juce::File& folder);

    //==============================================================================
    /** Latest first. Some may have been moved or deleted since. */
    juce::Array<juce::File> getRecentProjects();
    void addRecentProject (const juce::File&);
    void removeRecentProject (const juce::File&);
    void clearRecentProjects();

    /** Whether the app starts with the project that was open last, or with a new one. */
    bool getStartsWithLastProject();
    void setStartsWithLastProject (bool);

    /** Set for as long as opening one takes. If it is still there when the app starts, the app
        ended in the middle, and would again.
    */
    juce::File getProjectBeingOpened();
    void setProjectBeingOpened (const juce::File&);

    /** The same for a driver for ASIO, by its name. */
    juce::String getAudioDriverBeingOpened();
    void setAudioDriverBeingOpened (const juce::String&);

    //==============================================================================
    /** Where to look for VST3 plugins, or null for the usual places. */
    std::unique_ptr<juce::FileSearchPath> getPluginFolders();
    void setPluginFolders (const juce::FileSearchPath&);
    void usePluginFolderDefaults();

    //==============================================================================
    /** Where the file dialogs start. It may not exist yet. */
    juce::File getProjectFolder();
    void setProjectFolder (const juce::File&);

    /** 0 switches autosaving off. */
    int getAutosaveMinutes();
    void setAutosaveMinutes (int);

    /** Whether dragging in the timeline stops at the lines of the grid. */
    bool isSnapping();
    void setSnapping (bool);

    /** 1.0 is the normal size. */
    double getInterfaceScale();
    void setInterfaceScale (double);

    //==============================================================================
    /** Whether to find out about newer versions when the app starts. UpdateChecker does it. */
    bool getChecksForUpdates();
    void setChecksForUpdates (bool);

    /** The latest version there was at the last check that got an answer. */
    struct LatestRelease
    {
        juce::Time checked;
        juce::String version, page;
    };

    LatestRelease getLatestRelease();
    void setLatestRelease (const LatestRelease&);

    /** The version that the user does not want to be told about again. */
    juce::String getDismissedUpdate();
    void setDismissedUpdate (const juce::String& version);

    //==============================================================================
    /** Use ThemeManager to change this, so that it takes effect. */
    Appearance getAppearance();
    void setAppearance (const Appearance&);

    Workspace getWorkspace();
    void setWorkspace (const Workspace&);

    /** Plugins marked with a star in the browser, by their identifiers. */
    juce::StringArray getFavouritePlugins();
    void setFavouritePlugin (const juce::String& identifier, bool);

private:
    juce::PropertiesFile& getFile()             { return *properties.getUserSettings(); }
    void set (juce::StringRef name, const juce::var& value);

    juce::ApplicationProperties properties;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Preferences)
};
