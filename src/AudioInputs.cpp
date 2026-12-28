#include "AudioInputs.h"

#include "AudioDeviceSettings.h"
#include "MicrophoneAccess.h"

namespace te = tracktion;

namespace
{

/** Kept with the other audio settings, so the choice survives a restart. */
constexpr auto kMonitoringSetting = "monitorInputs";

/** Tracktion waits for this level before it records, and calls -100 dB silence. */
constexpr float kNoTriggerDb = -100.0f;

te::WaveInputDevice* findDevice (te::Engine& engine, const juce::String& id)
{
    for (auto* device : engine.getDeviceManager().getWaveInputDevices())
        if (device->getDeviceID() == id)
            return device;

    return nullptr;
}

} // namespace

juce::Array<audioInputs::Input> audioInputs::getAll (te::Engine& engine)
{
    juce::Array<Input> inputs;

    for (auto* device : engine.getDeviceManager().getWaveInputDevices())
    {
        juce::StringArray channels;

        for (const auto& channel : device->getChannels())
            channels.add (juce::String (channel.indexInDevice + 1));

        inputs.add ({ device->getDeviceID(), "Input " + channels.joinIntoString (" + ") });
    }

    return inputs;
}

juce::String audioInputs::getInputID (te::AudioTrack& track)
{
    return trackInputs::getInputID (track, trackInputs::Kind::audio);
}

void audioInputs::setInput (te::AudioTrack& track, const juce::String& id)
{
    applySettings (track.edit.engine);
    trackInputs::connect (track, trackInputs::Kind::audio, findDevice (track.edit.engine, id));
}

bool audioInputs::isArmed (te::AudioTrack& track)
{
    return trackInputs::isArmed (track, trackInputs::Kind::audio);
}

void audioInputs::setArmed (te::AudioTrack& track, bool shouldBeArmed)
{
    if (shouldBeArmed && getInputID (track).isEmpty())
        if (const auto inputs = getAll (track.edit.engine); ! inputs.isEmpty())
            setInput (track, inputs[0].id);

    trackInputs::setArmed (track, trackInputs::Kind::audio, shouldBeArmed);
}

bool audioInputs::isAnyArmed (te::Edit& edit)
{
    return trackInputs::isAnyArmed (edit, trackInputs::Kind::audio);
}

te::LevelMeasurer* audioInputs::getLevelMeasurer (te::AudioTrack& track)
{
    if (auto* instance = trackInputs::getInstances (track, trackInputs::Kind::audio).getFirst())
        return &instance->owner.levelMeasurer;

    return nullptr;
}

//==============================================================================
bool audioInputs::isMonitoring (te::Engine& engine)
{
    return engine.getPropertyStorage().getPropertyItem (te::SettingID::audiosettings, kMonitoringSetting, false);
}

void audioInputs::setMonitoring (te::Engine& engine, bool shouldMonitor)
{
    engine.getPropertyStorage().setPropertyItem (te::SettingID::audiosettings, kMonitoringSetting, shouldMonitor);
    applySettings (engine);
}

juce::String audioInputs::findAccessProblem (te::Engine& engine)
{
    return AudioDeviceSettings::isAsio (engine) ? juce::String() : microphoneAccess::findProblem();
}

void audioInputs::applySettings (te::Engine& engine)
{
    const auto mode = isMonitoring (engine) ? te::InputDevice::MonitorMode::automatic
                                            : te::InputDevice::MonitorMode::off;

    for (auto* device : engine.getDeviceManager().getWaveInputDevices())
    {
        device->setMonitorMode (mode);
        device->setRecordTriggerDb (kNoTriggerDb);
    }
}
