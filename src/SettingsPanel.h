#pragma once

#include "SettingsPages.h"

/** The content of the settings window: a list of pages, and the one chosen. Every change
    applies at once.
*/
class SettingsPanel final : public juce::Component
{
public:
    static constexpr int kWidth = 860, kHeight = 660;

    SettingsPanel (ThemeManager&, Preferences&, PlaybackSession&, UpdateChecker&, std::vector<Shortcut>);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct PageInfo
    {
        juce::String name, description;
        std::unique_ptr<widgets::SideButton> button;
        std::function<std::unique_ptr<SettingsPage>()> create;
    };

    void show (size_t page);

    std::vector<PageInfo> pages;
    size_t current = 0;
    juce::Viewport viewport;
    juce::Label description;
    juce::TooltipWindow tooltipWindow { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPanel)
};
