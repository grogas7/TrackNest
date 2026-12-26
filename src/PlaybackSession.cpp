#include "PlaybackSession.h"

#include "AudioInputs.h"
#include "HostBehaviour.h"
#include "Log.h"
#include "PluginChain.h"
#include "PluginWindow.h"
#include "TestTone.h"

namespace te = tracktion;

// Constructing the Engine also opens the audio devices. Inputs are opened too,
// ready to record from, and because without one there is no input latency to report.
PlaybackSession::PlaybackSession()
    : engine (JUCE_APPLICATION_NAME_STRING,
              std::make_unique<PluginWindowProvider>(),
              std::make_unique<HostBehaviour>())
{
    logMessage ("Engine created, reports itself as: " + te::Engine::getVersion());
    audioDevice.logStatus();

    leaveWindowsSynthClosed();

    // Tracktion looks for MIDI devices every 4 s, and applying a change rebuilds the
    // playback graph, which stops the transport. So switch that off, scan once now,
    // before anyone can press play, and leave later changes to MidiDeviceWatcher.
    engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (0);
    engine.getDeviceManager().rescanMidiDeviceList();

    edit = te::Edit::createSingleTrackEdit (engine);
    edit->ensureNumberOfAudioTracks (2);

    // Tracktion refuses to loop over nothing, so start with a region to adjust.
    edit->getTransport().setLoopRange ({ te::TimePosition(), te::TimeDuration::fromSeconds (4.0) });

    // Builds the playback graph now rather than on the first play. Plugins are then
    // prepared as they are added, instead of holding up the start of playback.
    edit->getTransport().ensureContextAllocated();

    recorder = std::make_unique<Recorder> (*edit);
    midiDeviceWatcher = std::make_unique<MidiDeviceWatcher> (*edit);

    // Tracktion lists the inputs again whenever the device changes.
    audioInputs::applySettings (engine);
    engine.getDeviceManager().addChangeListener (this);

    // The starting tracks are not something to undo. Tracktion would put them in order
    // later, which is, so have that done first.
    te::TrackList::sortTracksByType (edit->state, nullptr);
    edit->getUndoManager().clearUndoHistory();

    pluginScanner.start (PluginScanner::Scope::newOrChanged);
}

PlaybackSession::~PlaybackSession()
{
    engine.getDeviceManager().removeChangeListener (this);
    edit->getTransport().stop (false, true);
    midiDeviceWatcher.reset();
    recorder.reset();
    edit.reset();
    logMessage ("Edit destroyed, closing audio device and engine");
}

// Tracktion opens every MIDI output it finds. The synth built into Windows plays
// through the default audio device, and while it is open Windows refuses us that
// device in exclusive mode. Must run before the first MIDI scan.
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

void PlaybackSession::changeListenerCallback (juce::ChangeBroadcaster*)
{
    audioInputs::applySettings (engine);
}

void PlaybackSession::togglePlayback()
{
    auto& transport = edit->getTransport();

    if (transport.isPlaying())
    {
        const auto position = transport.getPosition().inSeconds();
        transport.stop (false, false);
        logMessage ("Stopped at " + juce::String (position, 3) + " s");
        return;
    }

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
        return recorder->start();

    recorder->stop();
    return juce::Result::ok();
}

void PlaybackSession::insertPlugin (te::AudioTrack& track, te::Plugin::Ptr plugin, bool isInstrument)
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

juce::Result PlaybackSession::addPlugin (te::AudioTrack& track, const juce::PluginDescription& description)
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
    for (auto* track : te::getAudioTracks (*edit))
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
