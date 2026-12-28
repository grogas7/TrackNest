#include "TimeRuler.h"

#include "Theme.h"
#include "TimeGrid.h"

#include <cmath>

namespace te = tracktion;

namespace
{

constexpr int kLoopStripHeight = 14;
constexpr int kEdgeGrabWidth = 6;
constexpr double kMinLoopSeconds = 0.05;

} // namespace

TimeRuler::TimeRuler (te::TransportControl& t, const TimelineScale& s)
    : transport (t),
      scale (s)
{
    setOpaque (true);
    setTooltip ("Click to move the playhead. Drag along the top strip to set the loop region. Right-click for bars or seconds.");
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
    g.fillAll (palette::header());

    g.setColour (palette::well());
    g.fillRect (0, 0, getWidth(), kLoopStripHeight);

    const auto loop = getLoopX();
    const auto region = juce::Rectangle<double> (loop.getStart(), 2.0, loop.getLength(), kLoopStripHeight - 4.0).toFloat();
    const auto colour = transport.looping ? palette::accent() : palette::mutedText().withAlpha (0.55f);
    g.setColour (colour);
    g.fillRoundedRectangle (region, 2.0f);

    // Ends to take hold of.
    g.setColour (colour.interpolatedWith (palette::text(), 0.5f));
    g.fillRoundedRectangle (region.withWidth (3.0f), 1.5f);
    g.fillRoundedRectangle (region.withLeft (region.getRight() - 3.0f), 1.5f);

    g.setFont (fonts::caption());
    const auto bottom = (float) getHeight();

    // A label reaches to the right of its line.
    const auto visible = g.getClipBounds().getHorizontalRange();

    for (const auto& line : timeGrid::getLines (scale, transport.edit.tempoSequence, timeGrid::getUnit(), visible.withStart (visible.getStart() - 74)))
    {
        g.setColour (line.isMajor ? palette::mutedText() : palette::border());
        g.drawVerticalLine (line.x, line.isMajor ? (float) kLoopStripHeight + 3.0f : bottom - 7.0f, bottom);

        if (line.isMajor)
        {
            g.setColour (palette::secondaryText());
            g.drawText (line.label, line.x + 4, kLoopStripHeight, 70, getHeight() - kLoopStripHeight - 3,
                        juce::Justification::centredLeft, false);
        }
    }

    g.setColour (palette::border());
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

void TimeRuler::showUnitMenu()
{
    const auto showsBars = timeGrid::getUnit() == timeGrid::Unit::bars;
    juce::PopupMenu menu;
    menu.addItem (1, "Bars and beats", true, showsBars);
    menu.addItem (2, "Minutes and seconds", true, ! showsBars);

    menu.showMenuAsync (juce::PopupMenu::Options(), [safeThis = SafePointer (this)] (int result)
    {
        if (safeThis != nullptr && result > 0 && safeThis->onUnitChange != nullptr)
            safeThis->onUnitChange (result == 1);
    });
}

void TimeRuler::mouseDown (const juce::MouseEvent& e)
{
    // Moves the view, see TimelineView.
    if (e.mods.isMiddleButtonDown())
        return;

    isShowingMenu = e.mods.isPopupMenu();

    if (isShowingMenu)
    {
        showUnitMenu();
        return;
    }

    isSettingLoop = e.y < kLoopStripHeight;

    if (isSettingLoop)
    {
        const auto loop = transport.getLoopRange();

        // The end that stays put while the other follows the mouse.
        switch (findLoopEdge (e.getPosition()))
        {
            case Edge::start:   loopAnchor = loop.getEnd(); break;
            case Edge::end:     loopAnchor = loop.getStart(); break;
            case Edge::none:    loopAnchor = timeGrid::snap (scale, transport.edit.tempoSequence, scale.xToTime (e.x), e.mods); break;
        }

        return;
    }

    mouseDrag (e);
}

void TimeRuler::mouseDrag (const juce::MouseEvent& e)
{
    if (isShowingMenu || e.mods.isMiddleButtonDown())
        return;

    if (! isSettingLoop)
    {
        transport.setPosition (scale.xToTime (e.x));
        return;
    }

    const auto time = timeGrid::snap (scale, transport.edit.tempoSequence, scale.xToTime (e.x), e.mods);

    // Tracktion refuses to play a loop of next to nothing.
    if (std::abs ((time - loopAnchor).inSeconds()) >= kMinLoopSeconds)
    {
        transport.setLoopRange (te::TimeRange::between (loopAnchor, time));
        timerCallback();
    }
}
