#include "TrackArea.h"

#include "Routing.h"
#include "Theme.h"
#include "TimeGrid.h"
#include "TrackInputs.h"
#include "TrackRows.h"

#include <algorithm>
#include <limits>

namespace te = tracktion;

namespace
{

constexpr int kEdgeGrabWidth = 7;
constexpr int kMinWidthForEdges = 24;
constexpr int kDragThreshold = 4;

double getMilliseconds()                { return juce::Time::getMillisecondCounterHiRes(); }

} // namespace

TrackArea::TrackArea (EditCommands& c, const TimelineScale& s)
    : commands (c),
      scale (s),
      edgeTimer ([this]
      {
          // After a hiccup, it goes on from where it was instead of leaping ahead.
          const auto now = getMilliseconds();
          scrollAtEdge (juce::jmin (0.1, (now - std::exchange (lastScrollTime, now)) / 1000.0));
      })
{
    setOpaque (true);
    commands.getSelection().addChangeListener (this);
    startTimerHz (20);
}

TrackArea::~TrackArea()
{
    commands.getSelection().removeChangeListener (this);
}

//==============================================================================
void TrackArea::refresh()
{
    juce::OwnedArray<ClipComponent> previous;
    previous.swapWith (clips);

    for (auto* track : commands.getTracks())
    {
        for (auto* clip : track->getClips())
        {
            // Keeping the component of a clip that is still here keeps its waveform.
            const auto existing = std::find_if (previous.begin(), previous.end(),
                                                [clip] (auto* component) { return &component->getClip() == clip; });

            if (existing != previous.end())
                clips.add (previous.removeAndReturn ((int) std::distance (previous.begin(), existing)))->refreshSource();
            else
            {
                auto* component = clips.add (new ClipComponent (*clip, scale));
                component->addMouseListener (this, false);
                addAndMakeVisible (component);
            }
        }
    }

    if (previous.contains (grabbed))
    {
        grabbed = nullptr;
        drag = {};
    }

    refreshAutomationLanes();
    layOutClips();
    repaint();
}

void TrackArea::refreshAutomationLanes()
{
    juce::OwnedArray<AutomationLane> previous;
    previous.swapWith (automationLanes);

    for (auto* track : automation::getChannels (commands.getEdit()))
    {
        for (auto* parameter : automation::getShownLanes (*track))
        {
            const auto existing = std::find_if (previous.begin(), previous.end(),
                                                [parameter] (auto* lane) { return &lane->getParameter() == parameter; });

            if (existing != previous.end())
            {
                automationLanes.add (previous.removeAndReturn ((int) std::distance (previous.begin(), existing)));
            }
            else
            {
                auto* lane = automationLanes.add (new AutomationLane (commands, *track, *parameter, scale));
                addAndMakeVisible (lane);
                lane->toBack();
            }
        }
    }
}

void TrackArea::changeListenerCallback (juce::ChangeBroadcaster*)
{
    layOutClips();
}

void TrackArea::viewChanged()
{
    if (drag.type != DragType::none)
        updateDrag();

    layOutClips();
    repaint();
}

void TrackArea::layOutClips()
{
    const auto tracks = commands.getTracks();
    const TrackRows rows (tracks);
    const auto anySolo = std::any_of (tracks.begin(), tracks.end(), [] (auto* track) { return track->isSolo (false); });

    for (auto* component : clips)
    {
        auto& clip = component->getClip();
        auto* track = dynamic_cast<te::AudioTrack*> (clip.getTrack());
        auto row = tracks.indexOf (track);

        // Removed from the Edit, and about to be removed from here.
        if (row < 0)
        {
            component->setVisible (false);
            continue;
        }

        const auto isSelected = commands.getSelection().isSelected (clip);
        const auto position = getShownPosition (clip);

        if (drag.type == DragType::move && isSelected)
            row += drag.trackDelta;

        // Rounding both ends the same way keeps neighbouring clips touching.
        const auto left = juce::roundToInt (scale.timeToX (position.getStart()));
        const auto right = juce::roundToInt (scale.timeToX (position.getEnd()));

        component->setVisible (true);
        component->setBounds (left, rows.getTop (row) + 2, juce::jmax (3, right - left), metrics::trackHeight - 6);
        component->setShownPosition (position);
        component->setAppearance (isSelected, track->isMuted (false) || (anySolo && ! track->isSolo (false)));
    }

    int laneIndex = 0;

    // The master's, above the first track, and then each track's below it.
    for (int i = -1; i < tracks.size(); ++i)
    {
        auto y = i < 0 ? 0 : rows.getTop (i) + metrics::trackHeight;

        // The lanes are in the same order. One that is new or gone is dealt with in refresh().
        for (; laneIndex < automationLanes.size() && y < rows.getTop (i + 1); ++laneIndex)
        {
            automationLanes[laneIndex]->setBounds (0, y, getWidth(), metrics::automationLaneHeight);
            automationLanes[laneIndex]->repaint();
            y += metrics::automationLaneHeight;
        }
    }
}

te::ClipPosition TrackArea::getShownPosition (te::Clip& clip) const
{
    auto position = clip.getPosition();

    if (drag.type == DragType::move && commands.getSelection().isSelected (clip))
    {
        position.time = position.time + drag.timeDelta;
    }
    else if (grabbed != nullptr && &grabbed->getClip() == &clip)
    {
        if (drag.type == DragType::trimStart)
        {
            position.time = position.time.withStart (position.getStart() + drag.timeDelta);
            position.offset = position.offset + drag.timeDelta;
        }
        else if (drag.type == DragType::trimEnd)
        {
            position.time = position.time.withEnd (position.getEnd() + drag.timeDelta);
        }
    }

    return position;
}

//==============================================================================
void TrackArea::paint (juce::Graphics& g)
{
    g.fillAll (palette::canvas());

    const auto tracks = commands.getTracks();
    const TrackRows rows (tracks);

    for (int i = 0; i < tracks.size(); ++i)
    {
        const juce::Rectangle<int> lane (0, rows.getTop (i), getWidth(), metrics::trackHeight - 2);
        g.setColour (commands.isCurrent (*tracks[i]) ? palette::lane().interpolatedWith (palette::raised(), 0.55f) : palette::lane());
        g.fillRect (lane);
    }

    // Over the tracks only, and faint enough to stay behind the clips.
    for (const auto& line : timeGrid::getLines (scale, commands.getEdit().tempoSequence, timeGrid::getUnit(), g.getClipBounds().getHorizontalRange()))
    {
        g.setColour (palette::border().withAlpha (line.isMajor ? 0.6f : 0.25f));
        g.fillRect (line.x, 0, 1, rows.getTotalHeight());
    }

    if (dropTrackIndex >= 0)
    {
        const auto top = rows.getTop (juce::jmin (dropTrackIndex, tracks.size()));
        g.setColour (palette::accent().withAlpha (0.18f));
        g.fillRect (0, top, getWidth(), metrics::trackHeight);
        g.setColour (palette::accent());
        g.fillRect (dropX, top, 2, metrics::trackHeight);
    }

    if (clips.isEmpty() && dropTrackIndex < 0 && ! isShowingRecording)
    {
        g.setColour (palette::mutedText());
        g.setFont (fonts::body());
        g.drawText ("Drop audio files here, or double-click for a MIDI clip", getLocalBounds().withHeight (tracks.isEmpty() ? 60 : metrics::trackHeight),
                    juce::Justification::centred);
    }
}

// What is being recorded only becomes a clip at the end, so mark where it will be.
void TrackArea::paintOverChildren (juce::Graphics& g)
{
    if (box.has_value())
    {
        g.setColour (palette::accent().withAlpha (0.18f));
        g.fillRect (*box);
        g.setColour (palette::accent());
        g.drawRect (*box);
    }

    if (! isShowingRecording)
        return;

    const auto tracks = commands.getTracks();
    const TrackRows rows (tracks);
    auto& transport = commands.getEdit().getTransport();
    const auto now = transport.getPosition();

    for (int i = 0; i < tracks.size(); ++i)
    {
        const auto start = trackInputs::getRecordingStart (*tracks[i]);

        // Not before the count-in is over.
        if (! start.has_value() || (now < *start && ! transport.looping))
            continue;

        // In a loop, each pass is added to the same place.
        const auto loop = transport.getLoopRange();
        const auto range = transport.looping && loop.contains (now) ? te::TimeRange (std::max (loop.getStart(), std::min (*start, now)), loop.getEnd())
                                                                    : te::TimeRange (std::min (*start, now), std::max (*start, now));
        const auto left = (float) scale.timeToX (range.getStart()), right = (float) scale.timeToX (range.getEnd());
        const juce::Rectangle<float> area (left, (float) rows.getTop (i) + 2.0f, right - left, (float) metrics::trackHeight - 6.0f);

        g.setColour (palette::record().withAlpha (0.28f));
        g.fillRoundedRectangle (area, metrics::cardCornerSize);
        g.setColour (palette::record());
        g.drawRoundedRectangle (area.reduced (0.5f), metrics::cardCornerSize, 1.5f);
    }
}

void TrackArea::timerCallback()
{
    const auto isRecording = commands.getEdit().getTransport().isRecording();

    if (std::exchange (isShowingRecording, isRecording) || isRecording)
        repaint();
}

//==============================================================================
ClipComponent* TrackArea::findClipComponent (juce::Component* component) const
{
    auto* clip = dynamic_cast<ClipComponent*> (component);
    return clips.contains (clip) ? clip : nullptr;
}

TrackArea::DragType TrackArea::getDragTypeAt (const ClipComponent& component, juce::Point<int> point) const
{
    if (component.getWidth() >= kMinWidthForEdges)
    {
        if (point.x < kEdgeGrabWidth)                               return DragType::trimStart;
        if (point.x >= component.getWidth() - kEdgeGrabWidth)       return DragType::trimEnd;
    }

    return DragType::move;
}

int TrackArea::getTrackIndexAt (int y) const
{
    return TrackRows (commands.getTracks()).getIndexAt (y);
}

// This also listens to the mouse on every clip, so these are called for both. The
// event says which component it happened on.
void TrackArea::mouseMove (const juce::MouseEvent& e)
{
    auto* component = findClipComponent (e.eventComponent);

    if (component != nullptr)
        component->setMouseCursor (getDragTypeAt (*component, e.getPosition()) == DragType::move
                                       ? juce::MouseCursor::NormalCursor
                                       : juce::MouseCursor::LeftRightResizeCursor);
}

void TrackArea::mouseDown (const juce::MouseEvent& e)
{
    const auto event = e.getEventRelativeTo (this);
    auto& selection = commands.getSelection();

    grabbed = nullptr;
    drag = {};
    selectOnlyOnMouseUp = false;
    canStartBox = false;

    // Moves the view instead, see TimelineView.
    if (e.mods.isMiddleButtonDown())
        return;

    grabbed = findClipComponent (e.eventComponent);
    canStartBox = grabbed == nullptr && e.mods.isLeftButtonDown();
    grabbedSecond = scale.xToSecond (event.position.x);
    edgeScroll.start();
    edgeScroll.moveTo (event.position.x, getWidth());

    if (auto* track = commands.getTracks()[getTrackIndexAt (event.y)])
        commands.setCurrentTrack (*track);

    if (grabbed == nullptr)
    {
        if (! e.mods.isShiftDown() && ! e.mods.isCommandDown())
            selection.deselectAll();

        selectedBeforeBox.clear();

        for (auto* clip : commands.getSelectedClips())
            selectedBeforeBox.add (clip->itemID);

        return;
    }

    auto& clip = grabbed->getClip();

    if (e.mods.isShiftDown() || e.mods.isCommandDown())
    {
        if (selection.isSelected (clip))
        {
            selection.deselect (&clip);
            grabbed = nullptr;
            return;
        }

        selection.addToSelection (clip);
    }
    else if (selection.isSelected (clip))
    {
        // Might be the start of dragging them all, so only narrow it down if not.
        selectOnlyOnMouseUp = true;
    }
    else
    {
        selection.selectOnly (clip);
    }
}

void TrackArea::beginDrag (ClipComponent& component, DragType type)
{
    drag = {};
    drag.type = type;

    const auto tracks = commands.getTracks();
    auto firstStart = component.getClip().getPosition().getStart();
    auto topTrack = std::numeric_limits<int>::max();
    auto bottomTrack = 0;

    for (auto* clip : commands.getSelectedClips())
    {
        const auto index = tracks.indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack()));
        firstStart = std::min (firstStart, clip->getPosition().getStart());
        topTrack = std::min (topTrack, index);
        bottomTrack = std::max (bottomTrack, index);
    }

    drag.earliestDelta = te::TimePosition() - firstStart;
    drag.trackDeltas = { -topTrack, tracks.size() - 1 - bottomTrack };
}

te::TimePosition TrackArea::snap (te::TimePosition time, juce::ModifierKeys modifiers) const
{
    return timeGrid::snap (scale, commands.getEdit().tempoSequence, time, modifiers);
}

void TrackArea::selectInBox (juce::Rectangle<int> area)
{
    auto& selection = commands.getSelection();

    for (auto* component : clips)
    {
        auto& clip = component->getClip();

        if (selectedBeforeBox.contains (clip.itemID) || (component->isVisible() && component->getBounds().intersects (area)))
            selection.addToSelection (clip);
        else
            selection.deselect (&clip);
    }
}

void TrackArea::mouseDrag (const juce::MouseEvent& e)
{
    if (grabbed == nullptr)
    {
        if (canStartBox && (box.has_value() || e.getDistanceFromDragStart() >= kDragThreshold))
        {
            const auto event = e.getEventRelativeTo (this);
            box = juce::Rectangle<int> (event.getMouseDownPosition(), event.getPosition());
            selectInBox (*box);
            repaint();
        }

        return;
    }

    if (drag.type == DragType::none)
    {
        if (e.getDistanceFromDragStart() < kDragThreshold)
            return;

        beginDrag (*grabbed, getDragTypeAt (*grabbed, e.getMouseDownPosition()));

        // Lets it be drawn over the lanes it passes.
        grabbed->toFront (false);
    }

    mouseOnScreen = e.eventComponent->localPointToGlobal (e.position);
    mouseModifiers = e.mods;
    updateDrag();
    layOutClips();
}

// Works everything out from where the mouse is now, whether it or the view has moved.
void TrackArea::updateDrag()
{
    const auto mouse = getLocalPoint (nullptr, mouseOnScreen);
    const auto delta = te::TimeDuration::fromSeconds (scale.xToSecond (mouse.x) - grabbedSecond);
    auto& clip = grabbed->getClip();
    const auto position = clip.getPosition();
    const auto limits = EditCommands::getTrimLimits (clip);
    const auto shortest = te::TimeDuration::fromSeconds (0.01);

    const auto moveFrom = [&] (te::TimePosition edge, te::TimeDuration earliest, te::TimeDuration latest)
    {
        drag.timeDelta = std::clamp (snap (edge + delta, mouseModifiers) - edge, earliest, latest);
        drag.isAtEarliest = delta <= earliest;
        drag.isAtLatest = delta >= latest;
    };

    switch (drag.type)
    {
        case DragType::move:
        {
            const auto from = commands.getTracks().indexOf (dynamic_cast<te::AudioTrack*> (clip.getTrack()));
            moveFrom (position.getStart(), drag.earliestDelta, te::Edit::getMaximumEditEnd() - position.getEnd());
            drag.trackDelta = juce::jlimit (drag.trackDeltas.getStart(), drag.trackDeltas.getEnd(),
                                            getTrackIndexAt (juce::roundToInt (mouse.y)) - from);
            break;
        }

        case DragType::trimStart:
            moveFrom (position.getStart(), limits.getStart() - position.getStart(), position.getLength() - shortest);
            break;

        case DragType::trimEnd:
            moveFrom (position.getEnd(), shortest - position.getLength(), limits.getEnd() - position.getEnd());
            break;

        case DragType::none:
            break;
    }

    drag.scrollSpeed = edgeScroll.moveTo (mouse.x, getWidth());

    if (drag.scrollSpeed != 0.0 && ! edgeTimer.isTimerRunning())
    {
        lastScrollTime = getMilliseconds();
        edgeTimer.startTimerHz (60);
    }
}

void TrackArea::scrollAtEdge (double elapsedSeconds)
{
    // Also once the clip has been let go, or is gone.
    if (drag.scrollSpeed == 0.0)
    {
        edgeTimer.stopTimer();
        return;
    }

    const auto old = scale.firstVisibleSecond;
    auto first = juce::jmax (0.0, old + drag.scrollSpeed * elapsedSeconds / scale.pixelsPerSecond);

    // What cannot go along any further is brought into view, and not left behind.
    const auto shown = getShownPosition (grabbed->getClip());
    const auto edge = (drag.type == DragType::trimEnd ? shown.getEnd() : shown.getStart()).inSeconds();

    if (drag.isAtEarliest && first < old)
        first = juce::jmin (old, juce::jmax (first, scale.getFirstSecondFor (edge, EdgeScroll::kZoneWidth)));
    else if (drag.isAtLatest && first > old)
        first = juce::jmax (old, juce::jmin (first, scale.getFirstSecondFor (edge, getWidth() - EdgeScroll::kZoneWidth)));

    if (first != old && onScroll != nullptr)
        onScroll (first);
}

void TrackArea::mouseUp (const juce::MouseEvent&)
{
    canStartBox = false;

    if (std::exchange (box, std::nullopt).has_value())
        repaint();

    if (grabbed == nullptr)
        return;

    // Committing the drag can delete the component, so finish with it first.
    const auto finished = std::exchange (drag, Drag());
    const te::Clip::Ptr clip = &std::exchange (grabbed, nullptr)->getClip();

    switch (finished.type)
    {
        case DragType::move:        commands.moveSelectedClips (finished.timeDelta, finished.trackDelta); break;
        case DragType::trimStart:   commands.trimClipStart (*clip, clip->getPosition().getStart() + finished.timeDelta); break;
        case DragType::trimEnd:     commands.trimClipEnd (*clip, clip->getPosition().getEnd() + finished.timeDelta); break;

        case DragType::none:
            if (selectOnlyOnMouseUp)
                commands.getSelection().selectOnly (clip.get());

            break;
    }

    layOutClips();
}

void TrackArea::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isMiddleButtonDown())
        return;

    if (auto* component = findClipComponent (e.eventComponent))
    {
        if (dynamic_cast<te::MidiClip*> (&component->getClip()) == nullptr)
            return;

        commands.getSelection().selectOnly (component->getClip());
    }
    else
    {
        auto* track = e.eventComponent == this ? commands.getTracks()[getTrackIndexAt (e.y)] : nullptr;

        if (track == nullptr || routing::isReturn (*track)
            || commands.insertMidiClip (*track, scale.xToTime (e.position.x)) == nullptr)
            return;
    }

    if (onEditNotes != nullptr)
        onEditNotes();
}

void TrackArea::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // A clip passes the wheel up to here as well, so ignore what the listener hears.
    if (e.eventComponent != this)
        return;

    if (onWheel == nullptr || ! onWheel (e, wheel))
        Component::mouseWheelMove (e, wheel);
}

//==============================================================================
bool TrackArea::isInterestedInFileDrag (const juce::StringArray& files)
{
    return std::any_of (files.begin(), files.end(), [this] (const auto& file) { return commands.canImport (juce::File (file)); });
}

void TrackArea::setDropPosition (int trackIndex, int x)
{
    if (dropTrackIndex != trackIndex || dropX != x)
    {
        dropTrackIndex = trackIndex;
        dropX = x;
        repaint();
    }
}

void TrackArea::fileDragMove (const juce::StringArray&, int x, int y)
{
    const auto time = snap (scale.xToTime (x), juce::ModifierKeys::getCurrentModifiersRealtime());
    setDropPosition (getTrackIndexAt (y), juce::roundToInt (scale.timeToX (time)));
}

void TrackArea::fileDragExit (const juce::StringArray&)                     { setDropPosition (-1, 0); }

void TrackArea::filesDropped (const juce::StringArray& paths, int x, int y)
{
    setDropPosition (-1, 0);

    juce::Array<juce::File> files;
    for (const auto& path : paths)
        files.add (juce::File (path));

    // Below the last track there is none to use, which makes a new one.
    const auto time = snap (scale.xToTime (x), juce::ModifierKeys::getCurrentModifiersRealtime());
    const auto result = commands.importFiles (files, commands.getTracks()[getTrackIndexAt (y)], time);

    if (result.failed() && onImportError != nullptr)
        onImportError (result.getErrorMessage());
}
