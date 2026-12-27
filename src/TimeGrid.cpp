#include "TimeGrid.h"

#include "Theme.h"

#include <cmath>
#include <limits>

namespace te = tracktion;

namespace
{

constexpr double kMinLabelSpacing = 62.0;
constexpr double kMinLineSpacing = 13.0;

// The smallest round number of seconds that leaves room for the labels.
double chooseSeconds (double pixelsPerSecond)
{
    for (const auto seconds : { 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0 })
        if (seconds * pixelsPerSecond >= kMinLabelSpacing)
            return seconds;

    return 600.0;
}

juce::String formatSeconds (double seconds, double spacing)
{
    const auto minutes = (int) (seconds / 60.0);
    const auto decimals = spacing < 0.1 ? 2 : spacing < 1.0 ? 1 : 0;
    const auto rest = juce::String (seconds - minutes * 60.0, decimals);

    return juce::String (minutes) + ":" + (rest.indexOfChar ('.') == 1 || rest.length() == 1 ? "0" : "") + rest;
}

std::vector<timeGrid::Line> getSecondLines (const TimelineScale& scale, juce::Range<int> range)
{
    std::vector<timeGrid::Line> lines;
    const auto spacing = chooseSeconds (scale.pixelsPerSecond);

    // Fives and tens divide neatly, and the lines stay further apart than a finger's width.
    const auto divisions = spacing * scale.pixelsPerSecond / 5.0 >= kMinLineSpacing ? 5 : 1;
    const auto step = spacing / divisions;

    for (auto index = (juce::int64) std::floor (scale.xToTime (range.getStart()).inSeconds() / step);; ++index)
    {
        const auto seconds = (double) index * step;
        const auto x = juce::roundToInt ((seconds - scale.firstVisibleSecond) * scale.pixelsPerSecond);

        if (x > range.getEnd())
            return lines;

        const auto isMajor = index % divisions == 0;
        lines.push_back ({ x, te::TimePosition::fromSeconds (seconds), isMajor, isMajor ? formatSeconds (seconds, spacing) : juce::String() });
    }
}

std::vector<timeGrid::Line> getBarLines (const TimelineScale& scale, te::TempoSequence& sequence, juce::Range<int> range)
{
    std::vector<timeGrid::Line> lines;

    const auto toTime = [&] (int bar, double beat)
    {
        te::tempo::BarsAndBeats position;
        position.bars = bar;
        position.beats = te::BeatDuration::fromBeats (beat);
        return sequence.toTime (position);
    };

    const auto toX = [&] (int bar, double beat) { return scale.timeToX (toTime (bar, beat)); };

    // The spacing is chosen where the view starts. A change of tempo further on only makes
    // the lines there closer together or further apart.
    const auto first = sequence.toBarsAndBeats (scale.xToTime (0.0));
    const auto firstBar = juce::jmax (0, first.bars);
    const auto numBeats = juce::jmax (1, first.numerator);
    const auto barWidth = juce::jmax (0.001, toX (firstBar + 1, 0.0) - toX (firstBar, 0.0));
    const auto beatWidth = barWidth / numBeats;

    int barStep = 1;

    while (barStep * barWidth < kMinLabelSpacing)
        barStep *= 2;

    // Halving a beat again and again, down to a 64th of it.
    int divisions = barStep == 1 && beatWidth >= kMinLineSpacing ? 1 : 0;

    while (divisions > 0 && divisions < 64 && beatWidth / (divisions * 2) >= kMinLineSpacing)
        divisions *= 2;

    const auto labelBeats = beatWidth >= kMinLabelSpacing;

    const auto barInRange = juce::jmax (0, sequence.toBarsAndBeats (scale.xToTime (range.getStart())).bars);

    for (auto bar = barInRange - barInRange % barStep;; bar += barStep)
    {
        const auto time = toTime (bar, 0.0);
        const auto x = scale.timeToX (time);

        if (x > range.getEnd())
            return lines;

        lines.push_back ({ juce::roundToInt (x), time, true, juce::String (bar + 1) + (labelBeats ? ".1" : "") });

        // Far zoomed in, only a small part of the bar is in view.
        const auto numLines = numBeats * divisions;
        const auto firstLine = juce::jmax (1, (int) std::floor ((range.getStart() - x) / beatWidth * divisions));

        for (int i = firstLine; i < numLines; ++i)
        {
            const auto lineTime = toTime (bar, (double) i / divisions);
            const auto lineX = scale.timeToX (lineTime);

            if (lineX > range.getEnd())
                break;

            const auto isMajor = labelBeats && i % divisions == 0;
            lines.push_back ({ juce::roundToInt (lineX), lineTime, isMajor,
                               isMajor ? juce::String (bar + 1) + "." + juce::String (i / divisions + 1) : juce::String() });
        }
    }
}

} // namespace

timeGrid::Unit timeGrid::getUnit()
{
    return theme::getAppearance().rulerShowsBars ? Unit::bars : Unit::seconds;
}

std::vector<timeGrid::Line> timeGrid::getLines (const TimelineScale& scale, te::TempoSequence& sequence, Unit unit, juce::Range<int> x)
{
    return unit == Unit::bars ? getBarLines (scale, sequence, x) : getSecondLines (scale, x);
}

te::TimePosition timeGrid::snap (const TimelineScale& scale, te::TempoSequence& sequence, te::TimePosition time, juce::ModifierKeys modifiers)
{
    if (! scale.isSnapping || modifiers.isAltDown())
        return time;

    // Lines are never further apart than this.
    constexpr int reach = 200;
    const auto x = juce::roundToInt (scale.timeToX (time));
    auto nearest = time;
    auto distance = std::numeric_limits<double>::max();

    for (const auto& line : getLines (scale, sequence, getUnit(), { x - reach, x + reach }))
    {
        if (const auto d = std::abs ((line.time - time).inSeconds()); d < distance)
        {
            nearest = line.time;
            distance = d;
        }
    }

    return nearest;
}
