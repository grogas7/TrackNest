#include "TransportBar.h"

#include "DarkLookAndFeel.h"

namespace te = tracktion;

namespace
{

/** mm:ss.ms */
juce::String formatPosition (te::TimePosition position)
{
    const auto totalMs = (juce::int64) (juce::jmax (0.0, position.inSeconds()) * 1000.0);

    return juce::String (totalMs / 60000).paddedLeft ('0', 2)
         + ":" + juce::String ((totalMs / 1000) % 60).paddedLeft ('0', 2)
         + "." + juce::String (totalMs % 1000).paddedLeft ('0', 3);
}

} // namespace

TransportBar::TransportBar (EditCommands& c, std::function<void()> togglePlayback, std::function<void()> toggleRecording)
    : commands (c),
      edit (c.getEdit())
{
    playButton.onClick = std::move (togglePlayback);
    recordButton.onClick = std::move (toggleRecording);
    recordButton.setOnColour (palette::record);
    stopButton.onClick = [this] { stopOrRewind(); };

    // Tracktion keeps the loop switch out of the undo history on purpose, along
    // with the rest of the transport state.
    loopButton.onClick = [this]
    {
        auto& transport = edit.getTransport();
        transport.looping = ! transport.looping;
    };

    undoButton.onClick = [this] { commands.undo(); };
    redoButton.onClick = [this] { commands.redo(); };
    leftPanelButton.onClick = [this] { if (onToggleLeftPanel != nullptr) onToggleLeftPanel(); };
    rightPanelButton.onClick = [this] { if (onToggleRightPanel != nullptr) onToggleRightPanel(); };

    bottomPanelButton.onClick = [this] { if (onToggleBottomPanel != nullptr) onToggleBottomPanel(); };

    playButton.setTooltip ("Play or stop (Space)");
    recordButton.setTooltip ("Record MIDI on the armed tracks (R). Audio recording is not possible yet.");
    stopButton.setTooltip ("Stop. Press again to return to the start.");

    for (auto* button : { &playButton, &stopButton, &recordButton, &loopButton, &undoButton, &redoButton,
                          &leftPanelButton, &rightPanelButton, &bottomPanelButton })
        addAndMakeVisible (button);

    positionLabel.setFont (fonts::digits());
    positionLabel.setJustificationType (juce::Justification::centred);
    positionLabel.setTitle ("Position");
    addAndMakeVisible (positionLabel);

    tempoLabel.setFont (fonts::body());
    tempoLabel.setColour (juce::Label::textColourId, palette::mutedText);
    tempoLabel.setJustificationType (juce::Justification::centredLeft);
    tempoLabel.setTitle ("Tempo");
    addAndMakeVisible (tempoLabel);

    timerCallback();
    startTimerHz (30);
}

void TransportBar::setPanelsShown (bool left, bool right, bool bottom)
{
    leftPanelButton.setToggleState (left, juce::dontSendNotification);
    rightPanelButton.setToggleState (right, juce::dontSendNotification);
    bottomPanelButton.setToggleState (bottom, juce::dontSendNotification);
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
    g.setColour (palette::outline);
    g.fillRect (getLocalBounds().removeFromBottom (1));
}

void TransportBar::resized()
{
    constexpr int buttonWidth = 40;
    auto area = getLocalBounds().reduced (metrics::padding, 9);

    const auto placeFromLeft = [&area] (juce::Component& component, int width, int gapAfter)
    {
        component.setBounds (area.removeFromLeft (width));
        area.removeFromLeft (gapAfter);
    };

    placeFromLeft (leftPanelButton, buttonWidth, 20);
    placeFromLeft (playButton, buttonWidth, 6);
    placeFromLeft (stopButton, buttonWidth, 6);
    placeFromLeft (recordButton, buttonWidth, 6);
    placeFromLeft (loopButton, buttonWidth, 14);
    placeFromLeft (positionLabel, 170, 10);
    placeFromLeft (tempoLabel, 90, 10);
    placeFromLeft (undoButton, buttonWidth, 6);
    placeFromLeft (redoButton, buttonWidth, 0);

    rightPanelButton.setBounds (area.removeFromRight (buttonWidth));
    area.removeFromRight (6);
    bottomPanelButton.setBounds (area.removeFromRight (buttonWidth));
}

// Everything shown is read back from the Edit, so the bar cannot disagree with it
// whether a change came from here, the spacebar or the engine itself.
void TransportBar::timerCallback()
{
    auto& transport = edit.getTransport();

    playButton.setToggleState (transport.isPlaying(), juce::dontSendNotification);
    recordButton.setToggleState (transport.isRecording(), juce::dontSendNotification);
    loopButton.setToggleState (transport.looping, juce::dontSendNotification);
    undoButton.setEnabled (commands.canUndo());
    redoButton.setEnabled (commands.canRedo());
    positionLabel.setText (formatPosition (transport.getPosition()), juce::dontSendNotification);
    tempoLabel.setText (juce::String (edit.tempoSequence.getTempo (0)->getBpm(), 1) + " BPM", juce::dontSendNotification);
}

void TransportBar::stopOrRewind()
{
    auto& transport = edit.getTransport();

    if (transport.isPlaying())
        transport.stop (false, false);
    else
        transport.setPosition (te::TimePosition());
}
