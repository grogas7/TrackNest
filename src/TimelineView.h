#pragma once

#include "EditWatcher.h"
#include "GlobalRows.h"
#include "TimeRuler.h"
#include "TrackArea.h"
#include "TrackHeader.h"
#include "TrackStrip.h"

#include <optional>

/** The arrangement: ruler, tempo and master, then each track's header, lane and strip, with
    the playhead over it all.

    Dragging with the middle mouse button moves the view, whatever is under the mouse.
*/
class TimelineView final : public juce::Component,
                           private juce::ChangeListener,
                           private juce::ScrollBar::Listener
{
public:
    explicit TimelineView (EditCommands&);
    ~TimelineView() override;

    /** Called when the user asks for a track's plugins, or for one to add. */
    std::function<void()> onShowPlugins, onAddPlugin;
    std::function<void (const juce::String&)> onImportError;

    /** Called when the user asks for the notes of a MIDI clip, with the clip selected. */
    std::function<void()> onEditNotes;

    /** Called when the user wants to change the tempo. */
    std::function<void()> onEditTempo;

    /** Whether dragging stops at the lines of the grid, and what to call when the user wants to
        change that.
    */
    void setSnapping (bool);
    std::function<void (bool)> onSnapChange;

    /** Called when the user chooses what the ruler counts. */
    std::function<void (bool showBars)> onRulerUnitChange;

    /** Writes the zoom and the scroll position to the project, which it takes them from when it
        is made.
    */
    void storeView();

    /** Above 1 zooms in, keeping the playhead or the middle where it is. */
    void zoom (double factor);

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

    // For the middle button, on the ruler, the lanes and everything on them.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    class Playhead;

    void refresh();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;

    bool handleWheel (const juce::MouseEvent&, const juce::MouseWheelDetails&);
    void zoomAround (double factor, double x);
    void scrollTo (double seconds);
    void scaleChanged();
    void updateScrollBar();
    void layOutTracks();
    double getVisibleSeconds() const;
    void stopPanning();
    int getStripWidth() const                   { return isStripShown ? metrics::trackStripWidth : 0; }

    EditCommands& commands;
    TimelineScale scale;

    TimeRuler ruler;
    GlobalRows globalRows;
    juce::TextButton unitButton;
    IconButton snapButton { "Snap to grid", icons::magnet() };
    IconButton addTrackButton { "Add track", icons::plus() }, addReturnButton { "Add return track", icons::returnTrack() };
    juce::Label pluginsLabel;
    bool isStripShown = true;
    int topToRestore = 0;

    juce::Viewport viewport;

    /** Holds everything that scrolls. */
    struct Content final : public juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            g.fillAll (palette::canvas());
            g.setColour (palette::panel());
            g.fillRect (getLocalBounds().withHeight (tracksHeight));
        }

        int tracksHeight = 0;
    };

    Content content;
    juce::OwnedArray<TrackHeader> headers;
    juce::OwnedArray<TrackStrip> strips;
    juce::OwnedArray<AutomationLaneHeader> laneHeaders;
    TrackArea trackArea;
    juce::ScrollBar scrollBar { false };
    std::unique_ptr<Playhead> playhead;

    /** The place that the middle button took hold of, which stays under the mouse. */
    struct Pan
    {
        double second = 0.0;
        std::optional<int> contentY;        // Not from above the tracks, which only moves sideways.
        juce::Component::SafePointer<juce::Component> pressed;
        juce::MouseCursor previousCursor;
    };

    std::optional<Pan> pan;

    EditWatcher watcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineView)
};
