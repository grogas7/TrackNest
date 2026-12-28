#include "TopBar.h"

#include "CommandIDs.h"

//==============================================================================
class TopBar::ProjectTab final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    ProjectTab (PlaybackSession& s, ProjectCommands& p) : session (s), projects (p)     { refresh(); }

    void refresh()
    {
        const auto file = session.getProjectFile();
        setTitle ("Project: " + projects.getTitle());
        setTooltip (file == juce::File() ? juce::String ("Not saved yet") : file.getFullPathName());
        repaint();
    }

    int getBestWidth() const
    {
        return juce::GlyphArrangement::getStringWidthInt (juce::Font (fonts::body()), session.getProjectName()) + 58;
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds();
        g.setColour (palette::selection());
        g.fillRoundedRectangle (area.withTrimmedTop (4).withHeight (getHeight() + 4).toFloat(), metrics::cardCornerSize);

        const auto isModified = projects.getTitle() != session.getProjectName();
        area = area.withTrimmedTop (4).reduced (10, 0);
        g.setColour (palette::onSelection());
        icons::draw (g, icons::track(), area.removeFromLeft (16).toFloat(), 15.0f);
        area.removeFromLeft (8);

        if (const auto mark = area.removeFromRight (12).toFloat(); isModified)
            g.fillEllipse (mark.withSizeKeepingCentre (7.0f, 7.0f));

        g.setFont (fonts::body());
        g.drawText (session.getProjectName(), area, juce::Justification::centredLeft);
    }

private:
    PlaybackSession& session;
    ProjectCommands& projects;
};

//==============================================================================
TopBar::TopBar (juce::ApplicationCommandManager& commandManager, juce::MenuBarModel& menus, PlaybackSession& session, ProjectCommands& p,
                UpdateChecker& u)
    : projects (p),
      updates (u),
      menuBar (&menus),
      projectTab (std::make_unique<ProjectTab> (session, p)),
      updateNotice (u)
{
    addAndMakeVisible (menuBar);
    addAndMakeVisible (*projectTab);
    addChildComponent (updateNotice);

    const auto connect = [&] (IconButton& button, int command)
    {
        // This also keeps the button in step with whether the panel is shown.
        button.setCommandToTrigger (&commandManager, command, true);
        button.setIconToken (Token::secondaryText);
        button.setIconProportion (0.62f);
        addAndMakeVisible (button);
    };

    connect (actionsButton, commandIDs::toggleActions);
    connect (mixerButton, commandIDs::toggleMixer);
    connect (pianoRollButton, commandIDs::togglePianoRoll);
    connect (keyboardButton, commandIDs::toggleKeyboard);
    connect (browserButton, commandIDs::toggleBrowser);
    connect (settingsButton, commandIDs::editSettings);

    projects.addChangeListener (this);
    updates.addChangeListener (this);
    lookAndFeelChanged();
}

TopBar::~TopBar()
{
    updates.removeChangeListener (this);
    projects.removeChangeListener (this);
    menuBar.setModel (nullptr);
}

void TopBar::lookAndFeelChanged()
{
    // The picture shows which side the panel is on.
    const auto isBrowserOnLeft = theme::getAppearance().browserOnLeft;
    actionsButton.setIcon (isBrowserOnLeft ? icons::rightPanel() : icons::leftPanel());
    browserButton.setIcon (isBrowserOnLeft ? icons::leftPanel() : icons::rightPanel());
    resized();
}

void TopBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    projectTab->refresh();
    updateNotice.refresh();
    resized();
}

void TopBar::paint (juce::Graphics& g)
{
    g.fillAll (palette::header());
    g.setColour (palette::border());
    g.fillRect (getLocalBounds().removeFromBottom (1));
}

void TopBar::resized()
{
    auto area = getLocalBounds().withTrimmedBottom (1);
    area.removeFromLeft (6);
    menuBar.setBounds (area.removeFromLeft (336));
    area.removeFromLeft (10);

    auto buttons = area.removeFromRight (6 * 32 + 26).withTrimmedRight (8).withSizeKeepingCentre (6 * 32 + 18, 26);

    const auto isBrowserOnLeft = theme::getAppearance().browserOnLeft;

    for (auto* button : { isBrowserOnLeft ? &browserButton : &actionsButton, &mixerButton, &pianoRollButton, &keyboardButton,
                          isBrowserOnLeft ? &actionsButton : &browserButton, &settingsButton })
    {
        // The settings are not a panel, so they stand a little apart.
        if (button == &settingsButton)
            buttons.removeFromLeft (10);

        button->setBounds (buttons.removeFromLeft (30));
        buttons.removeFromLeft (2);
    }

    area.removeFromRight (12);

    // The project's name comes first. In a small window the notice has fewer words.
    if (updateNotice.isVisible())
    {
        const auto hasRoom = area.getWidth() - projectTab->getBestWidth() - 12 >= updateNotice.getBestWidth();
        updateNotice.setBounds (area.removeFromRight (hasRoom ? updateNotice.getBestWidth() : updateNotice.getSmallestWidth())
                                    .withSizeKeepingCentre (hasRoom ? updateNotice.getBestWidth() : updateNotice.getSmallestWidth(), 26));
        area.removeFromRight (12);
    }

    projectTab->setBounds (area.removeFromLeft (juce::jlimit (0, juce::jmax (0, area.getWidth()), projectTab->getBestWidth())));
}
