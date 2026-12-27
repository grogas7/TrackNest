#include "HostBehaviour.h"

#include "BusyNotice.h"
#include "Routing.h"

namespace te = tracktion;

juce::File HostBehaviour::getRecordingsFolder (te::Engine& engine)
{
    if (auto* behaviour = dynamic_cast<HostBehaviour*> (&engine.getEngineBehaviour()))
        if (behaviour->recordingsFolder != juce::File())
            return behaviour->recordingsFolder;

    return getUnsavedRecordingsFolder (engine);
}

void HostBehaviour::setRecordingsFolder (te::Engine& engine, const juce::File& folder)
{
    if (auto* behaviour = dynamic_cast<HostBehaviour*> (&engine.getEngineBehaviour()))
        behaviour->recordingsFolder = folder;
}

juce::File HostBehaviour::getUnsavedRecordingsFolder (te::Engine& engine)
{
    return engine.getPropertyStorage().getAppPrefsFolder().getChildFile ("Recordings");
}

bool HostBehaviour::shouldLoadPlugin (te::ExternalPlugin& plugin)
{
    BusyNotice::setDetail ("Loading " + plugin.getName() + "...");
    return true;
}

bool HostBehaviour::keepMutedTracksRunning (te::Engine& engine, bool shouldRun)
{
    if (auto* behaviour = dynamic_cast<HostBehaviour*> (&engine.getEngineBehaviour()))
        return std::exchange (behaviour->areMutedTracksRunning, shouldRun);

    return false;
}

bool HostBehaviour::shouldProcessAuxSendWhenTrackIsMuted (te::AuxSendPlugin& send)
{
    return routing::isNeededForSolo (send);
}

juce::File HostBehaviour::getFileForNewAudioRecording (te::Track& track, const juce::String& extension)
{
    // Tracks recorded together start in the same second. Each file is created before the
    // next name is asked for, so the later ones get a number.
    return getRecordingsFolder (track.edit.engine)
               .getNonexistentChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), extension);
}

void HostBehaviour::describeWaveDevices (std::vector<te::WaveDeviceDescription>& devices, juce::AudioIODevice& device, bool isInput)
{
    const auto numChannels = (juce::uint32) (isInput ? device.getInputChannelNames() : device.getOutputChannelNames()).size();
    devices.clear();

    // Tracktion fills in the names.
    for (juce::uint32 i = 0; i < numChannels; i += 2)
        devices.push_back (te::WaveDeviceDescription::withNumChannels ({}, i, juce::jmin (2u, numChannels - i), true));

    if (isInput && numChannels > 1)
        for (juce::uint32 i = 0; i < numChannels; ++i)
            if (i + 1 < numChannels || numChannels % 2 == 0)    // A last odd one is there already.
                devices.push_back (te::WaveDeviceDescription::withNumChannels ({}, i, 1, true));
}
