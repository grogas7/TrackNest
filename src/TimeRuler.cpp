#include "TimeRuler.h"

#include "DarkLookAndFeel.h"

#include <cmath>

namespace te = tracktion;

namespace
{

constexpr int kLoopStripHeight = 14;
constexpr int kEdgeGrabWidth = 6;
constexpr double kMinLabelSpacing = 70.0;
constexpr double kMinLoopSeconds = 0.05;

// The smallest round number of seconds that leaves room for the labels.
double chooseTickSpacing (double pixelsPerSecond)
{
    for (const auto seconds : { 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0 })
        if (seconds * pixelsPerSecond >= kMinLabelSpacing)
            return seconds;

    return 600.0;
}

juce::String formatTick (double seconds, double spacing)
{
    const auto minutes = (int) (seconds / 60.0);
    const auto decimals = spacing < 0.1 ? 2 : spacing < 1.0 ? 1 : 0;
    const auto rest = juce::String (seconds - minutes * 60.0, decimals);

    return juce::String (minutes) + ":" + (rest.indexOfChar ('.') == 1 || rest.length() == 1 ? "0" : "") + rest;
}

} // namespace

TimeRuler::TimeRuler (te::TransportControl& t, const TimelineScale& s)
    : transport (t),
      scale (s)
{
    setOpaque (true);
    setTooltip ("Click to move the playhead. Drag along the top strip to set the loop region.");
    timerCallback();
    startTimerHz (15);
}

void TimeRuler::timerCallback()
{
    const auto loop = transport.getLoopRange();
    const bool looping = transport.looping;

    if (loop != shownLoop || looping != shownLooping)
    {
        shownLoop = loop;
        shownLooping = looping;
        repaint();
    }
}

juce::Range<double> TimeRuler::getLoopX() const
{
    const auto loop = transport.getLoopRange();
    return { scale.timeToX (loop.getStart()), scale.timeToX (loop.getEnd()) };
}

void TimeRuler::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);

    g.setColour (palette::background);
    g.fillRect (0, 0, getWidth(), kLoopStripHeight);

    const auto loop = getLoopX();
    const auto region = juce::Rectangle<double> (loop.getStart(), 1.0, loop.getLength(), kLoopStripHeight - 2.0).toFloat();
    g.setColour (transport.looping ? palette::accent : palette::outline.brighter (0.25f));
    g.fillRoundedRectangle (region, 2.0f);

    const auto spacing = chooseTickSpacing (scale.pixelsPerSecond);
    g.setFont (fonts::caption());

    for (auto index = (juce::int64) std::floor (scale.firstVisibleSecond / spacing);; ++index)
    {
        const auto seconds = (double) index * spacing;
        const auto x = juce::roundToInt ((seconds - scale.firstVisibleSecond) * scale.pixelsPerSecond);

        if (x > getWidth())
            break;

        g.setColour (palette::outline);
        g.drawVerticalLine (x, (float) kLoopStripHeight, (float) getHeight());

        g.setColour (palette::mutedText);
        g.drawText (formatTick (seconds, spacing), x + 4, kLoopStripHeight, 70, getHeight() - kLoopStripHeight,
                    juce::Justification::centredLeft, false);
    }

    g.setColour (palette::outline);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}

TimeRuler::Edge TimeRuler::findLoopEdge (juce::Point<int> point) const
{
    if (point.y >= kLoopStripHeight)
        return Edge::none;

    const auto loop = getLoopX();

    if (std::abs (point.x - loop.getEnd()) <= kEdgeGrabWidth)      return Edge::end;
    if (std::abs (point.x - loop.getStart()) <= kEdgeGrabWidth)    return Edge::start;

    return Edge::none;
}

void TimeRuler::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (findLoopEdge (e.getPosition()) != Edge::none ? juce::MouseCursor::LeftRightResizeCursor
                                                                 : juce::MouseCursor::NormalCursor);
}

void TimeRuler::mouseDown (const juce::MouseEvent& e)
{
    isSettingLoop = e.y < kLoopStripHeight;

    if (isSettingLoop)
    {
        const auto loop = transport.getLoopRange();

        // The end that stays put while the other follows the mouse.
        switch (findLoopEdge (e.getPosition()))
        {
            case Edge::start:   loopAnchor = loop.getEnd(); break;
            case Edge::end:     loopAnchor = loop.getStart(); break;
            case Edge::none:    loopAnchor = scale.xToTime (e.x); break;
        }

        return;
    }

    mouseDrag (e);
}

void TimeRuler::mouseDrag (const juce::MouseEvent& e)
{
    const auto time = scale.xToTime (e.x);

    if (! isSettingLoop)
    {
        transport.setPosition (time);
        return;
    }

    // Tracktion refuses to play a loop of next to nothing.
    if (std::abs ((time - loopAnchor).inSeconds()) >= kMinLoopSeconds)
    {
        transport.setLoopRange (te::TimeRange::between (loopAnchor, time));
        timerCallback();
    }
}
