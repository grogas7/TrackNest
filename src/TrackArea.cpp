#include "TrackArea.h"

#include "DarkLookAndFeel.h"

#include <algorithm>
#include <limits>

namespace te = tracktion;

namespace
{

constexpr int kEdgeGrabWidth = 7;
constexpr int kMinWidthForEdges = 24;
constexpr int kDragThreshold = 4;

} // namespace

TrackArea::TrackArea (EditCommands& c, const TimelineScale& s)
    : commands (c),
      scale (s)
{
    setOpaque (true);
    commands.getSelection().addChangeListener (this);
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
                clips.add (previous.removeAndReturn ((int) std::distance (previous.begin(), existing)));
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

    layOutClips();
    repaint();
}

void TrackArea::changeListenerCallback (juce::ChangeBroadcaster*)
{
    layOutClips();
}

void TrackArea::layOutClips()
{
    const auto tracks = commands.getTracks();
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
        component->setBounds (left, row * metrics::trackHeight + 3, juce::jmax (3, right - left), metrics::trackHeight - 7);
        component->setShownPosition (position);
        component->setAppearance (isSelected, track->isMuted (false) || (anySolo && ! track->isSolo (false)));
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
    g.fillAll (palette::background);

    const auto tracks = commands.getTracks();
    auto* current = commands.getCurrentTrack();

    for (int i = 0; i < tracks.size(); ++i)
    {
        const juce::Rectangle<int> lane (0, i * metrics::trackHeight, getWidth(), metrics::trackHeight);

        if (tracks[i] == current)
        {
            g.setColour (palette::panel);
            g.fillRect (lane);
        }

        g.setColour (palette::outline.withAlpha (0.6f));
        g.fillRect (lane.withTop (lane.getBottom() - 1));
    }

    if (dropTrackIndex >= 0)
    {
        const auto top = juce::jmin (dropTrackIndex, tracks.size()) * metrics::trackHeight;
        g.setColour (palette::accent.withAlpha (0.18f));
        g.fillRect (0, top, getWidth(), metrics::trackHeight);
        g.setColour (palette::accent);
        g.fillRect (dropX, top, 2, metrics::trackHeight);
    }

    if (clips.isEmpty() && dropTrackIndex < 0)
    {
        g.setColour (palette::mutedText);
        g.setFont (fonts::body());
        g.drawText ("Drop audio files here, or use File > Import audio", getLocalBounds().withHeight (tracks.isEmpty() ? 60 : metrics::trackHeight),
                    juce::Justification::centred);
    }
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
    return juce::jmax (0, y) / metrics::trackHeight;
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

    grabbed = findClipComponent (e.eventComponent);
    drag = {};
    selectOnlyOnMouseUp = false;

    if (auto* track = commands.getTracks()[getTrackIndexAt (event.y)])
        commands.setCurrentTrack (*track);

    if (grabbed == nullptr)
    {
        if (! e.mods.isShiftDown())
            selection.deselectAll();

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

void TrackArea::mouseDrag (const juce::MouseEvent& e)
{
    if (grabbed == nullptr)
        return;

    if (drag.type == DragType::none)
    {
        if (e.getDistanceFromDragStart() < kDragThreshold)
            return;

        beginDrag (*grabbed, getDragTypeAt (*grabbed, e.getMouseDownPosition()));

        // Lets it be drawn over the lanes it passes.
        grabbed->toFront (false);
    }

    // The clip moves under the mouse, so measure against this component instead.
    const auto event = e.getEventRelativeTo (this);
    const auto delta = scale.widthToDuration (event.getScreenPosition().x - e.getMouseDownScreenX());
    auto& clip = grabbed->getClip();
    const auto position = clip.getPosition();
    const auto limits = EditCommands::getTrimLimits (clip);
    const auto shortest = te::TimeDuration::fromSeconds (0.01);

    switch (drag.type)
    {
        case DragType::move:
        {
            const auto from = commands.getTracks().indexOf (dynamic_cast<te::AudioTrack*> (clip.getTrack()));
            drag.timeDelta = std::max (delta, drag.earliestDelta);
            drag.trackDelta = juce::jlimit (drag.trackDeltas.getStart(), drag.trackDeltas.getEnd(),
                                            getTrackIndexAt (event.y) - from);
            break;
        }

        case DragType::trimStart:
            drag.timeDelta = std::clamp (delta, limits.getStart() - position.getStart(), position.getLength() - shortest);
            break;

        case DragType::trimEnd:
            drag.timeDelta = std::clamp (delta, shortest - position.getLength(), limits.getEnd() - position.getEnd());
            break;

        case DragType::none:
            break;
    }

    layOutClips();
}

void TrackArea::mouseUp (const juce::MouseEvent&)
{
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

void TrackArea::fileDragMove (const juce::StringArray&, int x, int y)       { setDropPosition (getTrackIndexAt (y), x); }
void TrackArea::fileDragExit (const juce::StringArray&)                     { setDropPosition (-1, 0); }

void TrackArea::filesDropped (const juce::StringArray& paths, int x, int y)
{
    setDropPosition (-1, 0);

    juce::Array<juce::File> files;
    for (const auto& path : paths)
        files.add (juce::File (path));

    // Below the last track there is none to use, which makes a new one.
    const auto result = commands.importFiles (files, commands.getTracks()[getTrackIndexAt (y)], scale.xToTime (x));

    if (result.failed() && onImportError != nullptr)
        onImportError (result.getErrorMessage());
}
