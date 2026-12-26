#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>

/** Starts and stops recording MIDI onto the armed tracks, and makes each recording one
    undo step.
*/
class MidiRecorder final : private tracktion::TransportControl::Listener
{
public:
    explicit MidiRecorder (tracktion::Edit&);
    ~MidiRecorder() override;

    /** Starts playback too if it was stopped. Fails with a reason if nothing can be recorded. */
    juce::Result start();

    /** Playback carries on. */
    void stop();
    bool isRecording() const;

    /** Called with each new clip. Notes recorded over an existing clip go into that one. */
    std::function<void (tracktion::Clip&)> onClipRecorded;

private:
    void recordingAboutToStop (tracktion::InputDeviceInstance&, tracktion::EditItemID) override;
    void recordingFinished (tracktion::InputDeviceInstance&, tracktion::EditItemID,
                            const juce::ReferenceCountedArray<tracktion::Clip>&) override;
    void recordingStopped (tracktion::SyncPoint, bool) override;

    tracktion::Edit& edit;
    bool hasOpenedStep = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiRecorder)
};
