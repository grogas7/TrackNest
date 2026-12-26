#include "PreferencesPanel.h"

#include "DarkLookAndFeel.h"

namespace
{

constexpr int kAutosaveMinutes[] = { 1, 2, 5, 10, 15, 30 };
constexpr int kScalePercentages[] = { 75, 90, 100, 110, 125, 150, 175, 200 };

// A box cannot have an item 0.
constexpr int kNoAutosaveId = 1000;

constexpr int kWidth = 560, kHeight = 500;
constexpr int kLabelWidth = 130;

} // namespace

PreferencesPanel::PreferencesPanel (Preferences& p, PluginScanner& s)
    : preferences (p),
      scanner (s)
{
    const auto addLabel = [this] (juce::Label& label, const juce::String& text, juce::FontOptions font, juce::Colour colour)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (font);
        label.setColour (juce::Label::textColourId, colour);
        label.setBorderSize ({});
        addAndMakeVisible (label);
    };

    addLabel (pluginTitle, "Plugins", fonts::title(), palette::text);
    addLabel (pluginHint, "Folders searched for VST3 plugins, with everything inside them:", fonts::body(), palette::mutedText);
    addLabel (scanStatus, {}, fonts::body(), palette::mutedText);
    addLabel (projectTitle, "Projects", fonts::title(), palette::text);
    addLabel (projectFolderLabel, "Project folder", fonts::body(), palette::mutedText);
    addLabel (projectFolder, {}, fonts::body(), palette::text);
    addLabel (autosaveLabel, "Autosave", fonts::body(), palette::mutedText);
    addLabel (autosaveHint, "Keeps a backup to recover from after a crash. Your project file only changes when you save.",
              fonts::caption(), palette::mutedText);
    addLabel (displayTitle, "Display", fonts::title(), palette::text);
    addLabel (scaleLabel, "Interface size", fonts::body(), palette::mutedText);
    addLabel (audioHint, "The audio device, sample rate and buffer size are in the Audio device tab of the main window.",
              fonts::caption(), palette::mutedText);

    folderList.setTitle ("Plugin folders");
    folderList.setRowHeight (24);
    folderList.setColour (juce::ListBox::backgroundColourId, palette::background);
    folderList.setColour (juce::ListBox::outlineColourId, palette::outline);
    folderList.setOutlineThickness (1);
    addAndMakeVisible (folderList);

    addButton.onClick = [this] { addFolder(); };
    removeButton.onClick = [this] { removeFolder(); };
    defaultsButton.onClick = [this] { preferences.usePluginFolderDefaults(); };
    chooseButton.onClick = [this] { chooseProjectFolder(); };
    scanButton.onClick = [this]
    {
        if (scanner.isScanning())
            scanner.cancel();
        else
            scanner.start (PluginScanner::Scope::everything);

        refreshButtons();
    };

    for (auto* button : { &addButton, &removeButton, &defaultsButton, &scanButton, &chooseButton })
        addAndMakeVisible (button);

    for (const auto minutes : kAutosaveMinutes)
        autosave.addItem ("Every " + (minutes == 1 ? juce::String ("minute") : juce::String (minutes) + " minutes"), minutes);

    autosave.addItem ("Off", kNoAutosaveId);
    autosave.setTitle ("Autosave");
    autosave.onChange = [this]
    {
        const auto id = autosave.getSelectedId();
        preferences.setAutosaveMinutes (id == kNoAutosaveId ? 0 : id);
    };
    addAndMakeVisible (autosave);

    for (const auto percentage : kScalePercentages)
        scale.addItem (juce::String (percentage) + "%", percentage);

    scale.setTitle ("Interface size");
    scale.onChange = [this]
    {
        preferences.setInterfaceScale (scale.getSelectedId() / 100.0);

        // The window keeps the same number of pixels on the screen, which hold more or less
        // than before. Give it the right size again once the new scale is in use.
        juce::Timer::callAfterDelay (100, [safeThis = SafePointer (this)]
        {
            if (safeThis != nullptr)
                if (auto* window = safeThis->findParentComponentOfClass<juce::DialogWindow>())
                    window->setContentComponentSize (kWidth, kHeight);
        });
    };
    addAndMakeVisible (scale);

    preferences.addChangeListener (this);
    scanner.addChangeListener (this);
    setSize (kWidth, kHeight);
    refresh();

    // The scan thread ends just after its last message.
    startTimerHz (4);
}

PreferencesPanel::~PreferencesPanel()
{
    scanner.removeChangeListener (this);
    preferences.removeChangeListener (this);
}

//==============================================================================
void PreferencesPanel::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &scanner)
        refreshButtons();
    else
        refresh();
}

void PreferencesPanel::refresh()
{
    folders = scanner.getFolders();
    folderList.updateContent();
    folderList.repaint();

    projectFolder.setText (preferences.getProjectFolder().getFullPathName(), juce::dontSendNotification);
    projectFolder.setTooltip (preferences.getProjectFolder().getFullPathName());

    const auto minutes = preferences.getAutosaveMinutes();
    autosave.setSelectedId (minutes == 0 ? kNoAutosaveId : minutes, juce::dontSendNotification);
    scale.setSelectedId (juce::roundToInt (preferences.getInterfaceScale() * 100.0), juce::dontSendNotification);
    refreshButtons();
}

void PreferencesPanel::refreshButtons()
{
    const auto isScanning = scanner.isScanning();
    const auto numFailed = scanner.getNumFailed();

    removeButton.setEnabled (folderList.getNumSelectedRows() > 0);
    defaultsButton.setEnabled (preferences.getPluginFolders() != nullptr);
    scanButton.setButtonText (isScanning ? "Cancel" : "Rescan");
    scanStatus.setText (isScanning ? "Scanning " + scanner.getCurrentPlugin() + "..."
                                   : juce::String (scanner.getEffects().size() + scanner.getInstruments().size()) + " plugins found"
                                         + (numFailed > 0 ? ", " + juce::String (numFailed) + " failed to scan" : juce::String()),
                        juce::dontSendNotification);
}

void PreferencesPanel::addFolder()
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

void PreferencesPanel::removeFolder()
{
    if (const auto row = folderList.getSelectedRow(); row >= 0)
    {
        folders.remove (row);
        folderList.deselectAllRows();
        preferences.setPluginFolders (folders);
    }
}

void PreferencesPanel::chooseProjectFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose the folder for new projects", preferences.getProjectFolder());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& c)
                          {
                              if (const auto folder = c.getResult(); folder != juce::File())
                                  preferences.setProjectFolder (folder);
                          });
}

//==============================================================================
void PreferencesPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (isSelected)
        g.fillAll (palette::accent.withAlpha (0.35f));

    g.setColour (folders[row].isDirectory() ? palette::text : palette::mutedText);
    g.setFont (fonts::body());
    g.drawText (folders[row].getFullPathName() + (folders[row].isDirectory() ? "" : "  (does not exist)"),
                juce::Rectangle<int> (width, height).reduced (8, 0), juce::Justification::centredLeft);
}

void PreferencesPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
}

void PreferencesPanel::resized()
{
    auto area = getLocalBounds().reduced (20, 16);

    const auto addRow = [&area] (int height, int gapAfter)
    {
        const auto row = area.removeFromTop (height);
        area.removeFromTop (gapAfter);
        return row;
    };

    pluginTitle.setBounds (addRow (22, 6));
    pluginHint.setBounds (addRow (20, 6));
    folderList.setBounds (addRow (110, 8));

    auto buttons = addRow (metrics::controlHeight, 6);
    addButton.setBounds (buttons.removeFromLeft (110));
    buttons.removeFromLeft (metrics::gap);
    removeButton.setBounds (buttons.removeFromLeft (80));
    buttons.removeFromLeft (metrics::gap);
    defaultsButton.setBounds (buttons.removeFromLeft (160));
    scanButton.setBounds (buttons.removeFromRight (90));
    scanStatus.setBounds (addRow (20, 18));

    projectTitle.setBounds (addRow (22, 8));
    auto row = addRow (metrics::controlHeight, 8);
    projectFolderLabel.setBounds (row.removeFromLeft (kLabelWidth));
    chooseButton.setBounds (row.removeFromRight (90));
    projectFolder.setBounds (row.withTrimmedRight (metrics::gap));

    row = addRow (metrics::controlHeight, 4);
    autosaveLabel.setBounds (row.removeFromLeft (kLabelWidth));
    autosave.setBounds (row.removeFromLeft (170));
    autosaveHint.setBounds (addRow (18, 18).withTrimmedLeft (kLabelWidth));

    displayTitle.setBounds (addRow (22, 8));
    row = addRow (metrics::controlHeight, 14);
    scaleLabel.setBounds (row.removeFromLeft (kLabelWidth));
    scale.setBounds (row.removeFromLeft (170));

    audioHint.setBounds (addRow (18, 0));
}
