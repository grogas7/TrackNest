#include "TestEdit.h"

#include "../src/AutomationLane.h"
#include "../src/ParameterSlider.h"
#include "../src/Routing.h"
#include "../src/TrackRows.h"

namespace te = tracktion;

class AutomationTests final : public juce::UnitTest
{
public:
    AutomationTests() : UnitTest ("Automation", "TrackNest") {}

    void runTest() override
    {
        testUndo();
        testSound();
        testLanes();
        testMouse();
        testDrawing();
    }

private:
    static te::TimePosition seconds (double s)      { return te::TimePosition::fromSeconds (s); }

    void testUndo()
    {
        beginTest ("Points can be added, moved and removed, each as one undo step");
        TestEdit t;
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        const auto& curve = volume.getCurve();
        const auto original = volume.getCurrentValue();

        automation::addPoint (t.commands, volume, seconds (1.0), 0.5f);
        expectEquals (curve.getNumPoints(), 1);
        expectWithinAbsoluteError (volume.getCurrentValue(), 0.5f, 0.001f, "takes the value of the point");
        t.commands.undo();
        expectEquals (curve.getNumPoints(), 0);
        expectWithinAbsoluteError (volume.getCurrentValue(), original, 0.001f, "the fader goes back");
        expect (t.commands.canRedo());
        t.commands.redo();
        expectEquals (curve.getNumPoints(), 1);
        expectWithinAbsoluteError (volume.getCurrentValue(), 0.5f, 0.001f);

        automation::addPoint (t.commands, volume, seconds (3.0), 0.1f);
        t.movePlayhead (2.0);
        automation::followCurves (*t.edit);
        expectWithinAbsoluteError (volume.getCurrentValue(), 0.3f, 0.001f, "halfway along a straight line");

        automation::movePoint (t.commands, volume, 1, seconds (3.0), 0.3f);
        expectWithinAbsoluteError (curve.getPointValue (1), 0.3f, 0.001f);
        expectWithinAbsoluteError (volume.getCurrentValue(), 0.4f, 0.001f);
        t.commands.undo();
        expectWithinAbsoluteError (curve.getPointValue (1), 0.1f, 0.001f);
        expectWithinAbsoluteError (volume.getCurrentValue(), 0.3f, 0.001f);

        automation::removePoint (t.commands, volume, 0);
        expectEquals (curve.getNumPoints(), 1);
        t.commands.undo();
        expectEquals (curve.getNumPoints(), 2);

        beginTest ("Automation can be switched off and on");
        ParameterSlider slider (t.commands);
        slider.setParameter (&volume);
        expect (! slider.isEnabled(), "the fader follows");
        automation::setEnabled (t.commands, volume, false);
        expect (! automation::isEnabled (volume));
        expect (slider.isEnabled(), "the fader is free");
        t.commands.undo();
        expect (automation::isEnabled (volume));
        expect (! slider.isEnabled());

        beginTest ("Undoing everything brings back the first value");
        while (t.commands.canUndo())
            t.commands.undo();

        expectEquals (curve.getNumPoints(), 0);
        expectWithinAbsoluteError (volume.getCurrentValue(), original, 0.001f);
    }

    void testSound()
    {
        beginTest ("Volume automation is heard");
        TestEdit t;
        t.addTone (0, 0.0);
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        const auto level = t.getPeakDb (t.render(), 0.1, 0.3);
        const auto down = te::decibelsToVolumeFaderPosition (-20.0f);

        automation::addPoint (t.commands, volume, seconds (0.5), volume.getCurrentValue());
        automation::addPoint (t.commands, volume, seconds (1.5), down);
        auto audio = t.render();
        expectWithinAbsoluteError (t.getPeakDb (audio, 0.1, 0.3), level, 0.2f, "before the first point");
        expectWithinAbsoluteError (t.getPeakDb (audio, 1.6, 1.9), level - 20.0f, 0.2f, "after the last");
        const auto middle = t.getPeakDb (audio, 0.95, 1.05);
        expect (middle < level - 5.0f && middle > level - 15.0f, "on the way");

        automation::setEnabled (t.commands, volume, false);
        volume.setParameter (te::decibelsToVolumeFaderPosition (0.0f), juce::sendNotification);
        expectWithinAbsoluteError (t.getPeakDb (t.render(), 1.6, 1.9), level, 0.2f, "switched off");

        beginTest ("Automation of a plugin and of a send is heard");
        TestEdit p;
        p.addTone (0, 0.0);
        auto synth = p.edit->getPluginCache().createNewPlugin (te::LowPassPlugin::xmlTypeName, {});
        p.track (0).pluginList.insertPlugin (synth, 0, nullptr);
        auto& cutoff = *dynamic_cast<te::LowPassPlugin&> (*synth).frequency;
        automation::addPoint (p.commands, cutoff, seconds (0.8), cutoff.getValueRange().getEnd());
        automation::addPoint (p.commands, cutoff, seconds (1.0), cutoff.getValueRange().getStart());
        audio = p.render();
        expect (p.getPeakDb (audio, 1.5, 1.9) < p.getPeakDb (audio, 0.2, 0.7) - 20.0f, "the filter closes");

        while (p.commands.canUndo())
            p.commands.undo();

        p.addTone (0, 0.0);
        synth->removeFromParent();
        auto& bus = *p.commands.addReturnTrack();
        p.commands.addSend (p.track (0), bus);
        auto& send = *routing::getSends (p.track (0)).getFirst();
        p.commands.setPreFader (p.track (0), send, true);
        p.track (0).getVolumePlugin()->setVolumeDb (-100.0f);
        automation::addPoint (p.commands, *send.gain, seconds (0.9), 0.0f);
        automation::addPoint (p.commands, *send.gain, seconds (1.0), te::decibelsToVolumeFaderPosition (0.0f));
        audio = p.render();
        expect (p.getPeakDb (audio, 0.2, 0.7) < -90.0f, "no send yet");
        expect (p.getPeakDb (audio, 1.2, 1.8) > -30.0f, "then it comes in");
    }

    void testLanes()
    {
        beginTest ("Lanes are remembered with the track");
        TestEdit t;
        auto& track = t.track (0);
        auto& volume = *track.getVolumePlugin()->volParam;
        auto& pan = *track.getVolumePlugin()->panParam;
        const auto canUndo = t.commands.canUndo();
        automation::setLaneShown (track, volume, true);
        automation::setLaneShown (track, pan, true);
        expectEquals (automation::getShownLanes (track).size(), 2);
        expect (t.commands.canUndo() == canUndo, "showing a lane is not an edit");

        const TrackRows rows (t.commands.getTracks());
        const auto second = metrics::trackHeight + 2 * metrics::automationLaneHeight;
        expectEquals (rows.getTop (1), second);
        expectEquals (rows.getIndexAt (second - 1), 0);
        expectEquals (rows.getIndexAt (second), 1);
        expectEquals (rows.getIndexAt (rows.getTotalHeight()), 2);
        expectEquals (rows.getIndexAt (-20), 0);

        t.commands.removeTrack (track);
        t.commands.undo();
        expectEquals (automation::getShownLanes (t.track (0)).size(), 2, "after removing the track and undoing");

        automation::setLaneShown (t.track (0), *automation::getShownLanes (t.track (0)).getFirst(), false);
        expectEquals (automation::getShownLanes (t.track (0)).size(), 1);
    }

    void testMouse()
    {
        beginTest ("Clicking and dragging in a lane");
        TestEdit t;
        TimelineScale scale;
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        const auto& curve = volume.getCurve();
        AutomationLane lane (t.commands, t.track (0), volume, scale);
        lane.setSize (1000, 60);

        drag (lane, { 100, 30 }, { 100, 30 });
        expectEquals (curve.getNumPoints(), 1);
        expectWithinAbsoluteError (curve.getPointTime (0).inSeconds(), 1.0, 0.001);
        expectWithinAbsoluteError (curve.getPointValue (0), 0.5f, 0.02f);

        drag (lane, { 300, 30 }, { 400, -50 });
        expectEquals (curve.getNumPoints(), 2, "added and dragged in one go");
        expectWithinAbsoluteError (curve.getPointTime (1).inSeconds(), 4.0, 0.001);
        expectWithinAbsoluteError (curve.getPointValue (1), 1.0f, 0.001f, "stops at the top");
        t.commands.undo();
        expectEquals (curve.getNumPoints(), 1, "as one step");
        t.commands.redo();

        drag (lane, { 400, 7 }, { 50, 53 });
        expectWithinAbsoluteError (curve.getPointTime (1).inSeconds(), 1.0, 0.001, "cannot pass its neighbour");
        expectWithinAbsoluteError (curve.getPointValue (1), 0.0f, 0.001f);
        t.commands.undo();
        expectWithinAbsoluteError (curve.getPointTime (1).inSeconds(), 4.0, 0.001);

        drag (lane, { 400, 7 }, { 400, 7 }, juce::ModifierKeys::rightButtonModifier);
        expectEquals (curve.getNumPoints(), 1, "right-click deletes");
        drag (lane, { 700, 30 }, { 700, 30 }, juce::ModifierKeys::rightButtonModifier);
        expectEquals (curve.getNumPoints(), 1, "but only a point");
    }

    static juce::MouseEvent makeEvent (juce::Component& target, juce::Point<int> from, juce::Point<int> to,
                                       int button = juce::ModifierKeys::leftButtonModifier)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), to.toFloat(), juce::ModifierKeys (button),
                 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, from.toFloat(), now, 1, from != to };
    }

    static void drag (juce::Component& target, juce::Point<int> from, juce::Point<int> to,
                      int button = juce::ModifierKeys::leftButtonModifier)
    {
        target.mouseDown (makeEvent (target, from, from, button));

        if (from != to)
        {
            target.mouseDrag (makeEvent (target, from, from + (to - from) / 2, button));
            target.mouseDrag (makeEvent (target, from, to, button));
        }

        target.mouseUp (makeEvent (target, from, to, button));
    }

    /** What the playhead does: it has a narrow strip of the lane drawn again and again. */
    static int countDifferences (AutomationLane& lane)
    {
        const auto draw = [&lane] (int stripWidth)
        {
            juce::Image image (juce::Image::ARGB, lane.getWidth(), lane.getHeight(), true, juce::SoftwareImageType());

            for (int x = 0; x < lane.getWidth(); x += stripWidth)
            {
                juce::Graphics g (image);
                g.reduceClipRegion (x, 0, stripWidth, lane.getHeight());
                lane.paint (g);
            }

            return image;
        };

        const auto whole = draw (lane.getWidth()), parts = draw (7);
        auto numDifferent = 0;

        for (int y = 0; y < lane.getHeight(); ++y)
        {
            for (int x = 0; x < lane.getWidth(); ++x)
            {
                const auto a = whole.getPixelAt (x, y), b = parts.getPixelAt (x, y);

                if (std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()) > 12)
                    ++numDifferent;
            }
        }

        return numDifferent;
    }

    void testDrawing()
    {
        beginTest ("A lane drawn in strips looks the same as one drawn at once");
        TestEdit t;
        TimelineScale scale;
        auto& volume = *t.track (0).getVolumePlugin()->volParam;

        for (int i = 0; i < 300; ++i)
            volume.getCurve().addPoint (te::TimePosition::fromSeconds (1.0 + i * 0.35), 0.1f + 0.3f * (float) (i % 4), 0.0f, nullptr);

        AutomationLane lane (t.commands, t.track (0), volume, scale);
        lane.setSize (600, 60);

        for (const auto pixels : { 3.0, 40.0, 900.0 })
        {
            for (const auto start : { 0.0, 0.8, 50.0, 104.0, 500.0 })
            {
                scale.pixelsPerSecond = pixels;
                scale.firstVisibleSecond = start;
                expectEquals (countDifferences (lane), 0, juce::String (pixels) + " pixels per second from " + juce::String (start));
            }
        }

        beginTest ("Also while a point is being dragged");
        scale.pixelsPerSecond = 100.0;
        scale.firstVisibleSecond = 20.0;
        const auto numPoints = volume.getCurve().getNumPoints();

        // Between two points, which are 35 pixels apart here.
        lane.mouseDown (makeEvent (lane, { 322, 50 }, { 322, 50 }));
        lane.mouseDrag (makeEvent (lane, { 322, 50 }, { 318, 40 }));
        expectEquals (countDifferences (lane), 0, "a new one");
        lane.mouseUp (makeEvent (lane, { 322, 50 }, { 318, 40 }));
        expectEquals (volume.getCurve().getNumPoints(), numPoints + 1);
        expectEquals (countDifferences (lane), 0, "once it is there");

        lane.mouseDown (makeEvent (lane, { 318, 40 }, { 318, 40 }));
        lane.mouseDrag (makeEvent (lane, { 318, 40 }, { 312, 10 }));
        expectEquals (countDifferences (lane), 0, "one that was there");
        lane.mouseUp (makeEvent (lane, { 318, 40 }, { 312, 10 }));
        expectEquals (volume.getCurve().getNumPoints(), numPoints + 1, "moved, not added");

        beginTest ("Also if the curve gets shorter in the meantime");
        scale.firstVisibleSecond = 104.0;       // The last points, with room behind them.
        lane.mouseDown (makeEvent (lane, { 400, 30 }, { 400, 30 }));

        while (volume.getCurve().getNumPoints() > 5)
            volume.getCurve().removePoint (5, nullptr);

        expectEquals (countDifferences (lane), 0);
        scale.firstVisibleSecond = 0.0;
        expectEquals (countDifferences (lane), 0);
        lane.mouseUp (makeEvent (lane, { 400, 30 }, { 400, 30 }));
        expectEquals (volume.getCurve().getNumPoints(), 6);
    }
};

static AutomationTests automationTests;
