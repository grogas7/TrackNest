#include "TrackStrip.h"

#include "PluginChain.h"
#include "TrackColours.h"
#include "Widgets.h"

#include <algorithm>

namespace te = tracktion;

namespace
{

constexpr int kSlotHeight = 20;
constexpr int kSlotGap = 2;
constexpr int kNumRows = 3;

} // namespace

//==============================================================================
/** One plugin. Click to see the track's plugins, double-click for the plugin's own window. */
class TrackStrip::Slot final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    Slot (TrackStrip& s, te::Plugin& p) : strip (s), plugin (&p)        { refresh(); }

    te::Plugin& getPlugin() const       { return *plugin; }

    void refresh()
    {
        const auto name = plugin->getName();
        setTitle ("Plugin: " + name);
        setTooltip (name + (plugin->isMissing() ? " is missing" : plugin->isEnabled() ? "" : " is bypassed")
                    + ". Double-click to open its window.");
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto isOn = plugin->isEnabled() && ! plugin->isMissing();
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (isMouseOver() ? palette::hover() : palette::raised());
        g.fillRoundedRectangle (bounds, metrics::cornerSize);
        g.setColour (palette::border());
        g.drawRoundedRectangle (bounds, metrics::cornerSize, 1.0f);

        auto area = getLocalBounds().reduced (6, 0);
        const auto light = area.removeFromLeft (6).toFloat().withSizeKeepingCentre (5.0f, 5.0f);
        g.setColour (plugin->isMissing() ? palette::warning() : isOn ? palette::accent() : palette::border());
        g.fillEllipse (light);

        area.removeFromLeft (4);
        g.setColour (isOn ? palette::text() : palette::mutedText());
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (plugin->getName(), area, juce::Justification::centredLeft, 1, 0.85f);
    }

    void mouseEnter (const juce::MouseEvent&) override          { repaint(); }
    void mouseExit (const juce::MouseEvent&) override           { repaint(); }
    void mouseDown (const juce::MouseEvent&) override           { strip.callForThisTrack (strip.onShowPlugins); }
    void mouseDoubleClick (const juce::MouseEvent&) override    { plugin->showWindowExplicitly(); }

private:
    TrackStrip& strip;
    te::Plugin::Ptr plugin;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Slot)
};

//==============================================================================
TrackStrip::TrackStrip (EditCommands& c, te::AudioTrack& t)
    : commands (c),
      track (&t),
      meter ([this]() -> te::LevelMeasurer*
      {
          auto* plugin = track->getLevelMeterPlugin();
          return plugin != nullptr ? &plugin->measurer : nullptr;
      })
{
    addButton.setIconToken (Token::mutedText);
    addButton.setTooltip ("Add a plugin to this track");
    addButton.onClick = [this] { callForThisTrack (onAddPlugin); };
    moreButton.onClick = [this] { callForThisTrack (onShowPlugins); };

    muteButton.setTooltip ("Mute");
    muteButton.setTitle ("Mute");
    theme::setOnToken (muteButton, Token::warning);
    muteButton.onClick = [this] { commands.setMuted (*track, ! track->isMuted (false)); };

    soloButton.setTooltip ("Solo");
    soloButton.setTitle ("Solo");
    soloButton.onClick = [this] { commands.setSoloed (*track, ! track->isSolo (false)); };

    for (juce::Button* button : { (juce::Button*) &addButton, (juce::Button*) &moreButton, (juce::Button*) &muteButton, (juce::Button*) &soloButton })
    {
        widgets::keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    addAndMakeVisible (meter);
    refresh();
}

TrackStrip::~TrackStrip() = default;

void TrackStrip::callForThisTrack (const std::function<void()>& callback)
{
    commands.setCurrentTrack (*track);

    if (callback != nullptr)
        callback();
}

void TrackStrip::refresh()
{
    const auto plugins = pluginChain::getUserPlugins (*track);

    if (! std::equal (plugins.begin(), plugins.end(), slots.begin(), slots.end(),
                      [] (auto* plugin, auto* slot) { return &slot->getPlugin() == plugin; }))
    {
        slots.clear();

        for (auto* plugin : plugins)
            addAndMakeVisible (slots.add (new Slot (*this, *plugin)));

        resized();
    }

    for (auto* slot : slots)
        slot->refresh();

    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);
    repaint();
}

void TrackStrip::paint (juce::Graphics& g)
{
    const auto isCurrent = commands.getCurrentTrack() == track.get();

    g.fillAll (isCurrent ? palette::raised().interpolatedWith (palette::selection(), 0.15f) : palette::header());
    g.setColour (palette::border());
    g.fillRect (getLocalBounds().removeFromLeft (1));
    g.setColour (trackColours::get (*track));
    g.fillRect (getLocalBounds().removeFromRight (3));
    g.setColour (palette::canvas());
    g.fillRect (getLocalBounds().removeFromBottom (2));
}

void TrackStrip::resized()
{
    auto area = getLocalBounds().withTrimmedBottom (2).withTrimmedRight (3).reduced (6, 5);

    auto buttons = area.removeFromRight (24);
    muteButton.setBounds (buttons.removeFromTop (buttons.getHeight() / 2).withTrimmedBottom (1));
    soloButton.setBounds (buttons.withTrimmedTop (1));
    area.removeFromRight (6);
    meter.setBounds (area.removeFromRight (11));
    area.removeFromRight (6);

    // The last row is for adding one, or for how many more there are.
    const auto numShown = juce::jmin (slots.size(), slots.size() > kNumRows ? kNumRows - 1 : kNumRows);

    for (int i = 0; i < slots.size(); ++i)
    {
        slots[i]->setVisible (i < numShown);

        if (i < numShown)
        {
            slots[i]->setBounds (area.removeFromTop (kSlotHeight));
            area.removeFromTop (kSlotGap);
        }
    }

    moreButton.setVisible (slots.size() > numShown);
    moreButton.setButtonText ("+" + juce::String (slots.size() - numShown) + " more");
    moreButton.setBounds (area.withHeight (kSlotHeight));
    addButton.setVisible (slots.size() < kNumRows);
    addButton.setBounds (area.removeFromTop (kSlotHeight));
}

void TrackStrip::mouseDown (const juce::MouseEvent&)
{
    commands.setCurrentTrack (*track);
}
