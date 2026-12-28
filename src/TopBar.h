#pragma once

#include "Icons.h"
#include "ProjectCommands.h"
#include "UpdateNotice.h"

/** The menus, the name of the open project, buttons to show and hide the panels, and now and then
    a notice that there is a newer version of the app.
*/
class TopBar final : public juce::Component,
                     private juce::ChangeListener
{
public:
    TopBar (juce::ApplicationCommandManager&, juce::MenuBarModel&, PlaybackSession&, ProjectCommands&, UpdateChecker&);
    ~TopBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    /** Shows a star while there are unsaved changes, as the window's title does. */
    class ProjectTab;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    ProjectCommands& projects;
    UpdateChecker& updates;
    juce::MenuBarComponent menuBar;
    std::unique_ptr<ProjectTab> projectTab;
    UpdateNotice updateNotice;

    IconButton actionsButton { "Actions panel", icons::leftPanel(), IconButton::Style::flat },
               mixerButton { "Mixer", icons::mixer(), IconButton::Style::flat },
               pianoRollButton { "Piano roll", icons::pianoRoll(), IconButton::Style::flat },
               keyboardButton { "On-screen keyboard", icons::keyboard(), IconButton::Style::flat },
               browserButton { "Browser panel", icons::rightPanel(), IconButton::Style::flat },
               settingsButton { "Settings", icons::settings(), IconButton::Style::flat };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TopBar)
};
