#include "AutomationLane.h"

#include "TimeGrid.h"
#include "TrackColours.h"
#include "Widgets.h"

#include <algorithm>
#include <cmath>

namespace te = tracktion;

namespace
{

constexpr float kPointRadius = 4.0f;
constexpr float kGrabRadius = 8.0f;
constexpr float kMargin = 7.0f;
constexpr int kDragThreshold = 3;

juce::String describeValue (te::AutomatableParameter& parameter, float value)
{
    return (parameter.valueToString (value) + " " + parameter.getLabel()).trimEnd();
}

} // namespace

//==============================================================================
AutomationLane::AutomationLane (EditCommands& c, te::AudioTrack& t, te::AutomatableParameter& p, const TimelineScale& s)
    : commands (c),
      track (&t),
      plugin (p.getPlugin()),
      parameter (&p),
      scale (s)
{
    setTitle (automation::getName (p) + " automation");
    parameter->addListener (this);
}

AutomationLane::~AutomationLane()
{
    parameter->removeListener (this);
}

void AutomationLane::currentValueChanged (te::AutomatableParameter&)
{
    // Only drawn when there is no curve. With one, this comes many times a second.
    if (! automation::hasPoints (*parameter))
        repaint();
}

//==============================================================================
float AutomationLane::valueToY (float value) const
{
    const auto position = parameter->valueRange.convertTo0to1 (parameter->valueRange.getRange().clipValue (value));
    return juce::jmap (position, (float) getHeight() - kMargin, kMargin);
}

float AutomationLane::yToValue (float y) const
{
    const auto position = juce::jmap (y, (float) getHeight() - kMargin, kMargin, 0.0f, 1.0f);
    return parameter->snapToState (parameter->valueRange.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, position)));
}

juce::Point<float> AutomationLane::toScreen (Point point) const
{
    return { (float) scale.timeToX (point.time), valueToY (point.value) };
}

std::vector<AutomationLane::Point> AutomationLane::getShownPoints() const
{
    const auto& curve = parameter->getCurve();
    std::vector<Point> points;

    for (int i = 0; i < curve.getNumPoints(); ++i)
        points.push_back ({ curve.getPointTime (i), curve.getPointValue (i) });

    if (drag.has_value())
    {
        const auto position = points.begin() + juce::jmin (drag->index, (int) points.size());

        if (drag->isNew)
            points.insert (position, drag->point);
        else if (position != points.end())
            *position = drag->point;
    }

    return points;
}

int AutomationLane::findPointAt (juce::Point<float> position) const
{
    const auto points = getShownPoints();
    auto nearest = -1;
    auto nearestDistance = kGrabRadius;

    for (int i = 0; i < (int) points.size(); ++i)
    {
        if (const auto distance = toScreen (points[(size_t) i]).getDistanceFrom (position); distance <= nearestDistance)
        {
            nearest = i;
            nearestDistance = distance;
        }
    }

    return nearest;
}

//==============================================================================
void AutomationLane::paint (juce::Graphics& g)
{
    g.fillAll (palette::lane().interpolatedWith (palette::canvas(), 0.45f));

    for (const auto& gridLine : timeGrid::getLines (scale, commands.getEdit().tempoSequence, timeGrid::getUnit(), g.getClipBounds().getHorizontalRange()))
    {
        g.setColour (palette::border().withAlpha (gridLine.isMajor ? 0.45f : 0.2f));
        g.fillRect (gridLine.x, 0, 1, getHeight());
    }

    g.setColour (palette::canvas());
    g.fillRect (0, getHeight() - 2, getWidth(), 2);

    const auto points = getShownPoints();
    const auto width = (float) getWidth();
    const auto isEnabled = automation::isEnabled (*parameter);

    if (points.empty())
    {
        const auto y = valueToY (parameter->getCurrentValue());
        const float dashes[] = { 4.0f, 4.0f };
        g.setColour (palette::mutedText().withAlpha (0.8f));
        g.drawDashedLine ({ 0.0f, y, width, y }, dashes, 2);
        return;
    }

    // Straight lines in the parameter's own units, which its range may bend on screen.
    const auto range = parameter->valueRange.getRange();
    const auto isBent = std::abs (parameter->valueRange.convertTo0to1 (range.getStart() + range.getLength() * 0.5f) - 0.5f) > 0.001f;

    juce::Path line;
    const auto first = toScreen (points.front());
    line.startNewSubPath (juce::jmin (0.0f, first.x), first.y);
    line.lineTo (first);

    for (size_t i = 1; i < points.size(); ++i)
    {
        const auto from = points[i - 1], to = points[i];
        const auto start = toScreen (from), end = toScreen (to);

        if (isBent && end.x > 0.0f && start.x < width)
        {
            const auto numSteps = juce::jlimit (1, 200, juce::roundToInt ((end.x - start.x) / 6.0f));

            for (int step = 1; step < numSteps; ++step)
            {
                const auto proportion = (float) step / (float) numSteps;
                line.lineTo (start.x + (end.x - start.x) * proportion,
                             valueToY (from.value + (to.value - from.value) * proportion));
            }
        }

        line.lineTo (end);
    }

    const auto last = toScreen (points.back());
    line.lineTo (juce::jmax (width, last.x), last.y);

    const auto colour = isEnabled ? trackColours::get (*track) : palette::mutedText();

    if (isEnabled)
    {
        auto area = line;
        area.lineTo (juce::jmax (width, last.x), (float) getHeight());
        area.lineTo (juce::jmin (0.0f, first.x), (float) getHeight());
        area.closeSubPath();
        g.setColour (colour.withAlpha (0.16f));
        g.fillPath (area);
    }

    g.setColour (colour);
    g.strokePath (line, juce::PathStrokeType (1.5f));

    const auto active = drag.has_value() ? drag->index : hoveredPoint;

    for (int i = 0; i < (int) points.size(); ++i)
    {
        const auto centre = toScreen (points[(size_t) i]);

        if (centre.x < -kPointRadius || centre.x > width + kPointRadius)
            continue;

        const auto dot = juce::Rectangle<float> (kPointRadius * 2.0f, kPointRadius * 2.0f).withCentre (centre);
        g.setColour (i == active ? palette::text() : palette::canvas());
        g.fillEllipse (dot);
        g.setColour (colour);
        g.drawEllipse (dot, 1.5f);
    }

    if (juce::isPositiveAndBelow (active, (int) points.size()))
    {
        const auto& point = points[(size_t) active];
        const auto centre = toScreen (point);
        auto label = juce::Rectangle<int> (110, 16).withPosition (juce::roundToInt (centre.x) + 8, juce::roundToInt (centre.y) - 18);

        g.setColour (palette::text());
        g.setFont (fonts::caption());
        g.drawText (describeValue (*parameter, point.value), label.constrainedWithin (getLocalBounds()),
                    juce::Justification::centredLeft);
    }
}

//==============================================================================
void AutomationLane::mouseMove (const juce::MouseEvent& e)
{
    if (const auto point = findPointAt (e.position); std::exchange (hoveredPoint, point) != point)
        repaint();
}

void AutomationLane::mouseExit (const juce::MouseEvent&)
{
    if (std::exchange (hoveredPoint, -1) >= 0)
        repaint();
}

void AutomationLane::mouseDown (const juce::MouseEvent& e)
{
    commands.setCurrentTrack (*track);
    drag.reset();

    const auto index = findPointAt (e.position);

    if (e.mods.isPopupMenu())
    {
        if (index >= 0)
            automation::removePoint (commands, *parameter, index);

        return;
    }

    if (e.getNumberOfClicks() < 2)
        addedByFirstClick = index < 0;

    const auto points = getShownPoints();
    Drag started;

    if (index >= 0)
    {
        started.index = index;
        started.point = points[(size_t) index];
        started.grabOffset = toScreen (started.point) - e.position;
    }
    else
    {
        started.isNew = started.hasMoved = true;
        started.point = { scale.xToTime (e.position.x), yToValue (e.position.y) };
        started.index = (int) std::distance (points.begin(),
                                             std::find_if (points.begin(), points.end(),
                                                           [&] (const auto& p) { return p.time > started.point.time; }));
    }

    // A point stays between its neighbours.
    const auto next = (size_t) (started.isNew ? started.index : started.index + 1);
    started.limits = { started.index > 0 ? points[(size_t) started.index - 1].time : te::TimePosition(),
                       next < points.size() ? points[next].time : te::Edit::getMaximumEditEnd() };

    drag = started;
    repaint();
}

void AutomationLane::mouseDrag (const juce::MouseEvent& e)
{
    if (! drag.has_value() || (! drag->hasMoved && e.getDistanceFromDragStart() < kDragThreshold))
        return;

    drag->hasMoved = true;
    const auto position = e.position + drag->grabOffset;
    drag->point = { std::clamp (scale.xToTime (position.x), drag->limits.getStart(), drag->limits.getEnd()),
                    yToValue (position.y) };
    repaint();
}

void AutomationLane::mouseUp (const juce::MouseEvent&)
{
    if (! drag.has_value())
        return;

    const auto finished = *std::exchange (drag, std::nullopt);

    if (finished.isNew)
        automation::addPoint (commands, *parameter, finished.point.time, finished.point.value);
    else if (finished.hasMoved)
        automation::movePoint (commands, *parameter, finished.index, finished.point.time, finished.point.value);

    repaint();
}

void AutomationLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    // The first click of a double-click on empty space has just added this one.
    if (addedByFirstClick || e.mods.isPopupMenu())
        return;

    if (const auto index = findPointAt (e.position); index >= 0)
    {
        drag.reset();
        automation::removePoint (commands, *parameter, index);
    }
}

//==============================================================================
AutomationLaneHeader::AutomationLaneHeader (EditCommands& c, te::AudioTrack& t, te::AutomatableParameter& p)
    : commands (c),
      track (&t),
      plugin (p.getPlugin()),
      parameter (&p)
{
    for (auto* label : { &name, &value })
    {
        widgets::style (*label, fonts::caption(), Token::text);
        label->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
    }

    widgets::style (value, fonts::digits (12.0f), Token::secondaryText);
    value.setJustificationType (juce::Justification::centredRight);

    enableButton.setTooltip ("Switch this automation on or off");
    enableButton.onClick = [this] { automation::setEnabled (commands, *parameter, ! automation::isEnabled (*parameter)); };

    // Closing the lane deletes this header, but not until the timeline updates later.
    closeButton.onClick = [this] { automation::setLaneShown (*track, *parameter, false); };

    for (juce::Button* button : { (juce::Button*) &enableButton, (juce::Button*) &closeButton })
    {
        widgets::keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    parameter->addListener (this);
    refresh();
}

AutomationLaneHeader::~AutomationLaneHeader()
{
    parameter->removeListener (this);
}

void AutomationLaneHeader::refresh()
{
    const auto isMixerParameter = automation::getMixerParameters (*track).contains (parameter.get());
    const auto isEnabled = automation::isEnabled (*parameter);

    name.setText ((isMixerParameter ? juce::String() : plugin->getName() + ": ") + automation::getName (*parameter),
                  juce::dontSendNotification);
    value.setText (describeValue (*parameter, parameter->getCurrentValue()), juce::dontSendNotification);

    enableButton.setButtonText (isEnabled ? "On" : "Off");
    enableButton.setTitle ("Automation");
    enableButton.setToggleState (isEnabled && automation::hasPoints (*parameter), juce::dontSendNotification);
    enableButton.setEnabled (automation::hasPoints (*parameter));
}

void AutomationLaneHeader::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
    g.setColour (trackColours::get (*track).withMultipliedAlpha (0.55f));
    g.fillRect (0, 0, 6, getHeight() - 2);
    g.setColour (palette::canvas());
    g.fillRect (0, getHeight() - 2, getWidth(), 2);
    g.setColour (palette::border());
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    g.setColour (palette::mutedText());
    icons::draw (g, icons::automation(), juce::Rectangle<float> (14.0f, 7.0f, 16.0f, 20.0f), 13.0f);
}

void AutomationLaneHeader::resized()
{
    auto area = getLocalBounds().withTrimmedBottom (2).withTrimmedLeft (14).withTrimmedRight (6).reduced (0, 6);

    auto top = area.removeFromTop (20).withTrimmedLeft (22);
    closeButton.setBounds (top.removeFromRight (18).withSizeKeepingCentre (18, 18));
    name.setBounds (top);

    auto bottom = area.removeFromBottom (18);
    enableButton.setBounds (bottom.removeFromLeft (40));
    value.setBounds (bottom.withTrimmedRight (2));
}
