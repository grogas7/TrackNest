#include "TimelineView.h"

#include "DarkLookAndFeel.h"
#include "TrackRows.h"

#include <algorithm>
#include <cmath>

namespace te = tracktion;

namespace
{

constexpr int kRulerHeight = 38;
constexpr int kScrollBarHeight = 12;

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

    void update()
    {
        auto& transport = edit.getTransport();
        auto time = transport.getPosition();

        // While playing, the time of what can be heard is smoother than the transport's.
        if (transport.isPlaying())
            if (auto* context = edit.getCurrentPlaybackContext())
                time = context->getAudibleTimelineTime();

        const auto newX = juce::roundToInt (scale.timeToX (time));

        if (newX == x)
            return;

        const auto wasInView = x >= 0 && x < getWidth();
        repaintLine();
        x = newX;
        repaintLine();

        // Follow it off the edge, but not if the user has scrolled elsewhere.
        if (transport.isPlaying() && wasInView && x >= getWidth())
            onLeftView (time);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (palette::text);
        g.fillRect (x, 0, 1, getHeight());

        juce::Path marker;
        marker.addTriangle ((float) x - 5.0f, (float) kRulerHeight - 9.0f, (float) x + 6.0f, (float) kRulerHeight - 9.0f,
                            (float) x + 0.5f, (float) kRulerHeight - 1.0f);
        g.fillPath (marker);
    }

private:
    void repaintLine()      { repaint (x - 6, 0, 13, getHeight()); }

    te::Edit& edit;
    const TimelineScale& scale;
    std::function<void (te::TimePosition)> onLeftView;
    int x = 0;

    juce::VBlankAttachment frameUpdater { this, [this] { update(); } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Playhead)
};

//==============================================================================
TimelineView::TimelineView (EditCommands& c)
    : commands (c),
      ruler (c.getEdit().getTransport(), scale),
      trackArea (c, scale),
      watcher (c.getEdit(), [this] { refresh(); })
{
    tracksLabel.setText ("Tracks", juce::dontSendNotification);
    tracksLabel.setFont (fonts::body());
    tracksLabel.setColour (juce::Label::textColourId, palette::mutedText);
    addAndMakeVisible (tracksLabel);

    addTrackButton.onClick = [this] { commands.addTrack(); };
    addAndMakeVisible (addTrackButton);

    addAndMakeVisible (ruler);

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
    g.fillAll (palette::panel);
}

void TimelineView::resized()
{
    auto area = getLocalBounds();

    auto top = area.removeFromTop (kRulerHeight);
    auto corner = top.removeFromLeft (metrics::trackHeaderWidth).reduced (metrics::gap, 6);
    addTrackButton.setBounds (corner.removeFromRight (26));
    tracksLabel.setBounds (corner);
    ruler.setBounds (top);

    auto bottom = area.removeFromBottom (kScrollBarHeight);
    scrollBar.setBounds (bottom.withTrimmedLeft (metrics::trackHeaderWidth));

    viewport.setBounds (area);
    playhead->setBounds (area.withTrimmedLeft (metrics::trackHeaderWidth).withTop (0));

    layOutTracks();
    updateScrollBar();
}

void TimelineView::layOutTracks()
{
    const TrackRows rows (commands.getTracks());
    const auto tracksHeight = rows.getTotalHeight();

    // At least as tall as the view, so files can be dropped below the last track.
    const auto height = juce::jmax (viewport.getHeight(), tracksHeight + metrics::trackHeight / 2);
    const auto width = viewport.getWidth() - (height > viewport.getHeight() ? viewport.getScrollBarThickness() : 0);

    content.setSize (juce::jmax (0, width), height);
    trackArea.setBounds (content.getLocalBounds().withTrimmedLeft (metrics::trackHeaderWidth));

    for (int i = 0; i < headers.size(); ++i)
        headers[i]->setBounds (0, rows.getTop (i), metrics::trackHeaderWidth, metrics::trackHeight);

    int laneIndex = 0;

    for (int i = 0; i < headers.size(); ++i)
        for (int y = rows.getTop (i) + metrics::trackHeight; y < rows.getTop (i + 1) && laneIndex < laneHeaders.size();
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

        for (auto* track : tracks)
            content.addAndMakeVisible (headers.add (new TrackHeader (commands, *track, [this]
            {
                if (onShowPlugins != nullptr)
                    onShowPlugins();
            })));
    }

    juce::Array<std::pair<te::AudioTrack*, te::AutomatableParameter*>> lanes;

    for (auto* track : tracks)
        for (auto* parameter : automation::getShownLanes (*track))
            lanes.add ({ track, parameter });

    if (! std::equal (lanes.begin(), lanes.end(), laneHeaders.begin(), laneHeaders.end(),
                      [] (const auto& lane, auto* header) { return &header->getParameter() == lane.second; }))
    {
        laneHeaders.clear();

        for (const auto& [track, parameter] : lanes)
            content.addAndMakeVisible (laneHeaders.add (new AutomationLaneHeader (commands, *track, *parameter)));
    }

    layOutTracks();

    for (auto* header : headers)
        header->refresh();

    for (auto* header : laneHeaders)
        header->refresh();

    trackArea.refresh();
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

    trackArea.repaint();
}

//==============================================================================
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
    trackArea.layOutClips();
    playhead->update();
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
    const auto fixedSecond = scale.firstVisibleSecond + x / scale.pixelsPerSecond;

    scale.pixelsPerSecond = juce::jlimit (TimelineScale::kMinPixelsPerSecond, TimelineScale::kMaxPixelsPerSecond,
                                          scale.pixelsPerSecond * factor);
    scrollTo (fixedSecond - x / scale.pixelsPerSecond);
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
