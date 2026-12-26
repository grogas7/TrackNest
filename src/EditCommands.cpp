#include "EditCommands.h"

#include "Log.h"

#include <algorithm>
#include <limits>

namespace te = tracktion;

namespace
{

const auto kMinClipLength = te::TimeDuration::fromSeconds (0.01);

} // namespace

EditCommands::EditCommands (te::Edit& e)
    : edit (e),
      selection (e.engine)
{
    selection.edit = &edit;
}

//==============================================================================
void EditCommands::undo()    { undoOrRedo ([this] { edit.undo(); }); }
void EditCommands::redo()    { undoOrRedo ([this] { edit.redo(); }); }

void EditCommands::undoOrRedo (const std::function<void()>& step)
{
    // A clip put back on another track becomes a new object with the same ID.
    juce::Array<te::EditItemID> selected;

    for (auto* clip : getSelectedClips())
        selected.add (clip->itemID);

    step();
    updateGainsFromEdit();
    selectClips (selected);
}

// Undoing a gain change restores the value stored in the Edit, but Tracktion leaves the
// live parameter where it was.
void EditCommands::updateGainsFromEdit()
{
    for (auto* track : getTracks())
        if (auto* volume = track->getVolumePlugin())
            volume->volParam->updateFromAttachedValue();
}

bool EditCommands::canUndo() const  { return edit.getUndoManager().canUndo(); }
bool EditCommands::canRedo() const  { return edit.getUndoManager().canRedo(); }

void EditCommands::beginStep (const juce::String& name)
{
    edit.getUndoManager().beginNewTransaction (name);
}

void EditCommands::perform (const juce::String& name, const std::function<void()>& change)
{
    beginStep (name);
    change();

    // Closes the step, so that nothing that follows can be added to it.
    edit.getUndoManager().beginNewTransaction();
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
    return edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr).get();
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
    for (auto* plugin : track.pluginList.getPluginsOfType<te::ExternalPlugin>())
        storePluginState (*plugin);

    perform ("Remove " + track.getName(), [&] { edit.deleteTrack (&track); });
    sendChangeMessage();
}

void EditCommands::renameTrack (te::AudioTrack& track, const juce::String& name)
{
    if (name != track.getName())
        perform ("Rename track", [&] { track.setName (name); });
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
    // A gain that was never changed is not stored at all. Undoing back to that would make
    // Tracktion store it afresh, as a new step that wipes out what could be redone.
    if (auto* volume = track.getVolumePlugin(); volume != nullptr && ! volume->state.hasProperty (te::IDs::volume))
        volume->state.setProperty (te::IDs::volume, volume->volParam->getCurrentValue(), nullptr);

    beginStep ("Change gain");
}

//==============================================================================
// Tracktion can do this itself, but records it as an undo step of its own, which
// would look to the user like an undo that does nothing.
void EditCommands::storePluginState (te::ExternalPlugin& plugin)
{
    if (auto* instance = plugin.getAudioPluginInstance())
    {
        juce::MemoryBlock data;
        instance->getStateInformation (data);

        if (! data.isEmpty())
            plugin.state.setProperty (te::IDs::state, data.toBase64Encoding(), nullptr);
    }
}

void EditCommands::removePlugin (te::ExternalPlugin& plugin)
{
    storePluginState (plugin);
    perform ("Remove " + plugin.getName(), [&] { plugin.deleteFromParent(); });
}

void EditCommands::setPluginBypassed (te::ExternalPlugin& plugin, bool shouldBypass)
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
