#include "PianoRoll.h"

#include "TrackColours.h"
#include "Widgets.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>

namespace te = tracktion;

namespace
{

constexpr int kToolbarHeight = 38;
constexpr int kRulerHeight = 20;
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
        g.fillAll (palette::canvas());
        g.setFont (juce::FontOptions (12.0f));
        const auto scroll = viewport.getViewPositionY();
        const auto white = findColour (juce::MidiKeyboardComponent::whiteNoteColourId);
        const auto black = findColour (juce::MidiKeyboardComponent::blackNoteColourId);

        for (int pitch = NoteGrid::yToPitch (scroll + getHeight()); pitch <= NoteGrid::yToPitch (scroll); ++pitch)
        {
            const auto row = juce::Rectangle<int> (0, NoteGrid::pitchToY (pitch) - scroll, getWidth() - 1, NoteGrid::kRowHeight).toFloat();
            const auto isBlack = NoteGrid::isBlackKey (pitch);

            if (isBlack)
            {
                // The white keys on either side meet behind it.
                g.setColour (white.darker (0.08f));
                g.fillRect (row);
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.fillRect (row.withHeight (1.0f).withY (row.getCentreY()));
                g.setColour (pitch == playing ? palette::accent() : black);
                g.fillRoundedRectangle (row.withWidth (row.getWidth() * 0.62f).withLeft (-4.0f).reduced (0.0f, 0.5f), 2.5f);
                continue;
            }

            g.setColour (pitch == playing ? palette::accent() : white);
            g.fillRect (row);

            // Between E and F, and between B and C, there is no black key to tell them apart.
            if (pitch % 12 == 0 || pitch % 12 == 5)
            {
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.fillRect (row.withTop (row.getBottom() - 1.0f));
            }

            if (pitch % 12 == 0)
            {
                g.setColour (findColour (juce::MidiKeyboardComponent::textLabelColourId));
                g.drawText (juce::MidiMessage::getMidiNoteName (pitch, true, true, 4), row.withTrimmedRight (4.0f),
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
        g.fillAll (palette::header());
        g.setColour (palette::border());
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

            g.setColour (beatInBar == 0 ? palette::mutedText() : palette::border());
            g.fillRect (x, beatInBar == 0 ? 0 : getHeight() / 2, 1, getHeight());
            g.setColour (beatInBar == 0 ? palette::text() : palette::mutedText());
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
        g.setColour (palette::playhead());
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
        widgets::style (*label, fonts::body(), Token::secondaryText);
        addAndMakeVisible (label);
    }

    snapLabel.setText ("Grid", juce::dontSendNotification);
    velocityLabel.setText ("Velocity", juce::dontSendNotification);

    widgets::style (title, fonts::body().withStyle ("Semibold"), Token::text);
    widgets::style (hint, fonts::caption(), Token::mutedText);

    for (int i = 0; i < juce::numElementsInArray (kSnapChoices); ++i)
        snapBox.addItem (kSnapChoices[i].name, i + 1);

    snapBox.setTitle ("Grid");
    snapBox.setWantsKeyboardFocus (false);
    snapBox.onChange = [this] { grid.setSnap (kSnapChoices[juce::jmax (0, snapBox.getSelectedItemIndex())].beats); };
    snapBox.setSelectedItemIndex (kDefaultSnap);
    addAndMakeVisible (snapBox);

    quantiseButton.setTooltip ("Move the selected notes, or all of them, to the nearest line of the grid");
    widgets::keepFocusAway (quantiseButton);
    quantiseButton.onClick = [this] { grid.quantise(); };
    addAndMakeVisible (quantiseButton);

    velocity.setSliderStyle (juce::Slider::LinearHorizontal);
    velocity.setTextBoxStyle (juce::Slider::TextBoxRight, true, 36, 20);
    velocity.setRange (1, 127, 1);
    velocity.setTitle ("Velocity");
    velocity.setTooltip ("How hard the selected notes, or new ones, are played");
    velocity.setScrollWheelEnabled (false);
    widgets::keepFocusAway (velocity);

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
    repaint();
}

void PianoRoll::refreshControls()
{
    auto* clip = grid.getClip();
    const auto hasClip = clip != nullptr;

    title.setText (hasClip ? clip->getName() + (clip->getTrack() != nullptr ? " on " + clip->getTrack()->getName() : juce::String())
                           : "No MIDI clip selected", juce::dontSendNotification);
    hint.setText (hasClip ? "Click to draw, drag to move, right edge to resize, right-click to delete, Shift-drag to select, then copy, paste or duplicate"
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
    g.fillAll (palette::panel());
    g.setColour (palette::canvas());
    g.fillRect (viewport.getBounds());

    // The colour of the clip's track, beside its name.
    if (auto* clip = grid.getClip())
    {
        g.setColour (trackColours::getForClip (*clip));
        g.fillRoundedRectangle (title.getBounds().withX (metrics::gap).withWidth (4).toFloat().reduced (0.0f, 3.0f), 2.0f);
    }
}

void PianoRoll::resized()
{
    auto area = getLocalBounds();
    auto toolbar = area.removeFromTop (kToolbarHeight).reduced (metrics::gap, 6);

    title.setBounds (toolbar.removeFromLeft (190).withTrimmedLeft (10));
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
