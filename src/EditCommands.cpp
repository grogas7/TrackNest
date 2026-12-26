#include "EditCommands.h"

#include "Automation.h"
#include "Log.h"
#include "PluginChain.h"
#include "Routing.h"
#include "TrackColours.h"

#include <algorithm>
#include <limits>

namespace te = tracktion;

namespace
{

const auto kMinClipLength = te::TimeDuration::fromSeconds (0.01);
constexpr int kNewClipBars = 2;

/** Notes which parts of the Edit have their properties changed while it exists. */
struct PropertyChangeRecorder final : private juce::ValueTree::Listener
{
    explicit PropertyChangeRecorder (const juce::ValueTree& s) : state (s)      { state.addListener (this); }
    ~PropertyChangeRecorder() override                                          { state.removeListener (this); }

    bool hasChanged (const juce::ValueTree& tree) const                         { return changed.contains (tree); }

private:
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier&) override
    {
        changed.addIfNotAlreadyThere (tree);
    }

    juce::ValueTree state;
    juce::Array<juce::ValueTree> changed;
};

} // namespace

EditCommands::EditCommands (te::Edit& e)
    : edit (e),
      selection (e.engine)
{
    selection.edit = &edit;
}

//==============================================================================
void EditCommands::undo()    { if (canUndo()) undoOrRedo ([this] { edit.undo(); }); }
void EditCommands::redo()    { if (canRedo()) undoOrRedo ([this] { edit.redo(); }); }

void EditCommands::undoOrRedo (const std::function<void()>& step)
{
    // A clip put back on another track becomes a new object with the same ID.
    juce::Array<te::EditItemID> selected;

    for (auto* clip : getSelectedClips())
        selected.add (clip->itemID);

    const PropertyChangeRecorder changes (edit.state);
    step();

    routing::refreshOutputs (edit);

    // This restores the values stored in the Edit, but Tracktion leaves the live parameters
    // where they were. Only those that did change may be updated: the stored value of any
    // other can be one that automation left behind.
    for (auto* plugin : te::getAllPlugins (edit, true))
        if (changes.hasChanged (plugin->state))
            for (auto* parameter : plugin->getAutomatableParameters())
                // A single automation point moves with its parameter, which would be a new
                // change and wipe out what could be redone.
                if (parameter->getCurve().getNumPoints() != 1)
                    parameter->updateFromAttachedValue();

    automation::followCurves (edit);

    selectClips (selected);
}

bool EditCommands::canUndo() const  { return ! edit.getTransport().isRecording() && edit.getUndoManager().canUndo(); }
bool EditCommands::canRedo() const  { return ! edit.getTransport().isRecording() && edit.getUndoManager().canRedo(); }

void EditCommands::beginStep (const juce::String& name)
{
    edit.getUndoManager().beginNewTransaction (name);
}

void EditCommands::perform (const juce::String& name, const std::function<void()>& change)
{
    beginStep (name);
    change();

    // The step stays open until the next one begins. When clips or tracks are added or
    // moved, Tracktion puts them in order a moment later, with undo. In a step of its own,
    // that would be an undo that appears to do nothing.
}

//==============================================================================
juce::Array<te::AudioTrack*> EditCommands::getTracks() const
{
    return te::getAudioTracks (edit);
}

te::AudioTrack* EditCommands::getCurrentTrack() const
{
    if (auto* track = te::findAudioTrackForID (edit, currentTrackID))
        return track;

    return getTracks().getFirst();
}

void EditCommands::setCurrentTrack (te::AudioTrack& track)
{
    if (currentTrackID != track.itemID)
    {
        currentTrackID = track.itemID;
        sendChangeMessage();
    }
}

te::AudioTrack* EditCommands::insertTrackAtEnd()
{
    auto* track = edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr).get();

    if (track != nullptr)
        trackColours::assign (*track, &edit.getUndoManager());

    return track;
}

void EditCommands::addTrack()
{
    te::AudioTrack* added = nullptr;
    perform ("Add track", [&] { added = insertTrackAtEnd(); });

    if (added != nullptr)
        setCurrentTrack (*added);
}

void EditCommands::removeTrack (te::AudioTrack& track)
{
    for (auto* plugin : track.pluginList)
        pluginChain::storeSettings (*plugin);

    edit.getTransport().stopIfRecording();

    perform ("Remove " + track.getName(), [&]
    {
        // Whatever fed this track would go silent.
        for (auto* other : getTracks())
        {
            if (other->getOutput().getDestinationTrack() == &track)
                other->getOutput().setOutputToDefaultDevice (false);

            if (auto* send = routing::findSend (*other, track))
                send->removeFromParent();
        }

        edit.deleteTrack (&track);

        // Outputs are stored as track numbers, which have now changed.
        for (auto* other : getTracks())
            other->getOutput().flushStateToValueTree();
    });

    sendChangeMessage();
}

te::AudioTrack* EditCommands::addReturnTrack()
{
    te::AudioTrack* added = nullptr;

    perform ("Add return track", [&]
    {
        const auto bus = routing::getFreeBusNumber (edit);
        added = insertTrackAtEnd();

        if (added == nullptr)
            return;

        added->setName ("Return " + juce::String (bus + 1));
        added->state.setProperty (te::IDs::soloIsolate, true, &edit.getUndoManager());

        auto input = te::createValueTree (te::IDs::PLUGIN,
                                          te::IDs::type, te::AuxReturnPlugin::xmlTypeName,
                                          te::IDs::busNum, bus);
        added->pluginList.insertPlugin (input, 0);
    });

    if (added != nullptr)
        setCurrentTrack (*added);

    return added;
}

bool EditCommands::setOutput (te::AudioTrack& track, te::AudioTrack* destination)
{
    if (destination != nullptr && ! routing::canFeed (track, *destination))
        return false;

    if (destination == track.getOutput().getDestinationTrack())
        return true;

    perform ("Change output", [&]
    {
        if (destination != nullptr)
            track.getOutput().setOutputToTrack (destination);
        else
            track.getOutput().setOutputToDefaultDevice (false);
    });

    return true;
}

bool EditCommands::addSend (te::AudioTrack& track, te::AudioTrack& toReturn)
{
    auto* input = routing::getBusInput (toReturn);

    if (input == nullptr || routing::findSend (track, toReturn) != nullptr || ! routing::canFeed (track, toReturn))
        return false;

    perform ("Add send", [&]
    {
        auto send = te::AuxSendPlugin::create();
        send.setProperty (te::IDs::busNum, input->busNumber.get(), nullptr);

        // After the fader, so that turning the track down turns this down too, and after
        // the sends that are already there.
        auto index = track.pluginList.indexOf (track.getVolumePlugin()) + 1;

        for (auto* other : routing::getSends (track))
            index = juce::jmax (index, track.pluginList.indexOf (other) + 1);

        track.pluginList.insertPlugin (send, index);
    });

    return true;
}

void EditCommands::removeSend (te::AuxSendPlugin& send)
{
    perform ("Remove send", [&] { send.removeFromParent(); });
}

void EditCommands::setPreFader (te::AudioTrack& track, te::AuxSendPlugin& send, bool shouldBePreFader)
{
    auto* volume = track.getVolumePlugin();

    if (volume == nullptr || routing::isPreFader (track, send) == shouldBePreFader)
        return;

    perform (shouldBePreFader ? "Send before fader" : "Send after fader", [&]
    {
        // Taking the fader's place puts it on the other side, whichever that is.
        auto list = volume->state.getParent();
        list.moveChild (list.indexOf (send.state), list.indexOf (volume->state), &edit.getUndoManager());
    });
}

void EditCommands::renameTrack (te::AudioTrack& track, const juce::String& name)
{
    if (name != track.getName())
        perform ("Rename track", [&] { track.setName (name); });
}

void EditCommands::setTrackColour (te::AudioTrack& track, int place)
{
    if (place != trackColours::getPlace (track))
        perform ("Change track colour", [&] { trackColours::setPlace (track, place, &edit.getUndoManager()); });
}

void EditCommands::setTrackColour (te::AudioTrack& track, juce::Colour colour)
{
    if (colour != track.getColour())
        perform ("Change track colour", [&] { trackColours::setColour (track, colour, &edit.getUndoManager()); });
}

// AudioTrack::setMute() and setSolo() leave the undo history out, so set the same
// properties with it. The track follows its state either way.
void EditCommands::setMuted (te::AudioTrack& track, bool shouldMute)
{
    perform (shouldMute ? "Mute" : "Unmute",
             [&] { track.state.setProperty (te::IDs::mute, shouldMute, &edit.getUndoManager()); });
}

void EditCommands::setSoloed (te::AudioTrack& track, bool shouldSolo)
{
    perform (shouldSolo ? "Solo" : "Unsolo",
             [&] { track.state.setProperty (te::IDs::solo, shouldSolo, &edit.getUndoManager()); });
}

void EditCommands::beginGainChange (te::AudioTrack& track)
{
    if (auto* volume = track.getVolumePlugin())
        beginParameterChange (*volume->volParam);
}

void EditCommands::beginParameterChange (te::AutomatableParameter& parameter)
{
    // A value that was never changed is not stored in the Edit at all. Undoing back to that
    // would make Tracktion store it afresh, as a new step that wipes out what could be
    // redone. Setting the value it already has stores it without an undo step.
    if (parameter.getDefaultValue().has_value())
        parameter.setParameter (parameter.getCurrentValue(), juce::sendNotification);

    beginStep ("Change " + parameter.getParameterName().toLowerCase());

    if (onParameterChange != nullptr)
        onParameterChange();
}

//==============================================================================
void EditCommands::removePlugin (te::Plugin& plugin)
{
    pluginChain::storeSettings (plugin);
    perform ("Remove " + plugin.getName(), [&] { plugin.deleteFromParent(); });
}

void EditCommands::setPluginBypassed (te::Plugin& plugin, bool shouldBypass)
{
    perform ("Bypass " + plugin.getName(), [&] { plugin.setEnabled (! shouldBypass); });
}

//==============================================================================
juce::String EditCommands::getImportPattern() const
{
    return edit.engine.getAudioFileFormatManager().readFormatManager.getWildcardForAllFormats();
}

bool EditCommands::canImport (const juce::File& file) const
{
    return edit.engine.getAudioFileFormatManager().readFormatManager
               .findFormatForFileExtension (file.getFileExtension()) != nullptr;
}

juce::Result EditCommands::importFiles (const juce::Array<juce::File>& files, te::AudioTrack* track, te::TimePosition start)
{
    juce::StringArray unreadable;
    std::vector<std::pair<juce::File, te::TimeDuration>> readable;

    for (const auto& file : files)
    {
        const te::AudioFile audioFile (edit.engine, file);

        if (audioFile.isValid() && audioFile.getLength() > 0)
            readable.emplace_back (file, te::TimeDuration::fromSeconds (audioFile.getLength()));
        else
            unreadable.add (file.getFileName());
    }

    if (! readable.empty())
    {
        juce::Array<te::EditItemID> added;

        perform ("Import audio", [&]
        {
            if (track == nullptr)
                track = insertTrackAtEnd();

            if (track == nullptr)
                return;

            for (const auto& [file, length] : readable)
            {
                if (auto clip = track->insertWaveClip (file.getFileNameWithoutExtension(), file,
                                                       { { start, length }, {} }, false))
                {
                    added.add (clip->itemID);
                    logMessage ("Imported " + file.getFileName() + " to " + track->getName()
                                + ", " + juce::String (length.inSeconds(), 3) + " s");
                }

                start = start + length;
            }
        });

        if (track != nullptr)
            setCurrentTrack (*track);

        selectClips (added);
    }

    if (unreadable.isEmpty())
        return juce::Result::ok();

    logMessage ("Could not read: " + unreadable.joinIntoString (", "));
    return juce::Result::fail ("These files could not be read as audio:\n" + unreadable.joinIntoString ("\n"));
}

//==============================================================================
juce::Array<te::Clip*> EditCommands::getSelectedClips() const
{
    auto clips = selection.getItemsOfType<te::Clip>();

    // An undone clip can stay in the selection for a moment after leaving the Edit.
    clips.removeIf ([] (auto* clip) { return clip->getTrack() == nullptr; });
    return clips;
}

void EditCommands::selectClips (const juce::Array<te::EditItemID>& ids)
{
    selection.deselectAll();

    for (const auto& id : ids)
        if (auto* clip = te::findClipForID (edit, id))
            selection.addToSelection (clip);
}

void EditCommands::moveSelectedClips (te::TimeDuration timeDelta, int trackDelta)
{
    const auto clips = getSelectedClips();

    if (clips.isEmpty() || (timeDelta == te::TimeDuration() && trackDelta == 0))
        return;

    const auto tracks = getTracks();
    juce::Array<te::EditItemID> ids;

    perform ("Move clips", [&]
    {
        for (const te::Clip::Ptr clip : clips)
        {
            ids.add (clip->itemID);
            clip->setStart (clip->getPosition().getStart() + timeDelta, false, true);

            const auto from = tracks.indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack()));

            if (auto* target = tracks[from + trackDelta]; from >= 0 && trackDelta != 0 && target != nullptr)
                clip->moveTo (*target);
        }
    });

    // Changing track gives a clip a new parent, which drops it from the selection.
    selectClips (ids);
}

te::TimeRange EditCommands::getTrimLimits (te::Clip& clip)
{
    const auto position = clip.getPosition();
    const auto sourceStart = position.getStart() - position.getOffset();

    return { std::max (te::TimePosition(), sourceStart),
             std::max (position.getEnd(), sourceStart + clip.getMaximumLength()) };
}

void EditCommands::trimClipStart (te::Clip& clip, te::TimePosition newStart)
{
    const auto latest = clip.getPosition().getEnd() - kMinClipLength;
    newStart = std::clamp (newStart, getTrimLimits (clip).getStart(), latest);

    if (newStart != clip.getPosition().getStart())
        perform ("Trim clip", [&] { clip.setStart (newStart, true, false); });
}

void EditCommands::trimClipEnd (te::Clip& clip, te::TimePosition newEnd)
{
    const auto earliest = clip.getPosition().getStart() + kMinClipLength;
    newEnd = std::clamp (newEnd, earliest, getTrimLimits (clip).getEnd());

    if (newEnd != clip.getPosition().getEnd())
        perform ("Trim clip", [&] { clip.setEnd (newEnd, true); });
}

te::MidiClip* EditCommands::insertMidiClip (te::AudioTrack& track, te::TimePosition time)
{
    // Whole bars, so that the notes line up with the grid.
    auto& tempo = edit.tempoSequence;
    auto bar = tempo.toBarsAndBeats (time);
    bar.beats = {};
    const auto start = tempo.toTime (bar);
    bar.bars += kNewClipBars;
    auto end = tempo.toTime (bar);

    for (auto* clip : track.getClips())
        if (const auto other = clip->getPosition().time; other.getStart() > start && other.getStart() < end)
            end = other.getStart();

    te::MidiClip::Ptr clip;
    perform ("Insert MIDI clip", [&] { clip = track.insertMIDIClip ("MIDI", { start, end }, nullptr); });

    if (clip != nullptr)
    {
        setCurrentTrack (track);
        selection.selectOnly (*clip);
    }

    return clip.get();
}

void EditCommands::splitAtPlayhead()
{
    const auto time = edit.getTransport().getPosition();
    auto clips = getSelectedClips();

    if (clips.isEmpty())
        if (auto* track = getCurrentTrack())
            clips.addArray (track->getClips());

    clips.removeIf ([time] (auto* clip) { return ! clip->getPosition().time.contains (time); });

    if (clips.isEmpty())
        return;

    juce::Array<te::EditItemID> ids;

    perform ("Split", [&]
    {
        for (const te::Clip::Ptr clip : clips)
        {
            ids.add (clip->itemID);

            if (auto* rightHalf = te::split (*clip, time))
                ids.add (rightHalf->itemID);
        }
    });

    selectClips (ids);
}

void EditCommands::deleteSelectedClips()
{
    const auto clips = getSelectedClips();

    if (clips.isEmpty())
        return;

    selection.deselectAll();

    perform ("Delete clips", [&]
    {
        for (const te::Clip::Ptr clip : clips)
            clip->removeFromParent();
    });
}

//==============================================================================
std::vector<EditCommands::CopiedClip> EditCommands::copyOfSelection() const
{
    const auto tracks = getTracks();
    std::vector<CopiedClip> copies;

    for (auto* clip : getSelectedClips())
    {
        clip->flushStateToValueTree();
        copies.push_back ({ clip->state.createCopy(), clip->type, clip->getName(), clip->getPosition(),
                            tracks.indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack())) });
    }

    return copies;
}

void EditCommands::insertCopies (const std::vector<CopiedClip>& copies, te::TimeDuration timeOffset, int trackOffset)
{
    juce::Array<te::EditItemID> ids;

    for (const auto& copy : copies)
    {
        const auto index = juce::jmax (0, copy.trackIndex + trackOffset);

        while (getTracks().size() <= index)
            if (insertTrackAtEnd() == nullptr)
                return;

        auto position = copy.position;
        position.time = position.time + timeOffset;

        // This overload gives the copy an ID of its own.
        if (auto* clip = getTracks()[index]->insertClipWithState (copy.state.createCopy(), copy.name, copy.type,
                                                                  position, false, false))
            ids.add (clip->itemID);
    }

    selectClips (ids);
}

void EditCommands::copySelectedClips()
{
    if (auto copies = copyOfSelection(); ! copies.empty())
        clipboard = std::move (copies);
}

void EditCommands::cutSelectedClips()
{
    copySelectedClips();
    deleteSelectedClips();
}

void EditCommands::paste()
{
    if (clipboard.empty())
        return;

    auto firstStart = clipboard.front().position.getStart();
    auto topTrack = std::numeric_limits<int>::max();

    for (const auto& clip : clipboard)
    {
        firstStart = std::min (firstStart, clip.position.getStart());
        topTrack = std::min (topTrack, clip.trackIndex);
    }

    const auto targetTrack = juce::jmax (0, getTracks().indexOf (getCurrentTrack()));

    perform ("Paste", [&]
    {
        insertCopies (clipboard, edit.getTransport().getPosition() - firstStart, targetTrack - topTrack);
    });
}

void EditCommands::duplicateSelectedClips()
{
    const auto copies = copyOfSelection();

    if (copies.empty())
        return;

    auto range = copies.front().position.time;

    for (const auto& clip : copies)
        range = range.getUnionWith (clip.position.time);

    perform ("Duplicate", [&] { insertCopies (copies, range.getLength(), 0); });
}
