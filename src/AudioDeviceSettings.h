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
    /** How much of the time there is for each block of audio is spent making it, as proportions.
        Above 1, a block was late.
    */
    struct Load
    {
        double now = 0, average = 0, highest = 0;

        /** Blocks that were late, which can be heard while playing. */
        int dropouts = 0;

        /** Times that Windows lost some of the input, which can be heard in a recording. */
        int inputGaps = 0;
    };

    /** All but the first figure are since the last reset. Dropouts and gaps are not counted
        before there was one, or once the device has changed, as every device starts with a gap.
    */
    Load getLoad() const;
    void resetLoad();
    void logLoad() const;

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

    /** JUCE's own counts, which go on from when the device was opened. */
    struct Counts
    {
        int dropouts = 0, inputGaps = 0;
    };

    Counts getCounts() const;
    std::optional<Counts> countsAtReset;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioDeviceSettings)
};
