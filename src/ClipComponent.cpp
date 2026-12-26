#include "ClipComponent.h"

#include "DarkLookAndFeel.h"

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
    if (auto* audioClip = dynamic_cast<te::AudioClipBase*> (&c))
        thumbnail = std::make_unique<te::SmartThumbnail> (c.edit.engine, audioClip->getAudioFile(), *this, &c.edit);

    setTitle (c.getName());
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
    const auto colour = isSilent ? palette::accent.withSaturation (0.1f).darker (0.4f) : palette::accent;

    g.setColour (colour.darker (1.1f));
    g.fillRoundedRectangle (bounds, metrics::cornerSize);

    auto area = getLocalBounds().reduced (1);
    const auto nameArea = area.removeFromTop (kNameHeight);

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
