#pragma once

#include "DevicePanel.h"
#include "EditCommands.h"
#include "KeyboardPanel.h"
#include "MixerPanel.h"
#include "PianoRoll.h"
#include "PlaybackSession.h"
#include "PluginPanel.h"
#include "ProjectCommands.h"
#include "TimelineView.h"
#include "TransportBar.h"

#include <array>

/** Lays out the window and turns menus and shortcuts into commands. Everything in it belongs
    to one project, so opening another replaces it.

    Menu and transport bar across the top; then, side by side with draggable dividers,
    the browser, the timeline and the inspector. The mixer, piano roll and on-screen
    keyboard are in tabs below the first two.
*/
class MainComponent final : public juce::Component,
                            public juce::ApplicationCommandTarget,
                            private juce::MenuBarModel
{
public:
    /** What is shown and how large, to look the same with another project. */
    struct View
    {
        struct Panels
        {
            bool left = true, right = true, bottom = true;
        };

        Panels panels;
        std::array<double, 3> sizes { 170, 320, 420 };      // Browser, inspector, bottom panel.
        int inspectorTab = 0, bottomTab = 0;
    };

    MainComponent (PlaybackSession&, ProjectCommands&, Preferences&, const View&);
    ~MainComponent() override;

    View getView() const;

    /** Add this to the window as a key listener to make the shortcuts work. */
    juce::KeyListener* getShortcuts()           { return commandManager.getKeyMappings(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ApplicationCommandTarget* getNextCommandTarget() override                       { return nullptr; }
    void getAllCommands (juce::Array<juce::CommandID>&) override;
    void getCommandInfo (juce::CommandID, juce::ApplicationCommandInfo&) override;
    bool perform (const InvocationInfo&) override;

    juce::StringArray getMenuBarNames() override                                    { return { "File", "Edit", "Track", "View" }; }
    juce::PopupMenu getMenuForIndex (int index, const juce::String&) override;
    void menuItemSelected (int, int) override                                       {}

    void chooseFilesToImport();
    void insertTestTone();
    void importFiles (const juce::Array<juce::File>&);
    static void showError (const juce::String&);
    void showPreferences();
    juce::PopupMenu createRecentProjectsMenu();

    using ShownPanels = View::Panels;
    void setPanelsShown (ShownPanels);
    void storePanelSizes();
    void showPlugins();

    // In the order they are added.
    enum BottomTab { mixerTab, pianoRollTab, keyboardTab };

    void showBottomTab (BottomTab);
    void toggleBottomTab (BottomTab);
    bool isBottomTabShown (BottomTab) const;
    void toggleRecording();

    PlaybackSession& session;
    ProjectCommands& projects;
    Preferences& preferences;
    EditCommands& commands;
    juce::ApplicationCommandManager commandManager;

    juce::MenuBarComponent menuBar;
    TransportBar transportBar;
    juce::Label browserPlaceholder;
    TimelineView timeline;
    PluginPanel pluginPanel;
    DevicePanel devicePanel;
    MixerPanel mixer;
    PianoRoll pianoRoll;
    KeyboardPanel keyboard;
    juce::TabbedComponent inspector { juce::TabbedButtonBar::TabsAtTop },
                          bottomPanel { juce::TabbedButtonBar::TabsAtTop };

    ShownPanels shown { false, false, false };
    std::array<double, 3> panelSizes;
    juce::StretchableLayoutManager columns;
    juce::StretchableLayoutResizerBar leftDivider { &columns, 1, true }, rightDivider { &columns, 3, true };
    juce::StretchableLayoutManager rows;
    juce::StretchableLayoutResizerBar bottomDivider { &rows, 1, false };

    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::TooltipWindow tooltipWindow { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
