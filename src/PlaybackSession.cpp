#include "PlaybackSession.h"

#include "TestTone.h"

namespace te = tracktion;

namespace
{

void log (const juce::String& message)
{
    juce::Logger::writeToLog ("[DAW] " + message);
}

juce::String describeLatency (int samples, double sampleRate)
{
    return juce::String (samples) + " samples ("
         + juce::String (samples * 1000.0 / sampleRate, 2) + " ms)";
}

} // namespace

// Constructing the Engine also opens the system default devices. Inputs are
// opened too, because without one there is no input latency to report. Nothing
// is recorded or monitored: no input is assigned to a track.
PlaybackSession::PlaybackSession()
    : engine (JUCE_APPLICATION_NAME_STRING)
{
    log ("Engine created, reports itself as: " + te::Engine::getVersion());
    logDevice();

    // Tracktion leaves its first MIDI scan until 4 s after startup, and applying the
    // result rebuilds the playback graph, which stops the transport. Asking for the
    // scan now gets it done before anyone can press play.
    engine.getDeviceManager().rescanMidiDeviceList();

    createEdit();
}

PlaybackSession::~PlaybackSession()
{
    if (edit != nullptr)
        edit->getTransport().stop (false, true);

    edit.reset();
    log ("Edit destroyed, closing audio device and engine");
}

void PlaybackSession::togglePlayback()
{
    if (edit == nullptr)
    {
        log ("ERROR: nothing to play, the Edit was not created");
        return;
    }

    auto& transport = edit->getTransport();

    if (transport.isPlaying())
    {
        const auto position = transport.getPosition().inSeconds();
        transport.stop (false, false);
        log ("Stopped at " + juce::String (position, 3) + " s");
        return;
    }

    transport.play (false);

    if (! transport.isPlaying())
    {
        log ("ERROR: the transport did not start");
        return;
    }

    log ("Playing from " + juce::String (transport.getPosition().inSeconds(), 3) + " s");
    logLatency();
}

void PlaybackSession::createEdit()
{
    const auto toneFile = engine.getPropertyStorage().getAppPrefsFolder()
                                .getChildFile ("test-tone-440Hz.wav");

    if (const auto result = createTestToneIfMissing (toneFile); result.failed())
    {
        log ("ERROR: " + result.getErrorMessage());
        return;
    }

    const te::AudioFile audioFile (engine, toneFile);

    if (! audioFile.isValid())
    {
        log ("ERROR: Tracktion could not read " + toneFile.getFullPathName());
        return;
    }

    auto newEdit = te::Edit::createSingleTrackEdit (engine);
    auto* track = te::getAudioTracks (*newEdit).getFirst();

    if (track == nullptr)
    {
        log ("ERROR: the new Edit has no audio track");
        return;
    }

    const te::TimeRange clipRange (te::TimePosition(),
                                   te::TimeDuration::fromSeconds (audioFile.getLength()));

    if (track->insertWaveClip ("Test tone", toneFile, { clipRange, {} }, false) == nullptr)
    {
        log ("ERROR: could not insert the test tone clip");
        return;
    }

    // Without a loop the transport would run on in silence after two seconds.
    auto& transport = newEdit->getTransport();
    transport.setLoopRange (clipRange);
    transport.looping = true;

    edit = std::move (newEdit);
    log ("Edit ready: " + toneFile.getFullPathName() + ", "
         + juce::String (audioFile.getLength(), 3) + " s at "
         + juce::String (audioFile.getSampleRate()) + " Hz");
}

void PlaybackSession::logDevice() const
{
    auto& deviceManager = engine.getDeviceManager();
    auto* device = deviceManager.deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
    {
        log ("ERROR: no audio device could be opened");
        return;
    }

    const auto setup = deviceManager.deviceManager.getAudioDeviceSetup();

    log ("Device type: " + device->getTypeName());
    log ("Output device: " + setup.outputDeviceName);
    log ("Input device: " + (setup.inputDeviceName.isNotEmpty() ? setup.inputDeviceName
                                                                : juce::String ("none")));
    log ("Sample rate: " + juce::String (deviceManager.getSampleRate())
         + " Hz, buffer size: " + juce::String (deviceManager.getBlockSize()) + " samples");
}

void PlaybackSession::logLatency() const
{
    auto& deviceManager = engine.getDeviceManager();
    auto* device = deviceManager.deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
    {
        log ("ERROR: no audio device, so no latency to report");
        return;
    }

    // The device can change while the app runs, so log it with every figure.
    logDevice();

    // Tracktion only wraps the output latency and the sum, so the two halves come
    // from the JUCE device underneath. These are the driver's own figures, not a
    // loopback measurement.
    const auto sampleRate = deviceManager.getSampleRate();
    const auto inputOpen = device->getActiveInputChannels().countNumberOfSetBits() > 0;

    log ("Input latency: " + (inputOpen ? describeLatency (device->getInputLatencyInSamples(), sampleRate)
                                        : juce::String ("no input open")));
    log ("Output latency: " + describeLatency (device->getOutputLatencyInSamples(), sampleRate));
    log ((inputOpen ? "Round-trip latency (reported by driver): "
                    : "Output-only latency (no input, so not a round trip): ")
         + describeLatency (deviceManager.getRecordAdjustmentSamples(), sampleRate));
}
