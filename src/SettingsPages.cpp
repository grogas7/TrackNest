#include "SettingsPages.h"

#include "AboutPanel.h"
#include "ColourEditor.h"
#include "DevicePanel.h"
#include "HostBehaviour.h"
#include "ProjectFile.h"
#include "SettingsPanel.h"
#include "UnusedRecordings.h"

#include <algorithm>

namespace
{

constexpr int kAutosaveMinutes[] = { 1, 2, 5, 10, 15, 30 };
constexpr int kScalePercentages[] = { 75, 90, 100, 110, 125, 150, 175, 200 };

} // namespace

//==============================================================================
/** The main colours of the scheme in use, side by side. */
class AppearancePage::Swatches final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override
    {
        const auto& scheme = theme::getScheme();
        std::vector<juce::Colour> colours { scheme.background, scheme.panel, scheme.accent, scheme.selection, scheme.playhead, scheme.waveform };
        colours.insert (colours.end(), scheme.tracks.begin(), scheme.tracks.end());

        const auto width = (float) getWidth() / (float) colours.size();

        for (size_t i = 0; i < colours.size(); ++i)
        {
            const auto swatch = juce::Rectangle<float> ((float) i * width, 0.0f, width, (float) getHeight()).reduced (1.5f, 1.0f);
            g.setColour (colours[i]);
            g.fillRoundedRectangle (swatch, metrics::cornerSize);
            g.setColour (palette::border());
            g.drawRoundedRectangle (swatch, metrics::cornerSize, 1.0f);
        }
    }
};

AppearancePage::AppearancePage (ThemeManager& t, Preferences& p)
    : themes (t),
      preferences (p)
{
    const auto now = themes.get();

    addSection ("Language");
    addComingLater ("Language", "English");

    addSection ("Look and feel");

    juce::StringArray scales;
    auto scaleIndex = 0;

    for (const auto percentage : kScalePercentages)
    {
        if (percentage <= juce::roundToInt (preferences.getInterfaceScale() * 100.0))
            scaleIndex = scales.size();

        scales.add (juce::String (percentage) + "%");
    }

    addChoice ("Display scale", scales, scaleIndex, [this] (int index) { setScale (kScalePercentages[index] / 100.0); });
    addSwitch ("Animate panels", "Panels slide open and closed", now.animatePanels, [this] (bool isOn) { change ([isOn] (auto& a) { a.animatePanels = isOn; }); });
    addSwitch ("Simplify the interface", "Hides the strip at the right of each track and the less common actions",
               now.isSimplified, [this] (bool isOn) { change ([isOn] (auto& a) { a.isSimplified = isOn; }); });

    addSection ("Colour scheme");
    juce::StringArray names;

    for (const auto& preset : theme::getPresets())
        names.add (preset.name);

    presets = &addChoice ("Scheme", names, 0, [this] (int index)
    {
        change ([index] (auto& a) { a.preset = theme::getPresets()[(size_t) index].name; });
    });

    addRow ("Colours in use", std::make_unique<Swatches>(), 0, 22);

    auto& editButton = addRow ("Your own colours", std::make_unique<juce::TextButton> ("Show editor..."), 140);
    editButton.onClick = [this]
    {
        editor = widgets::showDialog ("Colour editor", std::make_unique<ColourEditor> (themes), getTopLevelComponent(), false);
    };

    resetButton = &addRow ("Undo your changes", std::make_unique<juce::TextButton> ("Reset to the scheme"), 140);
    resetButton->onClick = [this] { change ([] (auto& a) { a.setChanges ({}); }); };

    addSection ("Browser");
    addChoice ("Browser position", { "Left", "Right" }, now.browserOnLeft ? 0 : 1,
               [this] (int index) { change ([index] (auto& a) { a.browserOnLeft = index == 0; }); });
    addSwitch ("Group plugins by maker", "Otherwise they are one long list", now.groupPluginsByMaker,
               [this] (bool isOn) { change ([isOn] (auto& a) { a.groupPluginsByMaker = isOn; }); });

    addSection ("Clips");
    addSwitch ("Show waveforms", "Draws the sound of audio clips", now.showWaveforms, [this] (bool isOn) { change ([isOn] (auto& a) { a.showWaveforms = isOn; }); });
    addSwitch ("Show clip names", "Without them, there is more room for the waveform", now.showClipNames, [this] (bool isOn) { change ([isOn] (auto& a) { a.showClipNames = isOn; }); });
    addSwitch ("Link clip colour to track colour", "Otherwise every clip has the accent colour", now.linkClipsToTracks,
               [this] (bool isOn) { change ([isOn] (auto& a) { a.linkClipsToTracks = isOn; }); });

    addSection ("Tracks");
    addSwitch ("Automatically assign colours to new tracks", "Click the colour at the left of a track to choose it yourself", now.colourNewTracks,
               [this] (bool isOn) { change ([isOn] (auto& a) { a.colourNewTracks = isOn; }); });
    addChoice ("Ruler shows", { "Bars and beats", "Minutes and seconds" }, now.rulerShowsBars ? 0 : 1,
               [this] (int index) { change ([index] (auto& a) { a.rulerShowsBars = index == 0; }); });

    themes.addChangeListener (this);
    refresh();
}

AppearancePage::~AppearancePage()
{
    // It uses the same theme manager, which may not be there much longer.
    editor.deleteAndZero();
    themes.removeChangeListener (this);
}

void AppearancePage::change (const std::function<void (Appearance&)>& edit)
{
    auto appearance = themes.get();
    edit (appearance);
    themes.set (appearance);
}

void AppearancePage::refresh()
{
    const auto& all = theme::getPresets();
    const auto& now = themes.get();
    const auto found = std::find_if (all.begin(), all.end(), [&] (const auto& preset) { return now.preset == preset.name; });

    presets->setSelectedItemIndex (found != all.end() ? (int) std::distance (all.begin(), found) : 0, juce::dontSendNotification);
    resetButton->setEnabled (! now.getChanges().empty());
    repaint();
}

void AppearancePage::setScale (double scale)
{
    preferences.setInterfaceScale (scale);

    // The window keeps the same number of pixels on the screen, which hold more or less
    // than before. Give it the right size again once the new scale is in use.
    juce::Timer::callAfterDelay (100, [safeThis = SafePointer (this)]
    {
        if (safeThis != nullptr)
            if (auto* window = safeThis->findParentComponentOfClass<juce::DialogWindow>())
                window->setContentComponentSize (SettingsPanel::kWidth, SettingsPanel::kHeight);
    });
}

//==============================================================================
AudioPage::AudioPage (AudioDeviceSettings& settings)
{
    addSection ("Audio device");
    addNote ("Also in the Audio device tab of the main window, where you can watch it while playing.");
    addWide (std::make_unique<DevicePanel> (settings), DevicePanel::kHeight);
}

//==============================================================================
class PluginsPage::Folders final : public juce::Component,
                                   private juce::ListBoxModel,
                                   private juce::ChangeListener,
                                   private juce::Timer
{
public:
    static constexpr int kHeight = 226;

    Folders (Preferences& p, PluginScanner& s)
        : preferences (p),
          scanner (s)
    {
        list.setTitle ("Plugin folders");
        list.setRowHeight (metrics::rowHeight);
        list.setOutlineThickness (1);
        addAndMakeVisible (list);

        addButton.onClick = [this] { addFolder(); };
        removeButton.onClick = [this] { removeFolder(); };
        defaultsButton.onClick = [this] { preferences.usePluginFolderDefaults(); };
        scanButton.onClick = [this]
        {
            if (scanner.isScanning())
                scanner.cancel();
            else
                scanner.start (PluginScanner::Scope::everything);

            refreshButtons();
        };

        for (auto* button : { &addButton, &removeButton, &defaultsButton, &scanButton })
            addAndMakeVisible (button);

        widgets::style (status, fonts::body(), Token::secondaryText);
        addAndMakeVisible (status);

        preferences.addChangeListener (this);
        scanner.addChangeListener (this);
        refresh();

        // The scan thread ends just after its last message.
        startTimerHz (4);
    }

    ~Folders() override
    {
        scanner.removeChangeListener (this);
        preferences.removeChangeListener (this);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        status.setBounds (area.removeFromBottom (24));
        area.removeFromBottom (4);

        auto buttons = area.removeFromBottom (metrics::controlHeight);
        addButton.setBounds (buttons.removeFromLeft (110));
        buttons.removeFromLeft (metrics::gap);
        removeButton.setBounds (buttons.removeFromLeft (80));
        buttons.removeFromLeft (metrics::gap);
        defaultsButton.setBounds (buttons.removeFromLeft (160));
        scanButton.setBounds (buttons.removeFromRight (90));
        area.removeFromBottom (8);
        list.setBounds (area);
    }

private:
    int getNumRows() override                                   { return folders.getNumPaths(); }
    juce::String getNameForRow (int row) override               { return folders[row].getFullPathName(); }
    void selectedRowsChanged (int) override                     { refreshButtons(); }
    void deleteKeyPressed (int) override                        { removeFolder(); }
    void timerCallback() override                               { refreshButtons(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected) override
    {
        if (isSelected)
            g.fillAll (palette::selection());

        const auto exists = folders[row].isDirectory();
        g.setColour (isSelected ? palette::onSelection() : exists ? palette::text() : palette::mutedText());
        g.setFont (fonts::body());
        g.drawText (folders[row].getFullPathName() + (exists ? "" : "  (does not exist)"),
                    juce::Rectangle<int> (width, height).reduced (8, 0), juce::Justification::centredLeft);
    }

    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (source == &scanner)
            refreshButtons();
        else
            refresh();
    }

    void refresh()
    {
        folders = scanner.getFolders();
        list.updateContent();
        list.repaint();
        refreshButtons();
    }

    void refreshButtons()
    {
        const auto isScanning = scanner.isScanning();
        const auto numFailed = scanner.getNumFailed();

        removeButton.setEnabled (list.getNumSelectedRows() > 0);
        defaultsButton.setEnabled (preferences.getPluginFolders() != nullptr);
        scanButton.setButtonText (isScanning ? "Cancel" : "Rescan");
        status.setText (isScanning ? "Scanning " + scanner.getCurrentPlugin() + "..."
                                   : juce::String (scanner.getEffects().size() + scanner.getInstruments().size()) + " plugins found"
                                         + (numFailed > 0 ? ", " + juce::String (numFailed) + " failed to scan" : juce::String()),
                        juce::dontSendNotification);
    }

    void addFolder()
    {
        chooser = std::make_unique<juce::FileChooser> ("Add a folder with VST3 plugins", folders.getNumPaths() > 0 ? folders[0] : juce::File());

        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& c)
                              {
                                  if (const auto folder = c.getResult(); folder != juce::File())
                                  {
                                      folders.addIfNotAlreadyThere (folder);
                                      preferences.setPluginFolders (folders);
                                  }
                              });
    }

    void removeFolder()
    {
        if (const auto row = list.getSelectedRow(); row >= 0)
        {
            folders.remove (row);
            list.deselectAllRows();
            preferences.setPluginFolders (folders);
        }
    }

    Preferences& preferences;
    PluginScanner& scanner;
    juce::FileSearchPath folders;

    juce::ListBox list { {}, this };
    juce::TextButton addButton { "Add folder..." }, removeButton { "Remove" }, defaultsButton { "Use the usual folders" }, scanButton { "Rescan" };
    juce::Label status;
    std::unique_ptr<juce::FileChooser> chooser;
};

PluginsPage::PluginsPage (Preferences& preferences, PluginScanner& scanner)
{
    addSection ("VST3 folders");
    addNote ("Searched for plugins, with everything inside them. New plugins are found when the app starts.");
    addWide (std::make_unique<Folders> (preferences, scanner), Folders::kHeight);

    addSection ("Other formats");
    addComingLater ("Audio Units", "On macOS only");
}

//==============================================================================
ShortcutsPage::ShortcutsPage (const std::vector<Shortcut>& shortcuts)
{
    juce::String category;

    for (const auto& shortcut : shortcuts)
    {
        if (shortcut.category != category)
        {
            category = shortcut.category;
            addSection (category);
        }

        auto keys = std::make_unique<juce::Label> (juce::String(), shortcut.keys);
        widgets::style (*keys, fonts::body(), Token::accent);
        addRow (shortcut.name, std::move (keys), 0, 18);
    }

    addSection ("Your own shortcuts");
    addComingLater ("Change the keys", "They are fixed for now");
}

//==============================================================================
class FilesPage::FolderRow final : public juce::Component
{
public:
    FolderRow (std::function<juce::File()> get, std::function<void (const juce::File&)> set)
        : getFolder (std::move (get)),
          setFolder (std::move (set)),
          button (setFolder != nullptr ? "Choose..." : "Show")
    {
        widgets::style (path, fonts::body(), Token::secondaryText);
        path.setMinimumHorizontalScale (0.8f);
        addAndMakeVisible (path);
        button.onClick = [this] { press(); };
        addAndMakeVisible (button);
        refresh();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        button.setBounds (area.removeFromRight (90));
        path.setBounds (area.withTrimmedRight (metrics::gap));
    }

private:
    void refresh()
    {
        path.setText (getFolder().getFullPathName(), juce::dontSendNotification);
        path.setTooltip (getFolder().getFullPathName());
    }

    void press()
    {
        if (setFolder == nullptr)
        {
            // Some of them are only made when there is something to put in.
            auto folder = getFolder();
            (folder.exists() ? folder : folder.getParentDirectory()).revealToUser();
            return;
        }

        chooser = std::make_unique<juce::FileChooser> ("Choose a folder", getFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& c)
                              {
                                  if (const auto folder = c.getResult(); folder != juce::File())
                                  {
                                      setFolder (folder);
                                      refresh();
                                  }
                              });
    }

    std::function<juce::File()> getFolder;
    std::function<void (const juce::File&)> setFolder;
    juce::Label path;
    juce::TextButton button;
    std::unique_ptr<juce::FileChooser> chooser;
};

FilesPage::FilesPage (Preferences& p, PlaybackSession& s)
    : preferences (p),
      session (s)
{
    auto& engine = session.getEdit().engine;
    const auto recordings = HostBehaviour::getUnsavedRecordingsFolder (engine);
    const auto appFolder = engine.getPropertyStorage().getAppPrefsFolder();

    addSection ("Projects");
    addRow ("Project folder", std::make_unique<FolderRow> ([this] { return preferences.getProjectFolder(); },
                                                           [this] (const auto& folder) { preferences.setProjectFolder (folder); }), 0);
    addNote ("Where new projects are offered a place. Recordings go beside the project, in a folder of the same name.");

    if (const auto file = session.getProjectFile(); file != juce::File())
        addRow ("This one's recordings", std::make_unique<FolderRow> ([file] { return projectFile::getRecordingsFolder (file); }, nullptr), 0);

    auto& cleanUp = addRow ("Unused recordings", std::make_unique<juce::TextButton> ("Clean up..."), 140);
    cleanUp.onClick = [this] { cleanUpRecordings(); };
    addNote ("Takes that were deleted, undone or recorded over. You see what was found before anything happens.");

    addSection ("Kept by the app");
    addRow ("Recordings", std::make_unique<FolderRow> ([recordings] { return recordings; }, nullptr), 0);
    addNote ("Made before the project was saved for the first time. Saving copies them to the project. They stay here until you clean up.");
    addRow ("Settings and log", std::make_unique<FolderRow> ([appFolder] { return appFolder; }, nullptr), 0);
}

void FilesPage::cleanUpRecordings()
{
    const auto unused = session.findUnusedRecordings (preferences.getRecentProjects(), preferences.getProjectFolder());
    const auto show = [] (juce::MessageBoxOptions options, std::function<void (int)> callback)
    {
        juce::AlertWindow::showAsync (options.withIconType (juce::MessageBoxIconType::InfoIcon).withTitle ("Unused recordings"), std::move (callback));
    };

    if (unused.isEmpty())
    {
        show (juce::MessageBoxOptions().withButton ("OK").withMessage (
                  "Every recording is used by a project, or was made since the app started.\n\nThose from today's session can still come back "
                  "by undoing, so they are left alone until the app is started again."), nullptr);
        return;
    }

    constexpr int maxShown = 6;
    juce::StringArray names;

    for (int i = 0; i < juce::jmin (maxShown, unused.size()); ++i)
        names.add (unused[i].getFileName() + "   (" + unused[i].getParentDirectory().getFileName() + ")");

    if (unused.size() > maxShown)
        names.add ("and " + juce::String (unused.size() - maxShown) + " more");

    show (juce::MessageBoxOptions().withButton ("Move to the recycle bin").withButton ("Cancel").withMessage (
              juce::String (unused.size()) + (unused.size() == 1 ? " recording is" : " recordings are") + " not used by the open project, your recent projects "
              "or any project in your project folder. Together they take up " + juce::File::descriptionOfSizeInBytes (unusedRecordings::getTotalSize (unused)) + ".\n\n"
              + names.joinIntoString ("\n") + "\n\nProjects you keep in other folders, and have not opened for a while, are not looked at."),
          [show, unused] (int button)
    {
        if (button != 1)
            return;

        const auto left = unusedRecordings::moveToBin (unused);
        show (juce::MessageBoxOptions().withButton ("OK").withMessage (
                  left.isEmpty() ? "They are in the recycle bin."
                                 : juce::String (left.size()) + " could not be moved. Another program may be using them."), nullptr);
    });
}

//==============================================================================
class GeneralPage::UpdateStatus final : public juce::Component,
                                        private juce::ChangeListener
{
public:
    static constexpr int kHeight = metrics::controlHeight + 4 + 20;

    explicit UpdateStatus (UpdateChecker& u)
        : updates (u)
    {
        checkButton.onClick = [this] { updates.check(); };
        downloadButton.onClick = [this] { updates.openDownloadPage(); };
        theme::setTextToken (downloadButton, Token::accent);
        widgets::style (status, fonts::body(), Token::text);
        widgets::style (lastCheck, fonts::caption(), Token::secondaryText);
        status.setMinimumHorizontalScale (0.8f);

        addAndMakeVisible (checkButton);
        addAndMakeVisible (status);
        addAndMakeVisible (lastCheck);
        addChildComponent (downloadButton);

        updates.addChangeListener (this);
        refresh();
    }

    ~UpdateStatus() override        { updates.removeChangeListener (this); }

    void resized() override
    {
        auto area = getLocalBounds();
        lastCheck.setBounds (area.removeFromBottom (20));
        area = area.removeFromTop (metrics::controlHeight);
        checkButton.setBounds (area.removeFromLeft (100));
        area.removeFromLeft (metrics::gap);

        if (downloadButton.isVisible())
        {
            downloadButton.setBounds (area.removeFromRight (90));
            area.removeFromRight (metrics::gap);
        }

        status.setBounds (area);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override     { refresh(); }

    void refresh()
    {
        const auto update = updates.getUpdate();
        const auto checked = updates.getLastCheck();
        const auto hasChecked = checked.toMilliseconds() > 0;

        const auto text = updates.isChecking()               ? juce::String ("Checking...")
                        : updates.getProblem().isNotEmpty()  ? updates.getProblem()
                        : update.has_value()                 ? "Version " + update->version + " is available"
                        : hasChecked                         ? juce::String ("This is the latest version")
                                                             : juce::String();
        status.setText (text, juce::dontSendNotification);
        status.setTooltip (text);
        lastCheck.setText ("You have " + updates.getCurrentVersion() + ". Last checked: "
                               + (hasChecked ? checked.toString (true, true, false, true) : juce::String ("never")),
                           juce::dontSendNotification);

        checkButton.setEnabled (! updates.isChecking());
        downloadButton.setVisible (update.has_value() && ! updates.isChecking());
        resized();
    }

    UpdateChecker& updates;
    juce::TextButton checkButton { "Check now" }, downloadButton { "Download" };
    juce::Label status, lastCheck;
};

GeneralPage::GeneralPage (Preferences& preferences, UpdateChecker& updates)
{
    juce::StringArray choices;
    auto chosen = 0;

    for (const auto minutes : kAutosaveMinutes)
    {
        if (preferences.getAutosaveMinutes() >= minutes)
            chosen = choices.size();

        choices.add ("Every " + (minutes == 1 ? juce::String ("minute") : juce::String (minutes) + " minutes"));
    }

    if (preferences.getAutosaveMinutes() == 0)
        chosen = choices.size();

    choices.add ("Off");

    addSection ("Start");
    addChoice ("When the app starts", { "Open the last project", "Start a new project" }, preferences.getStartsWithLastProject() ? 0 : 1,
               [&preferences] (int index) { preferences.setStartsWithLastProject (index == 0); });

    addSection ("Autosave");
    addChoice ("Save a backup", choices, chosen, [&preferences] (int index)
    {
        preferences.setAutosaveMinutes (juce::isPositiveAndBelow (index, juce::numElementsInArray (kAutosaveMinutes)) ? kAutosaveMinutes[index] : 0);
    });
    addNote ("To recover from after a crash. Your project file only changes when you save.");

    addSection ("Updates");
    addSwitch ("Check for updates", "Says so at the top of the window when there is a newer version", updates.isEnabled(),
               [&updates] (bool isOn) { updates.setEnabled (isOn); });
    addNote ("When the app starts, at most once a day. It asks GitHub for the latest release, and only says which version is asking. "
             "Nothing about you or your projects is sent.");
    addRow ("Newer version", std::make_unique<UpdateStatus> (updates), 0, UpdateStatus::kHeight);

    addSection ("About " JUCE_APPLICATION_NAME_STRING);
    addWide (std::make_unique<AboutPanel>(), AboutPanel::kHeight);
}
