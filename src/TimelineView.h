#pragma once

#include "EditWatcher.h"
#include "TimeRuler.h"
#include "TrackArea.h"
#include "TrackHeader.h"

/** The arrangement: ruler, track headers, lanes and playhead. */
class TimelineView final : public juce::Component,
                           private juce::ChangeListener,
                           private juce::ScrollBar::Listener
{
public:
    explicit TimelineView (EditCommands&);
    ~TimelineView() override;

    /** Called when the user asks for a track's plugins. */
    std::function<void()> onShowPlugins;
    std::function<void (const juce::String&)> onImportError;

    /** Called when the user asks for the notes of a MIDI clip, with the clip selected. */
    std::function<void()> onEditNotes;

    /** Above 1 zooms in, keeping the playhead or the middle where it is. */
    void zoom (double factor);

    void paint (juce::Graphics&) override;
    void resized() override;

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

    EditCommands& commands;
    TimelineScale scale;

    TimeRuler ruler;
    IconButton addTrackButton { "Add track", icons::plus() };
    juce::Label tracksLabel;

    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<TrackHeader> headers;
    juce::OwnedArray<AutomationLaneHeader> laneHeaders;
    TrackArea trackArea;
    juce::ScrollBar scrollBar { false };
    std::unique_ptr<Playhead> playhead;

    EditWatcher watcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineView)
};
