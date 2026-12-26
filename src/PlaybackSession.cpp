#include "PlaybackSession.h"

#include "Log.h"
#include "PluginWindow.h"
#include "TestTone.h"

namespace te = tracktion;

namespace
{

class HostBehaviour final : public te::EngineBehaviour
{
public:
    // Needs the matching check at the start of DawApplication::initialise().
    bool canScanPluginsOutOfProcess() override      { return true; }
};

} // namespace

// Constructing the Engine also opens the audio devices. Inputs are opened too,
// because without one there is no input latency to report. Nothing is recorded or
// monitored: no input is assigned to a track.
PlaybackSession::PlaybackSession()
    : engine (JUCE_APPLICATION_NAME_STRING,
              std::make_unique<PluginWindowProvider>(),
              std::make_unique<HostBehaviour>())
{
    logMessage ("Engine created, reports itself as: " + te::Engine::getVersion());
    audioDevice.logStatus();

    leaveWindowsSynthClosed();

    // Tracktion leaves its first MIDI scan until 4 s after startup, and applying the
    // result rebuilds the playback graph, which stops the transport. Asking for the
    // scan now gets it done before anyone can press play.
    engine.getDeviceManager().rescanMidiDeviceList();

    edit = te::Edit::createSingleTrackEdit (engine);
    addTestTone();

    pluginScanner.start (PluginScanner::Scope::newOrChanged);
}

PlaybackSession::~PlaybackSession()
{
    edit->getTransport().stop (false, true);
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

juce::Result PlaybackSession::addPlugin (const juce::PluginDescription& description)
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

    // The track's own volume and level meter stay at the end.
    auto& chain = getTrack().pluginList;
    edit->getUndoManager().beginNewTransaction ("Add " + description.name);
    chain.insertPlugin (plugin, chain.getPluginsOfType<te::ExternalPlugin>().size(), nullptr);

    logMessage ("Loaded " + description.pluginFormatName + " " + description.name + " " + description.version + " in "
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
    const auto* track = te::getAudioTracks (*edit).getFirst();
    const auto plugins = track->pluginList.getPluginsOfType<te::ExternalPlugin>();

    for (auto* plugin : plugins)
        if (auto* instance = plugin->getAudioPluginInstance())
            logMessage ("Plugin latency: " + plugin->getName() + " reports "
                        + juce::String (instance->getLatencySamples()) + " samples"
                        + (plugin->isEnabled() ? "" : " (bypassed)"));

    const auto graphSamples = getPluginLatencySamples();
    logMessage ("Delay compensation: playback graph latency is " + juce::String (graphSamples) + " samples");

    if (const auto device = audioDevice.getLatency())
        logMessage ("Total latency, device and plugins: "
                    + juce::String (device->total() + graphSamples) + " samples ("
                    + juce::String (device->toMs (device->total() + graphSamples), 2) + " ms)");
}

void PlaybackSession::addTestTone()
{
    const auto toneFile = engine.getPropertyStorage().getAppPrefsFolder()
                                .getChildFile ("test-tone-440Hz.wav");

    if (const auto result = createTestToneIfMissing (toneFile); result.failed())
    {
        logMessage ("ERROR: " + result.getErrorMessage());
        return;
    }

    const te::AudioFile audioFile (engine, toneFile);

    if (! audioFile.isValid())
    {
        logMessage ("ERROR: Tracktion could not read " + toneFile.getFullPathName());
        return;
    }

    const te::TimeRange clipRange (te::TimePosition(),
                                   te::TimeDuration::fromSeconds (audioFile.getLength()));

    if (getTrack().insertWaveClip ("Test tone", toneFile, { clipRange, {} }, false) == nullptr)
    {
        logMessage ("ERROR: could not insert the test tone clip");
        return;
    }

    // Without a loop the transport would run on in silence after two seconds.
    auto& transport = edit->getTransport();
    transport.setLoopRange (clipRange);
    transport.looping = true;

    logMessage ("Edit ready: " + toneFile.getFullPathName() + ", "
                + juce::String (audioFile.getLength(), 3) + " s at "
                + juce::String (audioFile.getSampleRate()) + " Hz");
}
