#include "TestEdit.h"

#include "../src/DarkLookAndFeel.h"
#include "../src/TimeRuler.h"
#include "../src/TrackArea.h"

namespace te = tracktion;

/** Drives the timeline with made-up mouse events, at 100 pixels per second. */
class TimelineMouseTests final : public juce::UnitTest
{
public:
    TimelineMouseTests() : UnitTest ("Timeline mouse", "TrackNest") {}

    void runTest() override
    {
        testDragging();
        testSelecting();
        testRuler();
    }

private:
    /** Presses, moves and lets go, with positions relative to the parent. */
    static void drag (juce::Component& parent, juce::Component& target, juce::Point<int> from, juce::Point<int> to,
                      juce::ModifierKeys modifiers = {})
    {
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        const auto down = modifiers.withFlags (juce::ModifierKeys::leftButtonModifier);

        // Worked out each time, as the target moves with the mouse.
        const auto makeEvent = [&] (juce::Point<int> point)
        {
            return juce::MouseEvent (source, target.getLocalPoint (&parent, point).toFloat(), down,
                                     1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now,
                                     target.getLocalPoint (&parent, from).toFloat(), now, 1, from != to);
        };

        // The timeline listens to its clips, and gets its own events directly.
        parent.mouseDown (makeEvent (from));

        if (from != to)
        {
            parent.mouseDrag (makeEvent (from + (to - from) / 2));
            parent.mouseDrag (makeEvent (to));
        }

        parent.mouseUp (makeEvent (to));
    }

    static juce::Component& componentFor (TrackArea& area, te::Clip& clip)
    {
        area.refresh();

        for (auto* child : area.getChildren())
            if (auto* component = dynamic_cast<ClipComponent*> (child); component != nullptr && &component->getClip() == &clip)
                return *component;

        jassertfalse;
        return area;
    }

    void expectTimes (te::Clip& clip, double start, double end)
    {
        expectWithinAbsoluteError (clip.getPosition().getStart().inSeconds(), start, 0.0001, "start");
        expectWithinAbsoluteError (clip.getPosition().getEnd().inSeconds(), end, 0.0001, "end");
    }

    void testDragging()
    {
        TestEdit t;
        TimelineScale scale;
        TrackArea area (t.commands, scale);
        area.setSize (1000, 400);

        beginTest ("Drag a clip in time and to the next track");
        t.addTone (0, 1.0);
        drag (area, componentFor (area, t.clip (0, 0)), { 200, 40 }, { 350, 40 + metrics::trackHeight });
        expectEquals (t.numClips (1), 1);
        expectTimes (t.clip (1, 0), 2.5, 4.5);
        t.commands.undo();
        expectEquals (t.numClips (0), 1);
        expectTimes (t.clip (0, 0), 1.0, 3.0);

        beginTest ("A clip cannot leave the timeline");
        drag (area, componentFor (area, t.clip (0, 0)), { 200, 40 }, { -900, -500 });
        expectTimes (t.clip (0, 0), 0.0, 2.0);
        t.commands.undo();
        drag (area, componentFor (area, t.clip (0, 0)), { 200, 40 }, { 200, 5000 });
        expectEquals (t.numClips (1), 1, "stops at the last track");
        t.commands.undo();

        beginTest ("Drag the edges to trim");
        drag (area, componentFor (area, t.clip (0, 0)), { 102, 40 }, { 152, 40 });
        expectTimes (t.clip (0, 0), 1.5, 3.0);
        drag (area, componentFor (area, t.clip (0, 0)), { 298, 40 }, { 248, 40 });
        expectTimes (t.clip (0, 0), 1.5, 2.5);
        drag (area, componentFor (area, t.clip (0, 0)), { 248, 40 }, { 900, 40 });
        expectTimes (t.clip (0, 0), 1.5, 3.0);

        beginTest ("A tiny movement is a click, not a drag");
        const auto couldRedo = t.commands.canRedo();
        drag (area, componentFor (area, t.clip (0, 0)), { 200, 40 }, { 202, 41 });
        expectTimes (t.clip (0, 0), 1.5, 3.0);
        expect (t.commands.canRedo() == couldRedo);
    }

    void testSelecting()
    {
        beginTest ("Click, shift-click and click away");
        TestEdit t;
        TimelineScale scale;
        TrackArea area (t.commands, scale);
        area.setSize (1000, 400);

        t.addTone (0, 0.0);
        t.addTone (1, 3.0);
        auto& first = t.clip (0, 0);
        auto& second = t.clip (1, 0);
        const auto lowerLane = 40 + metrics::trackHeight;
        const juce::ModifierKeys shift (juce::ModifierKeys::shiftModifier);

        drag (area, componentFor (area, first), { 50, 40 }, { 50, 40 });
        expectEquals (t.commands.getSelectedClips().size(), 1);
        expect (t.commands.getSelection().isSelected (first));
        expect (t.commands.getCurrentTrack() == &t.track (0));

        drag (area, componentFor (area, second), { 350, lowerLane }, { 350, lowerLane }, shift);
        expectEquals (t.commands.getSelectedClips().size(), 2);

        beginTest ("Dragging one of several moves them all");
        drag (area, componentFor (area, first), { 50, 40 }, { 150, 40 });
        expectTimes (t.clip (0, 0), 1.0, 3.0);
        expectTimes (t.clip (1, 0), 4.0, 6.0);

        beginTest ("Clicking one of several selects just that one");
        drag (area, componentFor (area, t.clip (0, 0)), { 150, 40 }, { 150, 40 });
        expectEquals (t.commands.getSelectedClips().size(), 1);

        drag (area, area, { 900, 40 }, { 900, 40 });
        expect (t.commands.getSelectedClips().isEmpty());
    }

    void testRuler()
    {
        TestEdit t;
        TimelineScale scale;
        auto& transport = t.edit->getTransport();
        TimeRuler ruler (transport, scale);
        ruler.setSize (1000, 38);

        beginTest ("Click the ruler to move the playhead");
        drag (ruler, ruler, { 250, 30 }, { 250, 30 });
        expectWithinAbsoluteError (transport.getPosition().inSeconds(), 2.5, 0.0001);

        beginTest ("Drag along the strip to set the loop, in either direction");
        drag (ruler, ruler, { 600, 5 }, { 200, 5 });
        expectWithinAbsoluteError (transport.getLoopRange().getStart().inSeconds(), 2.0, 0.0001);
        expectWithinAbsoluteError (transport.getLoopRange().getEnd().inSeconds(), 6.0, 0.0001);

        beginTest ("Drag one end of the loop");
        drag (ruler, ruler, { 599, 5 }, { 400, 5 });
        expectWithinAbsoluteError (transport.getLoopRange().getStart().inSeconds(), 2.0, 0.0001);
        expectWithinAbsoluteError (transport.getLoopRange().getEnd().inSeconds(), 4.0, 0.0001);
        expect (! t.commands.canUndo(), "the transport is not part of the undo history");
    }
};

static TimelineMouseTests timelineMouseTests;
