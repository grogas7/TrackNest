#include "TrackInputs.h"

#include "Log.h"

namespace te = tracktion;

juce::Array<te::InputDeviceInstance*> trackInputs::getInstances (te::AudioTrack& track, Kind kind)
{
    juce::Array<te::InputDeviceInstance*> found;

    for (auto* instance : track.edit.getAllInputDevices())
        if (instance->owner.isMidi() == (kind == Kind::midi) && ! instance->owner.isTrackDevice()
            && instance->getTargets().contains (track.itemID))
            found.add (instance);

    return found;
}

juce::String trackInputs::getInputID (te::AudioTrack& track, Kind kind)
{
    if (auto* instance = getInstances (track, kind).getFirst())
        return instance->owner.getDeviceID();

    return {};
}

void trackInputs::connect (te::AudioTrack& track, Kind kind, te::InputDevice* device)
{
    const auto currentID = getInputID (track, kind);

    if (track.edit.getTransport().isRecording() || currentID == (device != nullptr ? device->getDeviceID() : juce::String()))
        return;

    const auto wasArmed = isArmed (track, kind);
    const juce::String kindName (kind == Kind::midi ? "MIDI" : "audio");

    for (auto* instance : getInstances (track, kind))
        if (const auto result = instance->removeTarget (track.itemID, nullptr); result.failed())
            logMessage ("ERROR: could not disconnect the " + kindName + " input: " + result.getErrorMessage());

    if (device == nullptr)
        return;

    track.edit.getTransport().ensureContextAllocated();
    auto* instance = track.edit.getCurrentInstanceForInputDevice (device);

    if (instance == nullptr)
    {
        logMessage ("ERROR: " + kindName + " input is not available: " + device->getName());
        return;
    }

    const auto result = instance->setTarget (track.itemID, false, nullptr, kind == Kind::midi ? 0 : 1);

    if (! result)
    {
        logMessage ("ERROR: could not connect the " + kindName + " input: " + result.error());
        return;
    }

    instance->setRecordingEnabled (track.itemID, wasArmed);
    logMessage ("The " + kindName + " input of " + track.getName() + " is " + device->getName());
}

bool trackInputs::isArmed (te::AudioTrack& track, Kind kind)
{
    for (auto* instance : getInstances (track, kind))
        if (instance->isRecordingEnabled (track.itemID))
            return true;

    return false;
}

void trackInputs::setArmed (te::AudioTrack& track, Kind kind, bool shouldBeArmed)
{
    for (auto* instance : getInstances (track, kind))
        instance->setRecordingEnabled (track.itemID, shouldBeArmed);
}

bool trackInputs::isAnyArmed (te::Edit& edit, Kind kind)
{
    for (auto* track : te::getAudioTracks (edit))
        if (isArmed (*track, kind))
            return true;

    return false;
}

bool trackInputs::isRecording (te::AudioTrack& track, Kind kind)
{
    for (auto* instance : getInstances (track, kind))
        if (instance->isRecording (track.itemID))
            return true;

    return false;
}

std::optional<te::TimePosition> trackInputs::getRecordingStart (te::AudioTrack& track)
{
    if (track.edit.getTransport().isRecording())
        for (const auto kind : { Kind::audio, Kind::midi })
            for (auto* instance : getInstances (track, kind))
                if (instance->isRecording (track.itemID))
                    return instance->getPunchInTime (track.itemID);

    return {};
}
