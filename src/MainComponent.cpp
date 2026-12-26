#include "MainComponent.h"

#include "DarkLookAndFeel.h"
#include "MissingAudio.h"
#include "NativeTitleBar.h"
#include "PreferencesPanel.h"

namespace
{

constexpr int kMenuHeight = 24;
constexpr int kTransportHeight = 52;

enum CommandIDs
{
    newProject = 1,
    openProject,
    saveProject,
    saveProjectAs,
    findMissingAudio,
    editPreferences,
    quitApp,
    importAudio,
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
    addReturnTrack,
    removeTrack,
    togglePlay,
    returnToStart,
    zoomIn,
    zoomOut,
    toggleBrowser,
    toggleInspector,
    toggleMixer,
    togglePianoRoll,
    toggleKeyboard,
    insertMidiClip,
    toggleRecord
};

} // namespace

MainComponent::MainComponent (PlaybackSession& s, ProjectCommands& p, Preferences& prefs, const View& view)
    : session (s),
      projects (p),
      preferences (prefs),
      commands (s.getCommands()),
      transportBar (commands, [this] { session.togglePlayback(); }, [this] { toggleRecording(); }),
      timeline (commands),
      pluginPanel (s, commands),
      devicePanel (s.getAudioDevice()),
      mixer (commands),
      pianoRoll (commands),
      keyboard (commands),
      panelSizes (view.sizes)
{
    commandManager.registerAllCommandsForTarget (this);

    // Without this, a menu opened while a text box has the focus would find no target.
    commandManager.setFirstCommandTarget (this);

    setApplicationCommandManagerToWatch (&commandManager);
    menuBar.setModel (this);
    addAndMakeVisible (menuBar);

    transportBar.onToggleLeftPanel = [this] { setPanelsShown ({ ! shown.left, shown.right, shown.bottom }); };
    transportBar.onToggleRightPanel = [this] { setPanelsShown ({ shown.left, ! shown.right, shown.bottom }); };
    transportBar.onToggleBottomPanel = [this] { setPanelsShown ({ shown.left, shown.right, ! shown.bottom }); };
    addAndMakeVisible (transportBar);

    browserPlaceholder.setText ("Browser\n\nComing in a later milestone.", juce::dontSendNotification);
    browserPlaceholder.setFont (fonts::body());
    browserPlaceholder.setColour (juce::Label::textColourId, palette::mutedText);
    browserPlaceholder.setColour (juce::Label::backgroundColourId, palette::panel);
    browserPlaceholder.setJustificationType (juce::Justification::topLeft);
    browserPlaceholder.setBorderSize (juce::BorderSize<int> (metrics::padding));
    addAndMakeVisible (browserPlaceholder);

    // Shows what was just recorded, and puts notes in the piano roll.
    session.getRecorder().onClipRecorded = [this] (auto& clip) { commands.getSelection().selectOnly (clip); };

    session.getRecorder().onWarning = [] (const auto& message) { showError (message); };

    timeline.onShowPlugins = [this] { showPlugins(); };
    timeline.onEditNotes = [this] { showBottomTab (pianoRollTab); };
    timeline.onImportError = [] (const auto& message) { showError (message); };
    addAndMakeVisible (timeline);

    inspector.setOutline (0);
    inspector.addTab ("Plugins", palette::panel, &pluginPanel, false);
    inspector.addTab ("Audio device", palette::panel, &devicePanel, false);
    addAndMakeVisible (inspector);

    mixer.onShowPlugins = [this] { showPlugins(); };
    bottomPanel.setOutline (0);
    bottomPanel.addTab ("Mixer", palette::panel, &mixer, false);
    bottomPanel.addTab ("Piano roll", palette::panel, &pianoRoll, false);
    bottomPanel.addTab ("Keyboard", palette::panel, &keyboard, false);
    addAndMakeVisible (bottomPanel);

    for (auto* divider : { &leftDivider, &rightDivider, &bottomDivider })
        addAndMakeVisible (divider);

    inspector.setCurrentTabIndex (view.inspectorTab);
    bottomPanel.setCurrentTabIndex (view.bottomTab);
    setPanelsShown (view.panels);

    // Opaque and filled below, so nothing behind the window can ever show through.
    setOpaque (true);
    setSize (1440, 900);
}

MainComponent::~MainComponent()
{
    session.getRecorder().onClipRecorded = nullptr;
    session.getRecorder().onWarning = nullptr;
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
    // the managers would shrink the panels to make room for it.
    const auto giveTheRestTo = [] (juce::StretchableLayoutManager& layout, int item, double smallestSize, int numItems, int total)
    {
        double smallest = 0, largest = 0, preferred = 0, others = 0;

        for (int i = 0; i < numItems; ++i)
            if (i != item && layout.getItemLayout (i, smallest, largest, preferred))
                others += preferred;

        layout.setItemLayout (item, smallestSize, -1.0, juce::jmax (smallestSize, total - others));
    };

    juce::Component* parts[] = { &browserPlaceholder, &leftDivider, &timeline, &rightDivider, &inspector };
    giveTheRestTo (columns, 2, 420, juce::numElementsInArray (parts), area.getWidth());
    columns.layOutComponents (parts, juce::numElementsInArray (parts),
                              area.getX(), area.getY(), area.getWidth(), area.getHeight(), false, true);

    // The inspector needs its full height, so the bottom panel only goes under the rest.
    if (shown.right)
        area.setRight (rightDivider.getX());

    juce::Component* sections[] = { nullptr, &bottomDivider, &bottomPanel };
    giveTheRestTo (rows, 0, 200, juce::numElementsInArray (sections), area.getHeight());
    rows.layOutComponents (sections, juce::numElementsInArray (sections),
                           area.getX(), area.getY(), area.getWidth(), area.getHeight(), true, true);

    for (auto* part : { (juce::Component*) &browserPlaceholder, (juce::Component*) &leftDivider, (juce::Component*) &timeline })
        part->setSize (part->getWidth(), rows.getItemCurrentAbsoluteSize (0));
}

void MainComponent::setPanelsShown (ShownPanels panels)
{
    // Keep the sizes the user gave them.
    storePanelSizes();

    const auto setItem = [] (juce::StretchableLayoutManager& layout, int index, bool isShown,
                             double smallest, double largest, double preferred)
    {
        layout.setItemLayout (index, isShown ? smallest : 0, isShown ? largest : 0, isShown ? preferred : 0);
    };

    constexpr auto divider = (double) metrics::splitterWidth;

    setItem (columns, 0, panels.left, 120, 400, panelSizes[0]);
    setItem (columns, 1, panels.left, divider, divider, divider);
    setItem (columns, 3, panels.right, divider, divider, divider);
    setItem (columns, 4, panels.right, 260, 600, panelSizes[1]);
    setItem (rows, 1, panels.bottom, divider, divider, divider);
    setItem (rows, 2, panels.bottom, 280, 700, panelSizes[2]);

    shown = panels;
    browserPlaceholder.setVisible (panels.left);
    leftDivider.setVisible (panels.left);
    inspector.setVisible (panels.right);
    rightDivider.setVisible (panels.right);
    bottomPanel.setVisible (panels.bottom);
    bottomDivider.setVisible (panels.bottom);

    transportBar.setPanelsShown (panels.left, panels.right, panels.bottom);
    resized();
}

void MainComponent::storePanelSizes()
{
    const auto store = [] (const juce::StretchableLayoutManager& layout, int index, bool isShown, double& size)
    {
        if (const auto current = layout.getItemCurrentAbsoluteSize (index); isShown && current > 0)
            size = current;
    };

    store (columns, 0, shown.left, panelSizes[0]);
    store (columns, 4, shown.right, panelSizes[1]);
    store (rows, 2, shown.bottom, panelSizes[2]);
}

MainComponent::View MainComponent::getView() const
{
    View view;
    view.panels = shown;
    view.sizes = panelSizes;

    // Hidden panels keep the size they had, and the shown ones may have been dragged since.
    if (shown.left)     view.sizes[0] = browserPlaceholder.getWidth();
    if (shown.right)    view.sizes[1] = inspector.getWidth();
    if (shown.bottom)   view.sizes[2] = bottomPanel.getHeight();

    view.inspectorTab = inspector.getCurrentTabIndex();
    view.bottomTab = bottomPanel.getCurrentTabIndex();
    return view;
}

void MainComponent::showPlugins()
{
    setPanelsShown ({ shown.left, true, shown.bottom });
    inspector.setCurrentTabIndex (0);
}

bool MainComponent::isBottomTabShown (BottomTab tab) const
{
    return shown.bottom && bottomPanel.getCurrentTabIndex() == tab;
}

void MainComponent::showBottomTab (BottomTab tab)
{
    if (! shown.bottom)
        setPanelsShown ({ shown.left, shown.right, true });

    bottomPanel.setCurrentTabIndex (tab);
}

void MainComponent::toggleBottomTab (BottomTab tab)
{
    if (isBottomTabShown (tab))
        setPanelsShown ({ shown.left, shown.right, false });
    else
        showBottomTab (tab);
}

void MainComponent::toggleRecording()
{
    if (const auto result = session.toggleRecording(); result.failed())
        showError (result.getErrorMessage());
}

//==============================================================================
void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    ids.addArray ({ newProject, openProject, saveProject, saveProjectAs, findMissingAudio, editPreferences, quitApp,
                    importAudio, insertTone, undoEdit, redoEdit, cutClips, copyClips, pasteClips,
                    duplicateClips, splitClips, deleteClips, addTrack, addReturnTrack, removeTrack, togglePlay,
                    returnToStart, zoomIn, zoomOut, toggleBrowser, toggleInspector, toggleMixer, togglePianoRoll, toggleKeyboard,
                    insertMidiClip, toggleRecord });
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
        case newProject:        describe ("New project", "File", true);                         info.addDefaultKeypress ('n', ctrl); break;
        case openProject:       describe ("Open...", "File", true);                             info.addDefaultKeypress ('o', ctrl); break;
        case saveProject:       describe ("Save", "File", true);                                info.addDefaultKeypress ('s', ctrl); break;
        case saveProjectAs:     describe ("Save as...", "File", true);                          info.addDefaultKeypress ('s', ctrlShift); break;
        case findMissingAudio:  describe ("Find missing audio...", "File", ! missingAudio::find (commands.getEdit()).isEmpty()); break;
        case editPreferences:   describe ("Preferences...", "File", true);                      info.addDefaultKeypress (',', ctrl); break;
        case quitApp:           describe ("Quit", "File", true);                                info.addDefaultKeypress ('q', ctrl); break;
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
        case addReturnTrack:    describe ("Add return track", "Track", true);                   info.addDefaultKeypress ('t', ctrlShift); break;
        case removeTrack:       describe ("Remove current track", "Track", commands.getCurrentTrack() != nullptr); break;

        case togglePlay:        describe ("Play or stop", "Transport", true);                   info.addDefaultKeypress (KeyPress::spaceKey, 0); break;
        case returnToStart:     describe ("Return to start", "Transport", true);                info.addDefaultKeypress (KeyPress::homeKey, 0); break;

        case zoomIn:            describe ("Zoom in", "View", true);                             info.addDefaultKeypress ('=', ctrl);
                                                                                                info.addDefaultKeypress ('+', ctrl); break;
        case zoomOut:           describe ("Zoom out", "View", true);                            info.addDefaultKeypress ('-', ctrl); break;
        case toggleBrowser:     describe ("Browser panel", "View", true);                       info.setTicked (shown.left); break;
        case toggleInspector:   describe ("Inspector panel", "View", true);                     info.setTicked (shown.right); break;
        case togglePianoRoll:   describe ("Piano roll", "View", true);                          info.setTicked (isBottomTabShown (pianoRollTab));
                                                                                                info.addDefaultKeypress (KeyPress::F4Key, 0); break;
        case toggleKeyboard:    describe ("On-screen keyboard", "View", true);                  info.setTicked (isBottomTabShown (keyboardTab));
                                                                                                info.addDefaultKeypress (KeyPress::F5Key, 0); break;
        case insertMidiClip:    describe ("Insert MIDI clip", "Track", commands.getCurrentTrack() != nullptr);
                                                                                                info.addDefaultKeypress ('m', ctrl); break;
        case toggleRecord:      describe ("Record", "Transport", true);                         info.addDefaultKeypress ('r', 0); break;
        case toggleMixer:       describe ("Mixer", "View", true);                               info.setTicked (isBottomTabShown (mixerTab));
                                                                                                info.addDefaultKeypress (KeyPress::F3Key, 0); break;
        default:                break;
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    switch (info.commandID)
    {
        case newProject:        projects.createNew(); break;
        case openProject:       projects.open(); break;
        case saveProject:       projects.save(); break;
        case saveProjectAs:     projects.saveAs(); break;
        case findMissingAudio:  projects.locateMissingAudio(); break;
        case editPreferences:   showPreferences(); break;
        case quitApp:           juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;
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
        case addReturnTrack:    commands.addReturnTrack(); break;
        case togglePlay:        session.togglePlayback(); break;
        case returnToStart:     session.getEdit().getTransport().setPosition ({}); break;
        case zoomIn:            timeline.zoom (1.5); break;
        case zoomOut:           timeline.zoom (1.0 / 1.5); break;
        case toggleBrowser:     setPanelsShown ({ ! shown.left, shown.right, shown.bottom }); break;
        case toggleInspector:   setPanelsShown ({ shown.left, ! shown.right, shown.bottom }); break;
        case toggleMixer:       toggleBottomTab (mixerTab); break;
        case togglePianoRoll:   toggleBottomTab (pianoRollTab); break;
        case toggleKeyboard:    toggleBottomTab (keyboardTab); break;
        case toggleRecord:      toggleRecording(); break;

        case insertMidiClip:
            if (auto* track = commands.getCurrentTrack())
                if (commands.insertMidiClip (*track, session.getEdit().getTransport().getPosition()) != nullptr)
                    showBottomTab (pianoRollTab);

            break;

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
        case 0:
            addItems ({ newProject, openProject });
            menu.addSubMenu ("Open recent", createRecentProjectsMenu());
            addItems ({ 0, saveProject, saveProjectAs, 0, importAudio, insertTone, findMissingAudio, 0, editPreferences, 0, quitApp });
            break;

        case 1:     addItems ({ undoEdit, redoEdit, 0, cutClips, copyClips, pasteClips, duplicateClips, 0, splitClips, deleteClips }); break;
        case 2:     addItems ({ addTrack, addReturnTrack, removeTrack, 0, insertMidiClip, toggleRecord }); break;
        case 3:     addItems ({ zoomIn, zoomOut, 0, toggleBrowser, toggleInspector, 0, toggleMixer, togglePianoRoll, toggleKeyboard }); break;
        default:    break;
    }

    return menu;
}

juce::PopupMenu MainComponent::createRecentProjectsMenu()
{
    juce::PopupMenu menu;
    const auto files = preferences.getRecentProjects();

    if (files.isEmpty())
        menu.addItem (-1, "None yet", false);

    // This component may be gone by the time a project opens, but these are not part of it.
    for (const auto& file : files)
        menu.addItem (file.getFileNameWithoutExtension() + "   (" + file.getParentDirectory().getFullPathName() + ")",
                      [&p = projects, file] { p.open (file); });

    menu.addSeparator();
    menu.addItem ("Clear this list", ! files.isEmpty(), false, [&p = preferences] { p.clearRecentProjects(); });
    return menu;
}

void MainComponent::showPreferences()
{
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Preferences";
    options.dialogBackgroundColour = palette::panel;
    options.content.setOwned (new PreferencesPanel (preferences, session.getPluginScanner()));
    options.componentToCentreAround = this;
    options.resizable = false;

    if (auto* peer = options.launchAsync()->getPeer())
        useDarkTitleBar (peer->getNativeHandle());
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
