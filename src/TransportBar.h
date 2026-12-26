#pragma once

#include "EditCommands.h"
#include "Icons.h"

/** Play, stop, loop, undo and redo, with a position and tempo readout. The buttons at
    the end show and hide the side panels.
*/
class TransportBar final : public juce::Component,
                           private juce::Timer
{
public:
    TransportBar (EditCommands&, std::function<void()> togglePlayback);

    /** Called when a panel button is pressed. */
    std::function<void()> onToggleLeftPanel, onToggleRightPanel;
    void setPanelsShown (bool left, bool right);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void stopOrRewind();

    EditCommands& commands;
    tracktion::Edit& edit;

    IconButton playButton { "Play", icons::play() },
               stopButton { "Stop", icons::stop() },
               loopButton { "Loop", icons::loop() },
               undoButton { "Undo", icons::undo() },
               redoButton { "Redo", icons::redo() },
               leftPanelButton { "Browser panel", icons::leftPanel() },
               rightPanelButton { "Inspector panel", icons::rightPanel() };
    juce::Label positionLabel, tempoLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
