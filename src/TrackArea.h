#pragma once

#include "AutomationLane.h"
#include "ClipComponent.h"
#include "EdgeScroll.h"
#include "EditCommands.h"

#include <optional>

/** The lanes, the clips on them and the automation below them. Handles selecting, dragging, trimming and dropped
    files.

    A drag is only drawn until the mouse is let go. Then it changes the Edit once, so it
    is one undo step and does not disturb playback on the way. Dragging over empty space
    selects the clips it touches.

    A clip that is held near the left or right edge scrolls the timeline, and stays under the
    mouse. It stops at time zero: Tracktion has no clips before that.
*/
class TrackArea final : public juce::Component,
                        public juce::FileDragAndDropTarget,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    TrackArea (EditCommands&, const TimelineScale&);
    ~TrackArea() override;

    /** Makes the clips and automation lanes match the Edit. */
    void refresh();

    /** Call after scrolling or zooming. What is being dragged stays under the mouse. */
    void viewChanged();

    /** Scrolls as far as it should in this time, if a clip is held near an edge. A timer does this. */
    void scrollAtEdge (double elapsedSeconds);

    /** Called with the mouse wheel first. Return true to use it. */
    std::function<bool (const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

    /** Called with the second that the view should start at. Call viewChanged() when it does. */
    std::function<void (double firstVisibleSecond)> onScroll;

    /** Called with a message if dropped files cannot be used. */
    std::function<void (const juce::String&)> onImportError;

    /** Called when a MIDI clip is added or double-clicked, with the clip selected. */
    std::function<void()> onEditNotes;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override                                 { layOutClips(); }

    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

private:
    enum class DragType { none, move, trimStart, trimEnd };

    struct Drag
    {
        DragType type = DragType::none;
        tracktion::TimeDuration timeDelta;
        int trackDelta = 0;

        // How far the selection can go before one of its clips leaves the timeline.
        tracktion::TimeDuration earliestDelta;
        juce::Range<int> trackDeltas;

        // The mouse has gone further than the clip or its edge can.
        bool isAtEarliest = false, isAtLatest = false;
        double scrollSpeed = 0.0;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void refreshAutomationLanes();
    void layOutClips();
    ClipComponent* findClipComponent (juce::Component*) const;
    DragType getDragTypeAt (const ClipComponent&, juce::Point<int>) const;
    void beginDrag (ClipComponent&, DragType);
    void updateDrag();
    tracktion::ClipPosition getShownPosition (tracktion::Clip&) const;
    int getTrackIndexAt (int y) const;
    void setDropPosition (int trackIndex, int x);
    void selectInBox (juce::Rectangle<int>);
    tracktion::TimePosition snap (tracktion::TimePosition, juce::ModifierKeys) const;

    EditCommands& commands;
    const TimelineScale& scale;

    juce::OwnedArray<ClipComponent> clips;
    juce::OwnedArray<AutomationLane> automationLanes;
    ClipComponent* grabbed = nullptr;
    Drag drag;
    bool selectOnlyOnMouseUp = false;

    // Where the mouse is, and the time it took hold of. What is dragged follows from these and the
    // scale, so it comes along when the view moves under a mouse that does not.
    juce::Point<float> mouseOnScreen;
    juce::ModifierKeys mouseModifiers;
    double grabbedSecond = 0.0;

    EdgeScroll edgeScroll;
    juce::TimedCallback edgeTimer;
    double lastScrollTime = 0.0;

    // The box being dragged, and what was selected before it.
    bool canStartBox = false;
    std::optional<juce::Rectangle<int>> box;
    juce::Array<tracktion::EditItemID> selectedBeforeBox;

    int dropTrackIndex = -1, dropX = 0;
    bool isShowingRecording = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackArea)
};
