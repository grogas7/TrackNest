#include "MainComponent.h"

#include "DarkLookAndFeel.h"

namespace
{

constexpr int kMenuHeight = 24;
constexpr int kTransportHeight = 52;

enum CommandIDs
{
    importAudio = 1,
    insertTone,
    undoEdit,
    redoEdit,
    cutClips,
    copyClips,
    pasteClips,
    duplicateClips,
    splitClips,
    deleteClips,
    addTrack,
    removeTrack,
    togglePlay,
    returnToStart,
    zoomIn,
    zoomOut,
    toggleBrowser,
    toggleInspector
};

} // namespace

MainComponent::MainComponent (PlaybackSession& s)
    : session (s),
      commands (s.getEdit()),
      transportBar (commands, [this] { session.togglePlayback(); }),
      timeline (commands),
      pluginPanel (s, commands),
      devicePanel (s.getAudioDevice())
{
    commandManager.registerAllCommandsForTarget (this);

    // Without this, a menu opened while a text box has the focus would find no target.
    commandManager.setFirstCommandTarget (this);

    setApplicationCommandManagerToWatch (&commandManager);
    menuBar.setModel (this);
    addAndMakeVisible (menuBar);

    transportBar.onToggleLeftPanel = [this] { setPanelsShown (! isLeftShown, isRightShown); };
    transportBar.onToggleRightPanel = [this] { setPanelsShown (isLeftShown, ! isRightShown); };
    addAndMakeVisible (transportBar);

    browserPlaceholder.setText ("Browser\n\nComing in a later milestone.", juce::dontSendNotification);
    browserPlaceholder.setFont (fonts::body());
    browserPlaceholder.setColour (juce::Label::textColourId, palette::mutedText);
    browserPlaceholder.setColour (juce::Label::backgroundColourId, palette::panel);
    browserPlaceholder.setJustificationType (juce::Justification::topLeft);
    browserPlaceholder.setBorderSize (juce::BorderSize<int> (metrics::padding));
    addAndMakeVisible (browserPlaceholder);

    timeline.onShowPlugins = [this]
    {
        setPanelsShown (isLeftShown, true);
        inspector.setCurrentTabIndex (0);
    };
    timeline.onImportError = [] (const auto& message) { showError (message); };
    addAndMakeVisible (timeline);

    inspector.setOutline (0);
    inspector.addTab ("Plugins", palette::panel, &pluginPanel, false);
    inspector.addTab ("Audio device", palette::panel, &devicePanel, false);
    addAndMakeVisible (inspector);

    addAndMakeVisible (leftDivider);
    addAndMakeVisible (rightDivider);
    setPanelsShown (true, true);

    // Opaque and filled below, so nothing behind the window can ever show through.
    setOpaque (true);
    setSize (1440, 800);
}

MainComponent::~MainComponent()
{
    menuBar.setModel (nullptr);
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    menuBar.setBounds (area.removeFromTop (kMenuHeight));
    transportBar.setBounds (area.removeFromTop (kTransportHeight));

    // The timeline takes whatever the panels and dividers do not ask for. Without this
    // the manager would shrink the panels to make room for it.
    double smallest = 0, largest = 0, preferred = 0, others = 0;

    for (const auto index : { 0, 1, 3, 4 })
        if (columns.getItemLayout (index, smallest, largest, preferred))
            others += preferred;

    columns.setItemLayout (2, 420, -1.0, juce::jmax (420.0, area.getWidth() - others));

    juce::Component* parts[] = { &browserPlaceholder, &leftDivider, &timeline, &rightDivider, &inspector };
    columns.layOutComponents (parts, juce::numElementsInArray (parts),
                              area.getX(), area.getY(), area.getWidth(), area.getHeight(), false, true);
}

void MainComponent::setPanelsShown (bool left, bool right)
{
    const auto leftWidth = isLeftShown ? columns.getItemCurrentAbsoluteSize (0) : 0;
    const auto rightWidth = isRightShown ? columns.getItemCurrentAbsoluteSize (4) : 0;

    isLeftShown = left;
    isRightShown = right;

    const auto setColumn = [this] (int index, bool shown, double smallest, double largest, double preferred)
    {
        columns.setItemLayout (index, shown ? smallest : 0, shown ? largest : 0, shown ? preferred : 0);
    };

    setColumn (0, left, 120, 400, leftWidth > 0 ? leftWidth : 170);
    setColumn (1, left, metrics::splitterWidth, metrics::splitterWidth, metrics::splitterWidth);
    setColumn (2, true, 420, -1.0, -1.0);
    setColumn (3, right, metrics::splitterWidth, metrics::splitterWidth, metrics::splitterWidth);
    setColumn (4, right, 260, 600, rightWidth > 0 ? rightWidth : 320);

    browserPlaceholder.setVisible (left);
    leftDivider.setVisible (left);
    inspector.setVisible (right);
    rightDivider.setVisible (right);

    transportBar.setPanelsShown (left, right);
    resized();
}

//==============================================================================
void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    ids.addArray ({ importAudio, insertTone, undoEdit, redoEdit, cutClips, copyClips, pasteClips,
                    duplicateClips, splitClips, deleteClips, addTrack, removeTrack, togglePlay,
                    returnToStart, zoomIn, zoomOut, toggleBrowser, toggleInspector });
}

void MainComponent::getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info)
{
    using juce::KeyPress;
    using juce::ModifierKeys;

    const auto ctrl = ModifierKeys::commandModifier;
    const auto ctrlShift = ModifierKeys::commandModifier | ModifierKeys::shiftModifier;
    const auto hasSelection = ! commands.getSelectedClips().isEmpty();

    const auto describe = [&info] (const char* name, const char* category, bool isActive)
    {
        info.setInfo (name, name, category, 0);
        info.setActive (isActive);
    };

    switch (id)
    {
        case importAudio:       describe ("Import audio...", "File", true);                     info.addDefaultKeypress ('i', ctrl); break;
        case insertTone:        describe ("Insert test tone", "File", true);                    break;

        case undoEdit:          describe ("Undo", "Edit", commands.canUndo());                  info.addDefaultKeypress ('z', ctrl); break;
        case redoEdit:          describe ("Redo", "Edit", commands.canRedo());                  info.addDefaultKeypress ('z', ctrlShift);
                                                                                                info.addDefaultKeypress ('y', ctrl); break;
        case cutClips:          describe ("Cut", "Edit", hasSelection);                         info.addDefaultKeypress ('x', ctrl); break;
        case copyClips:         describe ("Copy", "Edit", hasSelection);                        info.addDefaultKeypress ('c', ctrl); break;
        case pasteClips:        describe ("Paste at playhead", "Edit", commands.canPaste());    info.addDefaultKeypress ('v', ctrl); break;
        case duplicateClips:    describe ("Duplicate", "Edit", hasSelection);                   info.addDefaultKeypress ('d', ctrl); break;
        case splitClips:        describe ("Split at playhead", "Edit", true);                   info.addDefaultKeypress ('s', 0); break;
        case deleteClips:       describe ("Delete", "Edit", hasSelection);                      info.addDefaultKeypress (KeyPress::deleteKey, 0);
                                                                                                info.addDefaultKeypress (KeyPress::backspaceKey, 0); break;

        case addTrack:          describe ("Add track", "Track", true);                          info.addDefaultKeypress ('t', ctrl); break;
        case removeTrack:       describe ("Remove current track", "Track", commands.getCurrentTrack() != nullptr); break;

        case togglePlay:        describe ("Play or stop", "Transport", true);                   info.addDefaultKeypress (KeyPress::spaceKey, 0); break;
        case returnToStart:     describe ("Return to start", "Transport", true);                info.addDefaultKeypress (KeyPress::homeKey, 0); break;

        case zoomIn:            describe ("Zoom in", "View", true);                             info.addDefaultKeypress ('=', ctrl);
                                                                                                info.addDefaultKeypress ('+', ctrl); break;
        case zoomOut:           describe ("Zoom out", "View", true);                            info.addDefaultKeypress ('-', ctrl); break;
        case toggleBrowser:     describe ("Browser panel", "View", true);                       info.setTicked (isLeftShown); break;
        case toggleInspector:   describe ("Inspector panel", "View", true);                     info.setTicked (isRightShown); break;
        default:                break;
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    switch (info.commandID)
    {
        case importAudio:       chooseFilesToImport(); break;
        case insertTone:        insertTestTone(); break;
        case undoEdit:          commands.undo(); break;
        case redoEdit:          commands.redo(); break;
        case cutClips:          commands.cutSelectedClips(); break;
        case copyClips:         commands.copySelectedClips(); break;
        case pasteClips:        commands.paste(); break;
        case duplicateClips:    commands.duplicateSelectedClips(); break;
        case splitClips:        commands.splitAtPlayhead(); break;
        case deleteClips:       commands.deleteSelectedClips(); break;
        case addTrack:          commands.addTrack(); break;
        case togglePlay:        session.togglePlayback(); break;
        case returnToStart:     session.getEdit().getTransport().setPosition ({}); break;
        case zoomIn:            timeline.zoom (1.5); break;
        case zoomOut:           timeline.zoom (1.0 / 1.5); break;
        case toggleBrowser:     setPanelsShown (! isLeftShown, isRightShown); break;
        case toggleInspector:   setPanelsShown (isLeftShown, ! isRightShown); break;

        case removeTrack:
            if (auto* track = commands.getCurrentTrack())
                commands.removeTrack (*track);

            break;

        default:                return false;
    }

    return true;
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu menu;

    // An ID of 0 is a separator.
    const auto addItems = [this, &menu] (std::initializer_list<int> ids)
    {
        for (const auto id : ids)
        {
            if (id == 0)
                menu.addSeparator();
            else
                menu.addCommandItem (&commandManager, id);
        }
    };

    // The items look up what is possible now, such as whether there is anything to undo.
    commandManager.commandStatusChanged();

    switch (index)
    {
        case 0:     addItems ({ importAudio, insertTone }); break;
        case 1:     addItems ({ undoEdit, redoEdit, 0, cutClips, copyClips, pasteClips, duplicateClips, 0, splitClips, deleteClips }); break;
        case 2:     addItems ({ addTrack, removeTrack }); break;
        case 3:     addItems ({ zoomIn, zoomOut, 0, toggleBrowser, toggleInspector }); break;
        default:    break;
    }

    return menu;
}

//==============================================================================
void MainComponent::chooseFilesToImport()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Import audio", juce::File(), commands.getImportPattern());

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  if (const auto files = chooser.getResults(); ! files.isEmpty())
                                      importFiles (files);
                              });
}

void MainComponent::insertTestTone()
{
    juce::File tone;

    if (const auto result = session.getTestTone (tone); result.failed())
        showError (result.getErrorMessage());
    else
        importFiles ({ tone });
}

void MainComponent::importFiles (const juce::Array<juce::File>& files)
{
    const auto result = commands.importFiles (files, commands.getCurrentTrack(),
                                              session.getEdit().getTransport().getPosition());

    if (result.failed())
        showError (result.getErrorMessage());
}

void MainComponent::showError (const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "DAW", message);
}
