#pragma once

#include "DevicePanel.h"
#include "EditCommands.h"
#include "PlaybackSession.h"
#include "PluginPanel.h"
#include "TimelineView.h"
#include "TransportBar.h"

/** Lays out the window and turns menus and shortcuts into commands.

    Menu and transport bar across the top; then, side by side with draggable dividers,
    the browser, the timeline and the inspector.
*/
class MainComponent final : public juce::Component,
                            public juce::ApplicationCommandTarget,
                            private juce::MenuBarModel
{
public:
    explicit MainComponent (PlaybackSession&);
    ~MainComponent() override;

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
    void setPanelsShown (bool left, bool right);

    PlaybackSession& session;
    EditCommands commands;
    juce::ApplicationCommandManager commandManager;

    juce::MenuBarComponent menuBar;
    TransportBar transportBar;
    juce::Label browserPlaceholder;
    TimelineView timeline;
    PluginPanel pluginPanel;
    DevicePanel devicePanel;
    juce::TabbedComponent inspector { juce::TabbedButtonBar::TabsAtTop };

    bool isLeftShown = true, isRightShown = true;
    juce::StretchableLayoutManager columns;
    juce::StretchableLayoutResizerBar leftDivider { &columns, 1, true }, rightDivider { &columns, 3, true };

    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::TooltipWindow tooltipWindow { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
