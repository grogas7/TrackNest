#include "MidiInputs.h"

#include "Log.h"

namespace te = tracktion;

namespace
{

/** The ID Tracktion gives its virtual device that merges all the others. */
const juce::String kAllInputs ("all_midi_in");

std::shared_ptr<te::MidiInputDevice> findDevice (te::Engine& engine, const juce::String& id)
{
    for (auto& device : engine.getDeviceManager().getMidiInDevices())
        if (device->getDeviceID() == id)
            return device;

    return {};
}

/** Instances go whenever the playback graph's devices are reloaded, so never keep one. */
juce::Array<te::InputDeviceInstance*> getInstances (te::AudioTrack& track)
{
    juce::Array<te::InputDeviceInstance*> found;

    for (auto* instance : track.edit.getAllInputDevices())
        if (instance->owner.isMidi() && ! instance->owner.isTrackDevice() && instance->getTargets().contains (track.itemID))
            found.add (instance);

    return found;
}

} // namespace

juce::Array<midiInputs::Input> midiInputs::getAll (te::Engine& engine)
{
    juce::Array<Input> inputs;
    inputs.add ({ kAllInputs, "All MIDI inputs" });

    for (auto& device : engine.getDeviceManager().getMidiInDevices())
        if (device->getDeviceType() == te::InputDevice::physicalMidiDevice)
            inputs.add ({ device->getDeviceID(), device->getName() });

    return inputs;
}

juce::String midiInputs::getInputID (te::AudioTrack& track)
{
    if (auto* instance = getInstances (track).getFirst())
        return instance->owner.getDeviceID();

    return {};
}

void midiInputs::setInput (te::AudioTrack& track, const juce::String& id)
{
    if (track.edit.getTransport().isRecording() || getInputID (track) == id)
        return;

    const auto wasArmed = isArmed (track);

    for (auto* instance : getInstances (track))
        if (const auto result = instance->removeTarget (track.itemID, nullptr); result.failed())
            logMessage ("ERROR: could not disconnect a MIDI input: " + result.getErrorMessage());

    if (id.isEmpty())
        return;

    track.edit.getTransport().ensureContextAllocated();
    const auto device = findDevice (track.edit.engine, id);
    auto* instance = device != nullptr ? track.edit.getCurrentInstanceForInputDevice (device.get()) : nullptr;

    if (instance == nullptr)
    {
        logMessage ("ERROR: MIDI input is not available: " + id);
        return;
    }

    // Only an armed track should be heard. The combined input starts out always audible.
    if (device->getMonitorMode() != te::InputDevice::MonitorMode::automatic)
        device->setMonitorMode (te::InputDevice::MonitorMode::automatic);

    if (const auto result = instance->setTarget (track.itemID, false, nullptr, 0); ! result)
    {
        logMessage ("ERROR: could not connect a MIDI input: " + result.error());
        return;
    }

    instance->setRecordingEnabled (track.itemID, wasArmed);
    logMessage ("MIDI input of " + track.getName() + ": " + device->getName());
}

bool midiInputs::isArmed (te::AudioTrack& track)
{
    for (auto* instance : getInstances (track))
        if (instance->isRecordingEnabled (track.itemID))
            return true;

    return false;
}

void midiInputs::setArmed (te::AudioTrack& track, bool shouldBeArmed)
{
    if (shouldBeArmed && getInputID (track).isEmpty())
        setInput (track, kAllInputs);

    for (auto* instance : getInstances (track))
        instance->setRecordingEnabled (track.itemID, shouldBeArmed);
}

bool midiInputs::isAnyArmed (te::Edit& edit)
{
    for (auto* track : te::getAudioTracks (edit))
        if (isArmed (*track))
            return true;

    return false;
}

std::optional<te::TimePosition> midiInputs::getRecordingStart (te::AudioTrack& track)
{
    if (track.edit.getTransport().isRecording())
        for (auto* instance : getInstances (track))
            if (instance->isRecording (track.itemID))
                return instance->getPunchInTime (track.itemID);

    return {};
}

void midiInputs::sendMessage (te::Engine& engine, const juce::MidiMessage& message)
{
    if (const auto device = findDevice (engine, kAllInputs))
        device->handleIncomingMidiMessage (message, device->getMPESourceID());
}

//==============================================================================
MidiDeviceWatcher::MidiDeviceWatcher (te::Edit& e)
    : edit (e),
      connection (juce::MidiDeviceListConnection::make ([this] { startTimer (300); }))
{
}

void MidiDeviceWatcher::timerCallback()
{
    if (edit.getTransport().isPlaying())
        return;

    stopTimer();
    logMessage ("MIDI devices changed, updating the list");
    edit.engine.getDeviceManager().rescanMidiDeviceList();
}
