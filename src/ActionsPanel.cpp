#include "ActionsPanel.h"

#include "CommandIDs.h"
#include "TrackColours.h"
#include "Widgets.h"

namespace te = tracktion;

namespace
{

constexpr int kInfoHeight = 84;
constexpr int kTitleHeight = 28;
constexpr int kActionHeight = 25;

struct ActionInfo
{
    int command;
    juce::Path (*icon)();
    bool isEssential;       // Still there with the simplified interface.
};

struct GroupInfo
{
    const char* title;
    std::vector<ActionInfo> actions;
};

const std::vector<GroupInfo>& getGroups()
{
    using namespace commandIDs;

    static const std::vector<GroupInfo> groups
    {
        { "Project", { { newProject, icons::file, true }, { openProject, icons::folder, true }, { saveProject, icons::save, true },
                       { saveProjectAs, icons::save, false } } },
        { "Insert", { { importAudio, icons::waveform, true }, { insertMidiClip, icons::notes, true }, { insertTone, icons::tone, false } } },
        { "Tracks", { { addTrack, icons::plus, true }, { addReturnTrack, icons::returnTrack, false }, { removeTrack, icons::minus, false } } },
        { "Clips", { { splitClips, icons::split, true }, { duplicateClips, icons::duplicate, true }, { cutClips, icons::cut, false },
                     { copyClips, icons::copy, false }, { pasteClips, icons::paste, false }, { deleteClips, icons::bin, true },
                     { toggleSnap, icons::magnet, false } } },
        { "Transport", { { returnToStart, icons::toStart, false }, { toggleRecord, icons::record, false },
                         { toggleMetronome, icons::metronome, false }, { toggleWriteAutomation, icons::automation, false } } },
        { "View", { { zoomIn, icons::plus, false }, { zoomOut, icons::minus, false }, { toggleMixer, icons::mixer, false },
                    { togglePianoRoll, icons::pianoRoll, false }, { toggleKeyboard, icons::keyboard, false } } },
        { "App", { { editSettings, icons::settings, true }, { quitApp, icons::exit, false } } }
    };

    return groups;
}

} // namespace

//==============================================================================
class ActionsPanel::Action final : public juce::Button
{
public:
    Action (juce::ApplicationCommandManager& m, const ActionInfo& a)
        : Button (m.getNameOfCommand (a.command)),
          manager (m),
          action (a),
          icon (a.icon())
    {
        setCommandToTrigger (&manager, action.command, false);
        widgets::keepFocusAway (*this);

        if (const auto keys = manager.getKeyMappings()->getKeyPressesAssignedToCommand (action.command); ! keys.isEmpty())
            shortcut = widgets::describe (keys[0]);
    }

    bool isEssential() const        { return action.isEssential; }

    /** Whether it can be done now changes with the selection, the clipboard and much else. */
    void refresh()
    {
        juce::ApplicationCommandInfo status (action.command);

        if (manager.getTargetForCommand (action.command, status) != nullptr)
        {
            setEnabled ((status.flags & juce::ApplicationCommandInfo::isDisabled) == 0);
            setToggleState ((status.flags & juce::ApplicationCommandInfo::isTicked) != 0, juce::dontSendNotification);
        }
    }

    void paintButton (juce::Graphics& g, bool isHighlighted, bool isDown) override
    {
        auto area = getLocalBounds().reduced (6, 0);

        if ((isHighlighted || isDown) && isEnabled())
        {
            g.setColour (isDown ? palette::selection() : palette::hover());
            g.fillRoundedRectangle (area.toFloat().reduced (0.0f, 1.0f), metrics::cornerSize);
        }

        const auto alpha = isEnabled() ? 1.0f : 0.4f;
        area.reduce (8, 0);
        g.setColour ((getToggleState() ? palette::accent() : palette::secondaryText()).withMultipliedAlpha (alpha));
        icons::draw (g, icon, area.removeFromLeft (16).toFloat(), 14.0f);
        area.removeFromLeft (9);

        g.setFont (fonts::caption());
        g.setColour (palette::mutedText().withMultipliedAlpha (alpha));
        const auto width = shortcut.isEmpty() ? 0 : juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), shortcut) + 4;
        g.drawText (shortcut, area.removeFromRight (width), juce::Justification::centredRight);

        g.setFont (fonts::body());
        g.setColour (palette::text().withMultipliedAlpha (alpha));
        g.drawText (getButtonText(), area, juce::Justification::centredLeft);
    }

private:
    juce::ApplicationCommandManager& manager;
    const ActionInfo action;
    juce::Path icon;
    juce::String shortcut;
};

//==============================================================================
/** The name of the project, and a few facts about it. */
class ActionsPanel::Info final : public juce::Component
{
public:
    explicit Info (PlaybackSession& s) : session (s)
    {
        setTitle ("Project information");
        refresh();
    }

    void refresh()
    {
        auto& edit = session.getEdit();
        const auto numTracks = te::getAudioTracks (edit).size();
        const auto length = juce::roundToInt (edit.getLength().inSeconds());

        const juce::String newDetails = juce::String (numTracks) + (numTracks == 1 ? " track" : " tracks") + "  |  "
                                      + juce::String (length / 60) + ":" + juce::String (length % 60).paddedLeft ('0', 2) + " long";

        auto* current = session.getCommands().getCurrentChannel();
        const auto newTrack = current != nullptr ? current->getName() : juce::String ("No track");
        const auto newColour = current != nullptr ? trackColours::get (*current) : palette::mutedText();

        if (details != newDetails || name != session.getProjectName() || track != newTrack || trackColour != newColour)
        {
            details = newDetails;
            name = session.getProjectName();
            track = newTrack;
            trackColour = newColour;
            setDescription (name + ", " + details + ". Current track: " + track);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        widgets::drawCard (g, getLocalBounds());
        auto area = getLocalBounds().reduced (10, 6);

        g.setColour (palette::text());
        g.setFont (fonts::title());
        g.drawText (name, area.removeFromTop (24), juce::Justification::centredLeft);

        g.setColour (palette::secondaryText());
        g.setFont (fonts::caption());
        g.drawText (details, area.removeFromTop (18), juce::Justification::centredLeft);

        area.removeFromTop (4);
        auto row = area.removeFromTop (18);
        g.setColour (trackColour);
        g.fillRoundedRectangle (row.removeFromLeft (4).toFloat().reduced (0.0f, 2.0f), 2.0f);
        g.setColour (palette::text());
        g.drawText (track, row.withTrimmedLeft (8), juce::Justification::centredLeft);
    }

private:
    PlaybackSession& session;
    juce::String name, details, track;
    juce::Colour trackColour;
};

//==============================================================================
ActionsPanel::ActionsPanel (juce::ApplicationCommandManager& m, PlaybackSession& s)
    : commandManager (m),
      session (s),
      info (std::make_unique<Info> (s))
{
    addAndMakeVisible (*info);

    hideButton.setIconToken (Token::mutedText);
    hideButton.setCommandToTrigger (&commandManager, commandIDs::toggleActions, false);

    // The command would tick it, as the panel is showing whenever this can be seen.
    hideButton.setOnToken (Token::mutedText);
    addAndMakeVisible (hideButton);

    for (const auto& group : getGroups())
    {
        auto* added = groups.add (new Group());
        added->title = group.title;

        for (const auto& action : group.actions)
            content.addAndMakeVisible (added->actions.add (new Action (commandManager, action)));
    }

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    timerCallback();
    startTimerHz (5);
}

ActionsPanel::~ActionsPanel() = default;

void ActionsPanel::timerCallback()
{
    if (! isVisible())
        return;

    info->refresh();

    for (auto* group : groups)
        for (auto* action : group->actions)
            action->refresh();
}

void ActionsPanel::lookAndFeelChanged()
{
    layOutGroups();
}

void ActionsPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
    widgets::drawSectionTitle (g, "Actions", getLocalBounds().removeFromTop (30).withTrimmedLeft (14));
}

void ActionsPanel::resized()
{
    auto area = getLocalBounds();
    hideButton.setBounds (area.removeFromTop (30).removeFromRight (30).reduced (4));
    info->setBounds (area.removeFromTop (kInfoHeight - 6).reduced (8, 0));
    area.removeFromTop (4);
    viewport.setBounds (area);
    layOutGroups();
}

void ActionsPanel::layOutGroups()
{
    const auto isSimplified = theme::getAppearance().isSimplified;
    int height = 0;

    for (const auto pass : { 0, 1 })
    {
        // The second time, the scroll bar's width is known.
        const auto width = viewport.getWidth() - (pass == 1 && height > viewport.getHeight() ? viewport.getScrollBarThickness() : 0);
        height = 0;

        for (auto* group : groups)
        {
            group->y = height;
            auto y = height + kTitleHeight;
            auto numShown = 0;

            for (auto* action : group->actions)
            {
                const auto isShown = action->isEssential() || ! isSimplified;
                action->setVisible (isShown);

                if (! isShown)
                    continue;

                action->setBounds (0, y, width, kActionHeight);
                y += kActionHeight;
                ++numShown;
            }

            if (numShown > 0)
                height = y + 6;
            else
                group->y = -1;
        }

        content.setSize (juce::jmax (0, width), height + 8);
    }

    content.repaint();
}

void ActionsPanel::Content::paint (juce::Graphics& g)
{
    for (auto* group : panel.groups)
    {
        if (group->y < 0)
            continue;

        const auto row = getLocalBounds().withY (group->y).withHeight (kTitleHeight).reduced (14, 0);
        g.setColour (palette::border());
        g.fillRect (row.withHeight (1).withY (group->y + 2));
        g.setFont (fonts::section());
        g.setColour (palette::mutedText());
        g.drawText (group->title.toUpperCase(), row.withTrimmedTop (4), juce::Justification::centredLeft);
    }
}
