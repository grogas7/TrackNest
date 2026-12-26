#pragma once

#include "../src/EditCommands.h"
#include "../src/TestTone.h"

/** An Edit with two empty tracks. It opens no audio device, and keeps its files in a
    temporary folder that goes with it.
*/
class TestEdit final
{
    struct Storage final : public tracktion::PropertyStorage
    {
        explicit Storage (juce::File f) : PropertyStorage ("DAW tests"), folder (std::move (f)) {}

        juce::File getAppCacheFolder() override     { return folder; }
        juce::File getAppPrefsFolder() override     { return folder; }

        juce::File folder;
    };

    struct Behaviour final : public tracktion::EngineBehaviour
    {
        bool autoInitialiseDeviceManager() override     { return false; }
    };

    struct TemporaryFolder
    {
        TemporaryFolder()       { folder.createDirectory(); }
        ~TemporaryFolder()      { folder.deleteRecursively(); }

        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getNonexistentChildFile ("DAW tests", {});
    };

    TemporaryFolder temporary;

public:
    TestEdit()
    {
        edit->ensureNumberOfAudioTracks (2);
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

    juce::File folder { temporary.folder };
    juce::File tone { folder.getChildFile ("tone.wav") };

    tracktion::Engine engine { std::make_unique<Storage> (folder), nullptr, std::make_unique<Behaviour>() };
    std::unique_ptr<tracktion::Edit> edit { tracktion::Edit::createSingleTrackEdit (engine) };
    EditCommands commands { *edit };
};
