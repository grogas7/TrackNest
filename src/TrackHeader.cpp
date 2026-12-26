#include "TrackHeader.h"

#include "DarkLookAndFeel.h"

namespace te = tracktion;

TrackHeader::TrackHeader (EditCommands& c, te::AudioTrack& t, std::function<void()> showPlugins)
    : commands (c),
      track (&t)
{
    if (auto* plugin = track->getVolumePlugin())
        volume = plugin->volParam;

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

    for (juce::Button* button : { (juce::Button*) &muteButton, (juce::Button*) &soloButton,
                                  (juce::Button*) &pluginsButton, (juce::Button*) &removeButton })
    {
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (button);
    }

    // The slider works in fader positions, which give the useful range the most room.
    gain.setSliderStyle (juce::Slider::LinearHorizontal);
    gain.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    gain.setRange (0.0, 1.0);
    gain.setDoubleClickReturnValue (true, te::decibelsToVolumeFaderPosition (0.0f));
    gain.setScrollWheelEnabled (false);
    gain.setTitle ("Gain");
    gain.setEnabled (volume != nullptr);
    gain.onDragStart = [this] { commands.beginGainChange (*track); volume->parameterChangeGestureBegin(); };
    gain.onDragEnd = [this] { volume->parameterChangeGestureEnd(); };
    gain.onValueChange = [this] { volume->setParameter ((float) gain.getValue(), juce::sendNotification); };
    addAndMakeVisible (gain);

    gainText.setFont (fonts::caption());
    gainText.setColour (juce::Label::textColourId, palette::mutedText);
    gainText.setJustificationType (juce::Justification::centredRight);
    gainText.setBorderSize ({});
    gainText.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (gainText);

    if (volume != nullptr)
        volume->addListener (this);

    refresh();
}

TrackHeader::~TrackHeader()
{
    if (volume != nullptr)
        volume->removeListener (this);
}

void TrackHeader::refresh()
{
    name.setText (track->getName(), juce::dontSendNotification);
    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);

    const auto numPlugins = track->pluginList.getPluginsOfType<te::ExternalPlugin>().size();
    pluginsButton.setButtonText ("FX " + juce::String (numPlugins));
    pluginsButton.setToggleState (numPlugins > 0, juce::dontSendNotification);

    refreshGain();
    repaint();
}

void TrackHeader::refreshGain()
{
    if (volume == nullptr)
        return;

    gain.setValue (volume->getCurrentValue(), juce::dontSendNotification);
    gainText.setText (juce::Decibels::toString (te::volumeFaderPositionToDB (volume->getCurrentValue()), 1, -90.0f),
                      juce::dontSendNotification);
}

void TrackHeader::paint (juce::Graphics& g)
{
    const auto isCurrent = commands.getCurrentTrack() == track.get();

    g.fillAll (isCurrent ? palette::control : palette::panel);

    if (isCurrent)
    {
        g.setColour (palette::accent);
        g.fillRect (0, 0, 3, getHeight());
    }

    g.setColour (palette::outline);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
}

void TrackHeader::resized()
{
    auto area = getLocalBounds().reduced (metrics::gap, 6);

    auto top = area.removeFromTop (24);
    removeButton.setBounds (top.removeFromRight (20).withSizeKeepingCentre (20, 20));
    name.setBounds (top);

    area.removeFromTop (2);
    auto buttons = area.removeFromTop (22);
    muteButton.setBounds (buttons.removeFromLeft (28));
    buttons.removeFromLeft (4);
    soloButton.setBounds (buttons.removeFromLeft (28));
    buttons.removeFromLeft (4);
    pluginsButton.setBounds (buttons.removeFromLeft (52));

    area.removeFromTop (2);
    gainText.setBounds (area.removeFromRight (56));
    gain.setBounds (area.removeFromTop (20));
}

void TrackHeader::mouseDown (const juce::MouseEvent&)
{
    commands.setCurrentTrack (*track);
}
