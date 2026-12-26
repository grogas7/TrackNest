#include "AudioInputControl.h"

#include "AudioInputs.h"
#include "Widgets.h"

namespace te = tracktion;

AudioInputControl::AudioInputControl (te::AudioTrack& t)
    : track (&t),
      meter ([this] { return audioInputs::isArmed (*track) ? audioInputs::getLevelMeasurer (*track) : nullptr; })
{
    armButton.setTitle ("Arm audio");
    theme::setOnToken (armButton, Token::record);
    armButton.onClick = [this] { audioInputs::setArmed (*track, ! audioInputs::isArmed (*track)); };
    inputButton.onClick = [this] { showMenu(); };

    for (auto* button : { &armButton, &inputButton })
    {
        widgets::keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    meter.setTitle ("Input level");
    addChildComponent (meter);
    refresh();
}

void AudioInputControl::refresh()
{
    const auto inputs = audioInputs::getAll (track->edit.engine);
    const auto current = audioInputs::getInputID (*track);
    const auto isArmed = audioInputs::isArmed (*track);
    juce::String name (inputs.isEmpty() ? "No input open" : "No audio in");

    for (const auto& input : inputs)
        if (input.id == current)
            name = input.name;

    inputButton.setButtonText (name);
    inputButton.setTitle ("Audio input: " + name);

    const juce::String help (inputs.isEmpty() ? "Choose an input in the Audio device tab first." : "");
    inputButton.setTooltip (help.isNotEmpty() ? help : "Audio input: " + name + ". Click to change.");
    armButton.setTooltip (help.isNotEmpty() ? help : juce::String ("Arm for recording audio"));
    armButton.setEnabled (! inputs.isEmpty());
    armButton.setToggleState (isArmed, juce::dontSendNotification);

    if (meter.isVisible() != isArmed)
    {
        meter.setVisible (isArmed);
        resized();
    }
}

void AudioInputControl::resized()
{
    auto area = getLocalBounds();
    armButton.setBounds (area.removeFromLeft (22).withHeight (kHeight - 4));
    area.removeFromLeft (3);

    if (meter.isVisible())
    {
        // Squeezes the button a little, so that nothing around it moves.
        meter.setBounds (area.removeFromBottom (5));
        area.removeFromBottom (1);
    }

    inputButton.setBounds (area.withHeight (juce::jmin (area.getHeight(), kHeight - 4)));
}

void AudioInputControl::showMenu()
{
    auto& engine = track->edit.engine;
    const auto inputs = audioInputs::getAll (engine);
    const auto current = audioInputs::getInputID (*track);
    const auto canChange = ! track->edit.getTransport().isRecording();
    const auto device = engine.getDeviceManager().deviceManager.getAudioDeviceSetup().inputDeviceName;

    juce::PopupMenu menu;
    menu.addItem (1, "No audio input", canChange, current.isEmpty());
    menu.addSectionHeader (device.isNotEmpty() ? device : juce::String ("No input device is open"));

    for (int i = 0; i < inputs.size(); ++i)
        menu.addItem (i + 2, inputs[i].name, canChange, inputs[i].id == current);

    menu.addSeparator();
    menu.addItem (-1, "Other devices are in the Audio device tab", false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (inputButton),
                        [safeThis = SafePointer (this), inputs] (int result)
    {
        if (safeThis != nullptr && result > 0)
            audioInputs::setInput (*safeThis->track, result > 1 ? inputs[result - 2].id : juce::String());
    });
}
