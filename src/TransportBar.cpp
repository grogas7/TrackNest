#include "TransportBar.h"

#include "Widgets.h"

namespace te = tracktion;

namespace
{

#if JUCE_MAC
 #define TRACKNEST_COMMAND_KEY "Cmd"
#else
 #define TRACKNEST_COMMAND_KEY "Ctrl"
#endif

/** mm:ss.ms */
juce::String formatPosition (te::TimePosition position)
{
    const auto totalMs = (juce::int64) (juce::jmax (0.0, position.inSeconds()) * 1000.0);

    return juce::String (totalMs / 60000).paddedLeft ('0', 2)
         + ":" + juce::String ((totalMs / 1000) % 60).paddedLeft ('0', 2)
         + "." + juce::String (totalMs % 1000).paddedLeft ('0', 3);
}

/** Bar, beat and thousandths of a beat, counted from 1. */
juce::String formatBars (te::TempoSequence& sequence, te::TimePosition position)
{
    // The position is stored as a whole number of samples, which can fall just before a beat.
    const auto bars = sequence.toBarsAndBeats (position + te::TimeDuration::fromSeconds (0.00005));
    const auto fraction = juce::jlimit (0, 999, (int) (bars.getFractionalBeats().inBeats() * 1000.0));

    return juce::String (juce::jmax (0, bars.bars) + 1) + "." + juce::String (juce::jmax (0, bars.getWholeBeats()) + 1)
         + "." + juce::String (fraction).paddedLeft ('0', 3);
}

} // namespace

TransportBar::TransportBar (EditCommands& c, std::function<void()> togglePlayback, std::function<void()> toggleRecording)
    : commands (c),
      edit (c.getEdit()),
      masterMeter ([&e = c.getEdit()] { return getMasterMeasurer (e); })
{
    playButton.onClick = std::move (togglePlayback);
    playButton.setOnToken (Token::play);
    playButton.setIconToken (Token::play);
    recordButton.onClick = std::move (toggleRecording);
    recordButton.setOnToken (Token::record);
    recordButton.setIconToken (Token::record);
    stopButton.onClick = [this] { stopOrRewind(); };
    startButton.onClick = [this] { edit.getTransport().setPosition (te::TimePosition()); };

    // Tracktion keeps the loop switch out of the undo history on purpose, along
    // with the rest of the transport state.
    loopButton.onClick = [this]
    {
        auto& transport = edit.getTransport();
        transport.looping = ! transport.looping;
    };

    undoButton.onClick = [this] { commands.undo(); };
    redoButton.onClick = [this] { commands.redo(); };

    undoButton.setTooltip ("Undo (" TRACKNEST_COMMAND_KEY "+Z)");
    redoButton.setTooltip ("Redo (" TRACKNEST_COMMAND_KEY "+Shift+Z)");
    startButton.setTooltip ("Return to the start (Home)");
    playButton.setTooltip ("Play or stop (Space)");
    recordButton.setTooltip ("Record on the armed tracks (R)");
    stopButton.setTooltip ("Stop. Press again to return to the start.");
    loopButton.setTooltip ("Repeat the loop region, which you set along the top of the ruler");

    for (auto* button : { &undoButton, &redoButton, &startButton, &stopButton, &playButton, &recordButton, &loopButton })
        addAndMakeVisible (button);

    addReadout (position, "TIME", "Position", 21.0f);
    addReadout (bars, "BARS", "Position in bars", 21.0f);
    addReadout (tempo, "BPM", "Tempo", 15.0f);
    addReadout (signature, "SIG", "Time signature", 15.0f);

    masterMeter.setTitle ("Master level");
    addAndMakeVisible (masterMeter);

    timerCallback();
    startTimerHz (30);
}

void TransportBar::addReadout (Readout& readout, const juce::String& name, const juce::String& title, float digitHeight)
{
    readout.name = name;
    widgets::style (readout.value, fonts::digits (digitHeight), Token::text);
    readout.value.setJustificationType (juce::Justification::centredRight);
    readout.value.setTitle (title);
    addAndMakeVisible (readout.value);
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (palette::header());
    g.setColour (palette::border());
    g.fillRect (getLocalBounds().removeFromTop (1));

    g.setColour (palette::well());
    g.fillRoundedRectangle (display.toFloat(), metrics::cardCornerSize);
    g.setColour (palette::border());
    g.drawRoundedRectangle (display.toFloat().reduced (0.5f), metrics::cardCornerSize, 1.0f);

    g.setColour (palette::mutedText());
    g.setFont (juce::FontOptions (11.0f));

    for (const auto* readout : { &position, &bars, &tempo, &signature })
        g.drawText (readout->name, readout->nameArea, juce::Justification::centredLeft);

    // The display is as dark as the meter, which would leave nothing to see in silence.
    g.setColour (palette::border());
    g.drawRect (masterMeter.getBounds().expanded (2));

    g.setColour (palette::mutedText());
    g.drawText ("MASTER", meterName, juce::Justification::centredLeft);
}

void TransportBar::resized()
{
    auto area = getLocalBounds().withTrimmedTop (1).reduced (metrics::padding, 8);
    constexpr int gap = 5;

    // In the middle of the window, but never under the display.
    constexpr int controlsWidth = 38 + 38 + 76 + 76 + 38 + 4 * gap;
    display = area.removeFromRight (376);

    auto left = area.removeFromLeft (72);
    undoButton.setBounds (left.removeFromLeft (34).withSizeKeepingCentre (32, 32));
    redoButton.setBounds (left.removeFromLeft (34).withSizeKeepingCentre (32, 32));

    const auto x = juce::jlimit (area.getX(), juce::jmax (area.getX(), area.getRight() - controlsWidth - 10), (getWidth() - controlsWidth) / 2);
    auto controls = juce::Rectangle<int> (x, area.getY(), controlsWidth, area.getHeight()).withSizeKeepingCentre (controlsWidth, 34);

    for (const auto& [button, width] : { std::pair (&startButton, 38), std::pair (&stopButton, 38), std::pair (&playButton, 76),
                                         std::pair (&recordButton, 76), std::pair (&loopButton, 38) })
    {
        button->setBounds (controls.removeFromLeft (width));
        controls.removeFromLeft (gap);
    }

    auto inner = display.reduced (10, 2);
    auto meterArea = inner.removeFromRight (92);
    meterName = meterArea.removeFromTop (meterArea.getHeight() / 2).withTrimmedTop (2);
    masterMeter.setBounds (meterArea.reduced (2, 5));
    inner.removeFromRight (12);

    auto small = inner.removeFromRight (84);
    inner.removeFromRight (12);

    const auto place = [] (Readout& readout, juce::Rectangle<int> row, int nameWidth)
    {
        readout.nameArea = row.removeFromLeft (nameWidth);
        readout.value.setBounds (row);
    };

    place (position, inner.removeFromTop (inner.getHeight() / 2), 32);
    place (bars, inner, 32);
    place (tempo, small.removeFromTop (small.getHeight() / 2), 26);
    place (signature, small, 26);
}

// Everything shown is read back from the Edit, so the bar cannot disagree with it
// whether a change came from here, the spacebar or the engine itself.
void TransportBar::timerCallback()
{
    auto& transport = edit.getTransport();
    const auto now = transport.getPosition();

    playButton.setToggleState (transport.isPlaying(), juce::dontSendNotification);
    recordButton.setToggleState (transport.isRecording(), juce::dontSendNotification);
    loopButton.setToggleState (transport.looping, juce::dontSendNotification);
    undoButton.setEnabled (commands.canUndo());
    redoButton.setEnabled (commands.canRedo());

    position.value.setText (formatPosition (now), juce::dontSendNotification);
    bars.value.setText (formatBars (edit.tempoSequence, now), juce::dontSendNotification);
    tempo.value.setText (juce::String (edit.tempoSequence.getBpmAt (now), 2), juce::dontSendNotification);
    signature.value.setText (edit.tempoSequence.getTimeSigAt (now).getStringTimeSig(), juce::dontSendNotification);
}

void TransportBar::stopOrRewind()
{
    auto& transport = edit.getTransport();

    if (transport.isPlaying())
        transport.stop (false, false);
    else
        transport.setPosition (te::TimePosition());
}
