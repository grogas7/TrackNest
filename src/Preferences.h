#pragma once

#include "Theme.h"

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

    /** 1.0 is the normal size. */
    double getInterfaceScale();
    void setInterfaceScale (double);

    //==============================================================================
    /** Use ThemeManager to change this, so that it takes effect. */
    Appearance getAppearance();
    void setAppearance (const Appearance&);

    /** Plugins marked with a star in the browser, by their identifiers. */
    juce::StringArray getFavouritePlugins();
    void setFavouritePlugin (const juce::String& identifier, bool);

private:
    juce::PropertiesFile& getFile()             { return *properties.getUserSettings(); }
    void set (juce::StringRef name, const juce::var& value);

    juce::ApplicationProperties properties;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Preferences)
};
