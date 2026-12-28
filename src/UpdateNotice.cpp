#include "UpdateNotice.h"

namespace
{

constexpr int kDownloadWidth = 80, kDismissWidth = 66;
constexpr int kButtonsWidth = kDownloadWidth + 4 + kDismissWidth + 3;
constexpr int kMargin = 10;

} // namespace

UpdateNotice::UpdateNotice (UpdateChecker& u)
    : updates (u)
{
    downloadButton.setTooltip ("Opens the page to download it from in your browser");
    downloadButton.onClick = [this] { updates.openDownloadPage(); };
    theme::setTextToken (downloadButton, Token::accent);

    dismissButton.setTooltip ("Says no more about this version");
    dismissButton.onClick = [this] { updates.dismissUpdate(); };

    for (auto* button : { &downloadButton, &dismissButton })
    {
        widgets::keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    refresh();
}

void UpdateNotice::refresh()
{
    const auto update = updates.getUpdateToAnnounce();

    if (update.has_value())
    {
        shortText = "New: v" + update->version;
        text = "Update available: v" + update->version;
        setTitle (text);
        repaint();
    }

    setVisible (update.has_value());
}

int UpdateNotice::getWidthFor (const juce::String& words)
{
    return kMargin + juce::GlyphArrangement::getStringWidthInt (juce::Font (fonts::body()), words) + kMargin + kButtonsWidth;
}

void UpdateNotice::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (palette::accent().withAlpha (0.14f));
    g.fillRoundedRectangle (area, metrics::cornerSize);
    g.setColour (palette::accent().withAlpha (0.5f));
    g.drawRoundedRectangle (area, metrics::cornerSize, 1.0f);

    const auto room = getLocalBounds().withTrimmedRight (kButtonsWidth).reduced (kMargin, 0);
    g.setColour (palette::text());
    g.setFont (fonts::body());
    g.drawText (getWidth() >= getBestWidth() ? text : shortText, room, juce::Justification::centredLeft);
}

void UpdateNotice::resized()
{
    auto area = getLocalBounds().reduced (3);
    dismissButton.setBounds (area.removeFromRight (kDismissWidth));
    area.removeFromRight (4);
    downloadButton.setBounds (area.removeFromRight (kDownloadWidth));
}
