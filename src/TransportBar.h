#pragma once

#include "EditCommands.h"
#include "Icons.h"
#include "LevelMeter.h"

/** Along the bottom of the window: undo and redo, the transport's buttons, and where it is
    in time and in bars, with the tempo and the level of the master.
*/
class TransportBar final : public juce::Component,
                           private juce::Timer
{
public:
    TransportBar (EditCommands&, std::function<void()> togglePlayback, std::function<void()> toggleRecording);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void stopOrRewind();

    /** A number with a small name beside it. */
    struct Readout
    {
        juce::String name;
        juce::Label value;
        juce::Rectangle<int> nameArea;
    };

    void addReadout (Readout&, const juce::String& name, const juce::String& title, float digitHeight);

    EditCommands& commands;
    tracktion::Edit& edit;

    IconButton undoButton { "Undo", icons::undo(), IconButton::Style::flat },
               redoButton { "Redo", icons::redo(), IconButton::Style::flat },
               startButton { "Return to start", icons::toStart() },
               stopButton { "Stop", icons::stop() },
               playButton { "Play", icons::play() },
               recordButton { "Record", icons::record() },
               loopButton { "Loop", icons::loop() };

    Readout position, bars, tempo, signature;
    LevelMeter masterMeter;
    juce::Rectangle<int> display, meterName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
