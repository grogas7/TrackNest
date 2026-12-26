#include "PluginScanner.h"

#include "Log.h"

#include <algorithm>

namespace te = tracktion;

namespace
{

constexpr auto kFormatName = "VST3";

juce::AudioPluginFormat* findFormat (juce::AudioPluginFormatManager& manager)
{
    for (int i = 0; i < manager.getNumFormats(); ++i)
        if (auto* format = manager.getFormat (i); format->getName() == kFormatName)
            return format;

    return nullptr;
}

} // namespace

PluginScanner::PluginScanner (te::Engine& e, Preferences& p)
    : Thread ("Plugin scanner"),
      engine (e),
      preferences (p)
{
}

PluginScanner::~PluginScanner()
{
    cancel();
    stopThread (10000);
}

void PluginScanner::start (Scope newScope)
{
    if (isScanning())
        return;

    scope = newScope;
    folders = getFolders();
    startThread (Priority::background);
}

void PluginScanner::cancel()
{
    if (! isScanning())
        return;

    signalThreadShouldExit();
    engine.getPluginManager().abortCurrentPluginScan();
}

juce::FileSearchPath PluginScanner::getFolders() const
{
    if (const auto chosen = preferences.getPluginFolders())
        return *chosen;

    if (auto* format = findFormat (engine.getPluginManager().pluginFormatManager))
        return format->getDefaultLocationsToSearch();

    return {};
}

juce::String PluginScanner::getCurrentPlugin() const
{
    const juce::ScopedLock lock (currentPluginLock);
    return currentPlugin;
}

void PluginScanner::setCurrentPlugin (const juce::String& name)
{
    {
        const juce::ScopedLock lock (currentPluginLock);
        currentPlugin = name;
    }

    sendChangeMessage();
}

juce::Array<juce::PluginDescription> PluginScanner::getPlugins (bool instruments) const
{
    juce::Array<juce::PluginDescription> plugins;

    for (const auto& type : engine.getPluginManager().knownPluginList.getTypes())
        if (type.pluginFormatName == kFormatName && type.isInstrument == instruments)
            plugins.add (type);

    std::sort (plugins.begin(), plugins.end(),
               [] (const auto& a, const auto& b) { return a.name.compareNatural (b.name) < 0; });

    return plugins;
}

int PluginScanner::getNumFailed() const
{
    return engine.getPluginManager().knownPluginList.getBlacklistedFiles().size();
}

//==============================================================================
void PluginScanner::run()
{
    auto& manager = engine.getPluginManager();
    auto& list = manager.knownPluginList;
    auto* format = findFormat (manager.pluginFormatManager);

    if (format == nullptr)
    {
        logMessage ("ERROR: this build cannot host VST3 plugins");
        return;
    }

    if (scope == Scope::everything)
        list.clearBlacklistedFiles();

    for (const auto& type : list.getTypes())
        if (type.pluginFormatName == kFormatName
            && ! (format->doesPluginStillExist (type) && folders.isFileInPath (juce::File (type.fileOrIdentifier), true)))
            list.removeType (type);

    logMessage ("Scanning for VST3 plugins in: " + folders.toString());

    juce::PluginDirectoryScanner scanner (list, *format, folders, true, {});
    auto file = scanner.getNextPluginFileThatWillBeScanned();
    juce::String name;

    while (file.isNotEmpty() && ! threadShouldExit())
    {
        setCurrentPlugin (juce::File::createFileWithoutCheckingPath (file).getFileNameWithoutExtension());

        const auto moreToScan = scanner.scanNextFile (scope == Scope::newOrChanged, name);

        // Tracktion marks a plugin as faulty if its scan is cut short, but here it was
        // the user who cut it short.
        if (threadShouldExit())
            list.removeFromBlacklist (file);

        if (! moreToScan)
            break;

        file = scanner.getNextPluginFileThatWillBeScanned();
    }

    list.scanFinished();
    logResults (*format);
    setCurrentPlugin ({});
}

void PluginScanner::logResults (juce::AudioPluginFormat& format) const
{
    const auto& list = engine.getPluginManager().knownPluginList;

    logMessage (threadShouldExit() ? "Plugin scan cancelled" : "Plugin scan finished");

    for (const auto& type : list.getTypes())
        if (type.pluginFormatName == format.getName())
            logMessage ("  Found " + type.pluginFormatName + ": " + type.name + " " + type.version
                        + " by " + type.manufacturerName + (type.isInstrument ? " (instrument)" : " (effect)")
                        + ", " + juce::String (type.numInputChannels) + " in / "
                        + juce::String (type.numOutputChannels) + " out");

    for (const auto& failed : list.getBlacklistedFiles())
        logMessage ("  FAILED to scan: " + failed);
}
