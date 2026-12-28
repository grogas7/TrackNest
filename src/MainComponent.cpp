#include "MainComponent.h"

#include "AboutPanel.h"
#include "AudioInputs.h"
#include "CommandIDs.h"
#include "MicrophoneAccess.h"
#include "MissingAudio.h"
#include "SettingsPanel.h"

namespace
{

constexpr int kTabHeight = 30;
constexpr double kAnimationMs = 140.0;

} // namespace

MainComponent::MainComponent (PlaybackSession& s, ProjectCommands& p, Preferences& prefs, ThemeManager& t, UpdateChecker& u,
                              const Workspace& workspace)
    : session (s),
      projects (p),
      preferences (prefs),
      themes (t),
      updates (u),
      commands (s.getCommands()),
      transportBar (commands, [this] { session.togglePlayback(); }, [this] { toggleRecording(); }),
      timeline (commands),
      pluginBrowser (s, prefs),
      pluginPanel (s, commands),
      devicePanel (s.getAudioDevice()),
      mixer (commands),
      pianoRoll (commands),
      keyboard (commands),
      panelSizes (workspace.sizes),
      isBrowserOnLeft (theme::getAppearance().browserOnLeft)
{
    commandManager.registerAllCommandsForTarget (this);

    // Without this, a menu opened while a text box has the focus would find no target.
    commandManager.setFirstCommandTarget (this);

    setApplicationCommandManagerToWatch (&commandManager);
    topBar = std::make_unique<TopBar> (commandManager, static_cast<juce::MenuBarModel&> (*this), session, projects, updates);
    addAndMakeVisible (*topBar);
    addAndMakeVisible (transportBar);

    actions = std::make_unique<ActionsPanel> (commandManager, session);
    addAndMakeVisible (*actions);

    // Shows what was just recorded, and puts notes in the piano roll.
    session.getRecorder().onClipRecorded = [this] (auto& clip) { commands.getSelection().selectOnly (clip); };

    session.getRecorder().onWarning = [] (const auto& message) { showError (message); };
    session.onSaving = [this] { timeline.storeView(); };

    timeline.onShowPlugins = [this] { showBrowserTab (pluginsTab); };
    timeline.onAddPlugin = [this] { showBrowserTab (pluginBrowserTab); };
    timeline.onEditNotes = [this] { showBottomTab (pianoRollTab); };
    timeline.onImportError = [] (const auto& message) { showError (message); };
    timeline.onSnapChange = [this] (bool shouldSnap) { setSnapping (shouldSnap); };
    timeline.setSnapping (preferences.isSnapping());
    timeline.onEditTempo = [this] { transportBar.editTempo(); };
    timeline.onRulerUnitChange = [this] (bool showBars)
    {
        auto appearance = themes.get();
        appearance.rulerShowsBars = showBars;
        themes.set (appearance);
    };
    addAndMakeVisible (timeline);

    const auto none = juce::Colours::transparentBlack;
    browser.addTab ("Browser", none, &pluginBrowser, false);
    browser.addTab ("Plugins", none, &pluginPanel, false);
    browser.addTab ("Audio device", none, &devicePanel, false);

    mixer.onShowPlugins = [this] { showBrowserTab (pluginsTab); };
    bottomPanel.addTab ("Mixer", none, &mixer, false);
    bottomPanel.addTab ("Piano roll", none, &pianoRoll, false);
    bottomPanel.addTab ("Keyboard", none, &keyboard, false);

    for (auto* tabs : { &browser, &bottomPanel })
    {
        tabs->setOutline (0);
        tabs->setTabBarDepth (kTabHeight);
        addAndMakeVisible (tabs);
    }

    for (auto* divider : { &leftDivider, &rightDivider, &bottomDivider })
        addAndMakeVisible (divider);

    browser.setCurrentTabIndex (juce::jlimit (0, browser.getNumTabs() - 1, workspace.browserTab));
    bottomPanel.setCurrentTabIndex (juce::jlimit (0, bottomPanel.getNumTabs() - 1, workspace.bottomTab));
    bottomPanel.onChange = [this] { commandManager.commandStatusChanged(); };
    setPanelsShown (workspace.panels, false);

    // Opaque and filled below, so nothing behind the window can ever show through.
    setOpaque (true);
    setSize (1440, 900);
}

MainComponent::~MainComponent()
{
    settingsWindow.deleteAndZero();
    session.getRecorder().onClipRecorded = nullptr;
    session.getRecorder().onWarning = nullptr;
    session.onSaving = nullptr;
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (palette::canvas());
}

void MainComponent::lookAndFeelChanged()
{
    if (const auto isOnLeft = theme::getAppearance().browserOnLeft; isOnLeft != isBrowserOnLeft)
    {
        storePanelSizes();
        isBrowserOnLeft = isOnLeft;
        updatePanels();
    }
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    topBar->setBounds (area.removeFromTop (metrics::topBarHeight));
    transportBar.setBounds (area.removeFromBottom (metrics::transportHeight));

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

    juce::Component* parts[] = { actions.get(), &leftDivider, &timeline, &rightDivider, &browser };

    if (isBrowserOnLeft)
        std::swap (parts[0], parts[4]);

    giveTheRestTo (columns, 2, 420, juce::numElementsInArray (parts), area.getWidth());
    columns.layOutComponents (parts, juce::numElementsInArray (parts),
                              area.getX(), area.getY(), area.getWidth(), area.getHeight(), false, true);

    // The browser needs its full height, so the bottom panel only goes under the rest.
    if (browser.isVisible())
        area = isBrowserOnLeft ? area.withLeft (leftDivider.getRight()) : area.withRight (rightDivider.getX());

    juce::Component* sections[] = { nullptr, &bottomDivider, &bottomPanel };
    giveTheRestTo (rows, 0, 200, juce::numElementsInArray (sections), area.getHeight());
    rows.layOutComponents (sections, juce::numElementsInArray (sections),
                           area.getX(), area.getY(), area.getWidth(), area.getHeight(), true, true);

    for (auto* part : { (juce::Component*) actions.get(), (juce::Component*) (isBrowserOnLeft ? &rightDivider : &leftDivider), (juce::Component*) &timeline })
        part->setSize (part->getWidth(), rows.getItemCurrentAbsoluteSize (0));
}

//==============================================================================
bool MainComponent::isPanelShown (Panel panel) const
{
    return panel == actionsPanel ? shown.actions : panel == browserPanel ? shown.browser : shown.bottom;
}

void MainComponent::setPanelsShown (ShownPanels panels, bool shouldAnimate)
{
    // Keep the sizes the user gave them.
    storePanelSizes();
    shown = panels;

    if (shouldAnimate && theme::getAppearance().animatePanels && isShowing())
    {
        lastFrameTime = juce::Time::getMillisecondCounter();
        startTimerHz (60);
    }
    else
    {
        for (const auto panel : { actionsPanel, browserPanel, bottomPanelIndex })
            openness[panel] = isPanelShown (panel) ? 1.0 : 0.0;
    }

    updatePanels();
    commandManager.commandStatusChanged();
}

void MainComponent::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto step = (now - std::exchange (lastFrameTime, now)) / kAnimationMs;
    auto isDone = true;

    for (const auto panel : { actionsPanel, browserPanel, bottomPanelIndex })
    {
        const auto target = isPanelShown (panel) ? 1.0 : 0.0;
        openness[panel] = openness[panel] < target ? juce::jmin (target, openness[panel] + step) : juce::jmax (target, openness[panel] - step);
        isDone = isDone && juce::approximatelyEqual (openness[panel], target);
    }

    if (isDone)
        stopTimer();

    updatePanels();
}

void MainComponent::updatePanels()
{
    const auto place = [this] (juce::StretchableLayoutManager& layout, Panel panel, int item, int dividerItem, double smallest, double largest)
    {
        const auto open = openness[panel];

        // Slows down as it arrives.
        const auto size = panelSizes[panel] * (1.0 - (1.0 - open) * (1.0 - open));
        const auto isSettled = open >= 1.0;
        const auto divider = open > 0.0 ? (double) metrics::splitterWidth : 0.0;

        layout.setItemLayout (item, isSettled ? smallest : size, isSettled ? largest : size, size);
        layout.setItemLayout (dividerItem, divider, divider, divider);
    };

    place (columns, actionsPanel, isBrowserOnLeft ? 4 : 0, isBrowserOnLeft ? 3 : 1, 170, 400);
    place (columns, browserPanel, isBrowserOnLeft ? 0 : 4, isBrowserOnLeft ? 1 : 3, 290, 620);
    place (rows, bottomPanelIndex, 2, 1, 290, 700);

    actions->setVisible (openness[actionsPanel] > 0.0);
    browser.setVisible (openness[browserPanel] > 0.0);
    bottomPanel.setVisible (openness[bottomPanelIndex] > 0.0);
    leftDivider.setVisible (openness[isBrowserOnLeft ? browserPanel : actionsPanel] > 0.0);
    rightDivider.setVisible (openness[isBrowserOnLeft ? actionsPanel : browserPanel] > 0.0);
    bottomDivider.setVisible (openness[bottomPanelIndex] > 0.0);
    resized();
}

void MainComponent::storePanelSizes()
{
    // One that is still moving has a size of its own only for a moment.
    const auto store = [this] (const juce::StretchableLayoutManager& layout, Panel panel, int item)
    {
        if (const auto size = layout.getItemCurrentAbsoluteSize (item); isPanelShown (panel) && openness[panel] >= 1.0 && size > 0)
            panelSizes[panel] = size;
    };

    store (columns, actionsPanel, isBrowserOnLeft ? 4 : 0);
    store (columns, browserPanel, isBrowserOnLeft ? 0 : 4);
    store (rows, bottomPanelIndex, 2);
}

Workspace MainComponent::getWorkspace() const
{
    Workspace workspace;
    workspace.panels = shown;
    workspace.sizes = panelSizes;

    // Hidden panels keep the size they had, and the shown ones may have been dragged since.
    if (openness[actionsPanel] >= 1.0)      workspace.sizes[actionsPanel] = actions->getWidth();
    if (openness[browserPanel] >= 1.0)      workspace.sizes[browserPanel] = browser.getWidth();
    if (openness[bottomPanelIndex] >= 1.0)  workspace.sizes[bottomPanelIndex] = bottomPanel.getHeight();

    workspace.browserTab = browser.getCurrentTabIndex();
    workspace.bottomTab = bottomPanel.getCurrentTabIndex();
    return workspace;
}

void MainComponent::showBrowserTab (BrowserTab tab)
{
    browser.setCurrentTabIndex (tab);

    if (! shown.browser)
        setPanelsShown ({ shown.actions, true, shown.bottom }, true);
}

bool MainComponent::isBottomTabShown (BottomTab tab) const
{
    return shown.bottom && bottomPanel.getCurrentTabIndex() == tab;
}

void MainComponent::showBottomTab (BottomTab tab)
{
    bottomPanel.setCurrentTabIndex (tab);

    if (! shown.bottom)
        setPanelsShown ({ shown.actions, shown.browser, true }, true);
}

void MainComponent::toggleBottomTab (BottomTab tab)
{
    if (isBottomTabShown (tab))
        setPanelsShown ({ shown.actions, shown.browser, false }, true);
    else
        showBottomTab (tab);
}

void MainComponent::setSnapping (bool shouldSnap)
{
    preferences.setSnapping (shouldSnap);
    timeline.setSnapping (shouldSnap);
    commandManager.commandStatusChanged();
}

void MainComponent::toggleRecording()
{
    // Better to find out now than after the best take of the day.
    if (auto& recorder = session.getRecorder(); ! recorder.isRecording() && audioInputs::isAnyArmed (session.getEdit()))
    {
        if (const auto problem = audioInputs::findAccessProblem (session.getEdit().engine); problem.isNotEmpty())
        {
            const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                     .withTitle ("The audio input is blocked").withMessage (problem)
                                     .withButton ("Open Windows' settings").withButton ("Record anyway").withButton ("Cancel");

            juce::AlertWindow::showAsync (options, [safeThis = SafePointer (this)] (int button)
            {
                if (button == 1)
                    microphoneAccess::openSettings();
                else if (button == 2 && safeThis != nullptr)
                    safeThis->startOrStopRecording();
            });

            return;
        }
    }

    startOrStopRecording();
}

void MainComponent::startOrStopRecording()
{
    if (const auto result = session.toggleRecording(); result.failed())
        showError (result.getErrorMessage());
}

//==============================================================================
void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    using namespace commandIDs;

    ids.addArray ({ newProject, openProject, saveProject, saveProjectAs, findMissingAudio, editSettings, quitApp,
                    importAudio, insertTone, undoEdit, redoEdit, cutClips, copyClips, pasteClips,
                    duplicateClips, splitClips, deleteClips, addTrack, addReturnTrack, removeTrack, togglePlay,
                    returnToStart, zoomIn, zoomOut, toggleActions, toggleBrowser, toggleMixer, togglePianoRoll, toggleKeyboard,
                    insertMidiClip, toggleRecord, showAbout, toggleMetronome, toggleWriteAutomation, toggleSnap });
}

void MainComponent::getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info)
{
    using namespace commandIDs;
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
        case editSettings:   describe ("Settings...", "File", true);                      info.addDefaultKeypress (',', ctrl); break;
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
        case toggleActions:     describe ("Actions panel", "View", true);                       info.setTicked (shown.actions);
                                                                                                info.addDefaultKeypress (KeyPress::F6Key, 0); break;
        case toggleBrowser:     describe ("Browser panel", "View", true);                       info.setTicked (shown.browser);
                                                                                                info.addDefaultKeypress (KeyPress::F7Key, 0); break;
        case togglePianoRoll:   describe ("Piano roll", "View", true);                          info.setTicked (isBottomTabShown (pianoRollTab));
                                                                                                info.addDefaultKeypress (KeyPress::F4Key, 0); break;
        case toggleKeyboard:    describe ("On-screen keyboard", "View", true);                  info.setTicked (isBottomTabShown (keyboardTab));
                                                                                                info.addDefaultKeypress (KeyPress::F5Key, 0); break;
        case insertMidiClip:    describe ("Insert MIDI clip", "Track", commands.getCurrentTrack() != nullptr);
                                                                                                info.addDefaultKeypress ('m', ctrl); break;
        case toggleRecord:      describe ("Record", "Transport", true);                         info.addDefaultKeypress ('r', 0); break;
        case toggleMixer:       describe ("Mixer", "View", true);                               info.setTicked (isBottomTabShown (mixerTab));
                                                                                                info.addDefaultKeypress (KeyPress::F3Key, 0); break;
        case toggleMetronome:   describe ("Metronome", "Transport", true);                      info.setTicked (commands.getEdit().clickTrackEnabled);
                                                                                                info.addDefaultKeypress ('c', 0); break;
        case toggleWriteAutomation:
                                describe ("Write automation", "Transport", true);               info.setTicked (automation::isWriting (commands.getEdit()));
                                                                                                info.addDefaultKeypress ('w', 0); break;
        case toggleSnap:        describe ("Snap to grid", "Edit", true);                        info.setTicked (preferences.isSnapping());
                                                                                                info.addDefaultKeypress ('g', 0); break;
        case showAbout:         describe ("About " JUCE_APPLICATION_NAME_STRING, "Help", true); break;
        default:                break;
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    using namespace commandIDs;

    switch (info.commandID)
    {
        case newProject:        projects.createNew(); break;
        case openProject:       projects.open(); break;
        case saveProject:       projects.save(); break;
        case saveProjectAs:     projects.saveAs(); break;
        case findMissingAudio:  projects.locateMissingAudio(); break;
        case editSettings:   showSettings(); break;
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
        case toggleActions:     setPanelsShown ({ ! shown.actions, shown.browser, shown.bottom }, true); break;
        case toggleBrowser:     setPanelsShown ({ shown.actions, ! shown.browser, shown.bottom }, true); break;
        case toggleMixer:       toggleBottomTab (mixerTab); break;
        case togglePianoRoll:   toggleBottomTab (pianoRollTab); break;
        case toggleKeyboard:    toggleBottomTab (keyboardTab); break;
        case toggleRecord:      toggleRecording(); break;
        case toggleWriteAutomation: transportMenus::toggleWriting (session.getEdit()); break;
        case toggleSnap:        setSnapping (! preferences.isSnapping()); break;

        case toggleMetronome:
        {
            auto& isOn = session.getEdit().clickTrackEnabled;
            isOn = ! isOn;
            break;
        }

        case showAbout:         widgets::showDialog ("About " JUCE_APPLICATION_NAME_STRING, std::make_unique<AboutPanel>(), this, false); break;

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
    using namespace commandIDs;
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
            addItems ({ 0, saveProject, saveProjectAs, 0, importAudio, insertTone, findMissingAudio, 0, editSettings, 0, quitApp });
            break;

        case 1:     addItems ({ undoEdit, redoEdit, 0, cutClips, copyClips, pasteClips, duplicateClips, 0, splitClips, deleteClips, 0, toggleSnap }); break;
        case 2:     addItems ({ addTrack, addReturnTrack, removeTrack, 0, insertMidiClip }); break;

        case 3:
        {
            juce::PopupMenu metronome, writing;
            transportMenus::addMetronomeItems (metronome, session.getEdit());
            transportMenus::addWriteItems (writing, session.getEdit());
            addItems ({ togglePlay, returnToStart, toggleRecord, 0, toggleMetronome });
            menu.addSubMenu ("Metronome and count-in", metronome);
            addItems ({ 0, toggleWriteAutomation });
            menu.addSubMenu ("How automation is written", writing);
            break;
        }

        case 4:     addItems ({ zoomIn, zoomOut, 0, toggleActions, toggleBrowser, 0, toggleMixer, togglePianoRoll, toggleKeyboard }); break;
        case 5:     addItems ({ showAbout }); break;
        default:    break;
    }

    // JUCE would write them as "ctrl + Z", and a single letter as "shortcut: 'S'".
    for (juce::PopupMenu::MenuItemIterator item (menu); item.next();)
        if (auto& entry = item.getItem(); entry.commandManager != nullptr)
            if (const auto keys = commandManager.getKeyMappings()->getKeyPressesAssignedToCommand (entry.itemID); ! keys.isEmpty())
                entry.shortcutKeyDescription = widgets::describe (keys[0]);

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

std::vector<Shortcut> MainComponent::getShortcutList()
{
    std::vector<Shortcut> shortcuts;

    for (const auto& category : commandManager.getCommandCategories())
    {
        for (const auto id : commandManager.getCommandsInCategory (category))
        {
            juce::StringArray keys;

            for (const auto& key : commandManager.getKeyMappings()->getKeyPressesAssignedToCommand (id))
                keys.add (widgets::describe (key));

            if (! keys.isEmpty())
                shortcuts.push_back ({ category, commandManager.getNameOfCommand (id), keys.joinIntoString ("  or  ") });
        }
    }

    return shortcuts;
}

void MainComponent::showSettings()
{
    settingsWindow = widgets::showDialog ("Settings", std::make_unique<SettingsPanel> (themes, preferences, session, updates, getShortcutList()), this, true);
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
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, JUCE_APPLICATION_NAME_STRING, message);
}
