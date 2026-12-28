#include "TimelineView.h"

#include "StoredView.h"
#include "TimeGrid.h"
#include "TrackRows.h"
#include "Widgets.h"

#include <algorithm>
#include <cmath>

namespace te = tracktion;

namespace
{

constexpr int kRulerHeight = 38;
constexpr int kScrollBarHeight = 11;

// Narrower than this, the tracks need the room more than their strips do.
constexpr int kMinWidthForStrips = 640;

} // namespace

//==============================================================================
/** The line that follows playback. It lies over the ruler and lanes and lets the mouse
    through. Only the strip it leaves and the strip it enters are repainted.
*/
class TimelineView::Playhead final : public juce::Component
{
public:
    Playhead (te::Edit& e, const TimelineScale& s, std::function<void (te::TimePosition)> leftView)
        : edit (e),
          scale (s),
          onLeftView (std::move (leftView))
    {
        setInterceptsMouseClicks (false, false);
    }

    /** Call after scrolling or zooming. Then it is the user who has left the playhead. */
    void viewChanged()
    {
        moveTo (getTime());
        isFollowed = isInView();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (palette::playhead());
        g.fillRect (x, kRulerHeight - 9, 1, getHeight());

        juce::Path marker;
        marker.addTriangle ((float) x - 5.0f, (float) kRulerHeight - 9.0f, (float) x + 6.0f, (float) kRulerHeight - 9.0f,
                            (float) x + 0.5f, (float) kRulerHeight - 1.0f);
        g.fillPath (marker);
    }

private:
    void update()
    {
        const auto time = getTime();
        moveTo (time);

        if (isInView())
            isFollowed = true;
        else if (x < 0 || ! edit.getTransport().isPlaying())
            isFollowed = false;
        else if (isFollowed && ! getParentComponent()->isMouseButtonDown (true))    // Not in the middle of a drag.
            onLeftView (time);
    }

    te::TimePosition getTime() const
    {
        // While playing, the time of what can be heard is smoother than the transport's.
        if (edit.getTransport().isPlaying())
            if (auto* context = edit.getCurrentPlaybackContext())
                return context->getAudibleTimelineTime();

        return edit.getTransport().getPosition();
    }

    bool isInView() const               { return x >= 0 && x < getWidth(); }

    void moveTo (te::TimePosition time)
    {
        if (const auto newX = juce::roundToInt (scale.timeToX (time)); newX != x)
        {
            repaintLine();
            x = newX;
            repaintLine();
        }
    }

    void repaintLine()
    {
        // The line is thin, and the marker at its top is not. Everything below them is drawn
        // again as well, so it matters how much that is.
        repaint (x - 6, kRulerHeight - 10, 13, 10);
        repaint (x, kRulerHeight, 1, getHeight() - kRulerHeight);
    }

    te::Edit& edit;
    const TimelineScale& scale;
    std::function<void (te::TimePosition)> onLeftView;
    int x = 0;

    // It was in view, so the view goes along when playback takes it off the right edge.
    bool isFollowed = false;

    juce::VBlankAttachment frameUpdater { this, [this] { update(); } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Playhead)
};

//==============================================================================
TimelineView::TimelineView (EditCommands& c)
    : commands (c),
      ruler (c.getEdit().getTransport(), scale),
      globalRows (c, scale),
      trackArea (c, scale),
      watcher (c.getEdit(), [this] { refresh(); })
{
    unitButton.setTooltip ("What the ruler counts: bars and beats, or minutes and seconds");
    unitButton.setTitle ("Ruler unit");
    unitButton.onClick = [this] { ruler.showUnitMenu(); };
    widgets::keepFocusAway (unitButton);
    addAndMakeVisible (unitButton);

    ruler.onUnitChange = [this] (bool showBars)
    {
        if (onRulerUnitChange != nullptr)
            onRulerUnitChange (showBars);
    };

    snapButton.setTooltip ("Snap to grid (G): clips, automation points and the loop stop at the lines you see. Hold Alt for once not to.");
    snapButton.onClick = [this]
    {
        if (onSnapChange != nullptr)
            onSnapChange (! scale.isSnapping);
    };
    addAndMakeVisible (snapButton);

    addTrackButton.setIconToken (Token::accent);
    addTrackButton.onClick = [this] { commands.addTrack(); };
    addAndMakeVisible (addTrackButton);
    addReturnButton.setTooltip ("Add a return track, for effects that several tracks share");
    addReturnButton.onClick = [this] { commands.addReturnTrack(); };
    addAndMakeVisible (addReturnButton);

    pluginsLabel.setText ("Plugins and level", juce::dontSendNotification);
    widgets::style (pluginsLabel, fonts::caption(), Token::mutedText);
    addAndMakeVisible (pluginsLabel);

    addAndMakeVisible (ruler);
    addAndMakeVisible (globalRows);
    globalRows.onShowPlugins = [this]
    {
        if (onShowPlugins != nullptr)
            onShowPlugins();
    };
    globalRows.onEditTempo = [this]
    {
        if (onEditTempo != nullptr)
            onEditTempo();
    };

    trackArea.onScroll = [this] (double seconds) { scrollTo (seconds); };
    trackArea.onWheel = [this] (const auto& e, const auto& wheel) { return handleWheel (e, wheel); };
    trackArea.onImportError = [this] (const auto& message)
    {
        if (onImportError != nullptr)
            onImportError (message);
    };

    trackArea.onEditNotes = [this]
    {
        if (onEditNotes != nullptr)
            onEditNotes();
    };

    trackArea.addMouseListener (this, true);
    ruler.addMouseListener (this, false);
    globalRows.addMouseListener (this, false);

    content.addAndMakeVisible (trackArea);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    scrollBar.addListener (this);
    scrollBar.setAutoHide (false);
    addAndMakeVisible (scrollBar);

    playhead = std::make_unique<Playhead> (commands.getEdit(), scale,
                                           [this] (te::TimePosition time) { scrollTo (time.inSeconds()); });
    addAndMakeVisible (*playhead);

    if (const auto stored = StoredView::load (commands.getEdit()))
    {
        scale.pixelsPerSecond = stored->pixelsPerSecond;
        scale.firstVisibleSecond = stored->firstVisibleSecond;
        topToRestore = stored->top;
    }

    commands.addChangeListener (this);
    commands.getEdit().engine.getDeviceManager().addChangeListener (this);
    refresh();
}

TimelineView::~TimelineView()
{
    commands.getEdit().engine.getDeviceManager().removeChangeListener (this);
    commands.removeChangeListener (this);
    scrollBar.removeListener (this);
}

//==============================================================================
void TimelineView::paint (juce::Graphics& g)
{
    g.fillAll (palette::header());
    g.setColour (palette::border());
    g.fillRect (0, kRulerHeight - 1, getWidth(), 1);
}

void TimelineView::lookAndFeelChanged()
{
    // The switches for what clips and strips show are part of how the app looks.
    refresh();
    resized();
}

void TimelineView::resized()
{
    isStripShown = ! theme::getAppearance().isSimplified && getWidth() >= kMinWidthForStrips;
    unitButton.setButtonText (timeGrid::getUnit() == timeGrid::Unit::bars ? "Bars" : "Time");
    auto area = getLocalBounds();

    auto top = area.removeFromTop (kRulerHeight);
    auto corner = top.removeFromLeft (metrics::trackHeaderWidth).reduced (metrics::gap, 7);
    addReturnButton.setBounds (corner.removeFromRight (28));
    corner.removeFromRight (4);
    addTrackButton.setBounds (corner.removeFromRight (28));
    unitButton.setBounds (corner.removeFromLeft (52));
    corner.removeFromLeft (4);
    snapButton.setBounds (corner.removeFromLeft (28));

    // The vertical scroll bar is beside the strips, but only when it is needed, so the ruler
    // ends where the lanes do with or without it.
    auto bottom = area.removeFromBottom (kScrollBarHeight);
    auto rows = area.removeFromTop (GlobalRows::kHeight);
    viewport.setBounds (area);
    layOutTracks();

    const auto lanesWidth = trackArea.getWidth();
    ruler.setBounds (top.removeFromLeft (lanesWidth));
    pluginsLabel.setVisible (isStripShown);
    pluginsLabel.setBounds (top.withTrimmedLeft (10));
    globalRows.setStripShown (isStripShown);
    globalRows.setBounds (rows.withWidth (content.getWidth()));
    scrollBar.setBounds (bottom.withTrimmedLeft (metrics::trackHeaderWidth).withWidth (lanesWidth));
    playhead->setBounds (juce::Rectangle<int> (metrics::trackHeaderWidth, 0, lanesWidth, area.getBottom()));

    // Not possible before there is a size.
    if (topToRestore > 0 && viewport.getHeight() > 0)
        viewport.setViewPosition (0, std::exchange (topToRestore, 0));

    updateScrollBar();
}

void TimelineView::layOutTracks()
{
    const TrackRows rows (commands.getTracks());
    const auto tracksHeight = rows.getTotalHeight();

    // At least as tall as the view, so files can be dropped below the last track.
    const auto height = juce::jmax (viewport.getHeight(), tracksHeight + metrics::trackHeight / 2);
    const auto width = viewport.getWidth() - (height > viewport.getHeight() ? viewport.getScrollBarThickness() : 0);

    content.tracksHeight = tracksHeight;
    content.setSize (juce::jmax (0, width), height);
    trackArea.setBounds (content.getLocalBounds().withTrimmedLeft (metrics::trackHeaderWidth).withTrimmedRight (getStripWidth()));

    for (int i = 0; i < headers.size(); ++i)
    {
        headers[i]->setBounds (0, rows.getTop (i), metrics::trackHeaderWidth, metrics::trackHeight);
        headers[i]->setStripShown (isStripShown);
    }

    for (int i = 0; i < strips.size(); ++i)
    {
        strips[i]->setVisible (isStripShown);
        strips[i]->setBounds (content.getWidth() - metrics::trackStripWidth, rows.getTop (i), metrics::trackStripWidth, metrics::trackHeight);
    }

    int laneIndex = 0;

    for (int i = -1; i < headers.size(); ++i)
        for (int y = i < 0 ? 0 : rows.getTop (i) + metrics::trackHeight; y < rows.getTop (i + 1) && laneIndex < laneHeaders.size();
             y += metrics::automationLaneHeight)
            laneHeaders[laneIndex++]->setBounds (0, y, metrics::trackHeaderWidth, metrics::automationLaneHeight);
}

//==============================================================================
void TimelineView::refresh()
{
    const auto tracks = commands.getTracks();

    const auto isUnchanged = tracks.size() == headers.size()
                          && std::equal (tracks.begin(), tracks.end(), headers.begin(),
                                         [] (auto* track, auto* header) { return &header->getTrack() == track; });

    if (! isUnchanged)
    {
        headers.clear();
        strips.clear();

        const auto showPlugins = [this]
        {
            if (onShowPlugins != nullptr)
                onShowPlugins();
        };

        for (auto* track : tracks)
        {
            content.addAndMakeVisible (headers.add (new TrackHeader (commands, *track, showPlugins)));

            auto* strip = strips.add (new TrackStrip (commands, *track));
            strip->onShowPlugins = showPlugins;
            strip->onAddPlugin = [this]
            {
                if (onAddPlugin != nullptr)
                    onAddPlugin();
            };
            content.addAndMakeVisible (strip);
        }
    }

    juce::Array<std::pair<te::Track*, te::AutomatableParameter*>> lanes;

    for (auto* track : automation::getChannels (commands.getEdit()))
        for (auto* parameter : automation::getShownLanes (*track))
            lanes.add ({ track, parameter });

    if (! std::equal (lanes.begin(), lanes.end(), laneHeaders.begin(), laneHeaders.end(),
                      [] (const auto& lane, auto* header) { return &header->getParameter() == lane.second; }))
    {
        laneHeaders.clear();

        for (const auto& [track, parameter] : lanes)
            content.addAndMakeVisible (laneHeaders.add (new AutomationLaneHeader (commands, *track, *parameter)));
    }

    // One more track can make the difference for the scroll bar, and so for the width.
    const auto oldWidth = trackArea.getWidth();
    layOutTracks();

    if (trackArea.getWidth() != oldWidth)
        resized();

    for (auto* header : headers)
        header->refresh();

    for (auto* strip : strips)
        strip->refresh();

    for (auto* header : laneHeaders)
        header->refresh();

    // The tempo decides where the bars are.
    trackArea.refresh();
    globalRows.refresh();
    ruler.repaint();
    updateScrollBar();
}

void TimelineView::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    // The inputs that tracks can use have changed.
    if (source != &commands)
    {
        refresh();
        return;
    }

    for (auto* header : headers)
        header->repaint();

    for (auto* strip : strips)
        strip->repaint();

    trackArea.repaint();
    globalRows.refresh();
}

//==============================================================================
void TimelineView::setSnapping (bool shouldSnap)
{
    scale.isSnapping = shouldSnap;
    snapButton.setToggleState (shouldSnap, juce::dontSendNotification);
}

void TimelineView::storeView()
{
    StoredView { scale.pixelsPerSecond, scale.firstVisibleSecond,
                 topToRestore > 0 ? topToRestore : viewport.getViewPositionY() }.store (commands.getEdit());
}

double TimelineView::getVisibleSeconds() const
{
    return juce::jmax (1, ruler.getWidth()) / scale.pixelsPerSecond;
}

void TimelineView::updateScrollBar()
{
    const auto visible = getVisibleSeconds();
    const auto end = juce::jmax (commands.getEdit().getLength().inSeconds() + visible * 0.5,
                                 scale.firstVisibleSecond + visible);

    scrollBar.setRangeLimits (0.0, end, juce::dontSendNotification);
    scrollBar.setCurrentRange (scale.firstVisibleSecond, visible, juce::dontSendNotification);
}

void TimelineView::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    scrollTo (newRangeStart);
}

void TimelineView::scrollTo (double seconds)
{
    scale.firstVisibleSecond = juce::jmax (0.0, seconds);
    scaleChanged();
}

void TimelineView::scaleChanged()
{
    ruler.repaint();
    globalRows.repaint();
    trackArea.viewChanged();
    playhead->viewChanged();
    updateScrollBar();
}

void TimelineView::zoom (double factor)
{
    const auto playheadX = scale.timeToX (commands.getEdit().getTransport().getPosition());
    const auto isInView = playheadX >= 0 && playheadX < ruler.getWidth();
    zoomAround (factor, isInView ? playheadX : ruler.getWidth() / 2.0);
}

void TimelineView::zoomAround (double factor, double x)
{
    const auto fixedSecond = scale.xToSecond (x);

    scale.pixelsPerSecond = juce::jlimit (TimelineScale::kMinPixelsPerSecond, TimelineScale::kMaxPixelsPerSecond,
                                          scale.pixelsPerSecond * factor);
    scrollTo (scale.getFirstSecondFor (fixedSecond, x));
}

//==============================================================================
void TimelineView::mouseDown (const juce::MouseEvent& e)
{
    stopPanning();

    // This also gets the events of its own background, and those on the names of the master's rows.
    const auto x = e.getEventRelativeTo (&ruler).position.x;

    if (! e.mods.isMiddleButtonDown() || e.eventComponent == this || x < 0 || x >= (float) ruler.getWidth())
        return;

    pan.emplace();
    pan->second = scale.xToSecond (x);
    pan->pressed = e.eventComponent;
    pan->previousCursor = e.eventComponent->getMouseCursor();

    if (e.eventComponent == &trackArea || trackArea.isParentOf (e.eventComponent))
        pan->contentY = e.getEventRelativeTo (&content).y;

    e.eventComponent->setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void TimelineView::mouseDrag (const juce::MouseEvent& e)
{
    if (! pan.has_value())
        return;

    // Before scrolling, which can move what the event is relative to.
    const auto x = e.getEventRelativeTo (&ruler).position.x;
    const auto y = e.getEventRelativeTo (&viewport).y;

    if (pan->contentY.has_value())
        viewport.setViewPosition (0, *pan->contentY - y);

    scrollTo (scale.getFirstSecondFor (pan->second, x));
}

void TimelineView::mouseUp (const juce::MouseEvent&)
{
    stopPanning();
}

void TimelineView::stopPanning()
{
    if (const auto finished = std::exchange (pan, std::nullopt); finished.has_value() && finished->pressed != nullptr)
        finished->pressed->setMouseCursor (finished->previousCursor);
}

bool TimelineView::handleWheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCommandDown())
    {
        zoomAround (std::exp2 (wheel.deltaY * 2.0), e.position.x);
        return true;
    }

    const auto sideways = e.mods.isShiftDown() && wheel.deltaX == 0.0f ? wheel.deltaY : wheel.deltaX;

    if (std::abs (sideways) > 0.0f && (e.mods.isShiftDown() || std::abs (wheel.deltaX) > std::abs (wheel.deltaY)))
    {
        scrollTo (scale.firstVisibleSecond - sideways * getVisibleSeconds() * 0.5);
        return true;
    }

    // An ordinary turn of the wheel scrolls through the tracks.
    return false;
}
