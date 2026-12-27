#pragma once

#include "Automation.h"
#include "Icons.h"
#include "TimelineScale.h"

#include <optional>

/** Draws and edits the automation curve of one parameter.

    Click to add a point, drag to move it, right-click or double-click to delete it. As
    with clips, a drag changes the Edit once, when the mouse is let go.
*/
class AutomationLane final : public juce::Component,
                             private tracktion::AutomatableParameter::Listener
{
public:
    AutomationLane (EditCommands&, tracktion::Track&, tracktion::AutomatableParameter&, const TimelineScale&);
    ~AutomationLane() override;

    tracktion::AutomatableParameter& getParameter() const   { return *parameter; }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Point
    {
        tracktion::TimePosition time;
        float value = 0;
    };

    /** The point being dragged. A new one is not in the curve yet. */
    struct Drag
    {
        int index = 0;
        bool isNew = false, hasMoved = false;
        Point point;
        tracktion::TimeRange limits;
        juce::Point<float> grabOffset;
    };

    // With the point being dragged where it is now. Reading one takes a while, and a curve can
    // have thousands, so look up the ones that are needed instead of going through them all.
    int getNumPoints() const;
    Point getPoint (int index) const;
    int findFirstPointFrom (tracktion::TimePosition) const;

    juce::Point<float> toScreen (Point) const;
    float valueToY (float) const;
    float yToValue (float) const;
    tracktion::TimePosition snapTime (float x, juce::ModifierKeys) const;
    int findPointAt (juce::Point<float>) const;

    void currentValueChanged (tracktion::AutomatableParameter&) override;
    void curveHasChanged (tracktion::AutomatableParameter&) override       { repaint(); }

    EditCommands& commands;
    tracktion::Track::Ptr track;
    tracktion::Plugin::Ptr plugin;      // A parameter does not keep its plugin alive.
    tracktion::AutomatableParameter::Ptr parameter;
    const TimelineScale& scale;

    std::optional<Drag> drag;
    int hoveredPoint = -1;
    bool addedByFirstClick = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutomationLane)
};

/** The name, value and switches at the left of a lane. */
class AutomationLaneHeader final : public juce::Component,
                                   private tracktion::AutomatableParameter::Listener
{
public:
    AutomationLaneHeader (EditCommands&, tracktion::Track&, tracktion::AutomatableParameter&);
    ~AutomationLaneHeader() override;

    tracktion::AutomatableParameter& getParameter() const   { return *parameter; }
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void currentValueChanged (tracktion::AutomatableParameter&) override    { refresh(); }
    void curveHasChanged (tracktion::AutomatableParameter&) override        { refresh(); }

    EditCommands& commands;
    tracktion::Track::Ptr track;
    tracktion::Plugin::Ptr plugin;
    tracktion::AutomatableParameter::Ptr parameter;

    juce::Label name, value;
    juce::TextButton enableButton;
    IconButton closeButton { "Hide automation lane", icons::eye(), IconButton::Style::flat };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutomationLaneHeader)
};
