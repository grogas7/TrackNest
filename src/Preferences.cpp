#include "Preferences.h"

namespace
{

constexpr auto kRecentProjects = "recentProjects";
constexpr auto kPluginFolders = "pluginFolders";
constexpr auto kProjectFolder = "projectFolder";
constexpr auto kAutosaveMinutes = "autosaveMinutes";
constexpr auto kInterfaceScale = "interfaceScale";
constexpr auto kFavouritePlugins = "favouritePlugins";
constexpr auto kColourPreset = "colourPreset";
constexpr auto kColourChanges = "colourChanges";

struct Switch
{
    const char* name;
    bool Appearance::* value;
};

constexpr Switch kSwitches[] = { { "showWaveforms", &Appearance::showWaveforms },
                                 { "showClipNames", &Appearance::showClipNames },
                                 { "linkClipsToTracks", &Appearance::linkClipsToTracks },
                                 { "colourNewTracks", &Appearance::colourNewTracks },
                                 { "animatePanels", &Appearance::animatePanels },
                                 { "simplifiedInterface", &Appearance::isSimplified },
                                 { "rulerShowsBars", &Appearance::rulerShowsBars },
                                 { "browserOnLeft", &Appearance::browserOnLeft },
                                 { "groupPluginsByMaker", &Appearance::groupPluginsByMaker } };

constexpr int kMaxRecentProjects = 10;
constexpr int kDefaultAutosaveMinutes = 5;

} // namespace

Preferences::Preferences (const juce::File& folder)
{
    juce::PropertiesFile::Options options;
    options.applicationName = "Preferences";
    options.filenameSuffix = ".xml";
    options.osxLibrarySubFolder = "Application Support";

    // A full path is used as it is, on every platform.
    options.folderName = folder.getFullPathName();

    // Written at once, so that a crash loses nothing. The file is small and rarely changes.
    options.millisecondsBeforeSaving = 0;
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    properties.setStorageParameters (options);
}

void Preferences::set (juce::StringRef name, const juce::var& value)
{
    getFile().setValue (name, value);
    sendChangeMessage();
}

//==============================================================================
juce::Array<juce::File> Preferences::getRecentProjects()
{
    juce::Array<juce::File> files;

    for (const auto& path : juce::StringArray::fromLines (getFile().getValue (kRecentProjects)))
        if (juce::File::isAbsolutePath (path))
            files.add (juce::File (path));

    return files;
}

void Preferences::addRecentProject (const juce::File& file)
{
    auto files = getRecentProjects();
    files.removeAllInstancesOf (file);
    files.insert (0, file);
    juce::StringArray paths;

    for (int i = 0; i < juce::jmin (files.size(), kMaxRecentProjects); ++i)
        paths.add (files[i].getFullPathName());

    set (kRecentProjects, paths.joinIntoString ("\n"));
}

void Preferences::removeRecentProject (const juce::File& file)
{
    juce::StringArray paths;

    for (const auto& other : getRecentProjects())
        if (other != file)
            paths.add (other.getFullPathName());

    set (kRecentProjects, paths.joinIntoString ("\n"));
}

void Preferences::clearRecentProjects()
{
    set (kRecentProjects, {});
}

//==============================================================================
std::unique_ptr<juce::FileSearchPath> Preferences::getPluginFolders()
{
    // An empty list is a choice too, so it is not the same as having made none.
    if (! getFile().containsKey (kPluginFolders))
        return {};

    return std::make_unique<juce::FileSearchPath> (getFile().getValue (kPluginFolders));
}

void Preferences::setPluginFolders (const juce::FileSearchPath& folders)
{
    set (kPluginFolders, folders.toString());
}

void Preferences::usePluginFolderDefaults()
{
    getFile().removeValue (kPluginFolders);
    sendChangeMessage();
}

//==============================================================================
juce::File Preferences::getProjectFolder()
{
    if (const auto path = getFile().getValue (kProjectFolder); juce::File::isAbsolutePath (path))
        return juce::File (path);

    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (JUCE_APPLICATION_NAME_STRING " Projects");
}

void Preferences::setProjectFolder (const juce::File& folder)
{
    set (kProjectFolder, folder.getFullPathName());
}

int Preferences::getAutosaveMinutes()
{
    return juce::jlimit (0, 60, getFile().getIntValue (kAutosaveMinutes, kDefaultAutosaveMinutes));
}

void Preferences::setAutosaveMinutes (int minutes)
{
    set (kAutosaveMinutes, minutes);
}

double Preferences::getInterfaceScale()
{
    return juce::jlimit (0.75, 2.0, getFile().getDoubleValue (kInterfaceScale, 1.0));
}

void Preferences::setInterfaceScale (double scale)
{
    set (kInterfaceScale, scale);
}

//==============================================================================
Appearance Preferences::getAppearance()
{
    Appearance appearance;
    appearance.preset = getFile().getValue (kColourPreset, appearance.preset);

    for (const auto& line : juce::StringArray::fromLines (getFile().getValue (kColourChanges)))
    {
        // Such as "Charcoal/accent=ffe39a4b".
        const auto preset = line.upToFirstOccurrenceOf ("/", false, false);
        const auto id = line.fromFirstOccurrenceOf ("/", false, false).upToFirstOccurrenceOf ("=", false, false);
        const auto value = line.fromFirstOccurrenceOf ("=", false, false).trim();

        // Anything else came from a mistake in the file, or from a later version of the app.
        for (const auto& colour : theme::getEditableColours())
            if (colour.id == id && value.length() == 8 && value.containsOnly ("0123456789abcdefABCDEF"))
                appearance.changes[preset][id] = juce::Colour::fromString (value).withAlpha (1.0f);
    }

    for (const auto& item : kSwitches)
        appearance.*item.value = getFile().getBoolValue (item.name, appearance.*item.value);

    return appearance;
}

void Preferences::setAppearance (const Appearance& appearance)
{
    juce::StringArray changes;

    for (const auto& [preset, colours] : appearance.changes)
        for (const auto& [id, colour] : colours)
            changes.add (preset + "/" + id + "=" + colour.toString());

    set (kColourPreset, appearance.preset);
    set (kColourChanges, changes.joinIntoString ("\n"));

    for (const auto& item : kSwitches)
        set (item.name, appearance.*item.value);
}

juce::StringArray Preferences::getFavouritePlugins()
{
    auto identifiers = juce::StringArray::fromLines (getFile().getValue (kFavouritePlugins));
    identifiers.removeEmptyStrings();
    return identifiers;
}

void Preferences::setFavouritePlugin (const juce::String& identifier, bool isFavourite)
{
    auto identifiers = getFavouritePlugins();

    if (isFavourite)
        identifiers.addIfNotAlreadyThere (identifier);
    else
        identifiers.removeString (identifier);

    set (kFavouritePlugins, identifiers.joinIntoString ("\n"));
}
