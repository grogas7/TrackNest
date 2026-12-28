#include "SettingsPanel.h"

namespace
{

constexpr int kSidebarWidth = 190;

} // namespace

SettingsPanel::SettingsPanel (ThemeManager& themes, Preferences& preferences, PlaybackSession& session, UpdateChecker& updates,
                              std::vector<Shortcut> shortcuts)
{
    const auto add = [this] (const juce::String& name, juce::Path icon, const juce::String& about,
                             std::function<std::unique_ptr<SettingsPage>()> create)
    {
        PageInfo page { name, about, std::make_unique<widgets::SideButton> (name, std::move (icon)), std::move (create) };
        page.button->onClick = [this, index = pages.size()] { show (index); };
        addAndMakeVisible (*page.button);
        pages.push_back (std::move (page));
    };

    add ("Appearance", icons::brush(), "The colours and the overall look of the app, its tracks and its clips.",
         [&themes, &preferences] { return std::make_unique<AppearancePage> (themes, preferences); });
    add ("Audio Devices", icons::speaker(), "The device to play and record with, and the delay that comes with it.",
         [&session] { return std::make_unique<AudioPage> (session.getAudioDevice()); });
    add ("Plugins", icons::plug(), "Where the app looks for plugins.",
         [&preferences, &session] { return std::make_unique<PluginsPage> (preferences, session.getPluginScanner()); });
    add ("Keyboard Shortcuts", icons::keyboard(), "What each key does.",
         [shortcuts = std::move (shortcuts)] { return std::make_unique<ShortcutsPage> (shortcuts); });
    add ("File Locations", icons::folder(), "Where projects, recordings and the app's own files are.",
         [&preferences, &session] { return std::make_unique<FilesPage> (preferences, session); });
    add ("General", icons::settings(), "What the app starts with, backups, updates, and what this version is.",
         [&preferences, &updates] { return std::make_unique<GeneralPage> (preferences, updates); });

    widgets::style (description, fonts::caption(), Token::secondaryText);
    description.setJustificationType (juce::Justification::bottomLeft);
    addAndMakeVisible (description);

    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    setSize (kWidth, kHeight);
    show (0);
}

void SettingsPanel::show (size_t index)
{
    current = index;

    for (size_t i = 0; i < pages.size(); ++i)
        pages[i].button->setToggleState (i == index, juce::dontSendNotification);

    description.setText (pages[index].name + ":\n\n" + pages[index].description, juce::dontSendNotification);
    viewport.setViewedComponent (pages[index].create().release(), true);
    viewport.setViewPosition (0, 0);
    resized();
}

void SettingsPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
    g.setColour (palette::canvas());
    g.fillRect (getLocalBounds().removeFromLeft (kSidebarWidth));
}

void SettingsPanel::resized()
{
    auto area = getLocalBounds();
    auto sidebar = area.removeFromLeft (kSidebarWidth).reduced (8, 10);

    for (auto& page : pages)
        page.button->setBounds (sidebar.removeFromTop (32));

    description.setBounds (sidebar.removeFromBottom (110).reduced (4, 0));
    viewport.setBounds (area.withTrimmedTop (8));

    if (auto* page = dynamic_cast<SettingsPage*> (viewport.getViewedComponent()))
        page->setWidth (viewport.getWidth() - viewport.getScrollBarThickness());
}
