#include "TestEdit.h"

#include "../src/AutomationLane.h"
#include "../src/ClipOverlap.h"
#include "../src/NoteGrid.h"
#include "../src/TimeGrid.h"
#include "../src/TimeRuler.h"
#include "../src/TrackArea.h"

namespace te = tracktion;

/** Snapping, selecting with a box, clips on top of each other, and copying to other projects. */
class EditingTests final : public juce::UnitTest
{
public:
    EditingTests() : UnitTest ("Editing", "TrackNest") {}

    void runTest() override
    {
        testGrid();
        testSnapping();
        testBox();
        testOverlaps();
        testOtherProject();
        testNotes();
    }

private:
    static te::TimePosition at (double s)           { return te::TimePosition::fromSeconds (s); }

    void expectClip (te::Clip& clip, double start, double end, double offset, const juce::String& what = {})
    {
        const auto position = clip.getPosition();
        expectWithinAbsoluteError (position.getStart().inSeconds(), start, 0.0001, what + " start");
        expectWithinAbsoluteError (position.getEnd().inSeconds(), end, 0.0001, what + " end");
        expectWithinAbsoluteError (position.getOffset().inSeconds(), offset, 0.0001, what + " offset");
    }

    /** Presses, moves and lets go, with positions relative to the parent. */
    static void drag (juce::Component& parent, juce::Component& target, juce::Point<int> from, juce::Point<int> to, int extraFlags = 0)
    {
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        const auto makeEvent = [&] (juce::Point<int> point)
        {
            return juce::MouseEvent (source, target.getLocalPoint (&parent, point).toFloat(), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | extraFlags),
                                     1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, target.getLocalPoint (&parent, from).toFloat(), now, 1, from != to);
        };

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

    //==============================================================================
    void testGrid()
    {
        beginTest ("Snapping finds the nearest line that is drawn");
        TestEdit t;
        TimelineScale scale;                                // 100 pixels a second: lines every eighth note, 0.25 s
        auto& tempo = t.edit->tempoSequence;
        const auto snapped = [&] (double time, int flags = 0) { return timeGrid::snap (scale, tempo, at (time), juce::ModifierKeys (flags)).inSeconds(); };

        expectWithinAbsoluteError (snapped (1.13), 1.13, 0.0001, "off");
        scale.isSnapping = true;
        expectWithinAbsoluteError (snapped (1.13), 1.25, 0.0001);
        expectWithinAbsoluteError (snapped (1.12), 1.0, 0.0001);
        expectWithinAbsoluteError (snapped (0.05), 0.0, 0.0001);
        expectWithinAbsoluteError (snapped (1.13, juce::ModifierKeys::altModifier), 1.13, 0.0001, "Alt lets go of it");

        scale.pixelsPerSecond = 1000.0;
        expectWithinAbsoluteError (snapped (1.13), 1.125, 0.0001, "finer when zoomed in");
        scale.pixelsPerSecond = 10.0;                       // Lines every four bars, 8 s
        expectWithinAbsoluteError (snapped (11.0), 8.0, 0.0001, "coarser when zoomed out");
        expectWithinAbsoluteError (snapped (1000.3), 1000.0, 0.0001, "far along");

        scale.pixelsPerSecond = 100.0;
        scale.firstVisibleSecond = 50.0;
        expectWithinAbsoluteError (snapped (1.13), 1.25, 0.0001, "whatever part is in view");
        t.commands.setTempo (60.0);
        expectWithinAbsoluteError (snapped (1.4), 1.5, 0.0001, "and at another tempo");
    }

    void testSnapping()
    {
        beginTest ("Clips stop at the grid when moved and trimmed");
        TestEdit t;
        TimelineScale scale;
        scale.isSnapping = true;
        TrackArea area (t.commands, scale);
        area.setSize (1000, 400);
        t.addTone (0, 1.1);
        drag (area, componentFor (area, t.clip (0, 0)), { 200, 40 }, { 252, 40 });
        expectClip (t.clip (0, 0), 1.5, 3.5, 0.0, "moved");
        drag (area, componentFor (area, t.clip (0, 0)), { 200, 40 }, { 213, 40 }, juce::ModifierKeys::altModifier);
        expectClip (t.clip (0, 0), 1.63, 3.63, 0.0, "with Alt");
        t.commands.undo();
        drag (area, componentFor (area, t.clip (0, 0)), { 152, 40 }, { 210, 40 });
        expectClip (t.clip (0, 0), 2.0, 3.5, 0.5, "start trimmed");
        drag (area, componentFor (area, t.clip (0, 0)), { 348, 40 }, { 285, 40 });
        expectClip (t.clip (0, 0), 2.0, 2.75, 0.5, "end trimmed");

        beginTest ("Several clips keep their distance");
        auto& second = t.addTone (1, 4.13);
        t.commands.getSelection().addToSelection (t.clip (0, 0));
        drag (area, componentFor (area, t.clip (0, 0)), { 240, 40 }, { 290, 40 });
        expectClip (t.clip (0, 0), 2.5, 3.25, 0.5);
        expectClip (second, 4.63, 6.63, 0.0);

        beginTest ("So do automation points and the loop");
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        AutomationLane lane (t.commands, t.track (0), volume, scale);
        lane.setSize (1000, 60);
        drag (lane, lane, { 110, 30 }, { 110, 30 });
        expectWithinAbsoluteError (volume.getCurve().getPointTime (0).inSeconds(), 1.0, 0.0001);
        drag (lane, lane, { 100, 30 }, { 217, 20 });
        expectWithinAbsoluteError (volume.getCurve().getPointTime (0).inSeconds(), 2.25, 0.0001);
        TimeRuler ruler (t.edit->getTransport(), scale);
        ruler.setSize (1000, 38);
        drag (ruler, ruler, { 212, 5 }, { 590, 5 });
        expectWithinAbsoluteError (t.edit->getTransport().getLoopRange().getStart().inSeconds(), 2.0, 0.0001);
        expectWithinAbsoluteError (t.edit->getTransport().getLoopRange().getEnd().inSeconds(), 6.0, 0.0001);
    }

    void testBox()
    {
        beginTest ("Dragging over empty space selects the clips it touches");
        TestEdit t;
        TimelineScale scale;
        TrackArea area (t.commands, scale);
        area.setSize (1000, 400);
        auto& first = t.addTone (0, 1.0);
        auto& second = t.addTone (1, 2.0);
        auto& third = t.addTone (1, 7.0);
        area.refresh();
        const auto isSelected = [&t] (te::Clip& clip) { return t.commands.getSelection().isSelected (clip); };

        drag (area, area, { 20, 10 }, { 250, 40 + metrics::trackHeight });
        expect (isSelected (first) && isSelected (second) && ! isSelected (third));
        drag (area, area, { 950, 150 }, { 750, 90 });
        expect (! isSelected (first) && ! isSelected (second) && isSelected (third), "in any direction, and instead of the last ones");
        drag (area, area, { 20, 10 }, { 150, 30 }, juce::ModifierKeys::shiftModifier);
        expect (isSelected (first) && ! isSelected (second) && isSelected (third), "or as well with Shift");
        drag (area, area, { 500, 10 }, { 520, 20 });
        expect (t.commands.getSelectedClips().isEmpty(), "none of them");
        expectEquals (t.numClips (0) + t.numClips (1), 3, "nothing has moved");
    }

    //==============================================================================
    void testOverlaps()
    {
        beginTest ("A clip put on top of another takes its place");
        TestEdit t;
        auto& under = t.addTone (0, 2.0);                   // 2 to 4
        auto& moved = t.addTone (1, 0.0);
        t.commands.getSelection().selectOnly (moved);
        t.commands.moveSelectedClips (te::TimeDuration::fromSeconds (3.0), -1);
        expectEquals (t.numClips (0), 2);
        expectClip (under, 2.0, 3.0, 0.0, "its end is cut back");
        t.commands.undo();
        expectClip (under, 2.0, 4.0, 0.0, "one undo brings it back");
        expectEquals (t.numClips (1), 1);

        t.commands.getSelection().selectOnly (t.clip (1, 0));
        t.commands.moveSelectedClips (te::TimeDuration::fromSeconds (0.5), -1);
        expectClip (under, 2.5, 4.0, 0.5, "or its start, and what is left stays where it was");
        t.commands.undo();

        beginTest ("In the middle of a longer one it leaves both ends");
        t.commands.trimClipStart (t.clip (1, 0), at (0.5));
        t.commands.trimClipEnd (t.clip (1, 0), at (1.0));   // Half a second long
        t.commands.getSelection().selectOnly (t.clip (1, 0));
        t.commands.moveSelectedClips (te::TimeDuration::fromSeconds (2.0), -1);
        expectEquals (t.numClips (0), 3);
        expectClip (t.clip (0, 0), 2.0, 2.5, 0.0);
        expectClip (t.clip (0, 1), 2.5, 3.0, 0.5);
        expectClip (t.clip (0, 2), 3.0, 4.0, 1.0);
        t.commands.undo();
        expectEquals (t.numClips (0), 1);
        expectClip (t.clip (0, 0), 2.0, 4.0, 0.0);

        beginTest ("One that is covered goes");
        t.movePlayhead (1.9);
        t.commands.getSelection().selectOnly (t.clip (0, 0));
        t.commands.trimClipStart (t.clip (0, 0), at (2.5));
        t.commands.setCurrentTrack (t.track (0));
        t.commands.importFiles ({ t.tone }, &t.track (0), at (2.25));
        expectEquals (t.numClips (0), 1);
        expectClip (t.clip (0, 0), 2.25, 4.25, 0.0);

        beginTest ("Trimming, pasting and duplicating do the same, and clips that touch are left alone");
        TestEdit o;
        o.addTone (0, 0.0);
        o.commands.trimClipEnd (o.clip (0, 0), at (1.0));
        o.addTone (0, 1.0);
        expectClip (o.clip (0, 0), 0.0, 1.0, 0.0);
        o.commands.trimClipEnd (o.clip (0, 0), at (1.5));
        expectClip (o.clip (0, 1), 1.5, 3.0, 0.5, "trimmed over");
        o.commands.getSelection().selectOnly (o.clip (0, 0));
        o.commands.duplicateSelectedClips();
        expectEquals (o.numClips (0), 2);
        expectClip (o.clip (0, 1), 1.5, 3.0, 0.0, "duplicated over");

        beginTest ("Audio and MIDI do not get in each other's way");
        TestEdit m;
        m.addTone (0, 0.0);
        auto* notes = m.commands.insertMidiClip (m.track (0), at (0.0));
        expectEquals (m.numClips (0), 2);
        m.commands.getSelection().selectOnly (*notes);
        m.commands.moveSelectedClips (te::TimeDuration::fromSeconds (1.0), 0);
        expectEquals (m.numClips (0), 2);

        beginTest ("An empty MIDI clip goes behind the one that is there");
        TestEdit e;
        e.commands.insertMidiClip (e.track (0), at (0.0));      // Two bars, 0 to 4 s
        auto* next = e.commands.insertMidiClip (e.track (0), at (2.5));
        expectEquals (e.numClips (0), 2);
        expectClip (*next, 4.0, 8.0, 0.0);
    }

    //==============================================================================
    void testOtherProject()
    {
        beginTest ("Clips can be copied from one project to another");
        const auto clipboard = std::make_shared<Clipboard>();
        TestEdit a, b;
        EditCommands from (*a.edit, clipboard), to (*b.edit, clipboard);
        expect (! to.canPaste());

        // Trimmed audio two beats before notes on the next track, at 120 BPM.
        from.importFiles ({ a.tone }, &a.track (0), at (1.0));
        from.trimClipStart (a.clip (0, 0), at (1.5));
        auto* notes = from.insertMidiClip (a.track (1), at (2.0));
        notes->getSequence().addNote (64, te::BeatPosition::fromBeats (3.0), te::BeatDuration::fromBeats (1.0), 77, 0, nullptr);
        from.trimClipStart (*notes, at (2.5));
        from.getSelection().selectOnly (a.clip (0, 0));
        from.getSelection().addToSelection (*notes);
        from.copySelectedClips();

        to.setTempo (60.0);
        b.movePlayhead (10.0);
        expect (to.canPaste());
        to.paste();
        expectEquals (b.numClips (0), 1);
        expectEquals (b.numClips (1), 1);

        if (b.numClips (0) != 1 || b.numClips (1) != 1)
            return;

        expectClip (b.clip (0, 0), 10.0, 11.5, 0.5, "audio keeps its speed");
        expect (b.clip (0, 0).getSourceFileReference().getFile() == a.tone, "and its file");
        expectWithinAbsoluteError (b.clip (1, 0).getPosition().getStart().inSeconds(), 12.0, 0.001, "still two beats later");
        auto* pasted = dynamic_cast<te::MidiClip*> (&b.clip (1, 0));
        expect (pasted != nullptr && pasted->getSequence().getNumNotes() == 1);
        expectWithinAbsoluteError (pasted->getLengthInBeats().inBeats(), 7.0, 0.001);
        expectWithinAbsoluteError (pasted->getSequence().getNote (0)->getEditStartTime (*pasted).inSeconds(), 14.0, 0.001, "at the new tempo");
        expectEquals (pasted->getSequence().getNote (0)->getVelocity(), 77);
        to.undo();
        expectEquals (b.numClips (0) + b.numClips (1), 0, "one step");

        beginTest ("Recordings of the other project come along when the new one is saved");
        const auto source = a.folder.getChildFile ("Source.tracktionedit"), target = b.folder.getChildFile ("Target.tracktionedit");
        const auto recording = projectFile::getRecordingsFolder (source).getChildFile ("2026-12-27 12-00-00.wav");
        recording.getParentDirectory().createDirectory();
        a.tone.copyFileTo (recording);
        expect (projectFile::write (*a.edit, source, {}).wasOk());
        from.importFiles ({ recording }, &a.track (0), at (20.0));
        from.copySelectedClips();
        to.paste();
        expect (projectFile::write (*b.edit, target, {}).wasOk());
        expect (projectFile::getRecordingsFolder (target).getChildFile (recording.getFileName()).existsAsFile());
    }

    //==============================================================================
    void testNotes()
    {
        beginTest ("Notes can be copied, cut, pasted and duplicated");
        TestEdit t;
        auto* clip = t.commands.insertMidiClip (t.track (0), at (0.0));     // 8 beats
        auto& sequence = clip->getSequence();
        NoteGrid grid (t.commands);
        grid.setClip (clip);
        grid.setSnap (0.5);
        const auto add = [&sequence] (int pitch, double start, double length)
        {
            sequence.addNote (pitch, te::BeatPosition::fromBeats (start), te::BeatDuration::fromBeats (length), 50 + pitch % 12, 0, nullptr);
        };
        const auto expectNote = [&] (int index, int pitch, double start, double length)
        {
            auto* note = sequence.getNote (index);
            expect (note != nullptr);

            if (note != nullptr)
            {
                expectEquals (note->getNoteNumber(), pitch);
                expectWithinAbsoluteError (note->getStartBeat().inBeats(), start, 0.001);
                expectWithinAbsoluteError (note->getLengthBeats().inBeats(), length, 0.001);
            }
        };
        const auto press = [&grid] (char key) { return grid.keyPressed (juce::KeyPress (key, juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0)); };

        add (60, 0.0, 0.4);
        add (64, 0.6, 0.5);
        t.edit->getUndoManager().clearUndoHistory();
        expect (press ('d') && ! t.commands.canUndo(), "with nothing selected there is nothing to do");
        grid.selectAll();
        expect (press ('d'));
        expectEquals (sequence.getNumNotes(), 4);
        expectNote (2, 60, 1.5, 0.4);
        expectNote (3, 64, 2.1, 0.5);
        expectEquals (sequence.getNote (3)->getVelocity(), 54);
        expectEquals (grid.getNumSelected(), 2, "the copies are selected");
        expect (press ('d'));
        expectNote (4, 60, 3.0, 0.4);
        t.commands.undo();
        t.commands.undo();
        expectEquals (sequence.getNumNotes(), 2, "one step each");

        grid.refresh();
        grid.selectAll();
        expect (press ('c'));
        t.movePlayhead (2.6);                               // Beat 5.2
        expect (press ('v'));
        expectEquals (sequence.getNumNotes(), 4);
        expectNote (2, 60, 5.0, 0.4);
        expectNote (3, 64, 5.6, 0.5);

        beginTest ("Notes that do not fit into the clip are left out");
        t.movePlayhead (3.76);                              // Beat 7.5
        expect (press ('v'));
        expectEquals (sequence.getNumNotes(), 5);
        expectNote (4, 60, 7.5, 0.4);
        t.commands.undo();
        t.commands.undo();

        beginTest ("They go to other clips too, also of other projects");
        grid.refresh();
        grid.selectAll();
        expect (press ('x'));
        expectEquals (sequence.getNumNotes(), 0);
        auto* other = t.commands.insertMidiClip (t.track (1), at (8.0));
        grid.setClip (other);
        t.movePlayhead (0.0);
        expect (press ('v'), "with the playhead elsewhere, to the start");
        expectEquals (other->getSequence().getNumNotes(), 2);
        expectWithinAbsoluteError (other->getSequence().getNote (1)->getStartBeat().inBeats(), 0.6, 0.001);
        t.commands.undo();
        t.commands.undo();
        t.commands.undo();
        expectEquals (sequence.getNumNotes(), 2);
        expect (t.numClips (0) == 1 && ! t.commands.canUndo(), "the clip itself was never touched");
    }
};

static EditingTests editingTests;
