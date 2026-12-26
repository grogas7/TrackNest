#include "GlobalRows.h"

#include "TimeGrid.h"
#include "Widgets.h"

namespace te = tracktion;

GlobalRows::GlobalRows (EditCommands& commands, const TimelineScale& s)
    : edit (commands.getEdit()),
      scale (s),
      volume (commands),
      meter ([&e = commands.getEdit()] { return getMasterMeasurer (e); })
{
    volume.setSliderStyle (juce::Slider::LinearHorizontal);
    volume.onDisplayChange = [this] { volumeText.setText (volume.getValueText(), juce::dontSendNotification); };
    volume.setTitle ("Master volume");
    addAndMakeVisible (volume);

    widgets::style (volumeText, fonts::digits (12.0f), Token::secondaryText);
    volumeText.setJustificationType (juce::Justification::centredRight);
    volumeText.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (volumeText);

    meter.setTitle ("Master level");
    addAndMakeVisible (meter);

    if (auto plugin = edit.getMasterVolumePlugin())
        volume.setParameter (plugin->volParam);
}

void GlobalRows::setStripShown (bool shouldBeShown)
{
    isStripShown = shouldBeShown;
    meter.setVisible (shouldBeShown);
    resized();
    repaint();
}

void GlobalRows::paint (juce::Graphics& g)
{
    auto rows = getLocalBounds();
    const auto lanes = rows.withTrimmedLeft (metrics::trackHeaderWidth).withTrimmedRight (isStripShown ? metrics::trackStripWidth : 0);
    g.fillAll (palette::panel());

    g.setColour (palette::lane());
    g.fillRect (lanes);

    for (const auto* name : { "Tempo", "Master" })
    {
        const auto row = rows.removeFromTop (metrics::globalRowHeight);
        g.setColour (palette::secondaryText());
        g.setFont (fonts::body());
        g.drawText (name, row.withWidth (metrics::trackHeaderWidth).withTrimmedLeft (14), juce::Justification::centredLeft);
        g.setColour (palette::border());
        g.fillRect (row.withTop (row.getBottom() - 1));
    }

    g.setColour (palette::border());
    g.fillRect (metrics::trackHeaderWidth - 1, 0, 1, getHeight());

    if (isStripShown)
        g.fillRect (lanes.getRight(), 0, 1, getHeight());

    // Every tempo and time signature from where it starts.
    g.reduceClipRegion (lanes);
    g.setFont (fonts::caption());
    auto& sequence = edit.tempoSequence;
    const auto middle = metrics::globalRowHeight / 2;

    g.setColour (palette::accent().withAlpha (0.45f));
    g.fillRect (lanes.getX(), middle, lanes.getWidth(), 1);

    for (auto* tempo : sequence.getTempos())
    {
        // Stays in view while the tempo lasts.
        const auto x = lanes.getX() + juce::jmax (0, juce::roundToInt (scale.timeToX (tempo->getStartTime())));
        const auto text = juce::String (tempo->getBpm(), 2) + " BPM   " + sequence.getTimeSigAt (tempo->getStartTime()).getStringTimeSig();
        const juce::Rectangle<int> label (x + 6, 3, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 14, metrics::globalRowHeight - 7);
        g.setColour (palette::raised());
        g.fillRoundedRectangle (label.toFloat(), metrics::cornerSize);
        g.setColour (palette::text());
        g.drawText (text, label, juce::Justification::centred);
    }
}

void GlobalRows::resized()
{
    auto master = getLocalBounds().withTrimmedTop (metrics::globalRowHeight).withHeight (metrics::globalRowHeight - 1);
    auto header = master.removeFromLeft (metrics::trackHeaderWidth).withTrimmedLeft (66).withTrimmedRight (8);
    volumeText.setBounds (header.removeFromRight (62));
    volume.setBounds (header.reduced (0, 4));
    meter.setBounds (master.removeFromRight (metrics::trackStripWidth).reduced (8, 7));
}
