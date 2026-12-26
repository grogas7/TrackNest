#pragma once

#include "../src/EditCommands.h"
#include "../src/HostBehaviour.h"
#include "../src/ProjectFile.h"
#include "../src/TestTone.h"

/** An Edit with two empty tracks. It opens no audio device, and keeps its files in a
    temporary folder that goes with it.
*/
class TestEdit final
{
    struct Storage final : public tracktion::PropertyStorage
    {
        explicit Storage (juce::File f) : PropertyStorage ("TrackNest tests"), folder (std::move (f)) {}

        juce::File getAppCacheFolder() override     { return folder; }
        juce::File getAppPrefsFolder() override     { return folder; }

        juce::File folder;
    };

    struct Behaviour final : public HostBehaviour
    {
        bool autoInitialiseDeviceManager() override     { return false; }
        bool canScanPluginsOutOfProcess() override      { return false; }
    };

    struct UI final : public tracktion::UIBehaviour
    {
        void runTaskWithProgressBar (tracktion::ThreadPoolJobWithProgress& task) override
        {
            while (task.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {}
        }
    };

    struct TemporaryFolder
    {
        TemporaryFolder()       { folder.createDirectory(); }
        ~TemporaryFolder()      { folder.deleteRecursively(); }

        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("TrackNest tests " + juce::Uuid().toString());
    };

    TemporaryFolder temporary;

public:
    TestEdit()
        : TestEdit ([] (tracktion::Engine& e) { return projectFile::createNew (e); })
    {
    }

    /** Opens a project in an engine of its own, as starting the app again would. */
    explicit TestEdit (const juce::File& project)
        : TestEdit ([&project] (tracktion::Engine& e) -> std::unique_ptr<tracktion::Edit>
          {
              projectFile::Contents contents;

              if (projectFile::read (project, contents).failed())
                  return {};

              return projectFile::createEdit (e, contents);
          })
    {
    }

    explicit TestEdit (const std::function<std::unique_ptr<tracktion::Edit> (tracktion::Engine&)>& create)
        : edit (create (engine))
    {
        edit->getUndoManager().clearUndoHistory();
        createTestToneIfMissing (tone);
    }

    tracktion::AudioTrack& track (int index)            { return *commands.getTracks()[index]; }
    tracktion::Clip& clip (int trackIndex, int index)   { return *track (trackIndex).getClips()[index]; }
    int numClips (int trackIndex)                       { return track (trackIndex).getClips().size(); }

    /** Puts the two second tone on a track and selects it. */
    tracktion::Clip& addTone (int trackIndex, double start)
    {
        commands.importFiles ({ tone }, &track (trackIndex), tracktion::TimePosition::fromSeconds (start));
        return *commands.getSelectedClips().getFirst();
    }

    void movePlayhead (double seconds)
    {
        edit->getTransport().setPosition (tracktion::TimePosition::fromSeconds (seconds));
    }

    /** Plays the Edit into memory as fast as possible, through the same graph as real playback. */
    juce::AudioBuffer<float> render()
    {
        const auto file = folder.getNonexistentChildFile ("render", ".wav");

        // Renderer's simpler functions ignore mute and solo, as they are meant for freezing tracks.
        tracktion::Renderer::Parameters parameters (*edit);
        parameters.destFile = file;
        parameters.audioFormat = edit->engine.getAudioFileFormatManager().getWavFormat();
        parameters.bitDepth = 24;
        parameters.useMasterPlugins = true;
        parameters.checkNodesForAudio = false;
        parameters.sampleRateForAudio = renderedSampleRate;
        parameters.blockSizeForAudio = 512;
        parameters.time = { tracktion::TimePosition(), edit->getLength() };
        parameters.tracksToDo = tracktion::toBitSet (tracktion::getAllTracks (*edit));

        if (tracktion::Renderer::renderToFile ({}, parameters) == juce::File())
            return {};

        juce::WavAudioFormat format;
        const std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (file.createInputStream().release(), true));

        if (reader == nullptr)
            return {};

        renderedSampleRate = reader->sampleRate;
        juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples);
        reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
        return audio;
    }

    /** The highest level of a channel between two times, in decibels. */
    float getPeakDb (const juce::AudioBuffer<float>& audio, double startSeconds, double endSeconds, int channel = 0) const
    {
        const auto start = juce::jlimit (0, audio.getNumSamples(), juce::roundToInt (startSeconds * renderedSampleRate));
        const auto end = juce::jlimit (start, audio.getNumSamples(), juce::roundToInt (endSeconds * renderedSampleRate));
        return juce::Decibels::gainToDecibels (audio.getMagnitude (channel, start, end - start));
    }

    double renderedSampleRate = 44100.0;

    juce::File folder { temporary.folder };
    juce::File tone { folder.getChildFile ("tone.wav") };

    tracktion::Engine engine { std::make_unique<Storage> (folder), std::make_unique<UI>(), std::make_unique<Behaviour>() };
    std::unique_ptr<tracktion::Edit> edit;
    EditCommands commands { *edit };
};
