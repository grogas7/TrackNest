#include "TestEdit.h"

#include "../src/AudioInputs.h"
#include "../src/Automation.h"
#include "../src/ChangeTracker.h"
#include "../src/MissingAudio.h"
#include "../src/PluginChain.h"
#include "../src/Preferences.h"
#include "../src/Routing.h"
#include "../src/StoredView.h"
#include "../src/TimelineView.h"

namespace te = tracktion;

class ProjectTests final : public juce::UnitTest
{
public:
    ProjectTests() : UnitTest ("Projects", "TrackNest") {}

    void runTest() override
    {
        testRoundTrip();
        testUndoAcrossSaving();
        testChanges();
        testPaths();
        testRecordings();
        testMissingAudio();
        testBadFiles();
        testBackup();
        testArming();
        testTempo();
        testView();
        testPreferences();
    }

private:
    static te::TimePosition seconds (double s)      { return te::TimePosition::fromSeconds (s); }
    static juce::File getSource (te::Clip& clip)    { return clip.getSourceFileReference().getFile(); }

    /** The path a project file has for its first clip. */
    static juce::String getStoredPath (const juce::File& project)
    {
        const auto xml = juce::parseXML (project);
        juce::String path;

        const std::function<void (const juce::XmlElement&)> search = [&] (const juce::XmlElement& element)
        {
            if (path.isEmpty() && element.hasTagName ("AUDIOCLIP"))
                path = element.getStringAttribute ("source");

            for (auto* child : element.getChildIterator())
                search (*child);
        };

        if (xml != nullptr)
            search (*xml);

        return path;
    }

    //==============================================================================
    void testRoundTrip()
    {
        beginTest ("A project with everything in it survives saving and opening");
        TestEdit t;
        const auto project = t.folder.getChildFile ("Everything.tracktionedit");
        t.edit->tempoSequence.getTempo (0)->setBpm (132.0);

        // Audio on the first track: trimmed, split off, automated, and sent to a return.
        auto& audioTrack = t.track (0);
        t.commands.renameTrack (audioTrack, "Guitar & \"bass\" \xc3\xa9");
        auto& tone = t.addTone (0, 0.5);
        t.commands.trimClipStart (tone, seconds (0.8));
        t.commands.trimClipEnd (tone, seconds (2.2));
        auto& volume = *audioTrack.getVolumePlugin()->volParam;
        auto& pan = *audioTrack.getVolumePlugin()->panParam;
        automation::addPoint (t.commands, volume, seconds (1.0), te::decibelsToVolumeFaderPosition (-6.0f));
        automation::addPoint (t.commands, volume, seconds (2.0), te::decibelsToVolumeFaderPosition (-18.0f));
        automation::addPoint (t.commands, pan, seconds (1.0), -1.0f);
        automation::addPoint (t.commands, pan, seconds (2.0), 1.0f);
        automation::setEnabled (t.commands, pan, false);
        pan.setParameter (0.5f, juce::sendNotification);
        automation::setLaneShown (audioTrack, volume, true);

        // Notes on the second, through the synth and a bypassed effect.
        auto& midiTrack = t.track (1);
        auto synth = t.edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {});
        midiTrack.pluginList.insertPlugin (synth, 0, nullptr);
        auto& cutoff = *dynamic_cast<te::FourOscPlugin&> (*synth).filterFreq;
        cutoff.setNormalisedParameter (0.4f, juce::sendNotification);
        automation::addPoint (t.commands, *dynamic_cast<te::FourOscPlugin&> (*synth).masterLevel, seconds (0.0), -10.0f);
        automation::addPoint (t.commands, *dynamic_cast<te::FourOscPlugin&> (*synth).masterLevel, seconds (2.0), -20.0f);
        auto effect = t.edit->getPluginCache().createNewPlugin (te::LowPassPlugin::xmlTypeName, {});
        midiTrack.pluginList.insertPlugin (effect, 1, nullptr);
        t.commands.setPluginBypassed (*effect, true);
        auto* notes = t.commands.insertMidiClip (midiTrack, seconds (0.0));
        notes->getSequence().addNote (60, te::BeatPosition::fromBeats (1.0), te::BeatDuration::fromBeats (1.5), 90, 0, nullptr);
        notes->getSequence().addNote (67, te::BeatPosition::fromBeats (3.0), te::BeatDuration::fromBeats (0.5), 40, 0, nullptr);

        // Two returns, one after the other, and a muted and a soloed track.
        auto& first = *t.commands.addReturnTrack();
        auto& second = *t.commands.addReturnTrack();
        expect (t.commands.addSend (audioTrack, first));
        auto& send = *routing::getSends (audioTrack).getFirst();
        send.setGainDb (-9.0f);
        t.commands.setPreFader (audioTrack, send, true);
        expect (t.commands.setOutput (midiTrack, &second));
        expect (t.commands.setOutput (second, &first));
        t.commands.addTrack();
        t.commands.setMuted (*t.commands.getTracks().getLast(), true);
        t.commands.setSoloed (audioTrack, true);
        t.commands.setSoloed (midiTrack, true);
        t.edit->getMasterVolumePlugin()->setVolumeDb (-4.5f);
        t.edit->getMasterVolumePlugin()->setPan (0.25f);
        t.edit->getTransport().setLoopRange ({ seconds (1.0), seconds (3.0) });
        t.edit->getTransport().looping = true;

        const auto before = t.render();
        const auto saved = projectFile::write (*t.edit, project, {});
        expect (saved.wasOk(), saved.getErrorMessage());

        // Tracktion's own format: an EDIT, readable by its own loader.
        const auto xml = juce::parseXML (project);
        expect (xml != nullptr && xml->hasTagName ("EDIT"));
        expect (te::loadEditFromFile (t.engine, project, te::Edit::forExamining) != nullptr);

        TestEdit o (project);
        expectEquals (o.commands.getTracks().size(), 5);

        if (o.commands.getTracks().size() != 5)
            return;

        beginTest ("Tracks, clips and notes come back");
        expectEquals (o.track (0).getName(), audioTrack.getName());
        expectEquals (o.track (2).getName(), first.getName());
        expect (o.track (0).isSolo (false) && o.track (1).isSolo (false) && ! o.track (4).isSolo (false));
        expect (o.track (4).isMuted (false) && ! o.track (0).isMuted (false));
        expectEquals (o.numClips (0), 1);
        expectEquals (o.numClips (1), 1);
        auto& openedTone = o.clip (0, 0);
        expectWithinAbsoluteError (openedTone.getPosition().getStart().inSeconds(), 0.8, 0.0001);
        expectWithinAbsoluteError (openedTone.getPosition().getEnd().inSeconds(), 2.2, 0.0001);
        expectWithinAbsoluteError (openedTone.getPosition().getOffset().inSeconds(), 0.3, 0.0001);
        expect (getSource (openedTone) == t.tone);

        auto* openedNotes = dynamic_cast<te::MidiClip*> (&o.clip (1, 0));
        expect (openedNotes != nullptr);

        if (openedNotes != nullptr)
        {
            expectEquals (openedNotes->getSequence().getNumNotes(), 2);
            auto* note = openedNotes->getSequence().getNote (0);
            expectEquals (note->getNoteNumber(), 60);
            expectEquals (note->getVelocity(), 90);
            expectWithinAbsoluteError (note->getStartBeat().inBeats(), 1.0, 0.0001);
            expectWithinAbsoluteError (note->getLengthBeats().inBeats(), 1.5, 0.0001);
        }

        beginTest ("Plugins and their settings come back");
        const auto plugins = pluginChain::getUserPlugins (o.track (1));
        auto* openedSynth = dynamic_cast<te::FourOscPlugin*> (pluginChain::getInstrument (o.track (1)));
        expect (openedSynth != nullptr);
        expect (dynamic_cast<te::LowPassPlugin*> (o.track (1).pluginList[1]) != nullptr);
        expect (! o.track (1).pluginList[1]->isEnabled(), "still bypassed");

        if (openedSynth != nullptr)
        {
            expectWithinAbsoluteError (openedSynth->filterFreq->getCurrentNormalisedValue(), 0.4f, 0.001f);
            expectEquals (openedSynth->masterLevel->getCurve().getNumPoints(), 2, "with its automation");
        }

        beginTest ("The mix comes back: automation, sends, outputs and master");
        auto& openedVolume = *o.track (0).getVolumePlugin()->volParam;
        auto& openedPan = *o.track (0).getVolumePlugin()->panParam;
        expectEquals (openedVolume.getCurve().getNumPoints(), 2);
        expectWithinAbsoluteError (openedVolume.getCurve().getPointTime (1).inSeconds(), 2.0, 0.0001);
        expect (automation::isControlling (openedVolume));
        expectEquals (openedPan.getCurve().getNumPoints(), 2);
        expect (! automation::isEnabled (openedPan), "still switched off");
        expectWithinAbsoluteError (openedPan.getCurrentValue(), 0.5f, 0.001f);
        expect (automation::isLaneShown (o.track (0), openedVolume));
        expect (! automation::isLaneShown (o.track (0), openedPan));

        expectEquals (routing::getReturns (*o.edit).size(), 2);
        auto* openedSend = routing::findSend (o.track (0), o.track (2));
        expect (openedSend != nullptr);

        if (openedSend != nullptr)
        {
            expect (routing::isPreFader (o.track (0), *openedSend));
            expectWithinAbsoluteError (openedSend->getGainDb(), -9.0f, 0.01f);
        }

        expect (o.track (1).getOutput().getDestinationTrack() == &o.track (3));
        expect (o.track (3).getOutput().getDestinationTrack() == &o.track (2));
        expect (o.track (2).getOutput().getDestinationTrack() == nullptr);
        expect (o.track (2).isSoloIsolate (false), "returns are heard when others are soloed");
        expect (! routing::canFeed (o.track (2), o.track (3)), "feedback is still refused");
        expectWithinAbsoluteError (o.edit->getMasterVolumePlugin()->getVolumeDb(), -4.5f, 0.01f);
        expectWithinAbsoluteError (o.edit->getMasterVolumePlugin()->getPan(), 0.25f, 0.001f);
        expect (o.edit->getTransport().looping);
        expectWithinAbsoluteError (o.edit->getTransport().getLoopRange().getStart().inSeconds(), 1.0, 0.0001);
        expectWithinAbsoluteError (o.edit->tempoSequence.getTempo (0)->getBpm(), 132.0, 0.0001);

        beginTest ("It sounds the same");
        const auto after = o.render();
        expectEquals (after.getNumSamples(), before.getNumSamples());

        for (const auto time : { 0.1, 0.5, 0.9, 1.3, 1.7, 2.1 })
            for (const auto channel : { 0, 1 })
                expectWithinAbsoluteError (o.getPeakDb (after, time, time + 0.2, channel), t.getPeakDb (before, time, time + 0.2, channel), 0.5f,
                                           "at " + juce::String (time) + " s");

        expect (t.getPeakDb (before, 1.0, 2.0) > -40.0f, "and is not just silence");

        beginTest ("Undo works in an opened project, starting from nothing");
        expect (! o.commands.canUndo());
        const auto position = o.clip (0, 0).getPosition();
        o.commands.getSelection().selectOnly (o.clip (0, 0));
        o.commands.moveSelectedClips (te::TimeDuration::fromSeconds (1.0), 1);
        expectEquals (o.numClips (1), 2);
        o.commands.setMuted (o.track (2), true);
        automation::removePoint (o.commands, *o.track (0).getVolumePlugin()->volParam, 0);
        o.commands.removeTrack (o.track (3));
        expectEquals (o.commands.getTracks().size(), 4);

        while (o.commands.canUndo())
            o.commands.undo();

        expectEquals (o.commands.getTracks().size(), 5);
        expectEquals (o.numClips (0), 1);
        expect (o.clip (0, 0).getPosition() == position);
        expect (! o.track (2).isMuted (false));
        expectEquals (o.track (0).getVolumePlugin()->volParam->getCurve().getNumPoints(), 2);
        expect (o.track (1).getOutput().getDestinationTrack() == &o.track (3), "the output too");
        expect (o.commands.canRedo());
        o.commands.redo();
        expectEquals (o.numClips (1), 2);

        beginTest ("Saving again without changes gives the same project");
        o.commands.undo();
        const auto again = t.folder.getChildFile ("Again.tracktionedit");
        expect (projectFile::write (*o.edit, again, project).wasOk());
        TestEdit third (again);
        expectEquals (third.commands.getTracks().size(), 5);
        expectWithinAbsoluteError (third.getPeakDb (third.render(), 1.2, 1.4), t.getPeakDb (before, 1.2, 1.4), 0.5f);
    }

    void testUndoAcrossSaving()
    {
        beginTest ("Saving leaves the undo history alone");
        TestEdit t;
        const auto synth = t.edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {});
        t.track (1).pluginList.insertPlugin (synth, 0, nullptr);
        t.edit->getUndoManager().clearUndoHistory();
        t.addTone (0, 0.0);
        t.commands.setMuted (t.track (0), true);
        t.commands.undo();
        expect (projectFile::write (*t.edit, t.folder.getChildFile ("Undo.tracktionedit"), {}).wasOk());
        expect (t.commands.canRedo(), "what was undone can still be redone");
        t.commands.redo();
        expect (t.track (0).isMuted (false));
        t.commands.undo();
        t.commands.undo();
        expectEquals (t.numClips (0), 0, "no extra steps in between");
        expect (! t.commands.canUndo());
    }

    void testChanges()
    {
        beginTest ("Only what the user does counts as an unsaved change");
        TestEdit t;
        auto isUserInPluginWindow = false;
        auto hasSilentChange = false;
        ChangeTracker changes (*t.edit, { [&] { return isUserInPluginWindow; }, [&] { return std::exchange (hasSilentChange, false); } });
        t.commands.onParameterChange = [&changes] { changes.touch(); };
        expect (! changes.hasChanges(), "none in a new project");
        t.addTone (0, 0.0);
        expect (changes.hasChanges(), "an import");
        changes.reset();
        expect (! changes.hasChanges(), "none after saving");
        t.commands.undo();
        expect (changes.hasChanges(), "undoing something that was saved");
        changes.reset();

        t.movePlayhead (1.0);
        t.edit->getTransport().looping = true;
        expect (! changes.hasChanges(), "not the transport");
        t.edit->markAsChanged();
        expect (! changes.hasChanges(), "nor a plugin that says so by itself");
        expect (! t.edit->hasChangedSinceSaved(), "which is not held against the next one");
        isUserInPluginWindow = true;
        expect (! changes.hasChanges(), "nor when the user comes to the plugin later");
        t.edit->markAsChanged();
        expect (changes.hasChanges(), "but what a plugin reports while the user is changing it");
        changes.reset();
        isUserInPluginWindow = false;

        const auto before = t.edit->getTimeOfLastChange();
        juce::Thread::sleep (5);
        hasSilentChange = true;
        expect (changes.hasChanges(), "and using a plugin that never reports anything");
        expect (t.edit->getTimeOfLastChange() > before, "which the autosave has to know");
        hasSilentChange = true;
        changes.reset();
        expect (! changes.hasChanges(), "saved along with the rest");
        t.commands.beginParameterChange (*t.track (0).getVolumePlugin()->volParam);
        expect (changes.hasChanges(), "but a parameter moved by hand");

        beginTest ("The value under automation is saved as well");
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        const auto byHand = te::decibelsToVolumeFaderPosition (-3.0f);
        volume.setParameter (byHand, juce::sendNotification);
        automation::addPoint (t.commands, volume, seconds (0.0), 0.1f);
        automation::addPoint (t.commands, volume, seconds (1.0), 0.1f);
        volume.updateToFollowCurve (seconds (0.5));
        const auto held = volume.getCurrentExplicitValue();
        const auto project = t.folder.getChildFile ("Held.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit o (project);
        o.track (0).getVolumePlugin()->initialiseFully();
        expectWithinAbsoluteError (o.track (0).getVolumePlugin()->volParam->getCurrentExplicitValue(), held, 0.001f);
    }

    void testPaths()
    {
        beginTest ("Audio beside the project is found again after moving the folder");
        TestEdit t;
        const auto folder = t.folder.getChildFile ("Song");
        const auto inside = folder.getChildFile ("Samples").getChildFile ("inside.wav");
        inside.getParentDirectory().createDirectory();
        t.tone.copyFileTo (inside);
        t.commands.importFiles ({ inside }, &t.track (0), {});
        const auto project = folder.getChildFile ("Song.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        expectEquals (getStoredPath (project), juce::String ("Samples/inside.wav"));

        const auto moved = t.folder.getChildFile ("Moved");
        expect (folder.moveFileTo (moved));
        TestEdit o (moved.getChildFile ("Song.tracktionedit"));
        expect (missingAudio::find (*o.edit).isEmpty());
        expect (getSource (o.clip (0, 0)) == moved.getChildFile ("Samples/inside.wav"));

        beginTest ("Saving under another name in another folder keeps the audio");
        const auto elsewhere = t.folder.getChildFile ("Elsewhere").getChildFile ("Copy.tracktionedit");
        expect (projectFile::write (*o.edit, elsewhere, moved.getChildFile ("Song.tracktionedit")).wasOk(), "and makes the folder");
        expect (getSource (o.clip (0, 0)).existsAsFile(), "in the open project");
        TestEdit copy (elsewhere);
        expect (getSource (copy.clip (0, 0)) == moved.getChildFile ("Samples/inside.wav"));

        beginTest ("Audio from elsewhere keeps its full path");
        TestEdit far;
        far.addTone (0, 0.0);
        const auto other = far.folder.getChildFile ("Deep").getChildFile ("Far.tracktionedit");
        expect (projectFile::write (*far.edit, other, {}).wasOk());
        expectEquals (getStoredPath (other), far.tone.getFullPathName());
    }

    void testRecordings()
    {
        beginTest ("A saved project gets its own copy of the recordings");
        TestEdit t;
        const auto unsaved = HostBehaviour::getUnsavedRecordingsFolder (t.engine);
        expect (HostBehaviour::getRecordingsFolder (t.engine) == unsaved);
        const auto recording = unsaved.getChildFile ("2026-12-27 10-00-00.wav");
        unsaved.createDirectory();
        t.tone.copyFileTo (recording);
        t.commands.importFiles ({ recording }, &t.track (0), {});
        const auto project = t.folder.getChildFile ("Projects").getChildFile ("Demo.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());

        const auto own = projectFile::getRecordingsFolder (project);
        expect (own == project.getSiblingFile ("Demo Recordings"));
        expect (own.getChildFile (recording.getFileName()).existsAsFile());
        expect (recording.existsAsFile(), "the original stays, as undo may need it");
        expectEquals (getStoredPath (project), juce::String ("Demo Recordings/2026-12-27 10-00-00.wav"));
        expect (projectFile::write (*t.edit, project, project).wasOk());
        expectEquals (own.getNumberOfChildFiles (juce::File::findFiles), 1, "saving again makes no more copies");

        beginTest ("So does one saved under another name");
        TestEdit o (project);
        const auto renamed = t.folder.getChildFile ("Other").getChildFile ("Second.tracktionedit");
        expect (projectFile::write (*o.edit, renamed, project).wasOk());
        expect (projectFile::getRecordingsFolder (renamed).getChildFile (recording.getFileName()).existsAsFile());
        project.getParentDirectory().deleteRecursively();
        recording.deleteFile();
        TestEdit second (renamed);
        expect (missingAudio::find (*second.edit).isEmpty());

        beginTest ("New recordings go to the open project");
        HostBehaviour::setRecordingsFolder (t.engine, own);
        expect (HostBehaviour::getRecordingsFolder (t.engine) == own);
        HostBehaviour::setRecordingsFolder (t.engine, {});
        expect (HostBehaviour::getRecordingsFolder (t.engine) == unsaved);
    }

    void testMissingAudio()
    {
        beginTest ("Clips with missing audio stay, silent, until it is found");
        TestEdit t;
        const auto samples = t.folder.getChildFile ("Samples");
        samples.createDirectory();
        const auto kick = samples.getChildFile ("kick.wav"), snare = samples.getChildFile ("snare.wav");
        t.tone.copyFileTo (kick);
        t.tone.copyFileTo (snare);
        t.commands.importFiles ({ kick, snare }, &t.track (0), {});
        t.commands.importFiles ({ kick }, &t.track (1), {});
        const auto project = t.folder.getChildFile ("Missing.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        const auto level = [&]
        {
            // In an engine that is gone before the files are moved, as it keeps them open.
            TestEdit complete (project);
            return complete.getPeakDb (complete.render(), 2.5, 3.5);
        }();

        const auto moved = t.folder.getChildFile ("New place");
        expect (samples.moveFileTo (moved));
        TestEdit o (project);
        expectEquals (missingAudio::find (*o.edit).size(), 2, "each file once");
        expectEquals (o.numClips (0), 2);
        expect (missingAudio::isMissing (o.clip (0, 0)));
        expectWithinAbsoluteError (o.clip (0, 0).getPosition().getLength().inSeconds(), 2.0, 0.0001);
        expect (o.getPeakDb (o.render(), 0.0, 3.5) < -90.0f, "plays as silence");

        beginTest ("A project can be saved with audio still missing");
        const auto again = t.folder.getChildFile ("Still missing.tracktionedit");
        expect (projectFile::write (*o.edit, again, project).wasOk());
        expectEquals (missingAudio::find (*TestEdit (again).edit).size(), 2);

        beginTest ("Finding one file finds the others beside it, in one undo step");
        expectEquals (missingAudio::replace (o.commands, kick, moved.getChildFile ("kick.wav")), 2);
        expect (missingAudio::find (*o.edit).isEmpty());
        expect (getSource (o.clip (1, 0)) == moved.getChildFile ("kick.wav"), "in every clip that used it");
        expectWithinAbsoluteError (o.getPeakDb (o.render(), 2.5, 3.5), level, 0.2f, "heard again");
        o.commands.undo();
        expectEquals (missingAudio::find (*o.edit).size(), 2);
        expect (! o.commands.canUndo());
        o.commands.redo();
        expect (missingAudio::find (*o.edit).isEmpty());
    }

    void testBadFiles()
    {
        beginTest ("Files that are not projects are refused with a reason");
        TestEdit t;
        projectFile::Contents contents;
        const auto file = t.folder.getChildFile ("Bad.tracktionedit");
        expect (projectFile::read (file, contents).getErrorMessage().contains ("does not exist"));

        for (const auto* text : { "", "not xml", "<EDIT><TRACK>", "<PROPERTIES/>" })
        {
            file.replaceWithText (text);
            const auto result = projectFile::read (file, contents);
            expect (result.failed() && result.getErrorMessage().contains (file.getFullPathName()), text);
        }

        beginTest ("A failed save leaves the old file alone");
        file.replaceWithText ("precious");
        file.setReadOnly (true);
        const auto result = projectFile::write (*t.edit, file, {});
        expect (result.failed() && result.getErrorMessage().contains ("read-only"), result.getErrorMessage());
        file.setReadOnly (false);
        expectEquals (file.loadFileAsString(), juce::String ("precious"));
        expectEquals (t.folder.getNumberOfChildFiles (juce::File::findFiles, "Bad*"), 1, "and no temporary files");
    }

    void testBackup()
    {
        beginTest ("A backup remembers the project it belongs to");
        TestEdit t;
        t.addTone (0, 0.0);
        const auto backup = t.folder.getChildFile ("Backup.tracktionedit");
        const auto project = t.folder.getChildFile ("Projects/Real.tracktionedit");
        expect (projectFile::writeBackup (*t.edit, backup, project).wasOk());
        projectFile::Contents contents;
        expect (projectFile::read (backup, contents).wasOk());
        expect (contents.original == project);
        const auto opened = projectFile::createEdit (t.engine, contents);
        expect (opened != nullptr && missingAudio::find (*opened).isEmpty());

        expect (projectFile::writeBackup (*t.edit, backup, {}).wasOk());
        expect (projectFile::read (backup, contents).wasOk());
        expect (contents.original == juce::File(), "or that there was none");
    }

    void testArming()
    {
        beginTest ("No track is armed in a project that was just opened");
        TestEdit t;
        const auto project = t.folder.getChildFile ("Armed.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());

        // As an earlier version left it, one track for audio and one for MIDI.
        auto xml = juce::parseXML (project);
        auto* inputs = xml->createNewChildElement ("INPUTDEVICES");

        for (int i = 0; i < 2; ++i)
        {
            auto* destination = inputs->createNewChildElement ("INPUTDEVICE")->createNewChildElement ("INPUTDEVICEDESTINATION");
            destination->setAttribute ("targetID", t.track (i).itemID.toString());
            destination->setAttribute ("armed", 1);
        }

        expect (xml->writeTo (project));
        projectFile::Contents contents;
        expect (projectFile::read (project, contents).wasOk());
        int numFound = 0;

        const std::function<void (const juce::ValueTree&)> check = [&] (const auto& tree)
        {
            if (tree.hasType (te::IDs::INPUTDEVICEDESTINATION))
            {
                ++numFound;
                expect (! static_cast<bool> (tree[te::IDs::armed]));
                expect (tree.hasProperty (te::IDs::targetID), "but still connected");
            }

            for (const auto& child : tree)
                check (child);
        };

        check (contents.state);
        expectEquals (numFound, 2);
    }

    void testTempo()
    {
        beginTest ("Changing the tempo keeps everything on its beat");
        TestEdit t;
        auto& tone = t.addTone (0, 2.0);
        auto* notes = t.commands.insertMidiClip (t.track (1), seconds (4.0));
        notes->getSequence().addNote (60, te::BeatPosition::fromBeats (2.0), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        automation::addPoint (t.commands, volume, seconds (3.0), 0.5f);
        t.edit->getTransport().setLoopRange ({ seconds (0.0), seconds (4.0) });
        t.movePlayhead (2.0);

        t.commands.setTempo (60.0);
        const auto expectAt = [this] (te::TimePosition time, double expected, const char* what)
        {
            expectWithinAbsoluteError (time.inSeconds(), expected, 0.0001, what);
        };

        expectWithinAbsoluteError (t.edit->tempoSequence.getBpmAt ({}), 60.0, 0.0001);
        expectAt (tone.getPosition().getStart(), 4.0, "audio");
        expectWithinAbsoluteError (tone.getPosition().getLength().inSeconds(), 2.0, 0.0001, "at the speed it was recorded");
        expectAt (notes->getPosition().getStart(), 8.0, "MIDI");
        expectAt (notes->getPosition().getEnd(), 16.0, "two bars of it");
        expectAt (notes->getSequence().getNote (0)->getEditStartTime (*notes), 10.0, "its notes");
        expectAt (volume.getCurve().getPointTime (0), 6.0, "automation");
        expectAt (t.edit->getTransport().getLoopRange().getEnd(), 8.0, "the loop");
        expectAt (t.edit->getTransport().getPosition(), 4.0, "the playhead");

        beginTest ("One undo brings the tempo and everything back");
        t.commands.undo();
        expectWithinAbsoluteError (t.edit->tempoSequence.getBpmAt ({}), 120.0, 0.0001);
        expectAt (tone.getPosition().getStart(), 2.0, "audio");
        expectAt (notes->getPosition().getStart(), 4.0, "MIDI");
        expectAt (volume.getCurve().getPointTime (0), 3.0, "automation");
        expectAt (t.edit->getTransport().getLoopRange().getEnd(), 4.0, "the loop");
        t.commands.redo();
        expectAt (notes->getPosition().getStart(), 8.0, "and redo changes it again");
        expectAt (t.edit->getTransport().getLoopRange().getEnd(), 8.0, "the loop");

        beginTest ("The tempo stays within limits, and is saved with the time signature");
        t.commands.setTempo (1000.0);
        expectWithinAbsoluteError (t.edit->tempoSequence.getBpmAt ({}), 300.0, 0.0001);
        t.commands.setTempo (1.0);
        expectWithinAbsoluteError (t.edit->tempoSequence.getBpmAt ({}), 20.0, 0.0001);
        t.commands.setTempo (97.5);
        t.commands.setBeatsPerBar (3);
        const auto barOfBeat = [] (TestEdit& e, double beat)
        {
            return e.edit->tempoSequence.toBarsAndBeats (e.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (beat + 0.01))).bars;
        };
        expectEquals (barOfBeat (t, 2.0), 0);
        expectEquals (barOfBeat (t, 3.0), 1, "three beats to the bar");

        const auto project = t.folder.getChildFile ("Tempo.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit o (project);
        expectWithinAbsoluteError (o.edit->tempoSequence.getBpmAt ({}), 97.5, 0.0001);
        expectEquals (o.edit->tempoSequence.getTimeSigAt (te::TimePosition()).getStringTimeSig(), juce::String ("3/4"));
        expectEquals (barOfBeat (o, 3.0), 1);
        expectWithinAbsoluteError (o.clip (1, 0).getPosition().getStart().inSeconds(), notes->getPosition().getStart().inSeconds(), 0.0001);

        beginTest ("The same tempo again is not a step to undo");
        while (t.commands.canUndo())
            t.commands.undo();

        t.commands.setTempo (120.0);
        t.commands.setBeatsPerBar (4);
        expect (! t.commands.canUndo());
    }

    void testView()
    {
        beginTest ("The zoom and the scroll position are saved, without counting as a change");
        TestEdit t;
        expect (! StoredView::load (*t.edit).has_value());
        ChangeTracker changes (*t.edit, { [] { return true; }, [] { return false; } });

        for (int i = 0; i < 12; ++i)
            t.commands.addTrack();

        changes.reset();

        {
            TimelineView view (t.commands);
            view.setSize (1000, 500);
            view.zoom (4.0);
            view.storeView();
        }

        expect (! changes.hasChanges());
        auto stored = StoredView::load (*t.edit);
        expect (stored.has_value());
        expectWithinAbsoluteError (stored->pixelsPerSecond, 400.0, 0.001);
        StoredView { stored->pixelsPerSecond, 7.25, 160 }.store (*t.edit);
        const auto project = t.folder.getChildFile ("View.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());

        TestEdit o (project);
        {
            TimelineView view (o.commands);
            view.setSize (1000, 500);
            view.storeView();
        }
        stored = StoredView::load (*o.edit);
        expect (stored.has_value());
        expectWithinAbsoluteError (stored->pixelsPerSecond, 400.0, 0.001);
        expectWithinAbsoluteError (stored->firstVisibleSecond, 7.25, 0.001);
        expectEquals (stored->top, 160);

        beginTest ("A damaged view is put right");
        StoredView { 1.0e9, -5.0, -20 }.store (*o.edit);
        stored = StoredView::load (*o.edit);
        expectEquals (stored->pixelsPerSecond, TimelineScale::kMaxPixelsPerSecond);
        expectEquals (stored->firstVisibleSecond, 0.0);
        expectEquals (stored->top, 0);
    }

    void testPreferences()
    {
        beginTest ("Preferences are kept");
        TestEdit t;

        {
            Preferences preferences (t.folder);
            expect (preferences.getRecentProjects().isEmpty());
            expect (preferences.getPluginFolders() == nullptr);
            expectEquals (preferences.getAutosaveMinutes(), 5);
            expectEquals (preferences.getInterfaceScale(), 1.0);
            expect (preferences.getStartsWithLastProject());
            expect (preferences.getProjectBeingOpened() == juce::File());
            const Workspace fresh = preferences.getWorkspace();
            expect (fresh.panels.actions && fresh.panels.browser && ! fresh.panels.bottom && fresh.window.isEmpty());

            for (int i = 0; i < 12; ++i)
                preferences.addRecentProject (t.folder.getChildFile ("Project " + juce::String (i) + ".tracktionedit"));

            preferences.addRecentProject (t.folder.getChildFile ("Project 5.tracktionedit"));
            preferences.removeRecentProject (t.folder.getChildFile ("Project 11.tracktionedit"));
            juce::FileSearchPath folders;
            folders.add (t.folder.getChildFile ("Plugins; and more"));
            folders.add (t.folder.getChildFile ("Other"));
            preferences.setPluginFolders (folders);
            preferences.setProjectFolder (t.folder);
            preferences.setAutosaveMinutes (0);
            preferences.setInterfaceScale (1.25);
            preferences.setStartsWithLastProject (false);
            preferences.setProjectBeingOpened (t.folder.getChildFile ("Crashes.tracktionedit"));

            Workspace workspace;
            workspace.panels = { false, true, true };
            workspace.sizes = { 180.0, 333.0, 412.0 };
            workspace.browserTab = 2;
            workspace.bottomTab = 1;
            workspace.window = "fs 10 20 1300 700";
            preferences.setWorkspace (workspace);
        }

        expect (t.folder.getChildFile ("Preferences.xml").existsAsFile());
        Preferences preferences (t.folder);
        const auto recent = preferences.getRecentProjects();
        expectEquals (recent.size(), 9);
        expectEquals (recent[0].getFileNameWithoutExtension(), juce::String ("Project 5"), "latest first");
        expectEquals (recent[1].getFileNameWithoutExtension(), juce::String ("Project 10"));
        const auto folders = preferences.getPluginFolders();
        expect (folders != nullptr && folders->getNumPaths() == 2);
        expect (folders != nullptr && (*folders)[0] == t.folder.getChildFile ("Plugins; and more"));
        expect (preferences.getProjectFolder() == t.folder);
        expectEquals (preferences.getAutosaveMinutes(), 0);
        expectEquals (preferences.getInterfaceScale(), 1.25);
        expect (! preferences.getStartsWithLastProject(), "start");
        expect (preferences.getProjectBeingOpened() == t.folder.getChildFile ("Crashes.tracktionedit"), "being opened");
        preferences.setProjectBeingOpened ({});
        expect (preferences.getProjectBeingOpened() == juce::File(), "removed for good, also if it was there from the start");

        const auto workspace = preferences.getWorkspace();
        expect (! workspace.panels.actions && workspace.panels.browser && workspace.panels.bottom, "panels");
        expect (workspace.sizes == std::array<double, 3> { 180.0, 333.0, 412.0 }, "sizes");
        expect (workspace.browserTab == 2 && workspace.bottomTab == 1, "tabs");
        expectEquals (workspace.window, juce::String ("fs 10 20 1300 700"));

        beginTest ("An empty list of plugin folders is not the default one");
        preferences.usePluginFolderDefaults();
        expect (preferences.getPluginFolders() == nullptr, "chosen in an earlier session");
        preferences.setPluginFolders ({});
        expect (preferences.getPluginFolders() != nullptr && preferences.getPluginFolders()->getNumPaths() == 0);
        preferences.usePluginFolderDefaults();
        expect (preferences.getPluginFolders() == nullptr);
        preferences.clearRecentProjects();
        expect (preferences.getRecentProjects().isEmpty());
    }
};

static ProjectTests projectTests;
