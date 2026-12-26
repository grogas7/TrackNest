#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>

/** Calls back once after the structure of the Edit has changed: tracks, clips, notes,
    plugins or routing. Several parts can change at once, so it waits for the last.

    Parameter values and automation points are left out. During playback, automation
    changes them all the time; whatever shows one listens to the parameter itself.
*/
class EditWatcher final : private juce::ValueTree::Listener,
                          private juce::AsyncUpdater
{
public:
    EditWatcher (tracktion::Edit&, std::function<void()> onChange);
    ~EditWatcher() override;

private:
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& child) override            { treeChanged (child); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& child, int) override     { treeChanged (child); }
    void valueTreeChildOrderChanged (juce::ValueTree& parent, int, int) override            { treeChanged (parent); }
    void treeChanged (const juce::ValueTree&);
    void handleAsyncUpdate() override                                                       { callback(); }

    juce::ValueTree editState;
    std::function<void()> callback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditWatcher)
};
