#include "TrackView.h"

#include "DarkLookAndFeel.h"

namespace te = tracktion;

namespace
{

constexpr int kRulerHeight = 26;
constexpr int kHeaderWidth = 150;
constexpr int kTrackHeight = 84;
constexpr int kPixelsPerSecond = 120;

} // namespace

TrackView::TrackView (te::AudioTrack& t)
    : track (&t),
      trackListener (t.state, [this] { repaint(); })
{
    setOpaque (true);
}

void TrackView::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);

    auto area = getLocalBounds();
    auto ruler = area.removeFromTop (kRulerHeight);
    const auto lanesLeft = kHeaderWidth;

    g.setColour (palette::panel);
    g.fillRect (ruler);

    g.setFont (juce::FontOptions (12.0f));

    for (int second = 0; lanesLeft + second * kPixelsPerSecond < getWidth(); ++second)
    {
        const auto x = lanesLeft + second * kPixelsPerSecond;

        g.setColour (palette::outline.withAlpha (0.6f));
        g.drawVerticalLine (x, 0.0f, (float) getHeight());

        g.setColour (palette::mutedText);
        g.drawText (juce::String (second) + " s", x + 5, 0, kPixelsPerSecond - 10, kRulerHeight,
                    juce::Justification::centredLeft);
    }

    const auto row = area.removeFromTop (kTrackHeight);
    const auto header = row.withWidth (kHeaderWidth);

    g.setColour (palette::panel);
    g.fillRect (header);

    g.setColour (palette::text);
    g.setFont (juce::FontOptions (15.0f));
    g.drawText (track->getName(), header.reduced (14, 0), juce::Justification::centredLeft);

    {
        const juce::Graphics::ScopedSaveState clipToLane (g);
        g.reduceClipRegion (row.withTrimmedLeft (kHeaderWidth));

        for (auto* clip : track->getClips())
        {
            const auto time = clip->getPosition().time;
            const auto block = juce::Rectangle<double> (lanesLeft + time.getStart().inSeconds() * kPixelsPerSecond,
                                                        row.getY(),
                                                        time.getLength().inSeconds() * kPixelsPerSecond,
                                                        row.getHeight())
                                   .toFloat().reduced (1.0f, 6.0f);

            g.setColour (palette::accent);
            g.fillRoundedRectangle (block, 4.0f);

            g.setColour (palette::onAccent);
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (clip->getName(), block.reduced (8.0f, 5.0f), juce::Justification::topLeft);
        }
    }

    g.setColour (palette::outline);
    g.fillRect (0, kRulerHeight - 1, getWidth(), 1);
    g.fillRect (row.withTop (row.getBottom() - 1));
    g.fillRect (kHeaderWidth - 1, 0, 1, row.getBottom());
}
