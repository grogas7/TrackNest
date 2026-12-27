#pragma once

#include "ActionsPanel.h"
#include "DevicePanel.h"
#include "EditCommands.h"
#include "KeyboardPanel.h"
#include "MixerPanel.h"
#include "PianoRoll.h"
#include "PlaybackSession.h"
#include "PluginBrowser.h"
#include "PluginPanel.h"
#include "ProjectCommands.h"
#include "SettingsPages.h"
#include "ThemeManager.h"
#include "TimelineView.h"
#include "TopBar.h"
#include "TransportBar.h"

#include <array>

/** Lays out the window and turns menus and shortcuts into commands. Everything in it belongs
    to one project, so opening another replaces it.

    Menus across the top and the transport along the bottom. Between them, side by side with
    draggable dividers: the actions, the timeline, and the browser with its tabs for plugins and
    the audio device. The mixer, piano roll and on-screen keyboard are in tabs below the first two.
*/
class MainComponent final : public juce::Component,
                            public juce::ApplicationCommandTarget,
                            private juce::MenuBarModel,
                            private juce::Timer
{
public:
    /** What is shown and how large, to look the same with another project. */
    struct View
    {
        struct Panels
        {
            bool actions = true, browser = true, bottom = false;
        };

        Panels panels;
        std::array<double, 3> sizes { 214, 350, 400 };      // Actions, browser, bottom panel.
        int browserTab = 0, bottomTab = 0;
    };

    MainComponent (PlaybackSession&, ProjectCommands&, Preferences&, ThemeManager&, const View&);
    ~MainComponent() override;

    View getView() const;

    /** Add this to the window as a key listener to make the shortcuts work. */
    juce::KeyListener* getShortcuts()           { return commandManager.getKeyMappings(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    ApplicationCommandTarget* getNextCommandTarget() override                       { return nullptr; }
    void getAllCommands (juce::Array<juce::CommandID>&) override;
    void getCommandInfo (juce::CommandID, juce::ApplicationCommandInfo&) override;
    bool perform (const InvocationInfo&) override;

    juce::StringArray getMenuBarNames() override                                    { return { "File", "Edit", "Track", "View", "Help" }; }
    juce::PopupMenu getMenuForIndex (int index, const juce::String&) override;
    void menuItemSelected (int, int) override                                       {}

    void chooseFilesToImport();
    void insertTestTone();
    void importFiles (const juce::Array<juce::File>&);
    static void showError (const juce::String&);
    void showSettings();
    std::vector<Shortcut> getShortcutList();
    juce::PopupMenu createRecentProjectsMenu();

    //==============================================================================
    enum Panel { actionsPanel, browserPanel, bottomPanelIndex, numPanels };

    using ShownPanels = View::Panels;
    void setPanelsShown (ShownPanels, bool shouldAnimate);
    void timerCallback() override;
    void updatePanels();
    void storePanelSizes();
    bool isPanelShown (Panel) const;

    // In the order they are added.
    enum BrowserTab { pluginBrowserTab, pluginsTab, deviceTab };
    enum BottomTab { mixerTab, pianoRollTab, keyboardTab };

    void showBrowserTab (BrowserTab);
    void showBottomTab (BottomTab);
    void toggleBottomTab (BottomTab);
    bool isBottomTabShown (BottomTab) const;
    void toggleRecording();

    PlaybackSession& session;
    ProjectCommands& projects;
    Preferences& preferences;
    ThemeManager& themes;
    EditCommands& commands;
    juce::ApplicationCommandManager commandManager;

    // Made once the commands are known, which they take their names and shortcuts from.
    std::unique_ptr<TopBar> topBar;
    std::unique_ptr<ActionsPanel> actions;

    TransportBar transportBar;
    TimelineView timeline;
    PluginBrowser pluginBrowser;
    PluginPanel pluginPanel;
    DevicePanel devicePanel;
    MixerPanel mixer;
    PianoRoll pianoRoll;
    KeyboardPanel keyboard;

    /** Tells the commands when another tab is chosen, as they show which one it is. */
    struct Tabs final : public juce::TabbedComponent
    {
        using TabbedComponent::TabbedComponent;
        void currentTabChanged (int, const juce::String&) override      { if (onChange != nullptr) onChange(); }
        std::function<void()> onChange;
    };

    Tabs browser { juce::TabbedButtonBar::TabsAtTop }, bottomPanel { juce::TabbedButtonBar::TabsAtTop };

    ShownPanels shown { false, false, false };
    std::array<double, numPanels> panelSizes, openness {};     // How far open each is, from 0 to 1.
    bool isBrowserOnLeft = false;
    juce::uint32 lastFrameTime = 0;
    juce::StretchableLayoutManager columns;
    juce::StretchableLayoutResizerBar leftDivider { &columns, 1, true }, rightDivider { &columns, 3, true };
    juce::StretchableLayoutManager rows;
    juce::StretchableLayoutResizerBar bottomDivider { &rows, 1, false };

    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Component::SafePointer<juce::DialogWindow> settingsWindow;
    juce::TooltipWindow tooltipWindow { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
