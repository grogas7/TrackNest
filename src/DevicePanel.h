#pragma once

#include "AudioDeviceSettings.h"

#include <functional>

/** Chooses the audio device, and shows the latency that results and how the computer copes.

    An ASIO driver is one device for input and output, so then there is one box for it. Its own
    window is a button away.
*/
class DevicePanel final : public juce::Component,
                          private juce::ChangeListener,
                          private juce::Timer
{
public:
    /** How much room it needs. */
    static constexpr int kHeight = 571;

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
    void refreshMessage();

    void addRow (Row&, const juce::String& name, std::function<void()> onChange);

    /** For what stops the window for a while. */
    void changeSlowly (std::function<juce::Result()>);
    void showResult (const juce::Result&);

    AudioDeviceSettings& settings;

    juce::Label title, latencyTitle, latencyValue, latencyDetail, sharing, loadTitle, loadValue, loadDetail, message;
    Row mode, output, input, sampleRate, bufferSize;
    juce::ToggleButton monitorButton { "Hear armed inputs (use headphones)" };
    juce::TextButton controlPanelButton { "ASIO control panel" };

    /** Why the last change was refused, or empty. */
    juce::String refusal;

    juce::Rectangle<int> deviceCard, latencyCard, latencyBar;
    std::optional<AudioDeviceSettings::Latency> shownLatency;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
};
