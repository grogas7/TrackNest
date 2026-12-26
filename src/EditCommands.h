#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>
#include <vector>

/** Everything the user can do to the arrangement.

    Each operation is one named transaction in the Edit's UndoManager. The Edit is
    the only copy of the arrangement; what is kept here is just what the user is
    pointing at: the selected clips, the current track and the clipboard.

    Sends a change message when the current track changes. For the selection, listen
    to getSelection(). Message thread only.
*/
class EditCommands final : public juce::ChangeBroadcaster
{
public:
    explicit EditCommands (tracktion::Edit&);

    tracktion::Edit& getEdit()                          { return edit; }
    tracktion::SelectionManager& getSelection()         { return selection; }

    //==============================================================================
    // Not possible while recording, which would lose what is being recorded.
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;

    /** Runs a change to the Edit as one undoable step. */
    void perform (const juce::String& name, const std::function<void()>& change);

    /** Call before moving a parameter, to make one step of everything until the next one.
        Tracktion keeps no undo history for the parameters of VST3 plugins.
    */
    void beginParameterChange (tracktion::AutomatableParameter&);

    /** Called by that, as such changes are not always in the undo history. */
    std::function<void()> onParameterChange;

    //==============================================================================
    /** The track that imports, pastes and plugins go to. Null if there are none. */
    tracktion::AudioTrack* getCurrentTrack() const;
    void setCurrentTrack (tracktion::AudioTrack&);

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
    bool canPaste() const                               { return ! clipboard.empty(); }

    /** Pastes at the playhead, starting on the current track. */
    void paste();

    /** Repeats the selection straight after itself. */
    void duplicateSelectedClips();

private:
    void beginStep (const juce::String& name);

    struct CopiedClip
    {
        juce::ValueTree state;
        tracktion::TrackItem::Type type;
        juce::String name;
        tracktion::ClipPosition position;
        int trackIndex = 0;
    };

    std::vector<CopiedClip> copyOfSelection() const;
    void insertCopies (const std::vector<CopiedClip>&, tracktion::TimeDuration timeOffset, int trackOffset);
    tracktion::AudioTrack* insertTrackAtEnd();
    void undoOrRedo (const std::function<void()>&);
    void selectClips (const juce::Array<tracktion::EditItemID>&);

    tracktion::Edit& edit;
    tracktion::SelectionManager selection;
    tracktion::EditItemID currentTrackID;
    std::vector<CopiedClip> clipboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditCommands)
};
