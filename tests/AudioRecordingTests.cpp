#include "FakeDevice.h"
#include "TestEdit.h"
#include "TestPlugin.h"

#include "../src/AudioInputs.h"
#include "../src/MicrophoneAccess.h"
#include "../src/MidiInputs.h"
#include "../src/PluginChain.h"
#include "../src/Recorder.h"
#include "../src/UnusedRecordings.h"

namespace te = tracktion;

class AudioRecordingTests final : public juce::UnitTest
{
public:
    AudioRecordingTests() : UnitTest ("Audio recording", "TrackNest") {}

    void runTest() override
    {
        testInputs();
        testRecording();
        testTogether();
        testTiming();
        testLoop();
        testProblems();
        testOverlap();
        testCountIn();
        testMetronome();
        testInstrument();
        testUnused();
        testPermission();
    }

private:
    static te::TimePosition seconds (double s)      { return te::TimePosition::fromSeconds (s); }

    /** What a clip plays, straight from its file. */
    static juce::AudioBuffer<float> read (te::Clip& clip)
    {
        auto* audioClip = dynamic_cast<te::WaveAudioClip*> (&clip);

        if (audioClip == nullptr)
            return {};

        juce::WavAudioFormat format;
        const std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (audioClip->getOriginalFile().createInputStream().release(), true));

        if (reader == nullptr)
            return {};

        juce::AudioBuffer<float> audio ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (audio.getArrayOfWritePointers(), audio.getNumChannels(), 0, audio.getNumSamples());
        return audio;
    }

    static juce::File getFile (te::Clip& clip)      { return dynamic_cast<te::WaveAudioClip&> (clip).getOriginalFile(); }

    void testInputs()
    {
        beginTest ("Inputs are offered as pairs and one by one");
        TestEdit t;
        FakeDevice device (t.engine);
        t.edit->getTransport().ensureContextAllocated();
        auto& track = t.track (0);

        const auto inputs = audioInputs::getAll (t.engine);
        expectEquals (inputs.size(), 3);
        expectEquals (inputs[0].name, juce::String ("Input 1 + 2"));
        expectEquals (inputs[1].name, juce::String ("Input 1"));
        expectEquals (inputs[2].name, juce::String ("Input 2"));

        beginTest ("Audio and MIDI are armed separately");
        audioInputs::setArmed (track, true);
        expect (audioInputs::isArmed (track));
        expect (! midiInputs::isArmed (track));
        expectEquals (audioInputs::getInputID (track), inputs[0].id, "arming connects the first input");
        midiInputs::setArmed (track, true);
        audioInputs::setArmed (track, false);
        expect (midiInputs::isArmed (track) && ! audioInputs::isArmed (track));
        audioInputs::setArmed (track, true);

        audioInputs::setInput (track, inputs[2].id);
        expectEquals (audioInputs::getInputID (track), inputs[2].id);
        expect (audioInputs::isArmed (track), "stays armed when the input changes");
        expect (midiInputs::isArmed (track), "and leaves MIDI alone");
        expect (! audioInputs::isArmed (t.track (1)));

        beginTest ("An armed input is measured but not heard, unless monitoring is on");
        expect (! audioInputs::isMonitoring (t.engine), "off to begin with");
        device.right = 0.5f;
        te::LevelMeasurer::Client client;
        auto* measurer = audioInputs::getLevelMeasurer (track);
        expect (measurer != nullptr);

        if (measurer == nullptr)
            return;

        measurer->addClient (client);
        t.edit->getTransport().ensureContextAllocated (true);
        expect (device.run (0.2) < 0.0001f, "not heard");
        expectWithinAbsoluteError (client.getAndClearAudioLevel (0).dB, -6.0f, 0.1f, "but measured");
        measurer->removeClient (client);

        audioInputs::setMonitoring (t.engine, true);
        t.edit->getTransport().ensureContextAllocated (true);
        expect (device.run (0.2) > 0.05f, "heard with monitoring on");
        audioInputs::setMonitoring (t.engine, false);
        t.edit->getTransport().ensureContextAllocated (true);
        device.run (0.1);
        expect (device.run (0.2) < 0.0001f, "and not with it off");

        for (auto* input : t.engine.getDeviceManager().getWaveInputDevices())
            expect (input->getRecordTriggerDb() <= -50.0f, "records without waiting for a sound");
    }

    void testRecording()
    {
        beginTest ("Record audio from stop");
        TestEdit t;
        FakeDevice device (t.engine);
        t.edit->getTransport().ensureContextAllocated();
        Recorder recorder (*t.edit);
        te::Clip* reported = nullptr;
        juce::String warning;
        recorder.onClipRecorded = [&] (auto& clip) { reported = &clip; };
        recorder.onWarning = [&] (const auto& message) { warning = message; };

        const auto refused = recorder.start();
        expect (refused.failed() && refused.getErrorMessage().contains ("audio") && refused.getErrorMessage().contains ("MIDI"),
                "says how to arm either");

        device.left = 0.5f;
        device.right = 0.25f;
        audioInputs::setArmed (t.track (0), true);
        device.run (0.1);
        t.edit->getUndoManager().clearUndoHistory();

        const auto started = recorder.start();
        expect (started.wasOk(), started.getErrorMessage());
        expect (trackInputs::getRecordingStart (t.track (0)).has_value());
        device.run (1.0);
        t.edit->getTransport().stop (false, false);
        expect (! recorder.isRecording());

        expectEquals (t.numClips (0), 1);

        if (t.numClips (0) != 1)
            return;

        auto& clip = t.clip (0, 0);
        expect (reported == &clip);
        expect (warning.isEmpty(), warning);
        expectWithinAbsoluteError (clip.getPosition().getStart().inSeconds(), 0.0, 0.001);
        expectWithinAbsoluteError (clip.getPosition().getLength().inSeconds(), 1.0, 0.03);

        const auto file = getFile (clip);
        expect (file.getParentDirectory() == HostBehaviour::getRecordingsFolder (t.engine), file.getFullPathName());
        const auto audio = read (clip);
        expectEquals (audio.getNumChannels(), 2);
        expectWithinAbsoluteError (audio.getMagnitude (0, 4800, 38400), 0.5f, 0.01f, "left input");
        expectWithinAbsoluteError (audio.getMagnitude (1, 4800, 38400), 0.25f, 0.01f, "right input");

        beginTest ("A recording is one undo step, and keeps its file");
        expect (t.commands.canUndo());
        t.commands.undo();
        expectEquals (t.numClips (0), 0);
        expect (! t.commands.canUndo());
        expect (file.existsAsFile(), "or it could not be redone");
        t.commands.redo();
        expectEquals (t.numClips (0), 1);
        expect (getFile (t.clip (0, 0)) == file);

        beginTest ("A recording is heard on playback");
        audioInputs::setArmed (t.track (0), false);
        device.left = device.right = 0.0f;
        t.movePlayhead (0.0);
        t.edit->getTransport().ensureContextAllocated (true);
        t.edit->getTransport().play (false);
        expect (device.run (0.5) > 0.2f);
        t.edit->getTransport().stop (false, false);
    }

    void testTogether()
    {
        beginTest ("Punch in on one input during playback, with MIDI on the same track");
        TestEdit t;
        FakeDevice device (t.engine);
        t.edit->getTransport().ensureContextAllocated();
        Recorder recorder (*t.edit);
        auto& track = t.track (1);
        device.left = 0.1f;
        device.right = 0.4f;

        audioInputs::setInput (track, audioInputs::getAll (t.engine)[2].id);
        audioInputs::setArmed (track, true);
        midiInputs::setArmed (track, true);
        t.edit->getTransport().play (false);
        device.run (0.5);
        t.edit->getUndoManager().clearUndoHistory();
        expect (recorder.start().wasOk());
        expect (trackInputs::isRecording (track, trackInputs::Kind::audio) && trackInputs::isRecording (track, trackInputs::Kind::midi));
        device.run (0.1);
        midiInputs::sendMessage (t.engine, juce::MidiMessage::noteOn (1, 60, 0.8f));
        device.run (0.2);
        midiInputs::sendMessage (t.engine, juce::MidiMessage::noteOff (1, 60));
        device.run (0.3);
        recorder.stop();
        expect (t.edit->getTransport().isPlaying(), "playback carries on");
        t.edit->getTransport().stop (false, false);

        te::Clip* audioClip = nullptr;
        te::MidiClip* midiClip = nullptr;

        for (auto* clip : track.getClips())
        {
            if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                midiClip = midi;
            else
                audioClip = clip;
        }

        expect (audioClip != nullptr && midiClip != nullptr, "one clip of each kind");
        expectEquals (t.numClips (0), 0);

        if (audioClip != nullptr && midiClip != nullptr)
        {
            expectWithinAbsoluteError (audioClip->getPosition().getStart().inSeconds(), 0.5, 0.05, "starts where it was punched in");
            const auto audio = read (*audioClip);
            expectEquals (audio.getNumChannels(), 1, "a single input is mono");
            expectWithinAbsoluteError (audio.getMagnitude (0, 4800, 19200), 0.4f, 0.01f, "from the second input");
            expectEquals (midiClip->getSequence().getNumNotes(), 1);
        }

        t.commands.undo();
        expectEquals (t.numClips (1), 0, "both go in one step");
        expect (! t.commands.canUndo());

        beginTest ("Two tracks at once get a file each");
        audioInputs::setArmed (t.track (0), true);
        midiInputs::setArmed (track, false);
        expect (recorder.start().wasOk());
        device.run (0.4);
        t.edit->getTransport().stop (false, false);
        expectEquals (t.numClips (0), 1);
        expectEquals (t.numClips (1), 1);

        if (t.numClips (0) == 1 && t.numClips (1) == 1)
            expect (getFile (t.clip (0, 0)) != getFile (t.clip (1, 0)));
    }

    void testTiming()
    {
        beginTest ("A recording lines up with what was playing");
        TestEdit t;
        FakeDevice device (t.engine);
        t.edit->getTransport().ensureContextAllocated();
        Recorder recorder (*t.edit);

        // Records the tone on the first track through the "cable" onto the second.
        t.addTone (0, 0.5);
        device.isLoopedBack = true;
        audioInputs::setArmed (t.track (1), true);
        t.movePlayhead (0.0);
        t.edit->getTransport().ensureContextAllocated (true);
        device.run (0.1);
        expect (recorder.start().wasOk());
        device.run (1.0);
        t.edit->getTransport().stop (false, false);
        expectEquals (t.numClips (1), 1);

        if (t.numClips (1) == 1)
        {
            const auto audio = read (t.clip (1, 0));
            auto first = 0;

            while (first < audio.getNumSamples() && std::abs (audio.getSample (0, first)) < 0.005f)
                ++first;

            // The cable itself is a block late, which is 10 ms.
            const auto onset = t.clip (1, 0).getPosition().getStart().inSeconds() + first / 48000.0;
            expectWithinAbsoluteError (onset, 0.51, 0.012);
        }
    }

    void testLoop()
    {
        beginTest ("In a loop, the last complete pass is used");
        TestEdit t;
        FakeDevice device (t.engine);
        auto& transport = t.edit->getTransport();
        transport.setLoopRange ({ seconds (0.0), seconds (2.0) });
        transport.looping = true;
        transport.ensureContextAllocated();
        Recorder recorder (*t.edit);
        audioInputs::setArmed (t.track (0), true);
        device.run (0.1);
        t.edit->getUndoManager().clearUndoHistory();
        expect (recorder.start().wasOk());

        for (const auto level : { 0.1f, 0.3f })
        {
            device.left = device.right = level;
            device.run (2.0);
        }

        device.left = device.right = 0.6f;
        device.run (0.7);
        transport.stop (false, false);
        expectEquals (t.numClips (0), 1);

        if (t.numClips (0) == 1)
        {
            auto& clip = t.clip (0, 0);
            expectWithinAbsoluteError (clip.getPosition().getLength().inSeconds(), 2.0, 0.03);
            const auto audio = read (clip);
            expectWithinAbsoluteError (audio.getMagnitude (0, 24000, 48000), 0.3f, 0.01f, "the second time round");
            expect (! clip.hasAnyTakes());
            expectEquals (HostBehaviour::getRecordingsFolder (t.engine).getNumberOfChildFiles (juce::File::findFiles, "*.wav"), 3,
                          "the other passes are kept as files");
        }

        t.commands.undo();
        expectEquals (t.numClips (0), 0, "still one step");
        t.commands.redo();
        expectEquals (t.numClips (0), 1);

        if (t.numClips (0) == 1)
            expectWithinAbsoluteError (read (t.clip (0, 0)).getMagnitude (0, 24000, 48000), 0.3f, 0.01f);
    }

    void testProblems()
    {
        beginTest ("Silence is recorded, but with a warning");
        TestEdit t;
        FakeDevice device (t.engine);
        t.edit->getTransport().ensureContextAllocated();
        Recorder recorder (*t.edit);
        juce::String warning;
        recorder.onWarning = [&] (const auto& message) { warning = message; };
        audioInputs::setArmed (t.track (0), true);
        device.run (0.1);
        expect (recorder.start().wasOk());
        device.run (0.3);
        t.edit->getTransport().stop (false, false);
        expect (warning.contains ("Microphone"), "points to the permission");
        expectEquals (t.numClips (0), 1);

        beginTest ("A recording that cannot be saved is refused with a reason");
        const auto folder = HostBehaviour::getRecordingsFolder (t.engine);
        folder.deleteRecursively();
        folder.replaceWithText ("in the way");
        const auto result = recorder.start();
        expect (result.failed() && result.getErrorMessage().contains (folder.getFullPathName()), result.getErrorMessage());
        expect (! recorder.isRecording() && ! t.edit->getTransport().isPlaying());
        folder.deleteFile();
    }

    void testOverlap()
    {
        beginTest ("A recording takes the place of what was there, in the same undo step");
        TestEdit t;
        FakeDevice device (t.engine);
        t.edit->getTransport().ensureContextAllocated();
        Recorder recorder (*t.edit);
        t.addTone (0, 0.0);                 // 0 to 2 s
        audioInputs::setArmed (t.track (0), true);
        device.left = device.right = 0.5f;
        t.movePlayhead (1.0);
        t.edit->getTransport().ensureContextAllocated (true);
        device.run (0.1);
        t.edit->getUndoManager().clearUndoHistory();
        expect (recorder.start().wasOk());
        device.run (0.5);
        t.edit->getTransport().stop (false, false);
        expectEquals (t.numClips (0), 3);

        if (t.numClips (0) != 3)
            return;

        for (int i = 0; i < 2; ++i)
            expectWithinAbsoluteError ((t.clip (0, i + 1).getPosition().getStart() - t.clip (0, i).getPosition().getEnd()).inSeconds(), 0.0, 0.0001, "side by side");

        t.commands.undo();
        expectEquals (t.numClips (0), 1);
        expectWithinAbsoluteError (t.clip (0, 0).getPosition().getLength().inSeconds(), 2.0, 0.0001);
        expect (! t.commands.canUndo());
    }

    void testCountIn()
    {
        beginTest ("A count-in is heard, and recording starts after it");
        TestEdit t;
        FakeDevice device (t.engine);
        auto& transport = t.edit->getTransport();
        transport.ensureContextAllocated();
        Recorder recorder (*t.edit);
        audioInputs::setArmed (t.track (0), true);
        transport.ensureContextAllocated (true);
        t.edit->setCountInMode (te::Edit::CountIn::oneBar);         // 2 s, and half a beat before that
        expect (! t.edit->clickTrackEnabled, "also with the metronome off");
        t.movePlayhead (2.0);
        device.run (0.1);
        device.left = device.right = 0.1f;
        expect (recorder.start().wasOk());
        expect (device.run (0.2) < 0.001f, "a moment to get ready");
        expect (device.run (2.0) > 0.05f, "then the clicks");
        device.left = device.right = 0.4f;
        expect (device.run (1.0) < 0.001f, "and none once it records");
        transport.stop (false, false);
        expectEquals (t.numClips (0), 1);

        if (t.numClips (0) == 1)
        {
            auto& clip = t.clip (0, 0);
            expectWithinAbsoluteError (clip.getPosition().getStart().inSeconds(), 2.0, 0.001, "where the playhead was");
            expectWithinAbsoluteError (clip.getPosition().getLength().inSeconds(), 0.95, 0.06);
            const auto audio = read (clip);
            expectWithinAbsoluteError (audio.getMagnitude (0, audio.getNumSamples() / 2, audio.getNumSamples() / 2 - 480), 0.4f, 0.01f, "without what came in before");
        }

        beginTest ("Playing after that does not click");
        audioInputs::setArmed (t.track (0), false);
        t.commands.undo();
        device.left = device.right = 0.0f;
        t.movePlayhead (0.0);
        transport.ensureContextAllocated (true);
        transport.play (false);
        expect (device.run (2.2) < 0.001f);
        transport.stop (false, false);
    }

    void testMetronome()
    {
        beginTest ("The metronome clicks on the beat, and only while recording if that is chosen");
        TestEdit t;
        FakeDevice device (t.engine);
        auto& transport = t.edit->getTransport();
        transport.ensureContextAllocated();
        t.edit->clickTrackEnabled = true;
        transport.play (false);
        device.run (0.2);
        expect (device.run (0.2) < 0.01f, "nothing between beats");
        expect (device.run (0.2) > 0.05f, "a click on the second");
        t.edit->clickTrackRecordingOnly = true;
        device.run (0.2);
        expect (device.run (0.6) < 0.001f);
        transport.stop (false, false);

        beginTest ("It is saved with the project, and not in the undo history");
        expect (! t.commands.canUndo());
        const auto project = t.folder.getChildFile ("Click.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit o (project);
        expect (o.edit->clickTrackEnabled && o.edit->clickTrackRecordingOnly);
        expect (o.getPeakDb (o.render(), 0.0, 2.0) < -90.0f, "and never in a file");
    }

    void testInstrument()
    {
        beginTest ("A plugin instrument plays what comes in and what is in the clips, through the effects after it");
        TestEdit t;
        TestPlugin::makeAvailable (t.engine);
        FakeDevice device (t.engine);
        auto& track = t.track (0);
        const auto insert = [&] (bool isInstrument)
        {
            auto plugin = t.edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, TestPlugin::describe (isInstrument));
            track.pluginList.insertPlugin (plugin, pluginChain::getInsertIndex (track, isInstrument), nullptr);
            return plugin;
        };

        auto effect = insert (false), synth = insert (true);
        expect (pluginChain::getInstrument (track) == synth.get() && track.pluginList.indexOf (synth.get()) < track.pluginList.indexOf (effect.get()));
        pluginChain::getParameters (*effect)[0]->setNormalisedParameter (0.5f, juce::sendNotification);
        midiInputs::setArmed (track, true);
        t.edit->getTransport().ensureContextAllocated (true);

        // Notes are stamped by the clock, which this device does not keep to. So wait for them.
        const auto becomes = [&device] (bool shouldBeHeard)
        {
            for (int i = 0; i < 100; ++i)
                if ((device.run (0.05) > 0.2f) == shouldBeHeard)
                    return true;

            return false;
        };

        expect (becomes (false));
        midiInputs::sendMessage (t.engine, juce::MidiMessage::noteOn (1, 60, 0.8f));
        expect (becomes (true), "live");
        midiInputs::sendMessage (t.engine, juce::MidiMessage::noteOff (1, 60));
        expect (becomes (false), "until the key is let go");
        midiInputs::setArmed (track, false);

        auto* clip = t.commands.insertMidiClip (track, seconds (0.0));
        clip->getSequence().addNote (60, te::BeatPosition::fromBeats (2.0), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);
        auto audio = t.render();
        expect (t.getPeakDb (audio, 0.2, 0.9) < -90.0f && t.getPeakDb (audio, 1.6, 2.5) < -90.0f, "silent around the note");
        const auto clipLevel = t.getPeakDb (audio, 1.1, 1.4);
        expect (clipLevel > -30.0f, "from a clip");
        t.commands.setPluginBypassed (*effect, true);
        expectWithinAbsoluteError (t.getPeakDb (t.render(), 1.1, 1.4), clipLevel + 6.02f, 0.1f, "through the effect");
    }

    //==============================================================================
    void testUnused()
    {
        beginTest ("Only recordings that no project uses count as unused");
        TestEdit t;
        const auto recordings = HostBehaviour::getUnsavedRecordingsFolder (t.engine), projects = t.folder.getChildFile ("Projects");
        recordings.createDirectory();
        projects.createDirectory();
        const auto make = [&] (const juce::String& fileName)
        {
            const auto file = recordings.getChildFile (fileName);
            t.tone.copyFileTo (file);
            file.setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (3));
            return file;
        };

        const auto open = make ("open.wav"), saved = make ("saved.wav"), backup = make ("backup.wav"), unused = make ("unused.wav"), fresh = make ("fresh.wav");
        fresh.setLastModificationTime (juce::Time::getCurrentTime());
        t.commands.importFiles ({ open }, &t.track (0), {});

        {
            TestEdit other;
            other.commands.importFiles ({ saved }, &other.track (0), {});
            expect (projectFile::writeBackup (*other.edit, projects.getChildFile ("Deep/Other.tracktionedit"), {}).wasOk());
            other.commands.importFiles ({ backup }, &other.track (0), {});
            expect (projectFile::writeBackup (*other.edit, t.folder.getChildFile ("Recent.tracktionedit"), {}).wasOk());
        }

        unusedRecordings::Places places;
        places.recordingFolders.add (recordings);
        places.projectFolders.add (projects);
        places.projects.add (t.folder.getChildFile ("Recent.tracktionedit"));
        places.madeBefore = juce::Time::getCurrentTime() - juce::RelativeTime::hours (1);
        auto found = unusedRecordings::find (*t.edit, places);
        expectEquals (found.size(), 1);
        expect (found[0] == unused);
        expectEquals (unusedRecordings::getTotalSize (found), unused.getSize());

        // Undoing an import takes it out of the project, and this one is not from today's session.
        t.commands.undo();
        expectEquals (unusedRecordings::find (*t.edit, places).size(), 2);
        places.projects.clear();
        expectEquals (unusedRecordings::find (*t.edit, places).size(), 3, "a project nobody knows about");
    }

    void testPermission()
    {
        beginTest ("A blocked microphone is explained by the setting that blocks it");
        expect (microphoneAccess::describe ("Allow", "Allow", "Allow").isEmpty());
        expect (microphoneAccess::describe ({}, {}, {}).isEmpty(), "on versions of Windows that do not have it");
        expect (microphoneAccess::describe ("Deny", "Allow", "Allow").contains ("Microphone access"));
        expect (microphoneAccess::describe ("Allow", "Deny", "Allow").contains ("Let apps access"));
        const auto desktop = microphoneAccess::describe ("Allow", "Allow", "Deny");
        expect (desktop.contains ("Let desktop apps access") && desktop.contains ("Privacy & security > Microphone"), desktop);
    }
};

static AudioRecordingTests audioRecordingTests;
