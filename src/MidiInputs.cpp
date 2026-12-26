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
    return trackInputs::getInputID (track, trackInputs::Kind::midi);
}

void midiInputs::setInput (te::AudioTrack& track, const juce::String& id)
{
    const auto device = id.isNotEmpty() ? findDevice (track.edit.engine, id) : nullptr;

    if (id.isNotEmpty() && device == nullptr)
    {
        logMessage ("ERROR: MIDI input is not available: " + id);
        return;
    }

    // Only an armed track should be heard. The combined input starts out always audible.
    if (device != nullptr && device->getMonitorMode() != te::InputDevice::MonitorMode::automatic)
        device->setMonitorMode (te::InputDevice::MonitorMode::automatic);

    trackInputs::connect (track, trackInputs::Kind::midi, device.get());
}

bool midiInputs::isArmed (te::AudioTrack& track)
{
    return trackInputs::isArmed (track, trackInputs::Kind::midi);
}

void midiInputs::setArmed (te::AudioTrack& track, bool shouldBeArmed)
{
    if (shouldBeArmed && getInputID (track).isEmpty())
        setInput (track, kAllInputs);

    trackInputs::setArmed (track, trackInputs::Kind::midi, shouldBeArmed);
}

bool midiInputs::isAnyArmed (te::Edit& edit)
{
    return trackInputs::isAnyArmed (edit, trackInputs::Kind::midi);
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
