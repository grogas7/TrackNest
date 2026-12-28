#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Tells Tracktion how this app wants recordings, inputs and plugin scans handled. */
class HostBehaviour : public tracktion::EngineBehaviour
{
public:
    /** Where recordings go now: a saved project's folder, or the one below. */
    static juce::File getRecordingsFolder (tracktion::Engine&);

    /** Pass no file to use getUnsavedRecordingsFolder(). */
    static void setRecordingsFolder (tracktion::Engine&, const juce::File&);

    /** Where recordings go while the project has not been saved. */
    static juce::File getUnsavedRecordingsFolder (tracktion::Engine&);

    /** AudioDeviceSettings::openAtStart() does it, as it knows what to do if the device does not open. */
    bool autoInitialiseDeviceManager() override             { return false; }

    /** Always loads it, but says so first: it can take seconds. */
    bool shouldLoadPlugin (tracktion::ExternalPlugin&) override;

    /** Whether tracks that are not heard still play to their sends, which costs as much as if they
        were heard. Returns what it was before. See routing::updateSolo().
    */
    static bool keepMutedTracksRunning (tracktion::Engine&, bool);

    bool shouldProcessMutedTracks() override                { return areMutedTracksRunning; }
    bool shouldProcessAuxSendWhenTrackIsMuted (tracktion::AuxSendPlugin&) override;

    juce::File getFileForNewAudioRecording (tracktion::Track&, const juce::String& extension) override;

    // Needs the matching check at the start of TrackNestApplication::initialise().
    bool canScanPluginsOutOfProcess() override              { return true; }

    /** Offers the inputs both in pairs and one by one. Tracktion's own list has only pairs,
        and a microphone on one input of a pair would be recorded on one side only.
    */
    bool isDescriptionOfWaveDevicesSupported() override     { return true; }
    void describeWaveDevices (std::vector<tracktion::WaveDeviceDescription>&, juce::AudioIODevice&, bool isInput) override;

private:
    juce::File recordingsFolder;
    bool areMutedTracksRunning = false;
};
