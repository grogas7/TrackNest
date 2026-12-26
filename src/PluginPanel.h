#pragma once

#include "ParameterPanel.h"
#include "PlaybackSession.h"

/** The track's plugin chain on the left, and the selected plugin's parameters. */
class PluginPanel final : public juce::Component,
                          private juce::ChangeListener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    explicit PluginPanel (PlaybackSession&);
    ~PluginPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Strip;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void handleAsyncUpdate() override;
    void timerCallback() override;

    void refreshChain();
    void refreshScanStatus();
    void showAddMenu();
    void addPlugin (const juce::PluginDescription&);
    void select (tracktion::ExternalPlugin*);

    PlaybackSession& session;
    PluginScanner& scanner;
    tracktion::LambdaValueTreeAllEventListener trackListener;

    juce::Label title, status, latency;
    juce::TextButton addButton { "Add plugin" }, scanButton { "Rescan" };
    juce::OwnedArray<Strip> strips;
    tracktion::ExternalPlugin* selected = nullptr;
    bool isShowingScanProgress = true;
    int loggedLatency = 0;
    ParameterPanel parameterPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginPanel)
};
