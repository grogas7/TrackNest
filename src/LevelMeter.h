#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <array>

/** Shows the peak level of two channels, on the same scale as a fader beside it.

    Tracktion measures on the audio thread and keeps the highest level since it was last
    asked. This asks on a timer.
*/
class LevelMeter final : public juce::Component,
                         private juce::Timer
{
public:
    /** The measurer is looked up each time, because Tracktion replaces some of them. */
    explicit LevelMeter (std::function<tracktion::LevelMeasurer*()> findMeasurer);
    ~LevelMeter() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void attachTo (tracktion::LevelMeasurer*);

    struct Channel
    {
        float level = 0, peak = 0;      // As positions on the fader's scale.
        juce::uint32 peakTime = 0;
        bool hasClipped = false;
    };

    std::function<tracktion::LevelMeasurer*()> findMeasurer;
    juce::WeakReference<tracktion::LevelMeasurer> measurer;
    tracktion::LevelMeasurer::Client client;
    std::array<Channel, 2> channels;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelMeter)
};

/** What measures the sound sent to the device. Null while nothing is set up to play. */
tracktion::LevelMeasurer* getMasterMeasurer (tracktion::Edit&);
