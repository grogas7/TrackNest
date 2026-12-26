#pragma once

#include "EditCommands.h"
#include "Icons.h"
#include "PlaybackSession.h"

/** What is open, and the most useful commands with their shortcuts, one click away. */
class ActionsPanel final : public juce::Component,
                           private juce::Timer
{
public:
    ActionsPanel (juce::ApplicationCommandManager&, PlaybackSession&);
    ~ActionsPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Action;
    class Info;

    struct Group
    {
        juce::String title;
        juce::OwnedArray<Action> actions;
        int y = 0;
    };

    /** Holds the buttons, and draws the titles between them. */
    struct Content final : public juce::Component
    {
        explicit Content (ActionsPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        ActionsPanel& panel;
    };

    void timerCallback() override;
    void layOutGroups();

    juce::ApplicationCommandManager& commandManager;
    PlaybackSession& session;

    std::unique_ptr<Info> info;
    IconButton hideButton { "Hide the actions panel", icons::cross(), IconButton::Style::flat };
    juce::OwnedArray<Group> groups;
    Content content { *this };
    juce::Viewport viewport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ActionsPanel)
};
