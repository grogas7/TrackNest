#pragma once

#include "ChannelStrip.h"
#include "EditWatcher.h"

/** A strip for every track, side by side, with the master at the right. */
class MixerPanel final : public juce::Component,
                         private juce::ChangeListener
{
public:
    explicit MixerPanel (EditCommands&);
    ~MixerPanel() override;

    /** Called when the user asks for a track's plugins. */
    std::function<void()> onShowPlugins;

    /** Makes the strips match the Edit. Happens by itself soon after a change. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void layOutStrips();
    void selectMaster();

    EditCommands& commands;

    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<ChannelStrip> strips;
    juce::TextButton addTrackButton { "+ Track" }, addReturnButton { "+ Return" };

    juce::Label masterName;
    juce::TextButton masterPlugins;
    FaderSection master;

    EditWatcher watcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPanel)
};
