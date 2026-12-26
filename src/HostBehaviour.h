#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Tells Tracktion how this app wants recordings, inputs and plugin scans handled. */
class HostBehaviour : public tracktion::EngineBehaviour
{
public:
    /** Where recordings go. There are no project folders yet to put them in. */
    static juce::File getRecordingsFolder (tracktion::Engine&);

    juce::File getFileForNewAudioRecording (tracktion::Track&, const juce::String& extension) override;

    // Needs the matching check at the start of DawApplication::initialise().
    bool canScanPluginsOutOfProcess() override              { return true; }

    /** Offers the inputs both in pairs and one by one. Tracktion's own list has only pairs,
        and a microphone on one input of a pair would be recorded on one side only.
    */
    bool isDescriptionOfWaveDevicesSupported() override     { return true; }
    void describeWaveDevices (std::vector<tracktion::WaveDeviceDescription>&, juce::AudioIODevice&, bool isInput) override;
};
