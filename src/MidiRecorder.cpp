#include "MidiRecorder.h"

#include "Log.h"
#include "MidiInputs.h"

namespace te = tracktion;

namespace
{

/** Tracktion refuses to record in a shorter loop. */
const auto kMinLoopLength = te::TimeDuration::fromSeconds (2.0);

} // namespace

MidiRecorder::MidiRecorder (te::Edit& e)
    : edit (e)
{
    edit.getTransport().addListener (this);
}

MidiRecorder::~MidiRecorder()
{
    edit.getTransport().removeListener (this);
}

bool MidiRecorder::isRecording() const
{
    return edit.getTransport().isRecording();
}

juce::Result MidiRecorder::start()
{
    auto& transport = edit.getTransport();

    if (isRecording())
        return juce::Result::ok();

    if (! midiInputs::isAnyArmed (edit))
        return juce::Result::fail ("No track is armed for MIDI recording. Press R on a track first. "
                                   "Recording audio from a microphone is not possible yet.");

    if (transport.looping && transport.getLoopRange().getLength() < kMinLoopLength)
        return juce::Result::fail ("The loop has to be at least 2 seconds long to record in it. "
                                   "Lengthen it, or switch looping off.");

    transport.record (false);

    if (! isRecording())
        return juce::Result::fail ("Recording could not be started.");

    logMessage ("Recording MIDI from " + juce::String (transport.getPosition().inSeconds(), 3) + " s");
    return juce::Result::ok();
}

void MidiRecorder::stop()
{
    edit.getTransport().stopRecording();
}

// Called for each track, just before Tracktion adds what was recorded to the Edit.
void MidiRecorder::recordingAboutToStop (te::InputDeviceInstance&, te::EditItemID)
{
    if (! std::exchange (hasOpenedStep, true))
        edit.getUndoManager().beginNewTransaction ("Record MIDI");
}

void MidiRecorder::recordingFinished (te::InputDeviceInstance&, te::EditItemID trackID,
                                      const juce::ReferenceCountedArray<te::Clip>& clips)
{
    if (auto* track = te::findAudioTrackForID (edit, trackID))
        logMessage ("Recorded MIDI on " + track->getName() + ", new clips: " + juce::String (clips.size()));

    if (onClipRecorded != nullptr)
        for (auto* clip : clips)
            onClipRecorded (*clip);
}

void MidiRecorder::recordingStopped (te::SyncPoint, bool)
{
    if (std::exchange (hasOpenedStep, false))
        edit.getUndoManager().beginNewTransaction();
}
