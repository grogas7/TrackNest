#include "AudioDeviceSettings.h"

#include "AudioInputs.h"
#include "Log.h"
#include "Preferences.h"

#include <memory>
#include <vector>

namespace te = tracktion;

namespace
{

constexpr auto kAsio = "ASIO";

/** The driver in saved settings, or empty if they are not for ASIO. */
juce::String getAsioDriver (const juce::XmlElement* settings)
{
    if (settings == nullptr || settings->getStringAttribute ("deviceType") != kAsio)
        return {};

    const auto name = settings->getStringAttribute ("audioOutputDeviceName");
    return name.isNotEmpty() ? name : settings->getStringAttribute ("audioInputDeviceName");
}

juce::String describeAsioError (const juce::String& driver, const juce::String& error)
{
    return "The ASIO driver \"" + driver + "\" could not be used. Check that its device is connected, and that no other "
           "program is using it. (" + error.trim() + ")";
}

} // namespace

AudioDeviceSettings::AudioDeviceSettings (te::Engine& e)
    : engine (e)
{
    getManager().addChangeListener (this);
}

AudioDeviceSettings::~AudioDeviceSettings()
{
    getManager().removeChangeListener (this);
}

juce::AudioDeviceManager& AudioDeviceSettings::getManager() const
{
    return engine.getDeviceManager().deviceManager;
}

juce::AudioIODeviceType* AudioDeviceSettings::findType (const juce::String& mode) const
{
    for (auto* type : getManager().getAvailableDeviceTypes())
        if (type->getTypeName() == mode)
            return type;

    return nullptr;
}

juce::String AudioDeviceSettings::getModeWithoutAsio() const
{
    for (const auto& mode : getModes())
        if (mode != kAsio && canUseMode (mode))
            return mode;

    return {};
}

// Driver types name the same hardware differently, so a device can be missing from
// the new one.
juce::String AudioDeviceSettings::findDevice (const juce::String& wanted, const juce::String& otherwise, bool isInput) const
{
    auto* type = getManager().getCurrentDeviceTypeObject();

    if (type == nullptr)
        return {};

    const auto names = type->getDeviceNames (isInput);
    return names.contains (wanted) ? wanted : names.contains (otherwise) ? otherwise : names[type->getDefaultDeviceIndex (isInput)];
}

juce::ChangeBroadcaster& AudioDeviceSettings::getChangeBroadcaster() const
{
    return getManager();
}

//==============================================================================
void AudioDeviceSettings::openAtStart (Preferences& preferences)
{
    constexpr auto allChannels = te::DeviceManager::defaultNumChannelsToOpen;
    auto& storage = engine.getPropertyStorage();
    auto& manager = getManager();
    const auto saved = storage.getXmlProperty (te::SettingID::audio_device_setup);
    const auto driver = getAsioDriver (saved.get());

    if (driver.isEmpty())
    {
        engine.getDeviceManager().initialise();
        return;
    }

    const auto hasCrashed = preferences.getAudioDriverBeingOpened() == driver;
    juce::String reason;

    if (hasCrashed)
    {
        reason = "The app ended unexpectedly while it was opening the ASIO driver \"" + driver + "\".";
    }
    else if (auto* type = findType (kAsio); type == nullptr || ! type->getDeviceNames (false).contains (driver))
    {
        reason = "The ASIO driver \"" + driver + "\" is not installed any more.";
    }
    else
    {
        preferences.setAudioDriverBeingOpened (driver);

        // Left to itself, Tracktion would go on to open any other ASIO driver there is.
        if (const auto error = manager.initialise (allChannels, allChannels, saved.get(), false); error.isNotEmpty())
            reason = describeAsioError (driver, error);
    }

    if (reason.isNotEmpty())
    {
        // Without these, Tracktion opens the default device of the current type.
        storage.removeProperty (te::SettingID::audio_device_setup);
        manager.setCurrentAudioDeviceType (getModeWithoutAsio(), false);
    }

    engine.getDeviceManager().initialise();
    preferences.setAudioDriverBeingOpened ({});

    if (reason.isEmpty())
    {
        if (auto* device = manager.getCurrentAudioDevice(); device != nullptr && isAsio() && device->getName() == driver)
            return;

        reason = describeAsioError (driver, "It opened once, but not again");
        manager.setCurrentAudioDeviceType (getModeWithoutAsio(), false);
    }

    setProblem (driver, reason);

    if (! hasCrashed)
        storage.setXmlProperty (te::SettingID::audio_device_setup, *saved);
}

void AudioDeviceSettings::setProblem (const juce::String& driver, const juce::String& reason)
{
    problem = reason + "\nUsing " + getMode() + " for now.";

    if (auto* type = findType (kAsio); type != nullptr && type->getDeviceNames (false).contains (driver))
        problem << " To try the driver again, choose ASIO as the mode.";

    logMessage ("WARNING: " + problem.replaceCharacter ('\n', ' '));
    getManager().sendChangeMessage();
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

bool AudioDeviceSettings::canUseMode (const juce::String& mode) const
{
    auto* type = findType (mode);
    return type != nullptr && ! (type->getDeviceNames (false).isEmpty() && type->getDeviceNames (true).isEmpty());
}

bool AudioDeviceSettings::isAsio (te::Engine& engine)
{
    return engine.getDeviceManager().deviceManager.getCurrentAudioDeviceType() == kAsio;
}

bool AudioDeviceSettings::isAsioDriverMissing() const
{
    return getModes().contains (kAsio) && ! canUseMode (kAsio);
}

juce::String AudioDeviceSettings::getSharingDescription() const
{
    if (isAsio())
        return {};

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
    auto* type = getManager().getCurrentDeviceTypeObject();

    if (type == nullptr)
        return {};

    // The input of another driver would need that driver for the output as well.
    return type->hasSeparateInputsAndOutputs() ? type->getDeviceNames (true) : juce::StringArray (getOutputDevice());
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

    if (device == nullptr || ! device->isOpen() || device->getCurrentSampleRate() <= 0)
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

    // What Windows counts is lost input. What an ASIO driver counts is late blocks, like JUCE.
    counts.inputGaps = device != nullptr && ! isAsio() ? juce::jmax (0, device->getXRunCount()) : 0;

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
    // Finding this out from the attempt would take seconds, and stop the sound meanwhile.
    if (! canUseMode (mode))
        return juce::Result::fail (mode == kAsio ? juce::String ("No ASIO driver was found. The maker of an audio interface may have one for it.")
                                                 : "There is no device for " + mode + ".");

    const auto previous = getManager().getAudioDeviceSetup();

    // Without an open device the input name is empty because nothing is open, not
    // because the user chose to have no input.
    const auto choseNoInput = getManager().getCurrentAudioDevice() != nullptr
                           && previous.inputDeviceName.isEmpty();

    return change ([this, &mode, &previous, choseNoInput]
    {
        auto& manager = getManager();
        manager.setCurrentAudioDeviceType (mode, true);

        // That call opens the devices last used in the new mode, or else the default ones, and says
        // nothing if it fails. Asking for the user's devices keeps their choice and gets an error.
        auto setup = manager.getAudioDeviceSetup();
        setup.outputDeviceName = findDevice (previous.outputDeviceName, setup.outputDeviceName, false);

        if (! isAsio())
        {
            setup.inputDeviceName = choseNoInput ? juce::String() : findDevice (previous.inputDeviceName, setup.inputDeviceName, true);
            return open (setup);
        }

        // Drivers stay installed when their devices are gone, so the first one may not work.
        auto drivers = getOutputDevices();
        drivers.move (drivers.indexOf (setup.outputDeviceName), 0);
        juce::String firstError;

        for (const auto& driver : drivers)
        {
            setup.outputDeviceName = driver;
            setup.inputDeviceName = choseNoInput ? juce::String() : driver;
            const auto error = open (setup);

            if (error.isEmpty())
                return error;

            if (firstError.isEmpty())
                firstError = error;
        }

        return firstError;
    });
}

juce::Result AudioDeviceSettings::setOutputDevice (const juce::String& name)
{
    return changeSetup ([this, &name] (auto& setup)
    {
        setup.outputDeviceName = name;

        if (isAsio() && setup.inputDeviceName.isNotEmpty())
            setup.inputDeviceName = name;
    });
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

//==============================================================================
bool AudioDeviceSettings::hasControlPanel() const
{
    auto* device = getManager().getCurrentAudioDevice();
    return device != nullptr && device->hasControlPanel();
}

juce::Result AudioDeviceSettings::showControlPanel()
{
    if (! hasControlPanel())
        return juce::Result::fail ("This device has no window of its own.");

    auto* device = getManager().getCurrentAudioDevice();
    const auto size = getBufferSize(), suggested = device->getDefaultBufferSize();

    const auto hasWaited = [device]
    {
        // While a driver waits for the user, the rest of the app goes on. Nothing in it may close the
        // driver then, so nothing can be clicked.
        juce::Component blocker;
        blocker.setOpaque (true);
        blocker.addToDesktop (0);
        blocker.enterModalState();
        return device->showControlPanel();
    }();

    // The others say so themselves when something has changed.
    if (! hasWaited)
        return juce::Result::ok();

    if (const auto result = reopen(); result.failed())
        return result;

    // JUCE now uses the size that the driver suggests. If that is still the same one, the user
    // changed something else or nothing, and wants to keep the size they had.
    if (auto* now = getManager().getCurrentAudioDevice(); now != nullptr && now->getDefaultBufferSize() == suggested && getBufferSize() != size)
        return setBufferSize (size);

    return juce::Result::ok();
}

juce::Result AudioDeviceSettings::reopen()
{
    // The device manager does nothing if it is asked for what it has. This channel does not
    // exist, and is taken out again, as every channel there is gets opened.
    constexpr int unusedChannel = 1000;
    return changeSetup ([] (auto& setup) { setup.inputChannels.setBit (unusedChannel); });
}

// ASIO drivers can ask to be opened again, because the user changed something in their window, or just
// because the app did. ASIO4ALL does so half a second after most changes. JUCE then opens the device
// again, but does not save new settings, and does not mind if it fails. Tracktion stops playing.
void AudioDeviceSettings::changeListenerCallback (juce::ChangeBroadcaster*)
{
    auto& manager = getManager();
    auto* device = manager.getCurrentAudioDevice();

    if (isChanging || device == nullptr || ! isAsio())
        return;

    if (! device->isOpen())
    {
        const auto driver = device->getName(), error = device->getLastError();
        const auto mode = getModeWithoutAsio();
        change ([&manager, &mode] { manager.setCurrentAudioDeviceType (mode, false); return juce::String(); });
        setProblem (driver, describeAsioError (driver, error.isNotEmpty() ? error : juce::String ("It stopped working")));
        return;
    }

    const auto saved = manager.createStateXml();

    if (getAsioDriver (saved.get()) == device->getName()
         && (saved->getIntAttribute ("audioDeviceBufferSize") != device->getCurrentBufferSizeSamples()
              || ! juce::approximatelyEqual (saved->getDoubleAttribute ("audioDeviceRate"), device->getCurrentSampleRate())))
    {
        logMessage ("The driver has changed its settings");
        reopen();
    }
    else if (juce::exactlyEqual (engine.getDeviceManager().getCurrentStreamTime(), 0.0))
    {
        // It has just been opened, and not by change(), which is what keeps the transport playing.
        logMessage ("The driver was opened again");
        change ([] { return juce::String(); });
    }
}

//==============================================================================
juce::Result AudioDeviceSettings::changeSetup (const std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)>& edit)
{
    auto setup = getManager().getAudioDeviceSetup();
    edit (setup);

    return change ([this, &setup] { return open (setup); });
}

juce::String AudioDeviceSettings::open (const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    auto error = getManager().setAudioDeviceSetup (setup, true);

    if (error.isNotEmpty() && isAsio())
        return describeAsioError (setup.outputDeviceName, error);

    // The input and output are opened together, in the same mode. Some microphones work in
    // shared mode only, and then it helps to know that the output was not to blame.
    if (error.containsIgnoreCase ("input device") && setup.inputDeviceName.isNotEmpty())
        error = "The input \"" + setup.inputDeviceName + "\" cannot be used in the mode " + getMode()
              + ". Choose another input, or None, and try again. (" + error + ")";

    return error;
}

juce::Result AudioDeviceSettings::change (const std::function<juce::String()>& makeChange)
{
    const juce::ScopedValueSetter<bool> setter (isChanging, true);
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
    else
    {
        problem = {};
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
juce::String AudioDeviceSettings::findInputProblem() const
{
    return getInputDevice().isNotEmpty() ? audioInputs::findAccessProblem (engine) : juce::String();
}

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

    // Some ASIO drivers take hundreds.
    if (constexpr int maxShown = 24; sizes.size() > maxShown)
        sizes = juce::StringArray (sizes[0], sizes[1], sizes[2], "to", sizes[sizes.size() - 1]);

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
