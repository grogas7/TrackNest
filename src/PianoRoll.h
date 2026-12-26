#pragma once

#include "EditWatcher.h"
#include "NoteGrid.h"

/** Edits the notes of the MIDI clip selected last, with a keyboard at the left and a ruler
    along the top.
*/
class PianoRoll final : public juce::Component,
                        private juce::ChangeListener
{
public:
    explicit PianoRoll (EditCommands&);
    ~PianoRoll() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Keys;
    class Ruler;
    class Playhead;

    struct NoteViewport final : public juce::Viewport
    {
        std::function<void()> onScroll;
        void visibleAreaChanged (const juce::Rectangle<int>&) override      { if (onScroll != nullptr) onScroll(); }

        // Would scroll with keys such as Home, which belong to the transport.
        bool keyPressed (const juce::KeyPress&) override                    { return false; }
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refresh();
    void refreshControls();
    void zoom (double factor, float x);
    void scrollToNotes();

    EditCommands& commands;
    tracktion::EditItemID clipID;

    juce::Label title, snapLabel, velocityLabel, hint;
    juce::ComboBox snapBox;
    juce::TextButton quantiseButton { "Quantise" };
    juce::Slider velocity;

    NoteGrid grid;
    NoteViewport viewport;
    std::unique_ptr<Keys> keys;
    std::unique_ptr<Ruler> ruler;
    std::unique_ptr<Playhead> playhead;

    EditWatcher watcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
