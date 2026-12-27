#pragma once

#include "EditCommands.h"

#include <vector>

/** The notes of one MIDI clip. Pitch goes up, time goes right.

    Click empty space to draw a note and drag to lengthen it. Drag a note to move it, or
    its right edge to change its length. Shift-drag over empty space selects several.
    Right-click, double-click or Delete removes notes, and the usual shortcuts copy, cut,
    paste and duplicate them. As in the timeline, a drag changes
    the Edit once, when the mouse is let go.

    Times are in beats of the Edit, so the grid lines up with its bars wherever the clip
    starts.
*/
class NoteGrid final : public juce::Component
{
public:
    static constexpr int kRowHeight = 14;
    static constexpr int kNumPitches = 128;

    explicit NoteGrid (EditCommands&);

    /** Null for none. */
    void setClip (tracktion::MidiClip*);
    tracktion::MidiClip* getClip() const                { return clip.get(); }

    /** Call when the clip or its notes may have changed. */
    void refresh();

    /** 0 turns snapping off. */
    void setSnap (double beats)                         { snapBeats = beats; repaint(); }
    void setPixelsPerBeat (double);
    double getPixelsPerBeat() const                     { return pixelsPerBeat; }

    double beatToX (double editBeat) const;
    double xToBeat (double x) const;
    static int pitchToY (int pitch)                     { return (kNumPitches - 1 - pitch) * kRowHeight; }
    static int yToPitch (int y)                         { return juce::jlimit (0, kNumPitches - 1, kNumPitches - 1 - y / kRowHeight); }
    static bool isBlackKey (int pitch)                  { return juce::MidiMessage::isMidiNoteBlack (pitch); }

    //==============================================================================
    int getNumSelected() const                          { return selected.size(); }

    /** The selected notes' velocity, or the one that new notes get. */
    int getVelocity() const;
    void setVelocity (int);

    /** Moves the start of the selected notes, or of all, to the nearest line of the grid. */
    void quantise();
    void deleteSelected();
    void selectAll();

    void copySelected();
    void cutSelected();

    /** At the playhead if that is in the clip, or else after what is selected. */
    void paste();

    /** Repeats the selected notes straight after themselves, on the grid. */
    void duplicateSelected();

    std::function<void()> onSelectionChange;
    std::function<void (double factor, float x)> onZoom;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    /** A note as it is drawn, which differs from the clip's own during a drag. */
    struct Shown
    {
        tracktion::MidiNote* note = nullptr;    // Null for one being drawn.
        double start = 0, length = 0;
        int pitch = 0, velocity = 0;
        bool isSelected = false;
    };

    enum class DragType { none, draw, move, resize, select };

    struct Drag
    {
        DragType type = DragType::none;
        juce::ValueTree grabbed;
        double grabbedStart = 0, grabbedLength = 0;
        double earliest = 0, latest = 0, shortest = 0;      // Of the selected notes.
        int lowest = 0, highest = 0;
        double beatDelta = 0;
        int pitchDelta = 0;
        Shown drawn;
        juce::Rectangle<int> area;
        bool hasMoved = false;
    };

    std::vector<Shown> getShownNotes() const;
    juce::Rectangle<float> getBounds (const Shown&) const;
    tracktion::MidiNote* findNoteAt (juce::Point<float>) const;
    bool isOnRightEdge (const tracktion::MidiNote&, float x) const;

    double getClipStart() const;
    double getClipEnd() const;
    double getOrigin() const;
    double getGridBeats() const                         { return snapBeats > 0 ? snapBeats : 0.25; }
    double snap (double beat) const;
    double snapDown (double beat) const;
    double getNextLine (double beat) const;

    juce::Array<tracktion::MidiNote*> getSelectedNotes() const;
    void setSelected (juce::Array<juce::ValueTree>);
    void moveSelected (double beatDelta, int pitchDelta);
    void resizeSelected (double beatDelta);
    std::vector<Clipboard::Note> copyOfSelection (double& firstStart, double& lastEnd) const;
    void insertNotes (const juce::String& stepName, const std::vector<Clipboard::Note>&, double start);
    void audition (int pitch, int velocity);
    void stopAudition();

    EditCommands& commands;
    tracktion::MidiClip::Ptr clip;

    // The states stay the same when a note is removed and brought back by undoing.
    juce::Array<juce::ValueTree> selected;

    double pixelsPerBeat = 90.0, snapBeats = 0.25, lastLength = 0.25;
    int newVelocity = 100;
    Drag drag;
    bool drawnByFirstClick = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteGrid)
};
