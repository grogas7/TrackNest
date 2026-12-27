#include "AudioDeviceSettings.h"

#include "AudioInputs.h"
#include "Log.h"

#include <memory>
#include <vector>

namespace te = tracktion;

AudioDeviceSettings::AudioDeviceSettings (te::Engine& e)
    : engine (e)
{
}

juce::AudioDeviceManager& AudioDeviceSettings::getManager() const
{
    return engine.getDeviceManager().deviceManager;
}

// Driver types name the same hardware differently, so a device can be missing from
// the new one.
juce::String AudioDeviceSettings::findDeviceOrDefault (const juce::String& name, bool isInput) const
{
    auto* type = getManager().getCurrentDeviceTypeObject();

    if (type == nullptr)
        return {};

    const auto names = type->getDeviceNames (isInput);
    return names.contains (name) ? name : names[type->getDefaultDeviceIndex (isInput)];
}

juce::ChangeBroadcaster& AudioDeviceSettings::getChangeBroadcaster() const
{
    return getManager();
}

//==============================================================================
juce::StringArray AudioDeviceSettings::getModes() const
{
    juce::StringArray names;

    for (auto* type : getManager().getAvailableDeviceTypes())
        names.add (type->getTypeName());

    return names;
}

juce::String AudioDeviceSettings::getMode() const
{
    return getManager().getCurrentAudioDeviceType();
}

juce::String AudioDeviceSettings::getSharingDescription() const
{
   #if JUCE_WINDOWS
    // JUCE only tells the WASAPI modes apart by the name of the device type.
    const auto mode = getMode();

    if (mode.containsIgnoreCase ("Exclusive"))    return "Exclusive";
    if (mode.containsIgnoreCase ("Low Latency"))  return "Shared, low latency";

    return "Shared";
   #else
    return {};
   #endif
}

juce::StringArray AudioDeviceSettings::getOutputDevices() const
{
    if (auto* type = getManager().getCurrentDeviceTypeObject())
        return type->getDeviceNames (false);

    return {};
}

juce::StringArray AudioDeviceSettings::getInputDevices() const
{
    if (auto* type = getManager().getCurrentDeviceTypeObject())
        return type->getDeviceNames (true);

    return {};
}

juce::Array<double> AudioDeviceSettings::getSampleRates() const
{
    if (auto* device = getManager().getCurrentAudioDevice())
        return device->getAvailableSampleRates();

    return {};
}

juce::Array<int> AudioDeviceSettings::getBufferSizes() const
{
    if (auto* device = getManager().getCurrentAudioDevice())
        return device->getAvailableBufferSizes();

    return {};
}

juce::String AudioDeviceSettings::getOutputDevice() const    { return getManager().getAudioDeviceSetup().outputDeviceName; }
juce::String AudioDeviceSettings::getInputDevice() const     { return getManager().getAudioDeviceSetup().inputDeviceName; }
double AudioDeviceSettings::getSampleRate() const            { return engine.getDeviceManager().getSampleRate(); }
int AudioDeviceSettings::getBufferSize() const               { return engine.getDeviceManager().getBlockSize(); }

std::optional<AudioDeviceSettings::Latency> AudioDeviceSettings::getLatency() const
{
    auto* device = getManager().getCurrentAudioDevice();

    if (device == nullptr || device->getCurrentSampleRate() <= 0)
        return {};

    // Tracktion only wraps the output latency and the sum, so the two halves come
    // from the JUCE device underneath.
    Latency latency;
    latency.sampleRate = device->getCurrentSampleRate();
    latency.hasInput = ! device->getActiveInputChannels().isZero();
    latency.input = latency.hasInput ? device->getInputLatencyInSamples() : 0;
    latency.output = device->getOutputLatencyInSamples();
    return latency;
}

//==============================================================================
AudioDeviceSettings::Counts AudioDeviceSettings::getCounts() const
{
    auto* device = getManager().getCurrentAudioDevice();
    Counts counts;
    counts.inputGaps = device != nullptr ? juce::jmax (0, device->getXRunCount()) : 0;

    // This figure is both of them together.
    counts.dropouts = getManager().getXRunCount() - counts.inputGaps;
    return counts;
}

AudioDeviceSettings::Load AudioDeviceSettings::getLoad() const
{
    const auto& devices = engine.getDeviceManager();
    const auto blockSeconds = devices.getBlockSizeMs() / 1000.0;
    Load load;

    if (getManager().getCurrentAudioDevice() == nullptr || blockSeconds <= 0.0)
        return load;

    const auto statistics = devices.getCPUStatistics();
    load.now = devices.getCpuUsage();
    load.average = statistics.meanSeconds / blockSeconds;
    load.highest = statistics.maximumSeconds / blockSeconds;

    if (countsAtReset.has_value())
    {
        // If a count is lower than before, the device has been opened again since.
        const auto getSince = [] (int before, int now) { return now >= before ? now - before : now; };
        const auto now = getCounts();
        load.dropouts = getSince (countsAtReset->dropouts, now.dropouts);
        load.inputGaps = getSince (countsAtReset->inputGaps, now.inputGaps);
    }

    return load;
}

void AudioDeviceSettings::resetLoad()
{
    engine.getDeviceManager().restCPUStatistics();
    countsAtReset = getCounts();
}

void AudioDeviceSettings::logLoad() const
{
    const auto load = getLoad();
    const auto percent = [] (double proportion) { return juce::String (proportion * 100.0, 1) + " %"; };
    logMessage ("Audio load: " + percent (load.average) + " on average, " + percent (load.highest) + " at most. Dropouts: "
                + juce::String (load.dropouts) + ", gaps in the input: " + juce::String (load.inputGaps));
}

//==============================================================================
juce::Result AudioDeviceSettings::setMode (const juce::String& mode)
{
    const auto previous = getManager().getAudioDeviceSetup();

    // Without an open device the input name is empty because nothing is open, not
    // because the user chose to have no input.
    const auto choseNoInput = getManager().getCurrentAudioDevice() != nullptr
                           && previous.inputDeviceName.isEmpty();

    return change ([this, &mode, &previous, choseNoInput]
    {
        auto& manager = getManager();
        manager.setCurrentAudioDeviceType (mode, true);

        // That call opens the new driver's default devices and says nothing if it
        // fails. Asking for the user's devices keeps their choice and gets an error.
        auto setup = manager.getAudioDeviceSetup();
        setup.outputDeviceName = findDeviceOrDefault (previous.outputDeviceName, false);
        setup.inputDeviceName = choseNoInput ? juce::String()
                                             : findDeviceOrDefault (previous.inputDeviceName, true);
        return open (setup);
    });
}

juce::Result AudioDeviceSettings::setOutputDevice (const juce::String& name)
{
    return changeSetup ([&name] (auto& setup) { setup.outputDeviceName = name; });
}

juce::Result AudioDeviceSettings::setInputDevice (const juce::String& name)
{
    return changeSetup ([&name] (auto& setup)
    {
        setup.inputDeviceName = name;
        setup.useDefaultInputChannels = true;
    });
}

juce::Result AudioDeviceSettings::setSampleRate (double rate)
{
    return changeSetup ([rate] (auto& setup) { setup.sampleRate = rate; });
}

juce::Result AudioDeviceSettings::setBufferSize (int size)
{
    return changeSetup ([size] (auto& setup) { setup.bufferSize = size; });
}

juce::Result AudioDeviceSettings::changeSetup (const std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)>& edit)
{
    auto setup = getManager().getAudioDeviceSetup();
    edit (setup);

    return change ([this, &setup] { return open (setup); });
}

juce::String AudioDeviceSettings::open (const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    auto error = getManager().setAudioDeviceSetup (setup, true);

    // The input and output are opened together, in the same mode. Some microphones work in
    // shared mode only, and then it helps to know that the output was not to blame.
    if (error.containsIgnoreCase ("input device") && setup.inputDeviceName.isNotEmpty())
        error = "The input \"" + setup.inputDeviceName + "\" cannot be used in the mode " + getMode()
              + ". Choose another input, or None, and try again. (" + error + ")";

    return error;
}

juce::Result AudioDeviceSettings::change (const std::function<juce::String()>& makeChange)
{
    auto& manager = getManager();
    const auto previousMode = manager.getCurrentAudioDeviceType();
    const auto previousSetup = manager.getAudioDeviceSetup();

    // These start playback again when they go out of scope.
    std::vector<std::unique_ptr<te::TransportControl::ScopedPlaybackRestarter>> restarters;

    for (auto* transport : te::TransportControl::getAllActiveTransports (engine))
    {
        restarters.push_back (std::make_unique<te::TransportControl::ScopedPlaybackRestarter> (*transport));

        if (transport->isPlaying())
            transport->stop (false, false);
    }

    auto error = makeChange();

    if (error.isEmpty() && manager.getCurrentAudioDevice() == nullptr)
        error = "The device could not be opened";

    if (error.isNotEmpty())
    {
        logMessage ("Device change refused: " + error);
        manager.setCurrentAudioDeviceType (previousMode, true);

        if (const auto restoreError = manager.setAudioDeviceSetup (previousSetup, true); restoreError.isNotEmpty())
            logMessage ("ERROR: could not restore the previous device: " + restoreError);
    }

    // Tracktion normally rebuilds its device list a moment later, which would stop
    // the playback we are about to resume, so have it done now.
    manager.dispatchPendingMessages();
    engine.getDeviceManager().dispatchPendingUpdates();

    countsAtReset.reset();
    logStatus();
    return error.isEmpty() ? juce::Result::ok() : juce::Result::fail (error);
}

//==============================================================================
bool AudioDeviceSettings::isMonitoring() const                { return audioInputs::isMonitoring (engine); }
void AudioDeviceSettings::setMonitoring (bool shouldMonitor)  { audioInputs::setMonitoring (engine, shouldMonitor); }

//==============================================================================
void AudioDeviceSettings::logStatus() const
{
    const auto latency = getLatency();

    if (! latency.has_value())
    {
        logMessage ("ERROR: no audio device is open");
        return;
    }

    const auto describe = [&latency] (int samples)
    {
        return juce::String (samples) + " samples (" + juce::String (latency->toMs (samples), 2) + " ms)";
    };

    logMessage ("Device type: " + getMode());
    logMessage ("Output device: " + getOutputDevice());
    logMessage ("Input device: " + (latency->hasInput ? getInputDevice() : juce::String ("none")));
    logMessage ("Sample rate: " + juce::String (getSampleRate())
                + " Hz, buffer size: " + juce::String (getBufferSize()) + " samples");

    juce::StringArray sizes, rates;
    for (auto size : getBufferSizes())  sizes.add (juce::String (size));
    for (auto rate : getSampleRates())  rates.add (juce::String (rate));
    logMessage ("Offered buffer sizes: " + sizes.joinIntoString (" "));
    logMessage ("Offered sample rates: " + rates.joinIntoString (" "));

    // The driver's own figures, not a loopback measurement.
    if (latency->hasInput)
        logMessage ("Input latency: " + describe (latency->input));

    logMessage ("Output latency: " + describe (latency->output));

    if (latency->hasInput)
        logMessage ("Round-trip latency (reported by driver): " + describe (latency->total()));
    else
        logMessage ("No input is open, so there is no round trip to report");
}
