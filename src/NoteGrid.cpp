#include "NoteGrid.h"

#include "Theme.h"
#include "TrackColours.h"

#include <algorithm>
#include <cmath>

namespace te = tracktion;

namespace
{

constexpr float kEdgeGrabWidth = 7.0f;
constexpr int kDragThreshold = 3;
constexpr double kShortestNote = 1.0 / 32.0;

double getBeats (te::BeatPosition position)     { return position.inBeats(); }
te::BeatPosition toPosition (double beats)      { return te::BeatPosition::fromBeats (beats); }
te::BeatDuration toDuration (double beats)      { return te::BeatDuration::fromBeats (beats); }

} // namespace

NoteGrid::NoteGrid (EditCommands& c)
    : commands (c)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setTitle ("Notes");
}

void NoteGrid::setClip (te::MidiClip* newClip)
{
    if (clip.get() == newClip)
        return;

    stopAudition();
    drag = {};
    clip = newClip;
    selected.clear();
    refresh();
}

void NoteGrid::refresh()
{
    if (clip != nullptr)
    {
        juce::Array<juce::ValueTree> stillThere;

        for (auto* note : clip->getSequence().getNotes())
            if (selected.contains (note->state))
                stillThere.add (note->state);

        selected = stillThere;
    }

    const auto width = clip != nullptr ? (getClipEnd() - getClipStart()) * pixelsPerBeat : 1.0;
    setSize (juce::jmax (1, juce::roundToInt (width)), kNumPitches * kRowHeight);
    repaint();

    if (onSelectionChange != nullptr)
        onSelectionChange();
}

void NoteGrid::setPixelsPerBeat (double newValue)
{
    pixelsPerBeat = juce::jlimit (8.0, 1000.0, newValue);
    refresh();
}

//==============================================================================
double NoteGrid::getClipStart() const       { return getBeats (clip->getStartBeat()); }
double NoteGrid::getClipEnd() const         { return getBeats (clip->getEndBeat()); }

// Notes are stored from the start of the clip's content, which is before the clip itself
// if its start has been trimmed.
double NoteGrid::getOrigin() const          { return getClipStart() - clip->getOffsetInBeats().inBeats(); }

double NoteGrid::beatToX (double beat) const    { return clip != nullptr ? (beat - getClipStart()) * pixelsPerBeat : 0.0; }
double NoteGrid::xToBeat (double x) const       { return clip != nullptr ? getClipStart() + x / pixelsPerBeat : 0.0; }

double NoteGrid::snap (double beat) const
{
    return snapBeats > 0 ? std::round (beat / snapBeats) * snapBeats : beat;
}

double NoteGrid::snapDown (double beat) const
{
    return snapBeats > 0 ? std::floor (beat / snapBeats + 0.0001) * snapBeats : beat;
}

//==============================================================================
std::vector<NoteGrid::Shown> NoteGrid::getShownNotes() const
{
    std::vector<Shown> notes;

    if (clip == nullptr)
        return notes;

    const auto origin = getOrigin();

    for (auto* note : clip->getSequence().getNotes())
    {
        Shown shown { note, origin + getBeats (note->getStartBeat()), note->getLengthBeats().inBeats(),
                      note->getNoteNumber(), note->getVelocity(), selected.contains (note->state) };

        if (shown.isSelected && drag.type == DragType::move)
        {
            shown.start += drag.beatDelta;
            shown.pitch += drag.pitchDelta;
        }
        else if (shown.isSelected && drag.type == DragType::resize)
        {
            shown.length = juce::jmax (kShortestNote, shown.length + drag.beatDelta);
        }

        notes.push_back (shown);
    }

    if (drag.type == DragType::draw)
        notes.push_back (drag.drawn);

    return notes;
}

juce::Rectangle<float> NoteGrid::getBounds (const Shown& note) const
{
    return { (float) beatToX (note.start), (float) pitchToY (note.pitch),
             juce::jmax (3.0f, (float) (note.length * pixelsPerBeat)), (float) kRowHeight };
}

te::MidiNote* NoteGrid::findNoteAt (juce::Point<float> position) const
{
    const auto notes = getShownNotes();

    // The last one is drawn on top.
    for (auto note = notes.rbegin(); note != notes.rend(); ++note)
        if (note->note != nullptr && getBounds (*note).contains (position))
            return note->note;

    return nullptr;
}

bool NoteGrid::isOnRightEdge (const te::MidiNote& note, float x) const
{
    const auto left = (float) beatToX (getOrigin() + getBeats (note.getStartBeat()));
    const auto right = (float) beatToX (getOrigin() + getBeats (note.getEndBeat()));

    // Leaves at least half of a short note to move it by.
    return x > right - juce::jmin (kEdgeGrabWidth, (right - left) * 0.5f);
}

//==============================================================================
void NoteGrid::paint (juce::Graphics& g)
{
    g.fillAll (palette::canvas());

    if (clip == nullptr)
        return;

    const auto visible = g.getClipBounds();

    for (int pitch = yToPitch (visible.getBottom()); pitch <= yToPitch (visible.getY()); ++pitch)
    {
        const auto y = pitchToY (pitch);

        if (! isBlackKey (pitch))
        {
            g.setColour (palette::lane());
            g.fillRect (visible.getX(), y, visible.getWidth(), kRowHeight);
        }

        g.setColour (palette::border().withAlpha (pitch % 12 == 0 ? 0.9f : 0.35f));
        g.fillRect (visible.getX(), y + kRowHeight - 1, visible.getWidth(), 1);
    }

    // Leaves out the finest lines when zoomed out too far to tell them apart.
    auto step = getGridBeats();

    while (step * pixelsPerBeat < 7.0)
        step *= 2.0;

    const auto lastLine = (juce::int64) std::floor (xToBeat (visible.getRight()) / step);

    for (auto line = (juce::int64) std::ceil (xToBeat (visible.getX()) / step); line <= lastLine; ++line)
    {
        const auto beat = (double) line * step;
        const auto isBeat = std::abs (beat - std::round (beat)) < 0.001;
        const auto barsAndBeats = clip->edit.tempoSequence.toBarsAndBeats (clip->edit.tempoSequence.toTime (toPosition (beat)));
        const auto isBar = isBeat && std::abs (barsAndBeats.beats.inBeats() - std::round (barsAndBeats.beats.inBeats())) < 0.001
                        && (int) std::round (barsAndBeats.beats.inBeats()) % juce::jmax (1, barsAndBeats.numerator) == 0;

        g.setColour (isBar ? palette::mutedText().withAlpha (0.7f) : palette::border().withAlpha (isBeat ? 0.85f : 0.4f));
        g.fillRect (juce::roundToInt (beatToX (beat)), visible.getY(), 1, visible.getHeight());
    }

    g.setFont (juce::FontOptions (12.0f));
    const auto clipColour = trackColours::getForClip (*clip);

    for (const auto& note : getShownNotes())
    {
        const auto bounds = getBounds (note).reduced (0.5f);

        if (! bounds.intersects (visible.toFloat()))
            continue;

        // Louder notes are brighter.
        const auto brightness = 0.45f + 0.55f * (float) note.velocity / 127.0f;
        const auto colour = note.isSelected ? palette::text() : clipColour.withMultipliedBrightness (brightness);
        g.setColour (colour);
        g.fillRoundedRectangle (bounds, 2.5f);
        g.setColour (note.isSelected ? clipColour : colour.darker (0.5f));
        g.drawRoundedRectangle (bounds, 2.5f, note.isSelected ? 1.5f : 1.0f);

        if (bounds.getWidth() > 28.0f)
        {
            g.setColour (theme::getContrasting (colour));
            g.drawText (juce::MidiMessage::getMidiNoteName (note.pitch, true, true, 4), bounds.reduced (4.0f, 0.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    if (drag.type == DragType::select)
    {
        g.setColour (palette::accent().withAlpha (0.2f));
        g.fillRect (drag.area);
        g.setColour (palette::accent());
        g.drawRect (drag.area);
    }
}

//==============================================================================
void NoteGrid::mouseMove (const juce::MouseEvent& e)
{
    auto* note = findNoteAt (e.position);
    setMouseCursor (note != nullptr && isOnRightEdge (*note, e.position.x) ? juce::MouseCursor::LeftRightResizeCursor
                                                                           : juce::MouseCursor::NormalCursor);
}

void NoteGrid::mouseDown (const juce::MouseEvent& e)
{
    drag = {};

    if (clip == nullptr)
        return;

    auto* note = findNoteAt (e.position);

    if (e.getNumberOfClicks() < 2)
        drawnByFirstClick = note == nullptr;

    if (e.mods.isPopupMenu())
    {
        if (note != nullptr)
        {
            if (! selected.contains (note->state))
                setSelected ({ note->state });

            deleteSelected();
        }

        return;
    }

    if (note == nullptr)
    {
        if (e.mods.isShiftDown() || e.mods.isCommandDown())
        {
            drag.type = DragType::select;
            return;
        }

        const auto start = juce::jlimit (getClipStart(), juce::jmax (getClipStart(), getClipEnd() - kShortestNote),
                                         snapDown (xToBeat (e.position.x)));
        setSelected ({});
        drag.type = DragType::draw;
        drag.drawn = { nullptr, start, juce::jmin (lastLength, getClipEnd() - start),
                       yToPitch (e.y), newVelocity, true };
        audition (drag.drawn.pitch, newVelocity);
        repaint();
        return;
    }

    if (e.mods.isShiftDown() || e.mods.isCommandDown())
    {
        auto states = selected;

        if (states.contains (note->state))
            states.removeFirstMatchingValue (note->state);
        else
            states.add (note->state);

        setSelected (states);
        return;
    }

    if (! selected.contains (note->state))
        setSelected ({ note->state });

    const auto origin = getOrigin();
    drag.type = isOnRightEdge (*note, e.position.x) ? DragType::resize : DragType::move;
    drag.grabbed = note->state;
    drag.grabbedStart = origin + getBeats (note->getStartBeat());
    drag.grabbedLength = note->getLengthBeats().inBeats();
    drag.earliest = drag.latest = drag.grabbedStart;
    drag.shortest = drag.grabbedLength;
    drag.lowest = drag.highest = note->getNoteNumber();

    for (auto* other : getSelectedNotes())
    {
        const auto start = origin + getBeats (other->getStartBeat());
        drag.earliest = juce::jmin (drag.earliest, start);
        drag.latest = juce::jmax (drag.latest, start);
        drag.shortest = juce::jmin (drag.shortest, other->getLengthBeats().inBeats());
        drag.lowest = juce::jmin (drag.lowest, other->getNoteNumber());
        drag.highest = juce::jmax (drag.highest, other->getNoteNumber());
    }

    audition (note->getNoteNumber(), note->getVelocity());
}

void NoteGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (drag.type == DragType::none || clip == nullptr
        || (! drag.hasMoved && e.getDistanceFromDragStart() < kDragThreshold))
        return;

    drag.hasMoved = true;
    const auto beats = (e.position.x - e.mouseDownPosition.x) / pixelsPerBeat;

    switch (drag.type)
    {
        case DragType::draw:
        {
            // To the end of the cell the mouse is in.
            const auto cell = getGridBeats();
            const auto end = snapBeats > 0 ? snapDown (xToBeat (e.position.x)) + cell : xToBeat (e.position.x);
            drag.drawn.length = juce::jlimit (juce::jmin (snapBeats > 0 ? cell : kShortestNote, getClipEnd() - drag.drawn.start),
                                              getClipEnd() - drag.drawn.start, end - drag.drawn.start);
            break;
        }

        case DragType::move:
        {
            const auto lastStart = juce::jmax (getClipStart(), getClipEnd() - kShortestNote);
            drag.beatDelta = juce::jlimit (juce::jmin (0.0, getClipStart() - drag.earliest),
                                           juce::jmax (0.0, lastStart - drag.latest),
                                           snap (drag.grabbedStart + beats) - drag.grabbedStart);

            // A change of pitch alone should not pull an unquantised note onto the grid.
            if (std::abs (e.position.x - e.mouseDownPosition.x) < (float) kDragThreshold)
                drag.beatDelta = 0;

            const auto pitchDelta = juce::jlimit (-drag.lowest, kNumPitches - 1 - drag.highest,
                                                  yToPitch (e.y) - yToPitch (juce::roundToInt (e.mouseDownPosition.y)));

            if (std::exchange (drag.pitchDelta, pitchDelta) != pitchDelta)
                if (const te::MidiNote grabbed (drag.grabbed); true)
                    audition (grabbed.getNoteNumber() + pitchDelta, grabbed.getVelocity());

            break;
        }

        case DragType::resize:
        {
            const auto end = snap (drag.grabbedStart + drag.grabbedLength + beats);
            const auto shortest = snapBeats > 0 ? juce::jmin (snapBeats, drag.shortest) : kShortestNote;
            drag.beatDelta = juce::jmax (end - drag.grabbedStart - drag.grabbedLength, shortest - drag.shortest);
            break;
        }

        case DragType::select:
            drag.area = juce::Rectangle<int> (e.getMouseDownPosition(), e.getPosition());
            break;

        case DragType::none:
            break;
    }

    repaint();
}

void NoteGrid::mouseUp (const juce::MouseEvent&)
{
    stopAudition();

    if (clip == nullptr)
        return;

    if (drag.type == DragType::select)
    {
        auto states = selected;

        for (const auto& note : getShownNotes())
            if (getBounds (note).intersects (drag.area.toFloat()))
                states.addIfNotAlreadyThere (note.note->state);

        drag = {};
        setSelected (states);
        return;
    }

    const auto finished = std::exchange (drag, Drag());

    if (finished.type == DragType::draw)
    {
        lastLength = finished.drawn.length;
        juce::ValueTree added;

        commands.perform ("Add note", [&]
        {
            if (auto* note = clip->getSequence().addNote (finished.drawn.pitch, toPosition (finished.drawn.start - getOrigin()),
                                                          toDuration (finished.drawn.length), finished.drawn.velocity, 0,
                                                          &commands.getEdit().getUndoManager()))
                added = note->state;
        });

        if (added.isValid())
            setSelected ({ added });
    }
    else if (finished.type == DragType::move && finished.hasMoved)
    {
        moveSelected (finished.beatDelta, finished.pitchDelta);
    }
    else if (finished.type == DragType::resize && finished.hasMoved)
    {
        lastLength = juce::jmax (kShortestNote, finished.grabbedLength + finished.beatDelta);
        resizeSelected (finished.beatDelta);
    }

    repaint();
}

void NoteGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    // The first click of a double-click on empty space has just drawn this one.
    if (drawnByFirstClick || clip == nullptr || e.mods.isPopupMenu())
        return;

    if (auto* note = findNoteAt (e.position))
    {
        drag = {};
        stopAudition();
        setSelected ({ note->state });
        deleteSelected();
    }
}

void NoteGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCommandDown() && onZoom != nullptr)
        onZoom (std::exp2 (wheel.deltaY * 2.0), e.position.x);
    else
        Component::mouseWheelMove (e, wheel);
}

bool NoteGrid::keyPressed (const juce::KeyPress& key)
{
    if (clip == nullptr)
        return false;

    using juce::KeyPress;
    const auto ctrl = juce::ModifierKeys (juce::ModifierKeys::commandModifier);

    if (key.isKeyCode (KeyPress::deleteKey) || key.isKeyCode (KeyPress::backspaceKey))
    {
        deleteSelected();
        return true;
    }

    if (key == KeyPress ('a', ctrl, 0))
    {
        selectAll();
        return true;
    }

    // Without this, they would act on the clip in the timeline.
    if (key == KeyPress ('c', ctrl, 0))      { copySelected();          return true; }
    if (key == KeyPress ('x', ctrl, 0))      { cutSelected();           return true; }
    if (key == KeyPress ('v', ctrl, 0))      { paste();                 return true; }
    if (key == KeyPress ('d', ctrl, 0))      { duplicateSelected();     return true; }

    if (key == KeyPress ('s'))
        return true;

    const auto octave = key.getModifiers().isShiftDown() ? 12 : 1;

    if (key.isKeyCode (KeyPress::upKey))        { moveSelected (0, octave);             return true; }
    if (key.isKeyCode (KeyPress::downKey))      { moveSelected (0, -octave);            return true; }
    if (key.isKeyCode (KeyPress::leftKey))      { moveSelected (-getGridBeats(), 0);    return true; }
    if (key.isKeyCode (KeyPress::rightKey))     { moveSelected (getGridBeats(), 0);     return true; }

    return false;
}

//==============================================================================
juce::Array<te::MidiNote*> NoteGrid::getSelectedNotes() const
{
    juce::Array<te::MidiNote*> notes;

    if (clip != nullptr)
        for (auto* note : clip->getSequence().getNotes())
            if (selected.contains (note->state))
                notes.add (note);

    return notes;
}

void NoteGrid::setSelected (juce::Array<juce::ValueTree> states)
{
    selected = std::move (states);
    repaint();

    if (onSelectionChange != nullptr)
        onSelectionChange();
}

void NoteGrid::selectAll()
{
    juce::Array<juce::ValueTree> states;

    if (clip != nullptr)
        for (auto* note : clip->getSequence().getNotes())
            states.add (note->state);

    setSelected (states);
}

void NoteGrid::moveSelected (double beatDelta, int pitchDelta)
{
    const auto notes = getSelectedNotes();
    const auto origin = getOrigin();

    // Together or not at all, so that chords keep their shape at the edges.
    for (auto* note : notes)
    {
        const auto start = origin + getBeats (note->getStartBeat()) + beatDelta;

        if (! juce::isPositiveAndBelow (note->getNoteNumber() + pitchDelta, kNumPitches)
            || (beatDelta < 0 && start < getClipStart() - 0.0001) || (beatDelta > 0 && start >= getClipEnd()))
            return;
    }

    if (notes.isEmpty() || (beatDelta == 0 && pitchDelta == 0))
        return;

    auto* undoManager = &commands.getEdit().getUndoManager();

    commands.perform (notes.size() > 1 ? "Move notes" : "Move note", [&]
    {
        for (auto* note : notes)
        {
            note->setStartAndLength (note->getStartBeat() + toDuration (beatDelta), note->getLengthBeats(), undoManager);
            note->setNoteNumber (note->getNoteNumber() + pitchDelta, undoManager);
        }
    });

    repaint();
}

void NoteGrid::resizeSelected (double beatDelta)
{
    const auto notes = getSelectedNotes();

    if (notes.isEmpty() || beatDelta == 0)
        return;

    commands.perform (notes.size() > 1 ? "Resize notes" : "Resize note", [&]
    {
        for (auto* note : notes)
            note->setStartAndLength (note->getStartBeat(),
                                     toDuration (juce::jmax (kShortestNote, note->getLengthBeats().inBeats() + beatDelta)),
                                     &commands.getEdit().getUndoManager());
    });
}

void NoteGrid::deleteSelected()
{
    const auto notes = getSelectedNotes();

    if (notes.isEmpty())
        return;

    commands.perform (notes.size() > 1 ? "Delete notes" : "Delete note", [&]
    {
        for (auto* note : notes)
            clip->getSequence().removeNote (*note, &commands.getEdit().getUndoManager());
    });

    refresh();
}

//==============================================================================
std::vector<Clipboard::Note> NoteGrid::copyOfSelection (double& firstStart, double& lastEnd) const
{
    std::vector<Clipboard::Note> notes;
    const auto origin = getOrigin();

    for (auto* note : getSelectedNotes())
        notes.push_back ({ origin + getBeats (note->getStartBeat()), note->getLengthBeats().inBeats(), note->getNoteNumber(), note->getVelocity() });

    if (notes.empty())
        return notes;

    firstStart = std::min_element (notes.begin(), notes.end(), [] (const auto& a, const auto& b) { return a.start < b.start; })->start;
    lastEnd = firstStart;

    for (auto& note : notes)
    {
        lastEnd = juce::jmax (lastEnd, note.start + note.length);
        note.start -= firstStart;
    }

    return notes;
}

void NoteGrid::insertNotes (const juce::String& stepName, const std::vector<Clipboard::Note>& notes, double start)
{
    juce::Array<juce::ValueTree> added;

    if (std::none_of (notes.begin(), notes.end(), [&] (const auto& note) { return start + note.start < getClipEnd() - 0.0001; }))
        return;

    commands.perform (stepName, [&]
    {
        // Those that would begin after the end of the clip could not be seen or heard.
        for (const auto& note : notes)
            if (start + note.start < getClipEnd() - 0.0001)
                if (auto* newNote = clip->getSequence().addNote (note.pitch, toPosition (start + note.start - getOrigin()), toDuration (note.length),
                                                                 note.velocity, 0, &commands.getEdit().getUndoManager()))
                    added.add (newNote->state);
    });

    setSelected (added);
}

void NoteGrid::copySelected()
{
    double start = 0, end = 0;

    if (auto notes = copyOfSelection (start, end); ! notes.empty())
        commands.getClipboard().notes = std::move (notes);
}

void NoteGrid::cutSelected()
{
    copySelected();
    deleteSelected();
}

void NoteGrid::paste()
{
    const auto& notes = commands.getClipboard().notes;

    if (clip == nullptr || notes.empty())
        return;

    auto& edit = commands.getEdit();
    auto start = snap (getBeats (edit.tempoSequence.toBeats (edit.getTransport().getPosition())));

    if (start < getClipStart() - 0.0001 || start >= getClipEnd() - 0.0001)
    {
        double first = 0;
        start = getClipStart();

        if (! copyOfSelection (first, start).empty())
            start = getNextLine (start);
    }

    insertNotes (notes.size() > 1 ? "Paste notes" : "Paste note", std::vector (notes), start);
}

void NoteGrid::duplicateSelected()
{
    double start = 0, end = 0;

    // The first note of the copy is as far from the grid as the original was.
    if (const auto notes = copyOfSelection (start, end); ! notes.empty())
        insertNotes (notes.size() > 1 ? "Duplicate notes" : "Duplicate note", notes, start + getNextLine (end) - snapDown (start));
}

double NoteGrid::getNextLine (double beat) const
{
    return snapBeats > 0 ? std::ceil (beat / snapBeats - 0.0001) * snapBeats : beat;
}

void NoteGrid::quantise()
{
    if (clip == nullptr)
        return;

    auto notes = getSelectedNotes();

    if (notes.isEmpty())
        notes = clip->getSequence().getNotes();

    const auto grid = getGridBeats();
    const auto origin = getOrigin();

    if (notes.isEmpty())
        return;

    commands.perform ("Quantise notes", [&]
    {
        for (auto* note : notes)
        {
            const auto start = juce::jmax (getClipStart(), std::round ((origin + getBeats (note->getStartBeat())) / grid) * grid);
            note->setStartAndLength (toPosition (start - origin), note->getLengthBeats(), &commands.getEdit().getUndoManager());
        }
    });

    repaint();
}

int NoteGrid::getVelocity() const
{
    if (auto* note = getSelectedNotes().getFirst())
        return note->getVelocity();

    return newVelocity;
}

void NoteGrid::setVelocity (int velocity)
{
    newVelocity = juce::jlimit (1, 127, velocity);

    if (const auto notes = getSelectedNotes(); ! notes.isEmpty())
        commands.perform ("Change velocity", [&]
        {
            for (auto* note : notes)
                note->setVelocity (newVelocity, &commands.getEdit().getUndoManager());
        });

    repaint();
}

//==============================================================================
void NoteGrid::audition (int pitch, int velocity)
{
    // Through the track's own instrument and effects, as it would be played.
    if (auto* track = clip != nullptr ? clip->getAudioTrack() : nullptr)
        track->playGuideNote (pitch, te::MidiChannel (1), velocity, true, true);
}

void NoteGrid::stopAudition()
{
    if (auto* track = clip != nullptr ? clip->getAudioTrack() : nullptr)
        track->turnOffGuideNotes();
}
