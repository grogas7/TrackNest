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

TransportBar::TransportBar (te::Edit& e, std::function<void()> togglePlayback)
    : edit (e)
{
    playButton.onClick = std::move (togglePlayback);
    stopButton.onClick = [this] { stopOrRewind(); };

    // Tracktion keeps the loop switch out of the undo history on purpose, along
    // with the rest of the transport state.
    loopButton.onClick = [this]
    {
        auto& transport = edit.getTransport();
        transport.looping = ! transport.looping;
    };

    stopButton.setTooltip ("Stop. Press again to return to the start.");

    for (auto* button : { &playButton, &stopButton, &loopButton })
    {
        // Keeps the spacebar with the window rather than the last button clicked.
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (button);
    }

    // Monospaced, so the digits do not jitter as they change.
    positionLabel.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 26.0f, juce::Font::plain));
    positionLabel.setJustificationType (juce::Justification::centred);
    positionLabel.setTitle ("Position");
    addAndMakeVisible (positionLabel);

    tempoLabel.setColour (juce::Label::textColourId, palette::mutedText);
    tempoLabel.setJustificationType (juce::Justification::centredLeft);
    tempoLabel.setTitle ("Tempo");
    addAndMakeVisible (tempoLabel);

    timerCallback();
    startTimerHz (30);
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
    g.setColour (palette::outline);
    g.fillRect (getLocalBounds().removeFromBottom (1));
}

void TransportBar::resized()
{
    auto area = getLocalBounds().reduced (12, 10);

    for (auto* button : { &playButton, &stopButton, &loopButton })
    {
        button->setBounds (area.removeFromLeft (72));
        area.removeFromLeft (8);
    }

    area.removeFromLeft (12);
    positionLabel.setBounds (area.removeFromLeft (170));
    area.removeFromLeft (12);
    tempoLabel.setBounds (area.removeFromLeft (110));
}

// Everything shown is read back from the Edit, so the bar cannot disagree with it
// whether a change came from here, the spacebar or the engine itself.
void TransportBar::timerCallback()
{
    auto& transport = edit.getTransport();

    playButton.setToggleState (transport.isPlaying(), juce::dontSendNotification);
    loopButton.setToggleState (transport.looping, juce::dontSendNotification);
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
