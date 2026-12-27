#pragma once

#include "AudioDeviceSettings.h"

#include <functional>

/** Chooses the audio device, and shows the latency that results and how the computer copes. */
class DevicePanel final : public juce::Component,
                          private juce::ChangeListener,
                          private juce::Timer
{
public:
    /** How much room it needs. */
    static constexpr int kHeight = 537;

    explicit DevicePanel (AudioDeviceSettings&);
    ~DevicePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        juce::Label label;
        juce::ComboBox box;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refresh();
    void refreshSampleRates();
    void refreshBufferSizes();
    void refreshLatency();

    void addRow (Row&, const juce::String& name, std::function<void()> onChange);
    void changeMode (const juce::String&);
    void showResult (const juce::Result&);

    AudioDeviceSettings& settings;

    juce::Label title, latencyTitle, latencyValue, latencyDetail, sharing, loadTitle, loadValue, loadDetail, message;
    Row mode, output, input, sampleRate, bufferSize;
    juce::ToggleButton monitorButton { "Hear armed inputs (use headphones)" };

    juce::Rectangle<int> deviceCard, latencyCard, latencyBar;
    std::optional<AudioDeviceSettings::Latency> shownLatency;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
};
