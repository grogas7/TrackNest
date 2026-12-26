#include "TrackHeader.h"

#include "Automation.h"
#include "DarkLookAndFeel.h"
#include "MidiInputs.h"
#include "PluginChain.h"
#include "Routing.h"

namespace te = tracktion;

TrackHeader::TrackHeader (EditCommands& c, te::AudioTrack& t, std::function<void()> showPlugins)
    : commands (c),
      track (&t),
      audioInput (t),
      gain (c)
{
    name.setFont (fonts::body());
    name.setEditable (false, true);
    name.setTooltip ("Double-click to rename");
    name.setTitle ("Track name");
    name.onTextChange = [this] { commands.renameTrack (*track, name.getText()); };
    name.addMouseListener (this, false);
    addAndMakeVisible (name);

    muteButton.setTooltip ("Mute");
    muteButton.setTitle ("Mute");
    muteButton.setColour (juce::TextButton::buttonOnColourId, palette::warning);
    muteButton.onClick = [this] { commands.setMuted (*track, ! track->isMuted (false)); };

    soloButton.setTooltip ("Solo");
    soloButton.setTitle ("Solo");
    soloButton.onClick = [this] { commands.setSoloed (*track, ! track->isSolo (false)); };

    midiArmButton.setTooltip ("Arm for recording MIDI, and play this track from the keyboard");
    midiArmButton.setTitle ("Arm MIDI");
    midiArmButton.setColour (juce::TextButton::buttonOnColourId, palette::record);
    midiArmButton.onClick = [this]
    {
        commands.setCurrentTrack (*track);
        midiInputs::setArmed (*track, ! midiInputs::isArmed (*track));
    };

    automationButton.setTooltip ("Show automation lanes");
    automationButton.setTitle ("Automation");
    automationButton.onClick = [this] { showAutomationMenu(); };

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
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (button);
    }

    gain.setSliderStyle (juce::Slider::LinearHorizontal);
    gain.onDisplayChange = [this] { gainText.setText (gain.getValueText(), juce::dontSendNotification); };
    addAndMakeVisible (gain);

    // A return track gets its sound from other tracks.
    addChildComponent (audioInput);
    audioInput.setVisible (! routing::isReturn (*track));
    midiArmButton.setVisible (! routing::isReturn (*track));

    gainText.setFont (fonts::caption());
    gainText.setColour (juce::Label::textColourId, palette::mutedText);
    gainText.setJustificationType (juce::Justification::centredRight);
    gainText.setBorderSize ({});
    gainText.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (gainText);

    if (auto* plugin = track->getVolumePlugin())
        gain.setParameter (plugin->volParam);

    refresh();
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

    const auto isAutomated = [this]
    {
        for (auto* plugin : track->pluginList)
            for (auto* parameter : plugin->getAutomatableParameters())
                if (automation::hasPoints (*parameter))
                    return true;

        return false;
    };

    automationButton.setToggleState (isAutomated(), juce::dontSendNotification);
    repaint();
}

void TrackHeader::showAutomationMenu()
{
    auto offered = std::make_shared<juce::ReferenceCountedArray<te::AutomatableParameter>>();

    // The ones with a lane are ticked. A star marks those with points, shown or not.
    const auto addItem = [&] (juce::PopupMenu& menu, te::AutomatableParameter& parameter)
    {
        offered->add (&parameter);
        menu.addItem (offered->size(), automation::getName (parameter) + (automation::hasPoints (parameter) ? " *" : ""),
                      true, automation::isLaneShown (*track, parameter));
    };

    juce::PopupMenu menu;

    for (auto* parameter : automation::getMixerParameters (*track))
        addItem (menu, *parameter);

    for (auto* plugin : pluginChain::getUserPlugins (*track))
    {
        constexpr int perMenu = 30;
        const auto parameters = pluginChain::getParameters (*plugin);
        juce::PopupMenu pluginMenu;

        for (int start = 0; start < parameters.size(); start += perMenu)
        {
            const auto end = juce::jmin (start + perMenu, parameters.size());
            juce::PopupMenu part;

            for (int i = start; i < end; ++i)
                addItem (parameters.size() > perMenu ? part : pluginMenu, *parameters[i]);

            if (parameters.size() > perMenu)
                pluginMenu.addSubMenu (juce::String (start + 1) + " to " + juce::String (end), part);
        }

        menu.addSubMenu (plugin->getName(), pluginMenu, ! parameters.isEmpty());
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (automationButton),
                        [safeThis = SafePointer (this), offered] (int result)
    {
        if (safeThis == nullptr || result == 0)
            return;

        auto& parameter = *(*offered)[result - 1];
        automation::setLaneShown (*safeThis->track, parameter, ! automation::isLaneShown (*safeThis->track, parameter));
    });
}

void TrackHeader::paint (juce::Graphics& g)
{
    const auto isCurrent = commands.getCurrentTrack() == track.get();

    g.fillAll (isCurrent ? palette::control : palette::panel);

    if (isCurrent || routing::isReturn (*track))
    {
        g.setColour (isCurrent ? palette::accent : palette::bus);
        g.fillRect (0, 0, 3, getHeight());
    }

    g.setColour (palette::outline);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
}

void TrackHeader::resized()
{
    constexpr int gap = 2;
    auto area = getLocalBounds().reduced (metrics::gap, 4);

    auto top = area.removeFromTop (20);
    removeButton.setBounds (top.removeFromRight (20));
    name.setBounds (top);
    area.removeFromTop (gap);

    auto buttons = area.removeFromTop (20);

    for (auto* button : { &muteButton, &soloButton, &automationButton })
    {
        button->setBounds (buttons.removeFromLeft (28));
        buttons.removeFromLeft (4);
    }

    pluginsButton.setBounds (buttons.removeFromLeft (52));
    area.removeFromTop (gap);

    auto inputs = area.removeFromTop (AudioInputControl::kHeight);
    midiArmButton.setBounds (inputs.removeFromRight (46));
    inputs.removeFromRight (4);
    audioInput.setBounds (inputs);
    area.removeFromTop (gap);

    gainText.setBounds (area.removeFromRight (56));
    gain.setBounds (area.removeFromTop (18));
}

void TrackHeader::mouseDown (const juce::MouseEvent&)
{
    commands.setCurrentTrack (*track);
}
