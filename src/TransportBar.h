#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>

/** Play, stop and loop buttons with a position and tempo readout. */
class TransportBar final : public juce::Component,
                           private juce::Timer
{
public:
    TransportBar (tracktion::Edit&, std::function<void()> togglePlayback);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void stopOrRewind();

    tracktion::Edit& edit;

    juce::TextButton playButton { "Play" }, stopButton { "Stop" }, loopButton { "Loop" };
    juce::Label positionLabel, tempoLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
