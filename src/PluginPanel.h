#pragma once

#include "EditCommands.h"
#include "ParameterPanel.h"
#include "PlaybackSession.h"

/** The current track's plugin chain, with the selected plugin's parameters below. */
class PluginPanel final : public juce::Component,
                          private juce::ChangeListener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    PluginPanel (PlaybackSession&, EditCommands&);
    ~PluginPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Strip;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void handleAsyncUpdate() override;
    void timerCallback() override;

    void trackChanged();
    void refreshChain();
    void refreshScanStatus();
    void showAddMenu();
    void addPlugin (const juce::PluginDescription&);
    void select (tracktion::Plugin*);

    PlaybackSession& session;
    EditCommands& commands;
    PluginScanner& scanner;

    tracktion::AudioTrack::Ptr track;
    std::unique_ptr<tracktion::LambdaValueTreeAllEventListener> trackListener;

    juce::Label title, status, latency;
    juce::TextButton addButton { "Add plugin" }, scanButton { "Rescan" };
    juce::OwnedArray<Strip> strips;
    tracktion::Plugin* selected = nullptr;
    bool isShowingScanProgress = true;
    int loggedLatency = 0;
    ParameterPanel parameterPanel;
    juce::Rectangle<int> latencyArea, emptyArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginPanel)
};
