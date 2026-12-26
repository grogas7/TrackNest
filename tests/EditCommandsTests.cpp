#include "TestEdit.h"

namespace te = tracktion;

class EditCommandsTests final : public juce::UnitTest
{
public:
    EditCommandsTests() : UnitTest ("Edit commands", "TrackNest") {}

    void runTest() override
    {
        testImport();
        testMove();
        testTrim();
        testSplitAndDelete();
        testCopyAndPaste();
        testTracks();
    }

private:
    static te::TimeDuration seconds (double s)      { return te::TimeDuration::fromSeconds (s); }
    static te::TimePosition at (double s)           { return te::TimePosition::fromSeconds (s); }

    void expectClip (te::Clip& clip, double start, double end, double offset)
    {
        const auto position = clip.getPosition();
        expectWithinAbsoluteError (position.getStart().inSeconds(), start, 0.0001, "start");
        expectWithinAbsoluteError (position.getEnd().inSeconds(), end, 0.0001, "end");
        expectWithinAbsoluteError (position.getOffset().inSeconds(), offset, 0.0001, "offset");
    }

    void testImport()
    {
        beginTest ("Import, undo and redo");
        TestEdit t;
        expect (! t.commands.canUndo(), "a new Edit has nothing to undo");

        expect (t.commands.importFiles ({ t.tone, t.tone }, &t.track (0), at (1.0)).wasOk());
        expectEquals (t.numClips (0), 2);
        expectClip (t.clip (0, 0), 1.0, 3.0, 0.0);
        expectClip (t.clip (0, 1), 3.0, 5.0, 0.0);
        expectEquals (t.commands.getSelectedClips().size(), 2);

        t.commands.undo();
        expectEquals (t.numClips (0), 0, "one undo removes both");
        expect (t.commands.getSelectedClips().isEmpty());
        expect (! t.commands.canUndo());

        t.commands.redo();
        expectEquals (t.numClips (0), 2);
        expectClip (t.clip (0, 1), 3.0, 5.0, 0.0);

        beginTest ("Import skips what it cannot read");
        const auto notAudio = t.folder.getChildFile ("broken.wav");
        notAudio.replaceWithText ("this is not audio");
        const auto result = t.commands.importFiles ({ notAudio }, &t.track (1), at (0.0));
        expect (result.failed());
        expect (result.getErrorMessage().contains ("broken.wav"));
        expectEquals (t.numClips (1), 0);

        beginTest ("Import without a track adds one");
        expect (t.commands.importFiles ({ t.tone }, nullptr, at (0.0)).wasOk());
        expectEquals (t.commands.getTracks().size(), 3);
        t.commands.undo();
        expectEquals (t.commands.getTracks().size(), 2, "one undo removes the clip and its track");
    }

    void testMove()
    {
        beginTest ("Move in time and to another track");
        TestEdit t;
        t.addTone (0, 1.0);

        t.commands.moveSelectedClips (seconds (2.5), 1);
        expectEquals (t.numClips (0), 0);
        expectEquals (t.numClips (1), 1);
        expectClip (t.clip (1, 0), 3.5, 5.5, 0.0);
        expect (t.commands.getSelection().isSelected (t.clip (1, 0)), "still selected on the new track");

        t.commands.undo();
        expectEquals (t.numClips (0), 1);
        expectEquals (t.numClips (1), 0);
        expectClip (t.clip (0, 0), 1.0, 3.0, 0.0);
        expect (t.commands.getSelection().isSelected (t.clip (0, 0)), "still selected after undo");

        t.commands.redo();
        expectClip (t.clip (1, 0), 3.5, 5.5, 0.0);

        beginTest ("Move several together");
        TestEdit m;
        auto& first = m.addTone (0, 0.0);
        auto& second = m.addTone (0, 4.0);
        m.commands.getSelection().selectOnly (first);
        m.commands.getSelection().addToSelection (second);
        m.commands.moveSelectedClips (seconds (1.0), 1);
        expectEquals (m.numClips (1), 2);
        expectClip (m.clip (1, 0), 1.0, 3.0, 0.0);
        expectClip (m.clip (1, 1), 5.0, 7.0, 0.0);
        m.commands.undo();
        expectEquals (m.numClips (0), 2, "one undo moves both back");
    }

    void testTrim()
    {
        beginTest ("Trim keeps the audio in place");
        TestEdit t;
        auto& clip = t.addTone (0, 1.0);

        t.commands.trimClipStart (clip, at (1.5));
        expectClip (clip, 1.5, 3.0, 0.5);
        t.commands.trimClipEnd (clip, at (2.5));
        expectClip (clip, 1.5, 2.5, 0.5);

        beginTest ("Trim stops at the ends of the source");
        t.commands.trimClipStart (clip, at (0.0));
        expectClip (clip, 1.0, 2.5, 0.0);
        t.commands.trimClipEnd (clip, at (60.0));
        expectClip (clip, 1.0, 3.0, 0.0);
        t.commands.trimClipEnd (clip, at (0.0));
        expect (clip.getPosition().getLength() > te::TimeDuration(), "never trimmed to nothing");

        beginTest ("Trims undo one at a time");
        t.commands.undo();
        expectClip (clip, 1.0, 3.0, 0.0);
        t.commands.undo();
        expectClip (clip, 1.0, 2.5, 0.0);
        t.commands.undo();
        t.commands.undo();
        t.commands.undo();
        expectClip (clip, 1.0, 3.0, 0.0);
    }

    void testSplitAndDelete()
    {
        beginTest ("Split at the playhead");
        TestEdit t;
        t.addTone (0, 1.0);
        t.movePlayhead (1.75);
        t.commands.splitAtPlayhead();

        expectEquals (t.numClips (0), 2);
        expectClip (t.clip (0, 0), 1.0, 1.75, 0.0);
        expectClip (t.clip (0, 1), 1.75, 3.0, 0.75);
        expect (t.clip (0, 0).itemID != t.clip (0, 1).itemID);

        t.commands.undo();
        expectEquals (t.numClips (0), 1);
        expectClip (t.clip (0, 0), 1.0, 3.0, 0.0);

        beginTest ("Split with nothing selected uses the current track");
        t.commands.getSelection().deselectAll();
        t.commands.splitAtPlayhead();
        expectEquals (t.numClips (0), 2);
        t.commands.undo();

        beginTest ("Split away from any clip does nothing");
        t.movePlayhead (10.0);
        const auto couldRedo = t.commands.canRedo();
        t.commands.splitAtPlayhead();
        expectEquals (t.numClips (0), 1);
        expect (t.commands.canRedo() == couldRedo, "no empty undo step");

        beginTest ("Delete");
        t.commands.getSelection().selectOnly (t.clip (0, 0));
        t.commands.deleteSelectedClips();
        expectEquals (t.numClips (0), 0);
        t.commands.undo();
        expectEquals (t.numClips (0), 1);
        expectClip (t.clip (0, 0), 1.0, 3.0, 0.0);
    }

    void testCopyAndPaste()
    {
        beginTest ("Paste at the playhead on the current track");
        TestEdit t;
        auto& original = t.addTone (0, 1.0);
        t.commands.trimClipStart (original, at (1.5));
        t.commands.copySelectedClips();
        t.movePlayhead (6.0);
        t.commands.setCurrentTrack (t.track (1));
        t.commands.paste();

        expectEquals (t.numClips (0), 1);
        expectEquals (t.numClips (1), 1);
        expectClip (t.clip (1, 0), 6.0, 7.5, 0.5);
        expect (t.clip (1, 0).itemID != original.itemID);
        expect (t.commands.getSelection().isSelected (t.clip (1, 0)), "the copy is selected");
        t.commands.undo();
        expectEquals (t.numClips (1), 0);

        beginTest ("Pasting past the last track adds one");
        TestEdit p;
        auto& top = p.addTone (0, 0.0);
        auto& below = p.addTone (1, 1.0);
        p.commands.getSelection().selectOnly (top);
        p.commands.getSelection().addToSelection (below);
        p.commands.copySelectedClips();
        p.movePlayhead (5.0);
        p.commands.setCurrentTrack (p.track (1));
        p.commands.paste();
        expectEquals (p.commands.getTracks().size(), 3);
        expectClip (p.clip (1, 1), 5.0, 7.0, 0.0);
        expectClip (p.clip (2, 0), 6.0, 8.0, 0.0);
        p.commands.undo();
        expectEquals (p.commands.getTracks().size(), 2);

        beginTest ("What Tracktion tidies up after a step belongs to that step");
        {
            TestEdit own;
            own.addTone (0, 0.0);

            // With a message loop running, Tracktion moves a new clip in front of the plugins.
            auto state = own.track (0).state;
            state.moveChild (state.indexOf (own.clip (0, 0).state), 0, &own.edit->getUndoManager());
            own.commands.undo();
            expectEquals (own.numClips (0), 0, "one undo removes the clip");
            expect (! own.commands.canUndo());
        }

        beginTest ("Cut");
        p.commands.getSelection().selectOnly (p.clip (0, 0));
        p.commands.cutSelectedClips();
        expectEquals (p.numClips (0), 0);
        expect (p.commands.canPaste());
        p.commands.undo();
        expectEquals (p.numClips (0), 1);

        beginTest ("Duplicate follows straight on");
        TestEdit d;
        d.addTone (0, 1.0);
        d.commands.duplicateSelectedClips();
        d.commands.duplicateSelectedClips();
        expectEquals (d.numClips (0), 3);
        expectClip (d.clip (0, 1), 3.0, 5.0, 0.0);
        expectClip (d.clip (0, 2), 5.0, 7.0, 0.0);
        d.commands.undo();
        expectEquals (d.numClips (0), 2);
    }

    void testTracks()
    {
        beginTest ("Add, rename and remove tracks");
        TestEdit t;
        t.commands.addTrack();
        expectEquals (t.commands.getTracks().size(), 3);
        expect (t.commands.getCurrentTrack() == &t.track (2), "a new track becomes the current one");

        t.commands.renameTrack (t.track (0), "Drums");
        expectEquals (t.track (0).getName(), juce::String ("Drums"));
        t.commands.undo();
        expect (t.track (0).getName() != "Drums");
        t.commands.redo();

        t.addTone (0, 1.0);
        t.commands.removeTrack (t.track (0));
        expectEquals (t.commands.getTracks().size(), 2);
        t.commands.undo();
        expectEquals (t.commands.getTracks().size(), 3);
        expectEquals (t.track (0).getName(), juce::String ("Drums"));
        expectEquals (t.numClips (0), 1, "its clips come back with it");

        beginTest ("Mute, solo and gain can be undone");
        auto& track = t.track (1);
        t.commands.setMuted (track, true);
        t.commands.setSoloed (track, true);
        expect (track.isMuted (false) && track.isSolo (false));
        t.commands.undo();
        expect (track.isMuted (false) && ! track.isSolo (false));
        t.commands.undo();
        expect (! track.isMuted (false));

        auto volume = track.getVolumePlugin()->volParam;
        const auto before = volume->getCurrentValue();
        t.commands.beginGainChange (track);

        for (const auto value : { 0.6f, 0.5f, 0.4f })
            volume->setParameter (value, juce::sendNotification);

        expectWithinAbsoluteError (volume->getCurrentValue(), 0.4f, 0.001f);
        t.commands.undo();
        expectWithinAbsoluteError (volume->getCurrentValue(), before, 0.001f, "one undo for the whole drag");
        t.commands.redo();
        expectWithinAbsoluteError (volume->getCurrentValue(), 0.4f, 0.001f);
    }
};

static EditCommandsTests editCommandsTests;
