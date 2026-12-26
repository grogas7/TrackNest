#include "TestEdit.h"

#include "../src/MidiInputs.h"
#include "../src/MidiRecorder.h"
#include "../src/NoteGrid.h"
#include "../src/PluginChain.h"

namespace te = tracktion;

class MidiTests final : public juce::UnitTest
{
public:
    MidiTests() : UnitTest ("MIDI", "DAW") {}

    void runTest() override
    {
        testClips();
        testNoteGrid();
        testSynth();
        testRecording();
    }

private:
    static te::TimePosition seconds (double s)      { return te::TimePosition::fromSeconds (s); }

    static void addSynth (TestEdit& t, int trackIndex)
    {
        auto synth = t.edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {});
        t.track (trackIndex).pluginList.insertPlugin (synth, pluginChain::getInsertIndex (t.track (trackIndex), true), nullptr);
    }

    void testClips()
    {
        beginTest ("MIDI clips are whole bars and work with the clip commands");
        TestEdit t;
        auto* clip = t.commands.insertMidiClip (t.track (0), seconds (2.7));
        expect (clip != nullptr);
        expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 2.0, 0.001, "120 BPM, so a bar is 2 s");
        expectWithinAbsoluteError (clip->getPosition().getEnd().inSeconds(), 6.0, 0.001);

        auto* earlier = t.commands.insertMidiClip (t.track (0), seconds (0.0));
        expectWithinAbsoluteError (earlier->getPosition().getEnd().inSeconds(), 2.0, 0.001, "stops at the next clip");
        t.commands.undo();
        expectEquals (t.numClips (0), 1);

        clip->getSequence().addNote (60, te::BeatPosition::fromBeats (1.0), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);
        t.commands.getSelection().selectOnly (*clip);
        t.commands.duplicateSelectedClips();
        expectEquals (t.numClips (0), 2);
        auto* copy = dynamic_cast<te::MidiClip*> (&t.clip (0, 1));
        expect (copy != nullptr && copy->getSequence().getNumNotes() == 1, "the copy has the note");

        t.movePlayhead (4.0);
        t.commands.getSelection().selectOnly (*clip);
        t.commands.splitAtPlayhead();
        expectEquals (t.numClips (0), 3);
        t.commands.undo();
        t.commands.trimClipStart (*clip, seconds (2.4));
        expectWithinAbsoluteError (clip->getSequence().getNote (0)->getEditStartTime (*clip).inSeconds(), 2.5, 0.001,
                                   "trimming leaves the note where it is");
    }

    void testNoteGrid()
    {
        beginTest ("Draw, move, resize and delete notes");
        TestEdit t;
        auto* clip = t.commands.insertMidiClip (t.track (0), seconds (0.0));    // 8 beats
        NoteGrid grid (t.commands);
        grid.setPixelsPerBeat (100.0);
        grid.setClip (clip);
        grid.setSnap (0.25);
        expectEquals (grid.getWidth(), 800);

        const auto& sequence = clip->getSequence();
        const auto y = [] (int pitch) { return NoteGrid::pitchToY (pitch) + 5; };
        const auto expectNote = [&] (int index, int pitch, double start, double length, const char* what)
        {
            auto* note = sequence.getNote (index);
            expect (note != nullptr, what);

            if (note != nullptr)
            {
                expectEquals (note->getNoteNumber(), pitch, what);
                expectWithinAbsoluteError (note->getStartBeat().inBeats(), start, 0.001, what);
                expectWithinAbsoluteError (note->getLengthBeats().inBeats(), length, 0.001, what);
            }
        };

        drag (grid, { 110, y (60) }, { 110, y (60) });
        expectNote (0, 60, 1.0, 0.25, "a click draws a note on the grid");

        drag (grid, { 205, y (64) }, { 290, y (64) });
        expectNote (1, 64, 2.0, 1.0, "a drag sets its length");
        t.commands.undo();
        expectEquals (sequence.getNumNotes(), 1, "as one step");
        t.commands.redo();
        expectEquals (sequence.getNumNotes(), 2);

        drag (grid, { 240, y (64) }, { 292, y (67) });
        expectNote (1, 67, 2.5, 1.0, "moved in time and pitch");
        t.commands.undo();
        expectNote (1, 64, 2.0, 1.0, "move undone");

        drag (grid, { 298, y (64) }, { 397, y (64) });
        expectNote (1, 64, 2.0, 2.0, "resized");

        drag (grid, { 240, y (64) }, { -900, y (64) });
        expectWithinAbsoluteError (sequence.getNote (0)->getStartBeat().inBeats(), 0.0, 0.001, "stops at the start of the clip");
        t.commands.undo();

        beginTest ("Several notes at once");
        grid.selectAll();
        expectEquals (grid.getNumSelected(), 2);
        drag (grid, { 250, y (64) }, { 350, y (62) });
        expectNote (0, 58, 2.0, 0.25, "the first moves along");
        expectNote (1, 62, 3.0, 2.0, "with the grabbed one");
        t.commands.undo();
        expectNote (0, 60, 1.0, 0.25, "one step for both");

        grid.setVelocity (30);
        expectEquals (sequence.getNote (0)->getVelocity(), 30);
        expectEquals (sequence.getNote (1)->getVelocity(), 30);
        t.commands.undo();
        expectEquals (sequence.getNote (0)->getVelocity(), 100);

        beginTest ("Keys act on the notes, not on the clip");
        expect (grid.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
        expectNote (0, 61, 1.0, 0.25, "up a semitone");
        expect (grid.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
        expectEquals (sequence.getNumNotes(), 0);
        expectEquals (t.numClips (0), 1);
        t.commands.undo();
        expectEquals (sequence.getNumNotes(), 2);

        drag (grid, { 110, y (61) }, { 110, y (61) }, juce::ModifierKeys::rightButtonModifier);
        expectEquals (sequence.getNumNotes(), 1, "right-click deletes");

        beginTest ("Quantise, in a clip that starts off the grid");
        TestEdit q;
        auto* offGrid = q.track (0).insertMIDIClip ("MIDI", { seconds (0.3), seconds (4.0) }, nullptr).get();   // From beat 0.6
        auto* note = offGrid->getSequence().addNote (60, te::BeatPosition::fromBeats (0.5), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
        NoteGrid other (q.commands);
        other.setClip (offGrid);
        other.setSnap (1.0);
        other.quantise();
        expectWithinAbsoluteError (note->getEditStartTime (*offGrid).inSeconds(), 0.5, 0.001, "on a beat of the Edit");
        q.commands.undo();
        expectWithinAbsoluteError (note->getStartBeat().inBeats(), 0.5, 0.001);
    }

    void testSynth()
    {
        beginTest ("Notes play through the track's instrument and effects");
        TestEdit t;
        auto* clip = t.commands.insertMidiClip (t.track (0), seconds (0.0));
        clip->getSequence().addNote (60, te::BeatPosition::fromBeats (2.0), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);
        expect (t.getPeakDb (t.render(), 0.0, 4.0) < -90.0f, "silent without one");

        addSynth (t, 0);
        const auto audio = t.render();
        expect (t.getPeakDb (audio, 0.1, 0.9) < -90.0f, "silent before the note");
        const auto level = t.getPeakDb (audio, 1.05, 1.45);
        expect (level > -40.0f, "heard during it");

        t.track (0).getVolumePlugin()->setVolumeDb (-10.0f);
        expectWithinAbsoluteError (t.getPeakDb (t.render(), 1.05, 1.45), level - 10.0f, 1.0f, "through the fader");

        auto effect = t.edit->getPluginCache().createNewPlugin (te::LowPassPlugin::xmlTypeName, {});
        t.track (0).pluginList.insertPlugin (effect, pluginChain::getInsertIndex (t.track (0), false), nullptr);
        expect (pluginChain::getInstrument (t.track (0)) == t.track (0).pluginList[0], "the instrument is first");
    }

    void testRecording()
    {
        beginTest ("Record MIDI on an armed track");
        TestEdit t;
        auto& deviceManager = t.engine.getDeviceManager();
        auto& device = deviceManager.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters parameters;
        parameters.sampleRate = 48000.0;
        parameters.blockSize = 480;
        device.initialise (parameters);
        device.prepareToPlay (parameters.sampleRate, parameters.blockSize);

        // Tracktion silences the output when the CPU seems too busy, which means little when
        // the blocks come from a loop on a machine that is also doing something else.
        deviceManager.setCpuLimitBeforeMuting (1000.0);
        deviceManager.dispatchPendingUpdates();

        // Tracktion lists the MIDI devices on a timer, and no message loop runs here to
        // fire it. Only this kind of cast can reach a private base class.
        ((juce::Timer&) deviceManager).timerCallback();

        auto& track = t.track (0);
        addSynth (t, 0);
        t.edit->getTransport().ensureContextAllocated();
        MidiRecorder recorder (*t.edit);

        expect (recorder.start().failed(), "nothing is armed");
        midiInputs::setArmed (track, true);
        expect (midiInputs::isArmed (track));
        expect (! midiInputs::isArmed (t.track (1)));
        expect (midiInputs::getInputID (track).isNotEmpty(), "arming connects an input");

        // Arming adds the input to the playback graph, which the message loop would do.
        t.edit->getTransport().ensureContextAllocated (true);

        // Runs the audio callback in step with the clock, which is what stamps the notes.
        auto loudest = 0.0f;
        const auto run = [&] (double secondsToRun)
        {
            juce::AudioBuffer<float> audio (2, parameters.blockSize);
            juce::MidiBuffer midi;
            loudest = 0.0f;
            const auto end = juce::Time::getMillisecondCounterHiRes() + secondsToRun * 1000.0;

            for (auto next = juce::Time::getMillisecondCounterHiRes(); next < end; next += 10.0)
            {
                while (juce::Time::getMillisecondCounterHiRes() < next)
                    juce::Thread::sleep (1);

                audio.clear();
                device.processBlock (audio, midi);
                loudest = juce::jmax (loudest, audio.getMagnitude (0, audio.getNumSamples()));
            }
        };

        const auto play = [&] (int pitch)
        {
            midiInputs::sendMessage (t.engine, juce::MidiMessage::noteOn (1, pitch, 0.8f));
            run (0.2);
            const auto heard = loudest;
            midiInputs::sendMessage (t.engine, juce::MidiMessage::noteOff (1, pitch));
            run (0.1);
            return heard;
        };

        run (0.1);
        expect (play (60) > 0.001f, "an armed track is heard while stopped");
        run (0.5);

        t.edit->getUndoManager().clearUndoHistory();
        const auto started = recorder.start();
        expect (started.wasOk(), started.getErrorMessage());
        expect (t.edit->getTransport().isPlaying() && recorder.isRecording());
        expect (! t.commands.canUndo(), "no undo while recording");
        run (0.2);
        expect (play (64) > 0.001f, "heard while recording");
        play (67);
        recorder.stop();
        expect (! recorder.isRecording());
        expect (t.edit->getTransport().isPlaying(), "playback carries on");

        expectEquals (t.numClips (0), 1);
        auto* clip = t.numClips (0) > 0 ? dynamic_cast<te::MidiClip*> (&t.clip (0, 0)) : nullptr;
        expect (clip != nullptr);

        if (clip != nullptr)
        {
            const auto& sequence = clip->getSequence();
            expectEquals (sequence.getNumNotes(), 2);

            if (sequence.getNumNotes() == 2)
            {
                expectEquals (sequence.getNote (0)->getNoteNumber(), 64);
                expectEquals (sequence.getNote (1)->getNoteNumber(), 67);
                const auto gap = sequence.getNote (1)->getEditStartTime (*clip) - sequence.getNote (0)->getEditStartTime (*clip);
                expectWithinAbsoluteError (gap.inSeconds(), 0.3, 0.06, "timing");
                expectWithinAbsoluteError (sequence.getNote (0)->getLengthSeconds (*clip).inSeconds(), 0.2, 0.06, "length");
            }
        }

        expect (t.commands.canUndo());
        t.commands.undo();
        expectEquals (t.numClips (0), 0, "a recording is one step");
        t.commands.redo();
        expectEquals (t.numClips (0), 1);

        beginTest ("Punch in during playback, and disarm");
        run (0.1);
        expect (recorder.start().wasOk(), "recording joins playback");
        play (72);
        t.edit->getTransport().stop (false, false);
        expect (! recorder.isRecording());
        auto numNotes = 0;

        for (auto* recorded : t.track (0).getClips())
            if (auto* midiClip = dynamic_cast<te::MidiClip*> (recorded))
                numNotes += midiClip->getSequence().getNumNotes();

        expectEquals (numNotes, 3, "stopping keeps what was recorded");

        midiInputs::setArmed (track, false);
        expect (! midiInputs::isArmed (track));
        t.edit->getTransport().ensureContextAllocated (true);
        run (0.6);
        expect (play (60) < 0.001f, "a disarmed track is not heard");

        t.edit->getTransport().looping = true;
        t.edit->getTransport().setLoopRange ({ seconds (0.0), seconds (1.0) });
        midiInputs::setArmed (track, true);
        expect (recorder.start().failed(), "a loop that is too short is refused with a reason");

        t.edit->getTransport().stop (false, true);
        t.edit->getTransport().freePlaybackContext();
        deviceManager.deviceManager.closeAudioDevice();
        deviceManager.removeHostedAudioDeviceInterface();
    }

    static void drag (juce::Component& target, juce::Point<int> from, juce::Point<int> to,
                      int flags = juce::ModifierKeys::leftButtonModifier)
    {
        const auto now = juce::Time::getCurrentTime();
        const auto makeEvent = [&] (juce::Point<int> point)
        {
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), point.toFloat(), juce::ModifierKeys (flags),
                                     1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, from.toFloat(), now, 1, from != to);
        };

        target.mouseDown (makeEvent (from));

        if (from != to)
        {
            target.mouseDrag (makeEvent (from + (to - from) / 2));
            target.mouseDrag (makeEvent (to));
        }

        target.mouseUp (makeEvent (to));
    }
};

static MidiTests midiTests;
