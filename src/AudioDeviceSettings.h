#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>
#include <optional>

/** Reads and changes the audio device through Tracktion's DeviceManager.

    Holds no settings of its own: every getter asks the DeviceManager, which also
    saves the user's choice for the next launch. Message thread only.
*/
class AudioDeviceSettings final
{
public:
    explicit AudioDeviceSettings (tracktion::Engine&);

    /** As reported by the driver, in samples at the device's rate. */
    struct Latency
    {
        int input = 0, output = 0;
        double sampleRate = 0;
        bool hasInput = false;

        int total() const                           { return input + output; }
        double toMs (int samples) const             { return samples * 1000.0 / sampleRate; }
    };

    //==============================================================================
    /** The kinds of driver, which on Windows include shared and exclusive mode. */
    juce::StringArray getModes() const;
    juce::String getMode() const;

    /** "Shared" or "Exclusive" on Windows, empty where the idea does not apply. */
    juce::String getSharingDescription() const;

    juce::StringArray getOutputDevices() const;
    juce::StringArray getInputDevices() const;
    juce::Array<double> getSampleRates() const;
    juce::Array<int> getBufferSizes() const;

    juce::String getOutputDevice() const;
    juce::String getInputDevice() const;
    double getSampleRate() const;
    int getBufferSize() const;

    /** Empty when no device is open. */
    std::optional<Latency> getLatency() const;

    //==============================================================================
    // Each of these resumes playback if it was running. If the device refuses the
    // change, the previous settings are restored and the reason is returned.

    /** Blocks for about 1.5 s: JUCE waits between closing and opening drivers. */
    juce::Result setMode (const juce::String&);
    juce::Result setOutputDevice (const juce::String&);

    /** An empty name means no input. */
    juce::Result setInputDevice (const juce::String&);
    juce::Result setSampleRate (double);
    juce::Result setBufferSize (int);

    //==============================================================================
    /** Whether tracks armed for audio play their input too. Off to begin with. */
    bool isMonitoring() const;
    void setMonitoring (bool);

    //==============================================================================
    /** Sends a change message whenever the device or its settings change. */
    juce::ChangeBroadcaster& getChangeBroadcaster() const;

    void logStatus() const;

private:
    juce::AudioDeviceManager& getManager() const;
    juce::String findDeviceOrDefault (const juce::String& name, bool isInput) const;
    juce::String open (const juce::AudioDeviceManager::AudioDeviceSetup&);
    juce::Result change (const std::function<juce::String()>&);
    juce::Result changeSetup (const std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)>&);

    tracktion::Engine& engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioDeviceSettings)
};
