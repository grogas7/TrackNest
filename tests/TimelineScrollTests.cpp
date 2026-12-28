#include "FakeDevice.h"
#include "TestEdit.h"
#include "TestMouse.h"

#include "../src/StoredView.h"
#include "../src/TimelineView.h"

#include <cmath>

namespace te = tracktion;

/** Moves the view with made-up mouse events, at 100 pixels per second. */
class TimelineScrollTests final : public juce::UnitTest
{
public:
    TimelineScrollTests() : UnitTest ("Timeline scrolling", "TrackNest") {}

    void runTest() override
    {
        testScale();
        testEdgeSpeed();
        testMoveToStart();
        testMoveRight();
        testTrimming();
        testSeveral();
        testWhenNotToScroll();
        testViewMovesDuringDrag();
        testPanning();
        testPanningLeavesTheRestAlone();
        testWheel();
        testWhilePlaying();
    }

private:
    static constexpr int kRow = 40;     // Somewhere in the first track.

    template <typename Type>
    static Type* find (juce::Component& parent, const std::function<bool (Type&)>& isIt = nullptr)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* found = dynamic_cast<Type*> (child); found != nullptr && (isIt == nullptr || isIt (*found)))
                return found;

            if (auto* found = find<Type> (*child, isIt))
                return found;
        }

        return nullptr;
    }

    /** The timeline as the app has it, starting at some second. */
    struct Timeline
    {
        Timeline (TestEdit& e, double firstVisibleSecond)
            : t (e)
        {
            StoredView { 100.0, firstVisibleSecond, 0 }.store (*t.edit);
            view = std::make_unique<TimelineView> (t.commands);
            view->setSize (1000, 400);
            lanes = find<TrackArea> (*view);
            ruler = find<TimeRuler> (*view);
        }

        StoredView get() const
        {
            view->storeView();
            return *StoredView::load (*t.edit);
        }

        double getFirstSecond() const                   { return get().firstVisibleSecond; }
        double secondAt (int x) const                   { return getFirstSecond() + x / get().pixelsPerSecond; }

        ClipComponent& componentFor (te::Clip& clip) const
        {
            return *find<ClipComponent> (*lanes, [&clip] (auto& component) { return &component.getClip() == &clip; });
        }

        /** Where a clip is drawn, in seconds. */
        double shownStart (te::Clip& clip) const        { return secondAt (componentFor (clip).getX()); }
        double shownEnd (te::Clip& clip) const          { return secondAt (componentFor (clip).getRight()); }

        /** Presses a button on something in the lanes, which listen to the clips themselves. */
        TestMouse press (juce::Component& target, juce::Point<int> from, juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier, int numClicks = 1) const
        {
            if (dynamic_cast<ClipComponent*> (&target) != nullptr)
                return { *lanes, target, { lanes, view.get() }, from, mods, numClicks };

            return { *lanes, target, { view.get() }, from, mods, numClicks };
        }

        void hold (double seconds) const
        {
            for (int i = 0; i < juce::roundToInt (seconds * 60.0); ++i)
                lanes->scrollAtEdge (1.0 / 60.0);
        }

        TestEdit& t;
        std::unique_ptr<TimelineView> view;
        TrackArea* lanes = nullptr;
        TimeRuler* ruler = nullptr;
    };

    static double startOf (te::Clip& clip)              { return clip.getPosition().getStart().inSeconds(); }
    static double endOf (te::Clip& clip)                { return clip.getPosition().getEnd().inSeconds(); }

    void expectNear (double actual, double expected, const juce::String& what, double error = 0.0001)
    {
        expectWithinAbsoluteError (actual, expected, error, what);
    }

    //==============================================================================
    void testScale()
    {
        beginTest ("From the mouse to time and back, wherever the view is");
        TimelineScale scale { 50.0, 8.0 };
        expectNear (scale.xToSecond (100.0), 10.0, "in the view");
        expectNear (scale.xToSecond (-500.0), -2.0, "before the start, to measure with");
        expectNear (scale.xToTime (-500.0).inSeconds(), 0.0, "but there is no such time");

        scale.firstVisibleSecond = scale.getFirstSecondFor (10.0, 25.0);
        expectNear (scale.firstVisibleSecond, 9.5, "first second");
        expectNear (scale.xToSecond (25.0), 10.0, "is where it was put");

        beginTest ("Tracktion keeps clips from starting before zero");
        TestEdit t;
        auto& clip = t.addTone (0, 1.0);
        clip.setStart (te::TimePosition::fromSeconds (-3.0), false, true);
        expectNear (startOf (clip), 0.0, "start");
        expectNear (endOf (clip), 2.0, "end");
    }

    void testEdgeSpeed()
    {
        beginTest ("Near an edge the view scrolls, faster the closer it is");
        constexpr auto zone = EdgeScroll::kZoneWidth;
        constexpr auto width = 800.0;
        EdgeScroll scroll;
        scroll.start();
        expectEquals (scroll.moveTo (400.0, width), 0.0);
        expectEquals (scroll.moveTo (zone, width), 0.0);
        expectEquals (scroll.moveTo (width - zone, width), 0.0);
        expectNear (scroll.moveTo (zone - 1.0, width), -EdgeScroll::kSpeedPerPixel, "one pixel into the left zone");
        expectNear (scroll.moveTo (width - zone + 1.0, width), EdgeScroll::kSpeedPerPixel, "one pixel into the right one");
        expectNear (scroll.moveTo (zone / 2.0, width) * 2.0, scroll.moveTo (0.0, width), "in proportion");
        expect (scroll.moveTo (-20.0, width) < scroll.moveTo (0.0, width), "faster beyond the edge");
        expectEquals (scroll.moveTo (-5000.0, width), -EdgeScroll::kMaxSpeed);
        expectEquals (scroll.moveTo (5000.0, width), EdgeScroll::kMaxSpeed);

        beginTest ("Something picked up near an edge can go away from it");
        scroll.start();
        expectEquals (scroll.moveTo (10.0, width), 0.0);
        expectEquals (scroll.moveTo (15.0, width), 0.0);
        expectNear (scroll.moveTo (12.0, width), -3.0 * EdgeScroll::kSpeedPerPixel, "but back towards it counts");
        expectEquals (scroll.moveTo (200.0, width), 0.0);
        expectNear (scroll.moveTo (15.0, width), (15.0 - zone) * EdgeScroll::kSpeedPerPixel, "as it does after having been away");

        beginTest ("A narrow view keeps a middle that does not scroll");
        scroll.start();
        expectEquals (scroll.moveTo (20.0, 40.0), 0.0);
        expectEquals (scroll.moveTo (10.0, 40.0), 0.0);
        expect (scroll.moveTo (9.0, 40.0) < 0.0);
    }

    //==============================================================================
    void testMoveToStart()
    {
        TestEdit t;
        t.addTone (0, 12.0);
        t.edit->getUndoManager().clearUndoHistory();
        auto& clip = t.clip (0, 0);
        Timeline timeline (t, 11.0);

        beginTest ("A clip held at the left edge takes the view along, and stays under the mouse");
        auto mouse = timeline.press (timeline.componentFor (clip), { 150, kRow });      // Half a second into the clip.
        mouse.moveTo ({ 80, kRow });
        timeline.hold (0.5);
        expectNear (timeline.getFirstSecond(), 11.0, "not near the edge yet");

        const auto getHeaders = [&] { return timeline.view->createComponentSnapshot ({ 0, 120, metrics::trackHeaderWidth, 200 }); };
        const auto headers = getHeaders();

        mouse.moveTo ({ 5, kRow });
        auto previous = timeline.getFirstSecond();
        auto isUnderMouse = true, isMoving = true;

        while (timeline.getFirstSecond() > 0.6)
        {
            timeline.hold (0.1);
            const auto now = timeline.getFirstSecond();
            isMoving = isMoving && now < previous;
            isUnderMouse = isUnderMouse && std::abs (timeline.shownStart (clip) - juce::jmax (0.0, timeline.secondAt (5) - 0.5)) < 0.011;
            previous = now;

            if (! isMoving)
                break;
        }

        expect (isMoving, "keeps going");
        expect (isUnderMouse);
        expectNear (startOf (clip), 12.0, "the project does not change until the mouse is let go");

        beginTest ("At time zero both stop, with the clip in view");
        timeline.hold (2.0);
        expectEquals (timeline.getFirstSecond(), 0.0);
        expectEquals (timeline.componentFor (clip).getX(), 0);
        mouse.moveTo ({ -300, kRow });
        timeline.hold (1.0);
        expectEquals (timeline.getFirstSecond(), 0.0);
        expectEquals (timeline.componentFor (clip).getX(), 0);
        expectEquals (timeline.componentFor (clip).getWidth(), 200);

        beginTest ("Clips stay out of the column with the names");
        expect (! timeline.lanes->isPaintingUnclipped() && ! timeline.componentFor (clip).isPaintingUnclipped());
        expect (timeline.lanes->getX() >= find<TrackHeader> (*timeline.view)->getRight());
        const auto headersNow = getHeaders();
        auto isSame = true;

        for (int y = 0; y < headers.getHeight(); ++y)
            for (int x = 0; x < headers.getWidth(); ++x)
                isSame = isSame && headers.getPixelAt (x, y) == headersNow.getPixelAt (x, y);

        expect (isSame);

        beginTest ("Letting go stops it, and all of it is one step to undo");
        mouse.letGo();
        expectNear (startOf (clip), 0.0, "start");
        expectNear (endOf (clip), 2.0, "end");
        t.commands.undo();
        expectNear (startOf (t.clip (0, 0)), 12.0, "undone");
        expect (! t.commands.canUndo());
        t.commands.redo();
        expectNear (startOf (t.clip (0, 0)), 0.0, "redone");
    }

    void testMoveRight()
    {
        beginTest ("A clip held at the right edge goes as far as the user likes, to another track too");
        TestEdit t;
        t.addTone (0, 1.0);
        auto& clip = t.clip (0, 0);
        Timeline timeline (t, 0.0);
        const auto edge = timeline.lanes->getWidth() - 4;

        auto mouse = timeline.press (timeline.componentFor (clip), { 150, kRow });
        mouse.moveTo ({ edge, kRow + metrics::trackHeight });
        timeline.hold (6.0);
        expect (timeline.getFirstSecond() > 20.0);
        expectNear (timeline.shownStart (clip), timeline.secondAt (edge) - 0.5, "under the mouse", 0.011);

        const auto expected = timeline.secondAt (edge) - 0.5;
        mouse.letGo();
        const auto first = timeline.getFirstSecond();
        timeline.hold (1.0);
        expectEquals (timeline.getFirstSecond(), first, "nothing left to scroll for");
        expectEquals (t.numClips (1), 1);
        expectNear (startOf (t.clip (1, 0)), expected, "start");
        t.commands.undo();
        expectNear (startOf (t.clip (0, 0)), 1.0, "undone");

        beginTest ("Snapping still applies");
        timeline.lanes->refresh();
        timeline.view->setSnapping (true);
        StoredView before = timeline.get();
        auto second = timeline.press (timeline.componentFor (t.clip (0, 0)),
                                      { juce::roundToInt ((1.33 - before.firstVisibleSecond) * before.pixelsPerSecond), kRow });
        second.moveTo ({ 300, kRow });
        second.moveTo ({ 3, kRow });
        timeline.hold (0.25);
        second.moveTo ({ 317, kRow });
        second.letGo();
        const auto beats = startOf (t.clip (0, 0)) * 2.0;       // 120 of them in a minute.
        expectNear (beats * 4.0, std::round (beats * 4.0), "on a line");
        expect (startOf (t.clip (0, 0)) != 1.0);
    }

    void testTrimming()
    {
        TestEdit t;
        t.addTone (0, 12.0);
        auto& clip = t.clip (0, 0);
        t.commands.trimClipStart (clip, te::TimePosition::fromSeconds (13.0));

        beginTest ("The start of a clip can be trimmed past the edge, as far as there is audio");
        {
            Timeline timeline (t, 12.8);
            auto mouse = timeline.press (timeline.componentFor (clip), { 22, kRow });
            mouse.moveTo ({ -60, kRow });
            timeline.hold (2.0);
            expectNear (timeline.shownStart (clip), 12.0, "start", 0.011);
            expectNear (timeline.getFirstSecond(), 12.0 - EdgeScroll::kZoneWidth / 100.0, "stops where the edge can be seen");
            mouse.letGo();
            expectNear (startOf (clip), 12.0, "start");
            expectNear (endOf (clip), 14.0, "end");
        }

        beginTest ("So can the end");
        t.commands.trimClipEnd (clip, te::TimePosition::fromSeconds (13.0));
        {
            Timeline timeline (t, 13.1 - 6.0);
            const auto width = timeline.lanes->getWidth();
            expect (width > 590 && width < 640, "or the numbers here have to change");
            auto mouse = timeline.press (timeline.componentFor (clip), { 588, kRow });
            mouse.moveTo ({ width + 60, kRow });
            timeline.hold (2.0);
            expectNear (timeline.shownEnd (clip), 14.0, "end", 0.011);
            expectNear (timeline.secondAt (width), 14.0 + EdgeScroll::kZoneWidth / 100.0, "stops where the edge can be seen");
            mouse.letGo();
            expectNear (startOf (clip), 12.0, "start");
            expectNear (endOf (clip), 14.0, "end");
            t.commands.undo();
            expectNear (endOf (clip), 13.0, "one step");
        }
    }

    void testSeveral()
    {
        beginTest ("When another selected clip is at zero, the view does not leave the dragged one behind");
        TestEdit t;
        t.addTone (0, 20.0);
        t.addTone (1, 1.0);
        t.commands.getSelection().addToSelection (t.clip (0, 0));
        Timeline timeline (t, 19.5);
        auto mouse = timeline.press (timeline.componentFor (t.clip (0, 0)), { 100, kRow });
        mouse.moveTo ({ 2, kRow });
        timeline.hold (5.0);
        expectNear (timeline.shownStart (t.clip (0, 0)), 19.0, "start", 0.011);
        expectNear (timeline.getFirstSecond(), 19.0 - EdgeScroll::kZoneWidth / 100.0, "first second");
        mouse.letGo();
        expectNear (startOf (t.clip (0, 0)), 19.0, "one");
        expectNear (startOf (t.clip (1, 0)), 0.0, "the other");
    }

    void testWhenNotToScroll()
    {
        TestEdit t;
        t.addTone (0, 10.0);
        auto& clip = t.clip (0, 0);
        Timeline timeline (t, 10.0);

        beginTest ("A click near the edge does not scroll");
        auto click = timeline.press (timeline.componentFor (clip), { 10, kRow });
        timeline.hold (0.5);
        click.letGo();
        expectEquals (timeline.getFirstSecond(), 10.0);

        beginTest ("Nor does taking a clip away from the edge");
        auto mouse = timeline.press (timeline.componentFor (clip), { 10, kRow });
        mouse.moveTo ({ 20, kRow });
        timeline.hold (0.5);
        expectEquals (timeline.getFirstSecond(), 10.0);
        expectNear (timeline.shownStart (clip), 10.1, "start", 0.011);

        beginTest ("A clip that is deleted in the middle of a drag ends it");
        mouse.moveTo ({ 300, kRow });
        mouse.moveTo ({ 0, kRow });
        timeline.hold (0.1);
        t.commands.deleteSelectedClips();
        timeline.lanes->refresh();
        const auto first = timeline.getFirstSecond();
        expect (first < 10.0);
        timeline.hold (0.5);
        expectEquals (timeline.getFirstSecond(), first);
        mouse.letGo();
        expectEquals (t.numClips (0), 0);
    }

    void testViewMovesDuringDrag()
    {
        beginTest ("Zooming in the middle of a drag leaves the clip under the mouse as well");
        TestEdit t;
        t.addTone (0, 2.0);
        auto& clip = t.clip (0, 0);
        Timeline timeline (t, 0.0);
        auto mouse = timeline.press (timeline.componentFor (clip), { 250, kRow });
        mouse.moveTo ({ 300, kRow });
        timeline.view->zoom (0.5);
        expectNear (timeline.shownStart (clip), timeline.secondAt (300) - 0.5, "start", 0.021);
        mouse.letGo();
        expectNear (startOf (clip), timeline.secondAt (300) - 0.5, "start");
    }

    //==============================================================================
    static juce::ModifierKeys middle()                  { return juce::ModifierKeys::middleButtonModifier; }

    void testPanning()
    {
        TestEdit t;
        t.addTone (0, 11.0);

        for (int i = 0; i < 10; ++i)
            t.commands.addTrack();

        Timeline timeline (t, 10.0);
        auto& lanes = *timeline.lanes;

        beginTest ("Dragging with the middle button moves the view the other way, by as much");
        auto mouse = timeline.press (lanes, { 400, 200 }, middle());
        expect (lanes.getMouseCursor() == juce::MouseCursor::DraggingHandCursor);
        mouse.moveTo ({ 550, 200 });
        expectNear (timeline.getFirstSecond(), 8.5, "to the right");
        mouse.moveTo ({ 300, 200 });
        expectNear (timeline.getFirstSecond(), 11.0, "to the left");
        expectNear (timeline.secondAt (300), 14.0, "what was taken hold of is still under the mouse");

        beginTest ("It stops at time zero, and goes on from there when the mouse is back");
        mouse.moveTo ({ 3000, 200 });
        expectEquals (timeline.getFirstSecond(), 0.0);
        mouse.moveTo ({ 400, 200 });
        expectNear (timeline.getFirstSecond(), 10.0, "back");
        mouse.letGo();
        expect (lanes.getMouseCursor() == juce::MouseCursor::NormalCursor);
        mouse.moveTo ({ 100, 200 });
        expectNear (timeline.getFirstSecond(), 10.0, "let go");

        beginTest ("Up and down as well, no further than the tracks go");
        // Positions are relative to the lanes, which move, so the mouse has to go by the timeline here.
        const auto at = [&] (int x, int y) { return juce::Point<int> (metrics::trackHeaderWidth + x, 200 + y); };
        TestMouse upDown (*timeline.view, lanes, { timeline.view.get() }, at (300, 0), middle());
        upDown.moveTo (at (310, -90));
        expectEquals (timeline.get().top, 90);
        expectNear (timeline.getFirstSecond(), 9.9, "both at once");
        upDown.moveTo (at (300, -30));
        expectEquals (timeline.get().top, 30);
        upDown.moveTo (at (300, 500));
        expectEquals (timeline.get().top, 0);
        upDown.moveTo (at (300, -5000));
        const auto lowest = timeline.get().top;
        expectEquals (lowest, lanes.getHeight() - find<juce::Viewport> (*timeline.view)->getHeight());
        upDown.moveTo (at (300, 0));
        upDown.letGo();
        expectEquals (timeline.get().top, 0);

        beginTest ("From a clip, the ruler and the rows of the master");
        auto& component = timeline.componentFor (t.clip (0, 0));
        component.setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        auto onClip = timeline.press (component, { 200, kRow }, middle());
        expect (component.getMouseCursor() == juce::MouseCursor::DraggingHandCursor);
        onClip.moveTo ({ 260, kRow });
        onClip.letGo();
        expectNear (timeline.getFirstSecond(), 9.4, "on a clip");
        expect (component.getMouseCursor() == juce::MouseCursor::LeftRightResizeCursor, "the one it had");

        TestMouse onRuler (*timeline.ruler, *timeline.ruler, { timeline.view.get() }, { 100, 30 }, middle());
        onRuler.moveTo ({ 60, 330 });
        onRuler.letGo();
        expectNear (timeline.getFirstSecond(), 9.8, "on the ruler");
        expectEquals (timeline.get().top, 0, "only sideways from there");

        auto& master = *find<GlobalRows> (*timeline.view);
        TestMouse onMaster (master, master, { timeline.view.get() }, { metrics::trackHeaderWidth + 50, 30 }, middle());
        onMaster.moveTo ({ metrics::trackHeaderWidth + 70, 30 });
        onMaster.letGo();
        expectNear (timeline.getFirstSecond(), 9.6, "on the master");

        TestMouse onName (master, master, { timeline.view.get() }, { 20, 30 }, middle());
        onName.moveTo ({ 120, 30 });
        onName.letGo();
        expectNear (timeline.getFirstSecond(), 9.6, "its name is no part of the timeline");
    }

    void testPanningLeavesTheRestAlone()
    {
        beginTest ("The middle button does not select, move, draw or add anything");
        TestEdit t;
        t.addTone (0, 1.0);
        auto& first = t.clip (0, 0);
        t.commands.setCurrentTrack (t.track (1));
        t.edit->getUndoManager().clearUndoHistory();
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        automation::setLaneShown (t.track (0), volume, true);
        t.movePlayhead (3.0);
        const auto loop = t.edit->getTransport().getLoopRange();
        Timeline timeline (t, 0.0);
        auto& lanes = *timeline.lanes;
        auto& lane = *find<AutomationLane> (lanes);
        auto numEdited = 0;
        lanes.onEditNotes = [&] { ++numEdited; };

        for (int numClicks = 1; numClicks <= 2; ++numClicks)
        {
            for (auto* target : { (juce::Component*) &lanes, (juce::Component*) &timeline.componentFor (first), (juce::Component*) &lane })
            {
                auto mouse = timeline.press (*target, { 150, target == &lane ? metrics::trackHeight + 20 : kRow }, middle(), numClicks);

                if (numClicks == 1)
                {
                    mouse.moveTo ({ 100, kRow });
                    mouse.moveTo ({ 150, kRow });
                }

                mouse.letGo();
            }

            for (auto* target : { (juce::Component*) timeline.ruler, (juce::Component*) find<GlobalRows> (*timeline.view) })
            {
                // On the ruler that would be the playhead, or the loop on the strip above it.
                for (const auto y : { 5, 30 })
                {
                    TestMouse mouse (*target, *target, { timeline.view.get() }, { 300, y }, middle(), numClicks);
                    mouse.moveTo ({ 340, y });
                    mouse.moveTo ({ 300, y });
                    mouse.letGo();
                }
            }
        }

        expect (t.commands.getSelection().isSelected (first), "still selected");
        expectEquals (t.commands.getSelectedClips().size(), 1);
        expect (t.commands.isCurrent (t.track (1)));
        expect (! t.commands.canUndo());
        expectNear (startOf (first), 1.0, "start");
        expectEquals (t.numClips (0) + t.numClips (1), 1);
        expectEquals (volume.getCurve().getNumPoints(), 0);
        expectEquals (numEdited, 0);
        expectNear (t.edit->getTransport().getPosition().inSeconds(), 3.0, "playhead");
        expect (t.edit->getTransport().getLoopRange() == loop);

        beginTest ("The left button still does");
        auto box = timeline.press (lanes, { 390, kRow });
        box.moveTo ({ 250, kRow + 10 });
        expect (t.commands.getSelection().isSelected (first), "in the box");
        expectEquals (timeline.getFirstSecond(), 0.0);
        box.letGo();
        auto click = timeline.press (lanes, { 390, kRow });
        click.letGo();
        expect (t.commands.getSelectedClips().isEmpty());
    }

    void testWheel()
    {
        beginTest ("The wheel still zooms with Ctrl and scrolls with Shift");
        TestEdit t;
        Timeline timeline (t, 10.0);
        auto& lanes = *timeline.lanes;
        const auto visible = lanes.getWidth() / 100.0;

        TestMouse::turnWheel (lanes, { 200, kRow }, juce::ModifierKeys::shiftModifier, 0.0f, 0.5f);
        expectNear (timeline.getFirstSecond(), 10.0 - visible * 0.25, "shift");
        TestMouse::turnWheel (lanes, { 200, kRow }, {}, -0.5f, 0.0f);
        expectNear (timeline.getFirstSecond(), 10.0, "a wheel that goes sideways");
        TestMouse::turnWheel (lanes, { 200, kRow }, juce::ModifierKeys::commandModifier, 0.0f, 0.5f);
        expectNear (timeline.get().pixelsPerSecond, 200.0, "zoom");
        expectNear (timeline.secondAt (200), 12.0, "around the mouse");
        TestMouse::turnWheel (lanes, { 200, kRow }, {}, 0.0f, 0.5f);
        expectNear (timeline.secondAt (200), 12.0, "without either, that is for the tracks");
    }

    void testWhilePlaying()
    {
        beginTest ("While playing, scrolling away from the playhead does not jump back to it");
        TestEdit t;
        t.addTone (0, 12.0);
        FakeDevice device (t.engine);
        auto& transport = t.edit->getTransport();
        transport.ensureContextAllocated (true);
        t.movePlayhead (13.0);
        transport.play (false);
        device.run (0.3);
        expect (transport.isPlaying());
        expect (transport.getCurrentPlaybackContext()->getPosition().inSeconds() > 13.0);

        auto& clip = t.clip (0, 0);
        Timeline timeline (t, 11.0);
        auto mouse = timeline.press (timeline.componentFor (clip), { 150, kRow });
        mouse.moveTo ({ 0, kRow });

        for (int i = 0; i < 60 && timeline.getFirstSecond() > 0.0; ++i)
        {
            const auto before = timeline.getFirstSecond();
            timeline.hold (0.1);
            device.run (0.01);

            if (timeline.getFirstSecond() >= before)
                break;
        }

        expectEquals (timeline.getFirstSecond(), 0.0);
        expect (transport.isPlaying(), "and playing goes on");
        mouse.letGo();
        expectNear (startOf (clip), 0.0, "start");

        beginTest ("Nor does panning");
        auto pan = timeline.press (*timeline.lanes, { 500, 200 }, middle());
        pan.moveTo ({ 100, 200 });
        expectNear (timeline.getFirstSecond(), 4.0, "right");
        pan.moveTo ({ 450, 200 });
        expectNear (timeline.getFirstSecond(), 0.5, "left");
        pan.letGo();
        transport.stop (false, false);
    }
};

static TimelineScrollTests timelineScrollTests;
