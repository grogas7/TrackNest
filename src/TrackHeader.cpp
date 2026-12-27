#include "TrackHeader.h"

#include "Automation.h"
#include "AutomationMenu.h"
#include "MidiInputs.h"
#include "PluginChain.h"
#include "Routing.h"
#include "TrackColourMenu.h"
#include "TrackColours.h"
#include "Widgets.h"

namespace te = tracktion;

TrackHeader::TrackHeader (EditCommands& c, te::AudioTrack& t, std::function<void()> showPlugins)
    : commands (c),
      track (&t),
      audioInput (t),
      gain (c)
{
    addAndMakeVisible (colourStrip);

    widgets::style (name, fonts::body().withStyle ("Semibold"), Token::text);
    name.setEditable (false, true);
    name.setTooltip ("Double-click to rename");
    name.setTitle ("Track name");
    name.onTextChange = [this] { commands.renameTrack (*track, name.getText()); };
    name.addMouseListener (this, false);
    addAndMakeVisible (name);

    muteButton.setTooltip ("Mute");
    muteButton.setTitle ("Mute");
    theme::setOnToken (muteButton, Token::warning);
    muteButton.onClick = [this] { commands.setMuted (*track, ! track->isMuted (false)); };

    soloButton.setTooltip ("Solo");
    soloButton.setTitle ("Solo");
    soloButton.onClick = [this] { commands.setSoloed (*track, ! track->isSolo (false)); };

    midiArmButton.setTooltip ("Arm for recording MIDI, and play this track from the keyboard");
    midiArmButton.setTitle ("Arm MIDI");
    theme::setOnToken (midiArmButton, Token::record);
    midiArmButton.onClick = [this]
    {
        commands.setCurrentTrack (*track);
        midiInputs::setArmed (*track, ! midiInputs::isArmed (*track));
    };

    automationButton.setTooltip ("Show automation lanes");
    automationButton.setIconToken (Token::secondaryText);
    automationButton.setIconProportion (0.72f);
    removeButton.setIconToken (Token::mutedText);
    automationButton.onClick = [this] { showAutomationMenu (*track, automationButton); };

    pluginsButton.setTooltip ("Show this track's plugins");
    pluginsButton.onClick = [this, showPlugins = std::move (showPlugins)]
    {
        commands.setCurrentTrack (*track);
        showPlugins();
    };

    // Removing a track deletes this header, so let the click finish first.
    removeButton.onClick = [this]
    {
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer (this)]
        {
            if (safeThis != nullptr)
                safeThis->commands.removeTrack (*safeThis->track);
        });
    };

    for (juce::Button* button : { (juce::Button*) &muteButton, (juce::Button*) &soloButton, (juce::Button*) &midiArmButton,
                                  (juce::Button*) &automationButton, (juce::Button*) &pluginsButton, (juce::Button*) &removeButton })
    {
        widgets::keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    gain.setSliderStyle (juce::Slider::LinearHorizontal);
    gain.onDisplayChange = [this] { gainText.setText (gain.getValueText(), juce::dontSendNotification); };
    addAndMakeVisible (gain);

    // A return track gets its sound from other tracks.
    addChildComponent (audioInput);
    audioInput.setVisible (! routing::isReturn (*track));
    midiArmButton.setVisible (! routing::isReturn (*track));

    widgets::style (gainText, fonts::digits (12.0f), Token::secondaryText);
    gainText.setJustificationType (juce::Justification::centredRight);
    gainText.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (gainText);

    if (auto* plugin = track->getVolumePlugin())
        gain.setParameter (plugin->volParam);

    setStripShown (true);
    refresh();
}

void TrackHeader::setStripShown (bool shouldBeShown)
{
    isStripShown = shouldBeShown;

    for (auto* button : { &muteButton, &soloButton, &pluginsButton })
        button->setVisible (! isStripShown);

    resized();
}

void TrackHeader::refresh()
{
    name.setText (track->getName(), juce::dontSendNotification);
    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);

    audioInput.refresh();
    midiArmButton.setToggleState (midiInputs::isArmed (*track), juce::dontSendNotification);

    const auto numPlugins = pluginChain::getUserPlugins (*track).size();
    pluginsButton.setButtonText ("FX " + juce::String (numPlugins));
    pluginsButton.setToggleState (numPlugins > 0, juce::dontSendNotification);

    automationButton.setToggleState (automation::hasPoints (*track), juce::dontSendNotification);
    repaint();
}

void TrackHeader::paint (juce::Graphics& g)
{
    const auto isCurrent = commands.isCurrent (*track);

    g.fillAll (isCurrent ? palette::raised().interpolatedWith (palette::selection(), 0.15f) : palette::header());
    g.setColour (palette::canvas());
    g.fillRect (getLocalBounds().removeFromBottom (2));
    g.setColour (palette::border());
    g.fillRect (getLocalBounds().removeFromRight (1));

    // In place of the inputs, which it does not have.
    if (routing::isReturn (*track))
    {
        g.setColour (palette::bus());
        auto row = audioInput.getBounds().withRight (midiArmButton.getRight()).withHeight (20);
        icons::draw (g, icons::returnTrack(), row.removeFromLeft (20).toFloat(), 13.0f);
        g.setColour (palette::secondaryText());
        g.setFont (fonts::caption());
        g.drawText ("Return, fed by sends", row.withTrimmedLeft (4), juce::Justification::centredLeft);
    }
}

void TrackHeader::ColourStrip::paint (juce::Graphics& g)
{
    const auto colour = trackColours::get (*header.track);
    g.setColour (isMouseOver() ? colour.brighter (0.4f) : colour);
    g.fillRect (getLocalBounds().withWidth (isMouseOver() ? getWidth() : getWidth() - 3).withTrimmedBottom (2));
}

void TrackHeader::ColourStrip::mouseDown (const juce::MouseEvent&)
{
    header.commands.setCurrentTrack (*header.track);
    showTrackColourMenu (header.commands, *header.track, *this);
}

void TrackHeader::resized()
{
    auto area = getLocalBounds().withTrimmedBottom (2);
    colourStrip.setBounds (area.removeFromLeft (9).withBottom (getHeight()));
    area.reduce (5, 4);

    auto top = area.removeFromTop (20);
    removeButton.setBounds (top.removeFromRight (18).withSizeKeepingCentre (18, 18));
    top.removeFromRight (1);
    automationButton.setBounds (top.removeFromRight (22).withSizeKeepingCentre (22, 20));
    top.removeFromRight (3);

    if (! isStripShown)
    {
        soloButton.setBounds (top.removeFromRight (22).reduced (0, 1));
        top.removeFromRight (2);
        muteButton.setBounds (top.removeFromRight (22).reduced (0, 1));
        top.removeFromRight (4);
    }

    name.setBounds (top.withTrimmedLeft (3));
    area.removeFromTop (4);

    auto inputs = area.removeFromTop (AudioInputControl::kHeight);
    midiArmButton.setBounds (inputs.removeFromRight (42).withHeight (20));
    inputs.removeFromRight (4);
    audioInput.setBounds (inputs);
    area.removeFromTop (2);

    auto bottom = area.removeFromTop (16);

    if (! isStripShown)
    {
        pluginsButton.setBounds (bottom.removeFromLeft (40));
        bottom.removeFromLeft (4);
    }

    bottom.removeFromRight (2);
    gainText.setBounds (bottom.removeFromRight (62));
    gain.setBounds (bottom);
}

void TrackHeader::mouseDown (const juce::MouseEvent& e)
{
    commands.setCurrentTrack (*track);

    if (e.mods.isPopupMenu())
        showTrackColourMenu (commands, *track, colourStrip);
}
