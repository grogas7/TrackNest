#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>
#include <memory>
#include <vector>

/** Starts and stops recording audio and MIDI onto the armed tracks, and makes each
    recording one undo step.
*/
class Recorder final : private tracktion::TransportControl::Listener
{
public:
    explicit Recorder (tracktion::Edit&);
    ~Recorder() override;

    /** Starts playback too if it was stopped. Fails with a reason if nothing can be recorded. */
    juce::Result start();

    /** Playback carries on. */
    void stop();
    bool isRecording() const;

    /** Called with each new clip. Notes recorded over an existing clip go into that one. */
    std::function<void (tracktion::Clip&)> onClipRecorded;

    /** Called with a message if a recording was made but something is wrong with it. */
    std::function<void (const juce::String&)> onWarning;

private:
    /** Keeps the highest level that came in on one track. */
    struct InputLevel
    {
        tracktion::EditItemID trackID;
        juce::WeakReference<tracktion::LevelMeasurer> measurer;
        tracktion::LevelMeasurer::Client client;
    };

    void startMeasuring (const juce::Array<tracktion::AudioTrack*>&);
    void stopMeasuring();
    void audioRecordingFinished (tracktion::AudioTrack&, tracktion::InputDevice&,
                                 const juce::ReferenceCountedArray<tracktion::Clip>&);

    void recordingAboutToStop (tracktion::InputDeviceInstance&, tracktion::EditItemID) override;
    void recordingFinished (tracktion::InputDeviceInstance&, tracktion::EditItemID,
                            const juce::ReferenceCountedArray<tracktion::Clip>&) override;
    void recordingStopped (tracktion::SyncPoint, bool) override;

    tracktion::Edit& edit;
    bool hasOpenedStep = false;
    std::vector<std::unique_ptr<InputLevel>> inputLevels;
    juce::String warning;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Recorder)
};
