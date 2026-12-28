#include "Recorder.h"

#include "AudioDeviceSettings.h"
#include "AudioInputs.h"
#include "ClipOverlap.h"
#include "HostBehaviour.h"
#include "Log.h"
#include "MidiInputs.h"

namespace te = tracktion;

namespace
{

/** Tracktion refuses to record in a shorter loop. */
const auto kMinLoopLength = te::TimeDuration::fromSeconds (2.0);

/** Even a quiet room is well above this. Only a dead or blocked input stays below. */
constexpr float kSilenceDb = -99.0f;

/** Recording in a loop makes one file for each time round. Tracktion shows the first and
    keeps the rest as takes, which cannot be chosen between outside one of its projects. So
    use the last complete one, which is what the user was working towards. The other files
    stay in the folder.
*/
void useLastCompletePass (te::WaveAudioClip& clip, te::TimeDuration loopLength)
{
    auto takes = clip.state.getChildWithName (te::IDs::TAKES);

    if (! takes.isValid())
        return;

    auto* undoManager = &clip.edit.getUndoManager();
    juce::File lastComplete;

    // The first pass is listed again at the end.
    for (int i = 0; i < takes.getNumChildren() - 1; ++i)
    {
        auto take = takes.getChild (i);
        const auto file = te::SourceFileReference (clip.edit, take, te::IDs::source).getFile();

        if (te::AudioFile (clip.edit.engine, file).getLength() > loopLength.inSeconds() - 0.05)
            lastComplete = file;
    }

    clip.state.removeChild (takes, undoManager);

    if (lastComplete.existsAsFile())
        clip.getSourceFileReference().setToFile (lastComplete, te::SourceFileReference::PathStyle::alwaysAbsolute, false);
}

} // namespace

Recorder::Recorder (te::Edit& e)
    : edit (e)
{
    edit.getTransport().addListener (this);
}

Recorder::~Recorder()
{
    edit.getTransport().removeListener (this);
    stopMeasuring();
}

bool Recorder::isRecording() const
{
    return edit.getTransport().isRecording();
}

juce::Result Recorder::start()
{
    auto& transport = edit.getTransport();

    if (isRecording())
        return juce::Result::ok();

    juce::Array<te::AudioTrack*> audioTracks;

    for (auto* track : te::getAudioTracks (edit))
        if (audioInputs::isArmed (*track))
            audioTracks.add (track);

    if (audioTracks.isEmpty() && ! midiInputs::isAnyArmed (edit))
        return juce::Result::fail ("No track is armed for recording. Press R on a track to record audio, or MIDI to record notes."
                                   + juce::String (audioInputs::getAll (edit.engine).isEmpty()
                                                       ? "\n\nNo audio input is open. Choose one in the Audio device tab first." : ""));

    if (transport.looping && transport.getLoopRange().getLength() < kMinLoopLength)
        return juce::Result::fail ("The loop has to be at least 2 seconds long to record in it. "
                                   "Lengthen it, or switch looping off.");

    // Tracktion says nothing if it cannot create the file.
    if (const auto folder = HostBehaviour::getRecordingsFolder (edit.engine);
        ! audioTracks.isEmpty() && (folder.createDirectory().failed() || ! folder.hasWriteAccess()))
        return juce::Result::fail ("Recordings cannot be saved in " + folder.getFullPathName());

    const auto wasPlaying = transport.isPlaying();
    warning.clear();
    startMeasuring (audioTracks);
    transport.record (false);

    // The transport can report that it is recording when the inputs did not start.
    auto hasStarted = isRecording();

    for (auto* track : audioTracks)
        hasStarted = hasStarted && trackInputs::isRecording (*track, trackInputs::Kind::audio);

    if (! hasStarted)
    {
        logMessage ("ERROR: recording did not start");

        if (wasPlaying)
            transport.stopRecording (true);
        else if (transport.isPlaying())
            transport.stop (true, false);

        stopMeasuring();
        return juce::Result::fail ("Recording could not be started. The input or the file could not be opened.");
    }

    juce::StringArray sources;

    for (auto* track : te::getAudioTracks (edit))
        for (const auto kind : { trackInputs::Kind::audio, trackInputs::Kind::midi })
            for (auto* instance : trackInputs::getInstances (*track, kind))
                if (instance->isRecording (track->itemID))
                    sources.add (track->getName() + " from " + instance->owner.getName());

    // With a count-in, the playhead starts out before it.
    auto from = transport.getPosition();

    for (auto* track : te::getAudioTracks (edit))
        from = std::max (from, trackInputs::getRecordingStart (*track).value_or (from));

    logMessage ("Recording from " + juce::String (from.inSeconds(), 3) + " s: " + sources.joinIntoString (", "));
    return juce::Result::ok();
}

void Recorder::stop()
{
    edit.getTransport().stopRecording();
}

//==============================================================================
void Recorder::startMeasuring (const juce::Array<te::AudioTrack*>& tracks)
{
    stopMeasuring();

    for (auto* track : tracks)
    {
        if (auto* measurer = audioInputs::getLevelMeasurer (*track))
        {
            auto level = std::make_unique<InputLevel>();
            level->trackID = track->itemID;
            level->measurer = measurer;
            measurer->addClient (level->client);
            inputLevels.push_back (std::move (level));
        }
    }
}

void Recorder::stopMeasuring()
{
    for (auto& level : inputLevels)
        if (level->measurer != nullptr)
            level->measurer->removeClient (level->client);

    inputLevels.clear();
}

//==============================================================================
// Called for each input, just before Tracktion adds what was recorded to the Edit.
void Recorder::recordingAboutToStop (te::InputDeviceInstance&, te::EditItemID)
{
    if (! std::exchange (hasOpenedStep, true))
        edit.getUndoManager().beginNewTransaction ("Record");
}

void Recorder::recordingFinished (te::InputDeviceInstance& input, te::EditItemID trackID,
                                  const juce::ReferenceCountedArray<te::Clip>& clips)
{
    if (auto* track = te::findAudioTrackForID (edit, trackID))
    {
        if (input.owner.isMidi())
            logMessage ("Recorded MIDI on " + track->getName() + ", new clips: " + juce::String (clips.size()));
        else
            audioRecordingFinished (*track, input.owner, clips);

        // What was recorded last is what the user wants to hear.
        juce::Array<te::EditItemID> ids;

        for (auto* clip : clips)
            ids.add (clip->itemID);

        makeRoomForClips (edit, ids);
    }

    if (onClipRecorded != nullptr)
        for (auto* clip : clips)
            onClipRecorded (*clip);
}

void Recorder::audioRecordingFinished (te::AudioTrack& track, te::InputDevice& device,
                                       const juce::ReferenceCountedArray<te::Clip>& clips)
{
    auto peak = std::optional<float>();

    for (auto& level : inputLevels)
        if (level->trackID == track.itemID)
            for (int i = 0; i < level->client.getNumChannelsUsed(); ++i)
                peak = juce::jmax (peak.value_or (-100.0f), level->client.getAndClearAudioLevel (i).dB);

    const auto description = track.getName() + " from " + device.getName()
                           + (peak.has_value() ? ", highest input level " + juce::String (*peak, 1) + " dB" : juce::String());

    if (clips.isEmpty())
    {
        logMessage ("ERROR: no audio clip was made on " + description);
        return;
    }

    for (auto* clip : clips)
    {
        if (auto* audioClip = dynamic_cast<te::WaveAudioClip*> (clip))
        {
            useLastCompletePass (*audioClip, edit.getTransport().getLoopRange().getLength());
            logMessage ("Recorded " + juce::String (clip->getPosition().getLength().inSeconds(), 3) + " s of audio on "
                        + description + ", file: " + audioClip->getOriginalFile().getFullPathName());
        }
    }

    if (peak.has_value() && *peak <= kSilenceDb)
    {
        const auto problem = audioInputs::findAccessProblem (edit.engine);
        warning = "Nothing but silence came in from " + device.getName() + ".\n\n"
                  + (problem.isNotEmpty() ? problem : AudioDeviceSettings::isAsio (edit.engine) ? juce::String (
                  "Check that the microphone is connected and not muted, and that its input is switched on in the driver's own "
                  "window, which the ASIO control panel button in the Audio device tab opens.") : juce::String (
                  "Check that the microphone is not muted, that it is the input chosen in the Audio device tab, and that "
                  "the system lets desktop apps use it. On Windows that is in Settings > Privacy & security > Microphone."));
    }
}

void Recorder::recordingStopped (te::SyncPoint, bool)
{
    // The step stays open, for the reason given in EditCommands::perform().
    hasOpenedStep = false;
    stopMeasuring();

    if (const auto message = std::exchange (warning, {}); message.isNotEmpty())
    {
        logMessage ("WARNING: " + message);

        if (onWarning != nullptr)
            onWarning (message);
    }
}
