#pragma once

#include "Clipboard.h"

#include <tracktion_engine/tracktion_engine.h>

#include <functional>
#include <memory>
#include <vector>

/** Everything the user can do to the arrangement.

    Each operation is one named transaction in the Edit's UndoManager. The Edit is
    the only copy of the arrangement; what is kept here is just what the user is
    pointing at: the selected clips and the current track.

    Clips that are put on top of others take their place, see makeRoomForClips().

    Sends a change message when the current track changes. For the selection, listen
    to getSelection(). Message thread only.
*/
class EditCommands final : public juce::ChangeBroadcaster
{
public:
    /** The clipboard outlives this, which only lasts as long as the project is open. */
    explicit EditCommands (tracktion::Edit&, std::shared_ptr<Clipboard> = std::make_shared<Clipboard>());

    tracktion::Edit& getEdit()                          { return edit; }
    Clipboard& getClipboard()                           { return *clipboard; }
    tracktion::SelectionManager& getSelection()         { return selection; }

    //==============================================================================
    // Not possible while recording, which would lose what is being recorded.
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;

    /** Runs a change to the Edit as one undoable step. */
    void perform (const juce::String& name, const std::function<void()>& change);

    /** Call before moving a parameter, to make one step of everything until the next one. */
    void beginParameterChange (tracktion::AutomatableParameter&);

    /** Call after moving it, with the value it had before. Tracktion keeps no undo history for the
        parameters of VST3 plugins, so this adds them to it.
    */
    void endParameterChange (tracktion::AutomatableParameter&, float valueBefore);

    /** Called by that, as such changes are not always in the undo history. */
    std::function<void()> onParameterChange;

    //==============================================================================
    /** Changes the tempo at the playhead, within what Tracktion allows. Clips, notes, automation
        and the loop stay on their beats; recorded audio keeps its speed. Not while recording.
    */
    void setTempo (double bpm);

    /** Beats in a bar. A beat is always a quarter note. */
    void setBeatsPerBar (int);

    //==============================================================================
    /** The track that imports and pastes go to. Null if there are none. */
    tracktion::AudioTrack* getCurrentTrack() const;

    /** Where plugins go: the current track, or the master if that was chosen after it. */
    tracktion::Track* getCurrentChannel() const;

    /** An audio track, or the master. */
    void setCurrentTrack (tracktion::Track&);
    bool isCurrent (const tracktion::Track& track) const    { return getCurrentChannel() == &track; }

    juce::Array<tracktion::AudioTrack*> getTracks() const;
    void addTrack();
    void removeTrack (tracktion::AudioTrack&);
    void renameTrack (tracktion::AudioTrack&, const juce::String&);

    /** One of the scheme's track colours, or one of the user's own. */
    void setTrackColour (tracktion::AudioTrack&, int place);
    void setTrackColour (tracktion::AudioTrack&, juce::Colour);
    void setMuted (tracktion::AudioTrack&, bool);
    void setSoloed (tracktion::AudioTrack&, bool);

    /** beginParameterChange() for a track's volume. */
    void beginGainChange (tracktion::AudioTrack&);

    /** Plugins keep their settings if the removal is undone. */
    void removePlugin (tracktion::Plugin&);
    void setPluginBypassed (tracktion::Plugin&, bool);

    //==============================================================================
    /** Adds a track that sends and outputs can go to. It keeps sounding when another
        track is soloed, or the solo would be without its effects.
    */
    tracktion::AudioTrack* addReturnTrack();

    /** To the master if there is no track given. Refuses one that would cause feedback. */
    bool setOutput (tracktion::AudioTrack&, tracktion::AudioTrack* destination);

    /** Refuses a send that would cause feedback, or a second one to the same return. */
    bool addSend (tracktion::AudioTrack&, tracktion::AudioTrack& toReturn);
    void removeSend (tracktion::AuxSendPlugin&);
    void setPreFader (tracktion::AudioTrack&, tracktion::AuxSendPlugin&, bool);

    //==============================================================================
    /** Puts the files one after another. With no track, a new one is added.
        Files that cannot be read are skipped and named in the result.
    */
    juce::Result importFiles (const juce::Array<juce::File>&, tracktion::AudioTrack*, tracktion::TimePosition);

    /** The formats this build can read, as a file chooser pattern. */
    juce::String getImportPattern() const;
    bool canImport (const juce::File&) const;

    //==============================================================================
    juce::Array<tracktion::Clip*> getSelectedClips() const;

    void moveSelectedClips (tracktion::TimeDuration, int trackDelta);

    /** These keep the audio where it is in time, and stop at the ends of the source. */
    void trimClipStart (tracktion::Clip&, tracktion::TimePosition);
    void trimClipEnd (tracktion::Clip&, tracktion::TimePosition);

    /** The furthest each edge can go. */
    static tracktion::TimeRange getTrimLimits (tracktion::Clip&);

    /** An empty clip to draw notes in, shortened if another clip follows. Selects it. */
    tracktion::MidiClip* insertMidiClip (tracktion::AudioTrack&, tracktion::TimePosition);

    /** Splits the selected clips, or those on the current track if none are selected. */
    void splitAtPlayhead();
    void deleteSelectedClips();

    void copySelectedClips();
    void cutSelectedClips();
    bool canPaste() const                               { return ! clipboard->clips.empty(); }

    /** Pastes at the playhead, starting on the current track. */
    void paste();

    /** Repeats the selection straight after itself. */
    void duplicateSelectedClips();

private:
    void beginStep (const juce::String& name);

    std::vector<Clipboard::Clip> copyOfSelection() const;
    void insertCopies (const std::vector<Clipboard::Clip>&, tracktion::BeatDuration offset, int trackOffset);
    tracktion::AudioTrack* insertTrackAtEnd();
    void undoOrRedo (const std::function<void()>&);
    void selectClips (const juce::Array<tracktion::EditItemID>&);

    tracktion::Edit& edit;
    tracktion::SelectionManager selection;
    tracktion::EditItemID currentTrackID;
    bool isMasterCurrent = false;
    const std::shared_ptr<Clipboard> clipboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditCommands)
};
