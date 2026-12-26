#include "ThemeManager.h"

ThemeManager::ThemeManager (Preferences& p, DarkLookAndFeel& l)
    : preferences (p),
      lookAndFeel (l)
{
    theme::setAppearance (preferences.getAppearance());
    lookAndFeel.refreshColours();
}

void ThemeManager::set (const Appearance& appearance)
{
    if (appearance != preferences.getAppearance())
        preferences.setAppearance (appearance);

    preview (appearance);
}

void ThemeManager::preview (const Appearance& appearance)
{
    if (appearance == theme::getAppearance())
        return;

    theme::setAppearance (appearance);
    lookAndFeel.refreshColours();

    auto& desktop = juce::Desktop::getInstance();

    for (int i = desktop.getNumComponents(); --i >= 0;)
        if (auto* window = desktop.getComponent (i))
            window->sendLookAndFeelChange();

    sendChangeMessage();
}
