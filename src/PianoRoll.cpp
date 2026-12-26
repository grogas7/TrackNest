#include "PianoRoll.h"

#include "DarkLookAndFeel.h"

#include <cmath>

namespace te = tracktion;

namespace
{

constexpr int kToolbarHeight = 36;
constexpr int kRulerHeight = 18;
constexpr int kKeysWidth = 52;
constexpr int kMiddleC = 60;

struct SnapChoice
{
    const char* name;
    double beats;
};

constexpr SnapChoice kSnapChoices[] = { { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 }, { "Off", 0.0 } };
constexpr int kDefaultSnap = 2;

} // namespace

//==============================================================================
/** Shows which row is which, and plays a note when clicked. */
class PianoRoll::Keys final : public juce::Component
{
public:
    Keys (NoteGrid& g, juce::Viewport& v) : grid (g), viewport (v)      { setTitle ("Keys"); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (palette::control);
        g.setFont (fonts::caption());
        const auto scroll = viewport.getViewPositionY();

        for (int pitch = NoteGrid::yToPitch (scroll + getHeight()); pitch <= NoteGrid::yToPitch (scroll); ++pitch)
        {
            const juce::Rectangle<int> row (0, NoteGrid::pitchToY (pitch) - scroll, getWidth(), NoteGrid::kRowHeight);
            const auto isBlack = NoteGrid::isBlackKey (pitch);

            g.setColour (pitch == playing ? palette::accent : (isBlack ? palette::background : palette::text.withAlpha (0.85f)));
            g.fillRect (isBlack ? row.withWidth (getWidth() * 3 / 5) : row.withTrimmedBottom (1));

            if (pitch % 12 == 0)
            {
                g.setColour (palette::onAccent);
                g.drawText (juce::MidiMessage::getMidiNoteName (pitch, true, true, 4), row.reduced (4, 0),
                            juce::Justification::centredRight);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override     { play (NoteGrid::yToPitch (e.y + viewport.getViewPositionY())); }
    void mouseDrag (const juce::MouseEvent& e) override     { play (NoteGrid::yToPitch (e.y + viewport.getViewPositionY())); }
    void mouseUp (const juce::MouseEvent&) override         { play (-1); }

private:
    void play (int pitch)
    {
        if (std::exchange (playing, pitch) == pitch)
            return;

        if (auto* track = grid.getClip() != nullptr ? grid.getClip()->getAudioTrack() : nullptr)
        {
            if (pitch >= 0)
                track->playGuideNote (pitch, te::MidiChannel (1), grid.getVelocity(), true, true);
            else
                track->turnOffGuideNotes();
        }

        repaint();
    }

    NoteGrid& grid;
    juce::Viewport& viewport;
    int playing = -1;
};

//==============================================================================
/** Bar numbers. Click to move the playhead. */
class PianoRoll::Ruler final : public juce::Component
{
public:
    Ruler (NoteGrid& g, juce::Viewport& v) : grid (g), viewport (v)     { setTitle ("Bars"); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (palette::panel);
        g.setColour (palette::outline);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);

        auto* clip = grid.getClip();

        if (clip == nullptr)
            return;

        g.setFont (fonts::caption());
        const auto scroll = viewport.getViewPositionX();
        auto& tempo = clip->edit.tempoSequence;
        const auto last = (int) std::floor (grid.xToBeat (scroll + getWidth()));
        const auto isRoomy = grid.getPixelsPerBeat() > 40.0;

        for (auto beat = (int) std::ceil (grid.xToBeat (scroll) - 0.001); beat <= last; ++beat)
        {
            const auto position = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat)) + te::TimeDuration::fromSeconds (0.0001));
            const auto beatInBar = (int) position.beats.inBeats();
            const auto x = juce::roundToInt (grid.beatToX (beat)) - scroll;

            if (beatInBar != 0 && ! isRoomy)
                continue;

            g.setColour (palette::outline);
            g.fillRect (x, beatInBar == 0 ? 0 : getHeight() / 2, 1, getHeight());
            g.setColour (beatInBar == 0 ? palette::text : palette::mutedText);
            g.drawText (juce::String (position.bars + 1) + (isRoomy ? "." + juce::String (beatInBar + 1) : juce::String()),
                        x + 4, 0, 40, getHeight(), juce::Justification::centredLeft, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override     { movePlayhead (e); }
    void mouseDrag (const juce::MouseEvent& e) override     { movePlayhead (e); }

private:
    void movePlayhead (const juce::MouseEvent& e)
    {
        if (auto* clip = grid.getClip())
        {
            const auto beat = juce::jmax (0.0, grid.xToBeat (e.x + viewport.getViewPositionX()));
            clip->edit.getTransport().setPosition (clip->edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)));
        }
    }

    NoteGrid& grid;
    juce::Viewport& viewport;
};

//==============================================================================
/** The line that follows playback, repainting only where it leaves and arrives. */
class PianoRoll::Playhead final : public juce::Component
{
public:
    Playhead (NoteGrid& g, juce::Viewport& v) : grid (g), viewport (v)  { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (palette::text);
        g.fillRect (x, 0, 1, getHeight());
    }

private:
    void update()
    {
        auto newX = -1;

        if (auto* clip = grid.getClip())
        {
            auto& transport = clip->edit.getTransport();
            auto time = transport.getPosition();

            if (auto* context = transport.isPlaying() ? clip->edit.getCurrentPlaybackContext() : nullptr)
                time = context->getAudibleTimelineTime();

            newX = juce::roundToInt (grid.beatToX (clip->edit.tempoSequence.toBeats (time).inBeats())) - viewport.getViewPositionX();
        }

        if (newX != x)
        {
            repaint (x, 0, 1, getHeight());
            x = newX;
            repaint (x, 0, 1, getHeight());
        }
    }

    NoteGrid& grid;
    juce::Viewport& viewport;
    int x = -1;
    juce::VBlankAttachment frameUpdater { this, [this] { update(); } };
};

//==============================================================================
PianoRoll::PianoRoll (EditCommands& c)
    : commands (c),
      grid (c),
      watcher (c.getEdit(), [this] { refresh(); })
{
    for (auto* label : { &title, &snapLabel, &velocityLabel, &hint })
    {
        label->setFont (fonts::body());
        label->setBorderSize ({});
        addAndMakeVisible (label);
    }

    snapLabel.setText ("Grid", juce::dontSendNotification);
    velocityLabel.setText ("Velocity", juce::dontSendNotification);

    for (auto* label : { &snapLabel, &velocityLabel, &hint })
        label->setColour (juce::Label::textColourId, palette::mutedText);

    for (int i = 0; i < juce::numElementsInArray (kSnapChoices); ++i)
        snapBox.addItem (kSnapChoices[i].name, i + 1);

    snapBox.setTitle ("Grid");
    snapBox.setWantsKeyboardFocus (false);
    snapBox.onChange = [this] { grid.setSnap (kSnapChoices[juce::jmax (0, snapBox.getSelectedItemIndex())].beats); };
    snapBox.setSelectedItemIndex (kDefaultSnap);
    addAndMakeVisible (snapBox);

    quantiseButton.setTooltip ("Move the selected notes, or all of them, to the nearest line of the grid");
    quantiseButton.setWantsKeyboardFocus (false);
    quantiseButton.setMouseClickGrabsKeyboardFocus (false);
    quantiseButton.onClick = [this] { grid.quantise(); };
    addAndMakeVisible (quantiseButton);

    velocity.setSliderStyle (juce::Slider::LinearHorizontal);
    velocity.setTextBoxStyle (juce::Slider::TextBoxRight, true, 36, 20);
    velocity.setRange (1, 127, 1);
    velocity.setTitle ("Velocity");
    velocity.setTooltip ("How hard the selected notes, or new ones, are played");
    velocity.setScrollWheelEnabled (false);
    velocity.setWantsKeyboardFocus (false);
    velocity.setMouseClickGrabsKeyboardFocus (false);

    // One undo step for a whole drag.
    velocity.setChangeNotificationOnlyOnRelease (true);
    velocity.onValueChange = [this] { grid.setVelocity ((int) velocity.getValue()); };
    addAndMakeVisible (velocity);

    grid.onSelectionChange = [this] { refreshControls(); };
    grid.onZoom = [this] (double factor, float x) { zoom (factor, x); };

    keys = std::make_unique<Keys> (grid, viewport);
    ruler = std::make_unique<Ruler> (grid, viewport);
    playhead = std::make_unique<Playhead> (grid, viewport);

    viewport.setViewedComponent (&grid, false);
    viewport.setScrollBarsShown (true, true);
    viewport.onScroll = [this]
    {
        keys->repaint();
        ruler->repaint();
    };

    addAndMakeVisible (*keys);
    addAndMakeVisible (*ruler);
    addAndMakeVisible (viewport);
    addAndMakeVisible (*playhead);

    commands.getSelection().addChangeListener (this);
    refresh();
}

PianoRoll::~PianoRoll()
{
    commands.getSelection().removeChangeListener (this);
}

//==============================================================================
void PianoRoll::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void PianoRoll::refresh()
{
    // Stays on the same clip when something else, or nothing, is selected.
    for (auto* selected : commands.getSelectedClips())
    {
        if (dynamic_cast<te::MidiClip*> (selected) != nullptr)
        {
            clipID = selected->itemID;
            break;
        }
    }

    // Looked up again each time: undoing can replace a clip with a new object.
    auto* clip = dynamic_cast<te::MidiClip*> (te::findClipForID (commands.getEdit(), clipID));

    if (clip != grid.getClip())
    {
        grid.setClip (clip);
        scrollToNotes();
    }
    else
    {
        grid.refresh();
    }

    refreshControls();
    ruler->repaint();
}

void PianoRoll::refreshControls()
{
    auto* clip = grid.getClip();
    const auto hasClip = clip != nullptr;

    title.setText (hasClip ? clip->getName() + (clip->getTrack() != nullptr ? " on " + clip->getTrack()->getName() : juce::String())
                           : "No MIDI clip selected", juce::dontSendNotification);
    hint.setText (hasClip ? "Click to draw, drag to move, right edge to resize, right-click to delete, Shift-drag to select"
                          : "Double-click an empty part of a track to make one, or record from a keyboard",
                  juce::dontSendNotification);

    velocity.setValue (grid.getVelocity(), juce::dontSendNotification);
    velocityLabel.setText (grid.getNumSelected() > 0 ? "Velocity" : "New notes", juce::dontSendNotification);

    for (auto* component : { (juce::Component*) &snapBox, (juce::Component*) &quantiseButton, (juce::Component*) &velocity,
                             (juce::Component*) &viewport, (juce::Component*) keys.get() })
        component->setEnabled (hasClip);
}

void PianoRoll::scrollToNotes()
{
    auto pitch = kMiddleC;

    if (auto* clip = grid.getClip(); clip != nullptr && clip->getSequence().getNumNotes() > 0)
        pitch = clip->getSequence().getNoteNumberRange().getStart() + clip->getSequence().getNoteNumberRange().getLength() / 2;

    viewport.setViewPosition (0, NoteGrid::pitchToY (pitch) - viewport.getHeight() / 2);
}

void PianoRoll::zoom (double factor, float x)
{
    const auto beat = grid.xToBeat (x);
    const auto xInView = x - (float) viewport.getViewPositionX();
    grid.setPixelsPerBeat (grid.getPixelsPerBeat() * factor);
    viewport.setViewPosition (juce::roundToInt (grid.beatToX (beat) - xInView), viewport.getViewPositionY());
    ruler->repaint();
}

//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
    g.setColour (palette::background);
    g.fillRect (viewport.getBounds());
}

void PianoRoll::resized()
{
    auto area = getLocalBounds();
    auto toolbar = area.removeFromTop (kToolbarHeight).reduced (metrics::gap, 6);

    title.setBounds (toolbar.removeFromLeft (190));
    snapLabel.setBounds (toolbar.removeFromLeft (34));
    snapBox.setBounds (toolbar.removeFromLeft (72));
    toolbar.removeFromLeft (metrics::gap);
    quantiseButton.setBounds (toolbar.removeFromLeft (84));
    toolbar.removeFromLeft (16);
    velocityLabel.setBounds (toolbar.removeFromLeft (70));
    velocity.setBounds (toolbar.removeFromLeft (180));
    toolbar.removeFromLeft (16);
    hint.setBounds (toolbar);

    const auto oldHeight = viewport.getHeight();
    ruler->setBounds (area.removeFromTop (kRulerHeight).withTrimmedLeft (kKeysWidth));
    keys->setBounds (area.removeFromLeft (kKeysWidth));
    viewport.setBounds (area);
    playhead->setBounds (area.withTrimmedBottom (viewport.getScrollBarThickness()).withTrimmedRight (viewport.getScrollBarThickness()));

    // The tab has no size until it is first shown.
    if (oldHeight == 0)
        scrollToNotes();
}
