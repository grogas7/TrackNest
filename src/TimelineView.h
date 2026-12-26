#pragma once

#include "TimeRuler.h"
#include "TrackArea.h"
#include "TrackHeader.h"

/** The arrangement: ruler, track headers, lanes and playhead. */
class TimelineView final : public juce::Component,
                           private juce::ValueTree::Listener,
                           private juce::AsyncUpdater,
                           private juce::ChangeListener,
                           private juce::ScrollBar::Listener
{
public:
    explicit TimelineView (EditCommands&);
    ~TimelineView() override;

    /** Called when the user asks for a track's plugins. */
    std::function<void()> onShowPlugins;
    std::function<void (const juce::String&)> onImportError;

    /** Above 1 zooms in, keeping the playhead or the middle where it is. */
    void zoom (double factor);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Playhead;

    // Several parts of the Edit can change at once, so update after the last of them.
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& child) override            { treeChanged (child); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& child, int) override     { treeChanged (child); }
    void valueTreeChildOrderChanged (juce::ValueTree& parent, int, int) override            { treeChanged (parent); }
    void treeChanged (const juce::ValueTree&);
    void handleAsyncUpdate() override;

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
    juce::ValueTree editState;
    TimelineScale scale;

    TimeRuler ruler;
    IconButton addTrackButton { "Add track", icons::plus() };
    juce::Label tracksLabel;

    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<TrackHeader> headers;
    TrackArea trackArea;
    juce::ScrollBar scrollBar { false };
    std::unique_ptr<Playhead> playhead;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineView)
};
