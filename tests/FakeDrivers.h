#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>

/** What a computer has of one kind of audio driver, and how it behaves. It is still there when the
    app that uses it has ended.
*/
struct FakeDrivers
{
    juce::String mode;
    juce::StringArray outputs, inputs;

    /** An ASIO driver is one device for both. */
    bool areSeparate = true;

    /** Those that do not open. */
    juce::StringArray broken {};

    juce::Array<int> bufferSizes { 128, 256, 512 };
    juce::Array<double> sampleRates { 44100.0, 48000.0 };

    /** What the driver suggests, which its own window can change. */
    int suggestedSize = 256;

    /** Whether the window keeps the app waiting. If so, this is what the user chooses in it. */
    bool isWindowWaiting = false;
    int sizeChosenInWindow = 0;
    int numTimesShown = 0;

    int numLateBlocks = 0;

    /** Every device that was opened, in order. */
    juce::StringArray opened {};
};

/** A device that opens and closes like a real one, but makes no sound. */
class FakeAudioDevice final : public juce::AudioIODevice
{
public:
    FakeAudioDevice (const juce::String& deviceName, FakeDrivers& d, std::function<void()> onChange)
        : AudioIODevice (deviceName, d.mode), drivers (d), tellManager (std::move (onChange))
    {
    }

    ~FakeAudioDevice() override     { close(); }

    juce::StringArray getOutputChannelNames() override              { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override               { return { "In 1", "In 2", "In 3", "In 4" }; }
    juce::Array<double> getAvailableSampleRates() override          { return drivers.sampleRates; }
    juce::Array<int> getAvailableBufferSizes() override             { return drivers.bufferSizes; }
    int getDefaultBufferSize() override                             { return suggestedWhenOpened; }

    juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double rate, int size) override
    {
        close();
        drivers.opened.add (getName());

        if (drivers.broken.contains (getName()))
            return error = "Nothing is connected";

        // As JUCE does for ASIO.
        const auto usesSuggestion = std::exchange (shouldUseSuggestion, false) || drivers.suggestedSize != suggestedWhenOpened;
        suggestedWhenOpened = drivers.suggestedSize;
        bufferSize = usesSuggestion ? drivers.suggestedSize : size;
        sampleRate = rate;
        activeInputs = in;
        activeInputs.setRange (getInputChannelNames().size(), 1024, false);
        activeOutputs = out;
        activeOutputs.setRange (getOutputChannelNames().size(), 1024, false);
        isDeviceOpen = true;
        return error = {};
    }

    void close() override                                           { stop(); isDeviceOpen = false; }
    bool isOpen() override                                          { return isDeviceOpen; }
    bool isPlaying() override                                       { return callback != nullptr; }
    juce::String getLastError() override                            { return error; }

    void start (juce::AudioIODeviceCallback* newCallback) override
    {
        callback = newCallback;

        if (callback != nullptr)
            callback->audioDeviceAboutToStart (this);
    }

    void stop() override
    {
        if (auto* last = std::exchange (callback, nullptr))
            last->audioDeviceStopped();
    }

    int getCurrentBufferSizeSamples() override                      { return bufferSize; }
    double getCurrentSampleRate() override                          { return sampleRate; }
    int getCurrentBitDepth() override                               { return 24; }
    juce::BigInteger getActiveOutputChannels() const override       { return activeOutputs; }
    juce::BigInteger getActiveInputChannels() const override        { return activeInputs; }
    int getOutputLatencyInSamples() override                        { return bufferSize + 10; }
    int getInputLatencyInSamples() override                         { return bufferSize + 20; }
    int getXRunCount() const noexcept override                      { return drivers.numLateBlocks; }

    bool hasControlPanel() const override                           { return ! drivers.areSeparate; }

    bool showControlPanel() override
    {
        ++drivers.numTimesShown;

        if (drivers.sizeChosenInWindow > 0)
            drivers.suggestedSize = drivers.sizeChosenInWindow;

        shouldUseSuggestion = drivers.isWindowWaiting;
        return drivers.isWindowWaiting;
    }

    /** What an ASIO driver makes JUCE do when its settings change, or its device is unplugged. */
    void restartByItself()
    {
        auto* last = callback;
        open (activeInputs, activeOutputs, sampleRate, bufferSize);
        start (last);
        tellManager();
    }

private:
    FakeDrivers& drivers;
    std::function<void()> tellManager;
    juce::AudioIODeviceCallback* callback = nullptr;
    juce::BigInteger activeInputs, activeOutputs;
    juce::String error;
    double sampleRate = 0;
    int bufferSize = 0, suggestedWhenOpened = drivers.suggestedSize;
    bool isDeviceOpen = false, shouldUseSuggestion = false;
};

class FakeDriverType final : public juce::AudioIODeviceType
{
public:
    explicit FakeDriverType (FakeDrivers& d) : AudioIODeviceType (d.mode), drivers (d) {}

    void scanForDevices() override                                  {}
    juce::StringArray getDeviceNames (bool isInput) const override  { return isInput && drivers.areSeparate ? drivers.inputs : drivers.outputs; }
    int getDefaultDeviceIndex (bool) const override                 { return 0; }
    bool hasSeparateInputsAndOutputs() const override               { return drivers.areSeparate; }

    int getIndexOfDevice (juce::AudioIODevice* device, bool isInput) const override
    {
        return device != nullptr ? getDeviceNames (isInput).indexOf (device->getName()) : -1;
    }

    juce::AudioIODevice* createDevice (const juce::String& output, const juce::String& input) override
    {
        return new FakeAudioDevice (output.isNotEmpty() ? output : input, drivers, [this] { callDeviceChangeListeners(); });
    }

private:
    FakeDrivers& drivers;
};
