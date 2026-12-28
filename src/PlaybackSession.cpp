#include "PlaybackSession.h"

#include "AppStorage.h"
#include "AudioInputs.h"
#include "Automation.h"
#include "HostBehaviour.h"
#include "Log.h"
#include "PluginChain.h"
#include "PluginWindow.h"
#include "ProjectFile.h"
#include "Routing.h"
#include "TestTone.h"
#include "UnusedRecordings.h"

#include <algorithm>

namespace te = tracktion;

PlaybackSession::PlaybackSession (Preferences& preferences, const juce::File& dataFolder)
    : engine (std::make_unique<AppStorage> (dataFolder),
              std::make_unique<PluginWindowProvider>(),
              std::make_unique<HostBehaviour>()),
      pluginScanner (engine, preferences)
{
    logMessage ("Engine created, reports itself as: " + te::Engine::getVersion());

    // Inputs are opened too, ready to record from, and because without one there is no input
    // latency to report.
    audioDevice.openAtStart (preferences);
    audioDevice.logStatus();

    leaveWindowsSynthClosed();

    // Tracktion looks for MIDI devices every 4 s, and applying a change rebuilds the
    // playback graph, which stops the transport. So switch that off, scan once now,
    // before anyone can press play, and leave later changes to MidiDeviceWatcher.
    engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (0);
    engine.getDeviceManager().rescanMidiDeviceList();

    openEdit (projectFile::createNew (engine));

    // Tracktion lists the inputs again whenever the device changes.
    audioInputs::applySettings (engine);
    engine.getDeviceManager().addChangeListener (this);

    pluginScanner.addChangeListener (this);
    pluginScanner.start (PluginScanner::Scope::newOrChanged);
}

PlaybackSession::~PlaybackSession()
{
    pluginScanner.removeChangeListener (this);
    engine.getDeviceManager().removeChangeListener (this);
    closeEdit();
    logMessage ("Edit destroyed, closing audio device and engine");
}

//==============================================================================
void PlaybackSession::openEdit (std::unique_ptr<te::Edit> newEdit)
{
    edit = std::move (newEdit);

    // The playback graph depends on it.
    routing::updateSolo (*edit);

    // Builds the playback graph now rather than on the first play. Plugins are then
    // prepared as they are added, instead of holding up the start of playback.
    edit->getTransport().ensureContextAllocated();

    commands = std::make_unique<EditCommands> (*edit, clipboard);
    recorder = std::make_unique<Recorder> (*edit);
    midiDeviceWatcher = std::make_unique<MidiDeviceWatcher> (*edit);

    // What it took to get here is not something to undo. Tracktion would put the tracks in
    // order later, which is, so have that done first.
    te::TrackList::sortTracksByType (edit->state, nullptr);
    edit->getUndoManager().clearUndoHistory();
    changes = std::make_unique<ChangeTracker> (*edit, ChangeTracker::PluginUse
    {
        [this] { return getPluginWindows().isUserChangingPlugins(); },
        [this] { return getPluginWindows().takeSilentChange(); }
    });
    commands->onParameterChange = [this] { changes->touch(); };

    getPluginWindows().onMoveBegin = [this] (auto& parameter) { edit->getUndoManager().beginNewTransaction ("Change " + parameter.getParameterName()); };
    getPluginWindows().onMoveEnd = [this] (auto& parameter, float before) { commands->endParameterChange (parameter, before); };

    // The first beat of a bar sounds different.
    edit->clickTrackEmphasiseBars = true;
}

void PlaybackSession::closeEdit()
{
    edit->getTransport().stop (false, true);
    getPluginWindows().onMoveBegin = nullptr;
    getPluginWindows().onMoveEnd = nullptr;
    midiDeviceWatcher.reset();
    recorder.reset();
    commands.reset();
    changes.reset();
    edit.reset();
}

bool PlaybackSession::replaceEdit (const EditCreator& create, const juce::File& newProjectFile)
{
    const juce::ScopeGuard restoreCursor { [] { juce::MouseCursor::hideWaitCursor(); } };
    juce::MouseCursor::showWaitCursor();

    if (onEditClosing != nullptr)
        onEditClosing();

    // The old one goes first, as many plugins cost a lot of memory twice over, and some
    // allow only one copy of themselves.
    closeEdit();
    isRecovered = false;

    auto newEdit = create();
    const auto isOk = newEdit != nullptr;
    setProjectFile (isOk ? newProjectFile : juce::File());
    openEdit (isOk ? std::move (newEdit) : projectFile::createNew (engine));

    if (onEditOpened != nullptr)
        onEditOpened();

    return isOk;
}

void PlaybackSession::setProjectFile (const juce::File& file)
{
    currentFile = file;
    HostBehaviour::setRecordingsFolder (engine, file != juce::File() ? projectFile::getRecordingsFolder (file) : juce::File());
}

void PlaybackSession::newProject()
{
    replaceEdit ([this] { return projectFile::createNew (engine); }, {});
    logMessage ("New project");
}

juce::Result PlaybackSession::openProject (const juce::File& file)      { return open (file, false); }
juce::Result PlaybackSession::recoverProject (const juce::File& backup) { return open (backup, true); }

juce::Result PlaybackSession::open (const juce::File& file, bool isBackup)
{
    const auto startTime = juce::Time::getMillisecondCounter();
    projectFile::Contents contents;

    // Read before the open project is closed, so that a bad file leaves everything as it was.
    if (const auto result = projectFile::read (file, contents); result.failed())
        return result;

    if (! replaceEdit ([&] { return projectFile::createEdit (engine, contents); }, isBackup ? contents.original : file))
    {
        logMessage ("ERROR: Tracktion could not open " + file.getFullPathName());
        return juce::Result::fail ("Could not open " + file.getFullPathName() + "\n\nThe project may be damaged.");
    }

    isRecovered = isBackup;
    logMessage ((isBackup ? "Recovered " : "Opened ") + file.getFullPathName() + " in "
                + juce::String (juce::Time::getMillisecondCounter() - startTime) + " ms, "
                + juce::String (commands->getTracks().size()) + " tracks, " + describePlugins());
    return juce::Result::ok();
}

/** For the log, so that it shows what went into a project's file and what came out again. */
juce::String PlaybackSession::describePlugins() const
{
    juce::StringArray names;

    for (auto* plugin : te::getAllPlugins (*edit, true))
        if (pluginChain::isUserPlugin (*plugin))
            names.add (plugin->getName() + (plugin->isMissing() ? " (missing)" : ""));

    return "plugins: " + (names.isEmpty() ? juce::String ("none") : names.joinIntoString (", "));
}

juce::Result PlaybackSession::saveProject (const juce::File& file)
{
    const auto startTime = juce::Time::getMillisecondCounter();
    const juce::ScopeGuard restoreCursor { [] { juce::MouseCursor::hideWaitCursor(); } };
    juce::MouseCursor::showWaitCursor();

    if (onSaving != nullptr)
        onSaving();

    if (const auto result = projectFile::write (*edit, file, currentFile); result.failed())
        return result;

    setProjectFile (file);
    changes->reset();
    isRecovered = false;
    logMessage ("Saved " + file.getFullPathName() + " in " + juce::String (juce::Time::getMillisecondCounter() - startTime) + " ms, "
                + describePlugins());
    return juce::Result::ok();
}

juce::Result PlaybackSession::writeBackup (const juce::File& file)
{
    if (onSaving != nullptr)
        onSaving();

    return projectFile::writeBackup (*edit, file, currentFile);
}

juce::String PlaybackSession::getProjectName() const
{
    return currentFile != juce::File() ? currentFile.getFileNameWithoutExtension() : juce::String ("New project");
}

bool PlaybackSession::isModified() const
{
    return isRecovered || changes->hasChanges();
}

//==============================================================================
juce::Array<te::ExternalPlugin*> PlaybackSession::getMissingPlugins() const
{
    juce::Array<te::ExternalPlugin*> missing;

    for (auto* plugin : te::getAllPlugins (*edit, true))
        if (auto* external = dynamic_cast<te::ExternalPlugin*> (plugin))
            if (external->isMissing())
                missing.add (external);

    return missing;
}

void PlaybackSession::loadFoundPlugins()
{
    const auto known = engine.getPluginManager().knownPluginList.getTypes();

    for (const te::Plugin::Ptr plugin : getMissingPlugins())
    {
        auto& external = dynamic_cast<te::ExternalPlugin&> (*plugin);

        // Trying again stops playback, so only do it if there is something to load.
        if (std::none_of (known.begin(), known.end(), [&external] (const auto& type) { return type.name == external.desc.name; }))
            continue;

        external.forceFullReinitialise();
        logMessage ((external.isMissing() ? "ERROR: still could not load " : "Loaded after all: ") + external.getName());
    }
}

void PlaybackSession::setShortcuts (juce::KeyListener* shortcuts)
{
    getPluginWindows().shortcuts = shortcuts;
}

PluginWindowProvider& PlaybackSession::getPluginWindows()
{
    // The one this class gave to the engine.
    return dynamic_cast<PluginWindowProvider&> (engine.getUIBehaviour());
}

// Tracktion opens every MIDI output it finds. The synth built into Windows plays
// through the default audio device, and while it is open Windows refuses us that
// device in exclusive mode. So it does to ASIO drivers that use it without its maker's
// help, such as ASIO4ALL. Must run before the first MIDI scan.
//
// This overrides the saved setting every time, because Tracktion saves one itself on
// shutdown. Once users can choose MIDI outputs, their choice has to win instead.
void PlaybackSession::leaveWindowsSynthClosed()
{
   #if JUCE_WINDOWS
    juce::XmlElement properties ("SETTINGS");
    properties.setAttribute ("enabled", false);
    engine.getPropertyStorage().setXmlPropertyItem (te::SettingID::midiout,
                                                    "Microsoft GS Wavetable Synth", properties);
   #endif
}

void PlaybackSession::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source != &pluginScanner)
        audioInputs::applySettings (engine);
    else if (pluginScanner.getCurrentPlugin().isEmpty())
        loadFoundPlugins();
}

void PlaybackSession::togglePlayback()
{
    auto& transport = edit->getTransport();

    if (transport.isPlaying())
    {
        const auto position = transport.getPosition().inSeconds();
        transport.stop (false, false);
        logMessage ("Stopped at " + juce::String (position, 3) + " s");
        audioDevice.logLoad();
        return;
    }

    audioDevice.resetLoad();
    transport.play (false);

    if (! transport.isPlaying())
    {
        logMessage ("ERROR: the transport did not start");
        return;
    }

    logMessage ("Playing from " + juce::String (transport.getPosition().inSeconds(), 3) + " s");
    audioDevice.logStatus();
    logPluginLatency();
}

juce::Result PlaybackSession::toggleRecording()
{
    if (! recorder->isRecording())
    {
        // Recording from stop starts playback as well.
        if (! edit->getTransport().isPlaying())
            audioDevice.resetLoad();

        return recorder->start();
    }

    recorder->stop();
    return juce::Result::ok();
}

juce::Array<juce::File> PlaybackSession::findUnusedRecordings (const juce::Array<juce::File>& otherProjects, const juce::File& projectFolder) const
{
    unusedRecordings::Places places;
    places.recordingFolders.add (HostBehaviour::getUnsavedRecordingsFolder (edit->engine));
    places.projects = otherProjects;
    places.projectFolders.add (projectFolder);

    // With the backups of unsaved changes.
    places.projectFolders.add (edit->engine.getPropertyStorage().getAppPrefsFolder());

    if (currentFile != juce::File())
    {
        places.recordingFolders.add (projectFile::getRecordingsFolder (currentFile));
        places.projects.addIfNotAlreadyThere (currentFile);

        for (const auto& neighbour : currentFile.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*" + juce::String (projectFile::kExtension)))
            places.projects.addIfNotAlreadyThere (neighbour);
    }

    places.madeBefore = sessionStart;
    return unusedRecordings::find (*edit, places);
}

void PlaybackSession::insertPlugin (te::Track& track, te::Plugin::Ptr plugin, bool isInstrument)
{
    edit->getUndoManager().beginNewTransaction ("Add " + plugin->getName());
    track.pluginList.insertPlugin (plugin, pluginChain::getInsertIndex (track, isInstrument), nullptr);
    edit->getUndoManager().beginNewTransaction();
}

void PlaybackSession::addBuiltInSynth (te::AudioTrack& track)
{
    insertPlugin (track, edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {}), true);
    logMessage ("Added the built-in synth to " + track.getName());
}

juce::Result PlaybackSession::addPlugin (te::Track& track, const juce::PluginDescription& description)
{
    const auto startTime = juce::Time::getMillisecondCounter();
    te::Plugin::Ptr plugin;

    // This only catches C++ exceptions. A plugin that crashes outright still takes the
    // app with it, because it runs in our process.
    try
    {
        plugin = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, description);

        if (plugin != nullptr)
            plugin->initialiseFully();
    }
    catch (const std::exception& e)
    {
        return juce::Result::fail (description.name + " failed: " + e.what());
    }
    catch (...)
    {
        return juce::Result::fail (description.name + " failed to load");
    }

    auto* external = dynamic_cast<te::ExternalPlugin*> (plugin.get());

    if (external == nullptr || external->getAudioPluginInstance() == nullptr)
    {
        const auto reason = external != nullptr ? external->getLoadError() : juce::String();
        logMessage ("ERROR: could not load " + description.name + ": " + reason);
        return juce::Result::fail ("Could not load " + description.name + ". " + reason);
    }

    insertPlugin (track, plugin, description.isInstrument);

    logMessage ("Loaded " + description.pluginFormatName + " " + description.name + " " + description.version
                + " on " + track.getName() + " in "
                + juce::String (juce::Time::getMillisecondCounter() - startTime) + " ms, "
                + juce::String (external->getNumAutomatableParameters() - 2) + " automatable parameters");
    return juce::Result::ok();
}

int PlaybackSession::getPluginLatencySamples() const
{
    // The playback graph knows the figure it is actually compensating for.
    if (auto* context = edit->getCurrentPlaybackContext())
        return context->getLatencySamples();

    return 0;
}

void PlaybackSession::logPluginLatency() const
{
    for (auto* track : automation::getChannels (*edit))
        for (auto* plugin : track->pluginList.getPluginsOfType<te::ExternalPlugin>())
            if (auto* instance = plugin->getAudioPluginInstance())
                logMessage ("Plugin latency: " + plugin->getName() + " on " + track->getName() + " reports "
                            + juce::String (instance->getLatencySamples()) + " samples"
                            + (plugin->isEnabled() ? "" : " (bypassed)"));

    const auto graphSamples = getPluginLatencySamples();
    logMessage ("Delay compensation: playback graph latency is " + juce::String (graphSamples) + " samples");

    if (const auto device = audioDevice.getLatency())
        logMessage ("Total latency, device and plugins: "
                    + juce::String (device->total() + graphSamples) + " samples ("
                    + juce::String (device->toMs (device->total() + graphSamples), 2) + " ms)");
}

juce::Result PlaybackSession::getTestTone (juce::File& result) const
{
    result = engine.getPropertyStorage().getAppPrefsFolder().getChildFile ("test-tone-440Hz.wav");
    return createTestToneIfMissing (result);
}
