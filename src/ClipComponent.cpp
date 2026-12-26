#include "ClipComponent.h"

#include "DarkLookAndFeel.h"
#include "MissingAudio.h"

namespace te = tracktion;

namespace
{

constexpr int kNameHeight = 18;
constexpr int kMinNameWidth = 24;

} // namespace

ClipComponent::ClipComponent (te::Clip& c, const TimelineScale& s)
    : clip (&c),
      scale (s),
      shownPosition (c.getPosition())
{
    refreshSource();
}

void ClipComponent::refreshSource()
{
    isOffline = missingAudio::isMissing (*clip);

    if (auto* audioClip = dynamic_cast<te::AudioClipBase*> (clip.get()))
    {
        const auto audioFile = audioClip->getAudioFile();

        if (thumbnail == nullptr || shownFile != audioFile.getFile())
        {
            thumbnail = std::make_unique<te::SmartThumbnail> (clip->edit.engine, audioFile, *this, &clip->edit);
            shownFile = audioFile.getFile();
            repaint();
        }
    }

    setTitle (clip->getName() + (isOffline ? " (audio missing)" : ""));
}

void ClipComponent::setShownPosition (te::ClipPosition position)
{
    shownPosition = position;
    repaint();
}

void ClipComponent::setAppearance (bool nowSelected, bool nowSilent)
{
    if (isSelected != nowSelected || isSilent != nowSilent)
    {
        isSelected = nowSelected;
        isSilent = nowSilent;
        repaint();
    }
}

void ClipComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const auto colour = isOffline ? palette::warning.darker (0.3f)
                       : isSilent ? palette::accent.withSaturation (0.1f).darker (0.4f) : palette::accent;

    g.setColour (colour.darker (1.1f));
    g.fillRoundedRectangle (bounds, metrics::cornerSize);

    auto area = getLocalBounds().reduced (1);
    const auto nameArea = area.removeFromTop (kNameHeight);

    if (auto* midiClip = dynamic_cast<te::MidiClip*> (clip.get()))
        drawNotes (g, area.reduced (0, 4), *midiClip);
    else if (isOffline)
        drawMissing (g, area.reduced (6, 2));
    else
        drawWaveform (g, area.reduced (0, 2));

    g.setColour (isSelected ? colour.brighter (0.3f) : colour);
    g.fillRoundedRectangle (nameArea.toFloat(), metrics::cornerSize);

    // Keeps the name in view when the start of a long clip is scrolled off screen.
    const auto textArea = nameArea.withTrimmedLeft (juce::jmax (0, -getX())).reduced (6, 0);

    if (textArea.getWidth() >= kMinNameWidth)
    {
        g.setColour (palette::onAccent);
        g.setFont (fonts::caption());
        g.drawText (clip->getName(), textArea, juce::Justification::centredLeft);
    }

    g.setColour (isSelected ? palette::text : palette::background);
    g.drawRoundedRectangle (bounds, metrics::cornerSize, isSelected ? 1.5f : 1.0f);
}

void ClipComponent::drawMissing (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (palette::text);
    g.setFont (fonts::caption());
    g.drawFittedText ("Audio missing: " + clip->getSourceFileReference().getFile().getFileName(), area, juce::Justification::centredLeft, 2);
}

void ClipComponent::drawWaveform (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (thumbnail == nullptr)
        return;

    // Only what is being repainted: zoomed in, a clip can be far wider than the screen.
    const auto visible = area.getIntersection (g.getClipBounds());

    if (visible.isEmpty() || area.getHeight() < 4)
        return;

    const auto speed = clip->getSpeedRatio();
    const auto toSourceTime = [&] (int x)
    {
        const auto fromClipStart = scale.widthToDuration (x) + shownPosition.getOffset();
        return te::TimePosition::fromSeconds (fromClipStart.inSeconds() * speed);
    };

    g.setColour (palette::accent.brighter (0.5f).withAlpha (isSilent ? 0.35f : 0.9f));
    thumbnail->drawChannels (g, visible.withY (area.getY()).withHeight (area.getHeight()),
                             { toSourceTime (visible.getX()), toSourceTime (visible.getRight()) }, 1.0f);

    if (! thumbnail->isFullyLoaded())
    {
        g.setColour (palette::mutedText);
        g.setFont (fonts::caption());
        g.drawText ("Reading audio...", area.reduced (6, 0), juce::Justification::centredLeft);
    }
}

void ClipComponent::drawNotes (juce::Graphics& g, juce::Rectangle<int> area, te::MidiClip& midiClip)
{
    const auto& sequence = midiClip.getSequence();

    if (sequence.getNumNotes() == 0 || area.getHeight() < 4)
        return;

    // At least an octave high, so that a single note is not a solid block.
    const auto range = sequence.getNoteNumberRange();
    const auto middle = (range.getStart() + range.getEnd()) / 2;
    const auto lowest = juce::jmin (range.getStart(), middle - 6), highest = juce::jmax (range.getEnd(), middle + 6);
    const auto rowHeight = (float) area.getHeight() / (float) (highest - lowest + 1);

    // The notes know their place in the Edit. A drag moves where the clip's content starts.
    const auto position = clip->getPosition();
    const auto contentShift = (shownPosition.getStart() - shownPosition.getOffset()) - (position.getStart() - position.getOffset());
    const auto toX = [&] (te::TimePosition time)
    {
        return (float) ((time + contentShift - shownPosition.getStart()).inSeconds() * scale.pixelsPerSecond);
    };

    g.setColour (palette::accent.brighter (0.5f).withAlpha (isSilent ? 0.35f : 0.9f));
    const auto visible = g.getClipBounds().toFloat();

    for (auto* note : sequence.getNotes())
    {
        const auto times = note->getEditTimeRange (midiClip);
        const auto left = juce::jmax (1.0f, toX (times.getStart()));
        const auto right = juce::jmin ((float) getWidth() - 1.0f, toX (times.getEnd()));

        if (right > left && left < visible.getRight() && right > visible.getX())
            g.fillRect (left, (float) area.getY() + (float) (highest - note->getNoteNumber()) * rowHeight,
                        juce::jmax (1.5f, right - left - 0.5f), juce::jmax (1.5f, rowHeight - 0.5f));
    }
}
