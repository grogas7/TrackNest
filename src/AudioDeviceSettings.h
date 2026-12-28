#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>
#include <optional>

class Preferences;

/** Reads and changes the audio device through Tracktion's DeviceManager.

    Holds no settings of its own: every getter asks the DeviceManager, which also
    saves the user's choice for the next launch. Message thread only.

    On Windows a device is used either through Windows, in one of its modes, or through its maker's
    own driver, which is called ASIO. Such a driver is a single device for input and output. It is
    a part of the app while it runs, so it needs more care when it is opened.
*/
class AudioDeviceSettings final : private juce::ChangeListener
{
public:
    explicit AudioDeviceSettings (tracktion::Engine&);
    ~AudioDeviceSettings() override;

    /** Opens the device chosen last, or else the system's default one. Nothing is open before.

        An ASIO driver can be gone, or refuse to work because its device is not connected. The app
        then goes through Windows for now, and tries the driver again the next time it starts.
        Not if the app crashed while it was opening it: that would happen again.
    */
    void openAtStart (Preferences&);

    /** Why the app is not using the ASIO driver the user chose, for them to read, or empty. */
    juce::String getProblem() const             { return problem; }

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

    /** False if there is no device for it, such as for ASIO without a driver. */
    bool canUseMode (const juce::String&) const;

    /** Whether an ASIO driver is in use. */
    bool isAsio() const                         { return isAsio (engine); }
    static bool isAsio (tracktion::Engine&);

    /** Whether ASIO could be used, if only there were a driver for it. */
    bool isAsioDriverMissing() const;

    /** "Shared" or "Exclusive" on Windows, empty where the idea does not apply, such as for ASIO. */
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

    /** For ASIO this is the driver, and the input goes along with it. */
    juce::Result setOutputDevice (const juce::String&);

    /** An empty name means no input. */
    juce::Result setInputDevice (const juce::String&);
    juce::Result setSampleRate (double);
    juce::Result setBufferSize (int);

    /** ASIO drivers have a window of their own, where some have settings that are nowhere else. */
    bool hasControlPanel() const;

    /** Opens it. Some drivers only return once the user has closed it. */
    juce::Result showControlPanel();

    //==============================================================================
    /** Why the open input may stay silent, for the user to read, or empty. */
    juce::String findInputProblem() const;

    /** Whether tracks armed for audio play their input too. Off to begin with. */
    bool isMonitoring() const;
    void setMonitoring (bool);

    //==============================================================================
    /** Sends a change message whenever the device or its settings change. */
    juce::ChangeBroadcaster& getChangeBroadcaster() const;

    void logStatus() const;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    juce::AudioDeviceManager& getManager() const;
    juce::AudioIODeviceType* findType (const juce::String& mode) const;
    juce::String getModeWithoutAsio() const;
    juce::String findDevice (const juce::String& wanted, const juce::String& otherwise, bool isInput) const;
    void setProblem (const juce::String& driver, const juce::String& reason);
    juce::Result reopen();
    juce::String open (const juce::AudioDeviceManager::AudioDeviceSetup&);
    juce::Result change (const std::function<juce::String()>&);
    juce::Result changeSetup (const std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)>&);

    tracktion::Engine& engine;
    juce::String problem;
    bool isChanging = false;

    /** JUCE's own counts, which go on from when the device was opened. */
    struct Counts
    {
        int dropouts = 0, inputGaps = 0;
    };

    Counts getCounts() const;
    std::optional<Counts> countsAtReset;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioDeviceSettings)
};
