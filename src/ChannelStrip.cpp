#include "ChannelStrip.h"

#include "DarkLookAndFeel.h"
#include "MidiInputs.h"
#include "PluginChain.h"
#include "Routing.h"

namespace te = tracktion;

namespace
{

constexpr int kRowHeight = 20;
constexpr int kRowGap = 4;

} // namespace

//==============================================================================
FaderSection::FaderSection (EditCommands& commands, te::VolumeAndPanPlugin* plugin, std::function<te::LevelMeasurer*()> findMeasurer)
    : fader (commands),
      pan (commands),
      meter (std::move (findMeasurer))
{
    pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pan.setPopupDisplayEnabled (true, true, nullptr);
    addAndMakeVisible (pan);

    level.setFont (fonts::caption());
    level.setColour (juce::Label::textColourId, palette::mutedText);
    level.setJustificationType (juce::Justification::centred);
    level.setBorderSize ({});
    addAndMakeVisible (level);

    fader.setSliderStyle (juce::Slider::LinearVertical);
    fader.onDisplayChange = [this] { level.setText (fader.getValueText(), juce::dontSendNotification); };
    addAndMakeVisible (fader);
    addAndMakeVisible (meter);

    if (plugin != nullptr)
    {
        fader.setParameter (plugin->volParam);
        pan.setParameter (plugin->panParam);
    }
}

void FaderSection::resized()
{
    auto area = getLocalBounds();
    pan.setBounds (area.removeFromTop (38).withSizeKeepingCentre (38, 38));
    level.setBounds (area.removeFromBottom (16));

    auto column = area.withSizeKeepingCentre (62, area.getHeight());
    fader.setBounds (column.removeFromLeft (34));

    // Between the ends of the fader's travel, so that the two line up.
    column.removeFromLeft (8);
    meter.setBounds (column.reduced (0, 5));
}

//==============================================================================
ChannelStrip::ChannelStrip (EditCommands& c, te::AudioTrack& t, std::function<void()> showPlugins)
    : commands (c),
      track (&t),
      audioInput (t),
      sends (c, t),
      fader (c, t.getVolumePlugin(), [this]() -> te::LevelMeasurer*
      {
          auto* meter = track->getLevelMeterPlugin();
          return meter != nullptr ? &meter->measurer : nullptr;
      })
{
    name.setFont (fonts::body());
    name.setJustificationType (juce::Justification::centred);
    name.setEditable (false, true);
    name.setTooltip ("Double-click to rename");
    name.setTitle ("Track name");
    name.onTextChange = [this] { commands.renameTrack (*track, name.getText()); };
    name.addMouseListener (this, false);
    addAndMakeVisible (name);

    pluginsButton.onClick = [this, showPlugins = std::move (showPlugins)]
    {
        commands.setCurrentTrack (*track);
        showPlugins();
    };

    midiInputButton.onClick = [this] { showMidiInputMenu(); };
    outputButton.onClick = [this] { showOutputMenu(); };

    midiArmButton.setTooltip ("Arm for recording MIDI, and play this track from the keyboard");
    midiArmButton.setTitle ("Arm MIDI");
    midiArmButton.setColour (juce::TextButton::buttonOnColourId, palette::record);
    midiArmButton.onClick = [this] { midiInputs::setArmed (*track, ! midiInputs::isArmed (*track)); };

    muteButton.setTooltip ("Mute");
    muteButton.setTitle ("Mute");
    muteButton.setColour (juce::TextButton::buttonOnColourId, palette::warning);
    muteButton.onClick = [this] { commands.setMuted (*track, ! track->isMuted (false)); };

    soloButton.setTooltip ("Solo");
    soloButton.setTitle ("Solo");
    soloButton.onClick = [this] { commands.setSoloed (*track, ! track->isSolo (false)); };

    for (auto* button : { &pluginsButton, &midiInputButton, &outputButton, &muteButton, &soloButton, &midiArmButton })
    {
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (button);
    }

    // A return track gets its sound from other tracks.
    addChildComponent (audioInput);

    for (auto* component : { (juce::Component*) &audioInput, (juce::Component*) &midiInputButton, (juce::Component*) &midiArmButton })
        component->setVisible (! routing::isReturn (*track));

    addAndMakeVisible (sends);
    addAndMakeVisible (fader);
    refresh();
}

void ChannelStrip::refresh()
{
    name.setText (track->getName(), juce::dontSendNotification);
    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);

    const auto plugins = pluginChain::getUserPlugins (*track);
    juce::StringArray names;

    for (auto* plugin : plugins)
        names.add (plugin->getName() + (plugin->isEnabled() ? "" : " (bypassed)"));

    pluginsButton.setButtonText (names.isEmpty() ? "No plugins"
                                                 : names[0] + (names.size() > 1 ? " +" + juce::String (names.size() - 1) : juce::String()));
    pluginsButton.setTooltip (names.isEmpty() ? "Add plugins to this track" : names.joinIntoString ("\n"));

    audioInput.refresh();
    midiArmButton.setToggleState (midiInputs::isArmed (*track), juce::dontSendNotification);

    juce::String inputName ("No MIDI in");

    for (const auto& input : midiInputs::getAll (track->edit.engine))
        if (input.id == midiInputs::getInputID (*track))
            inputName = input.name;

    midiInputButton.setButtonText (inputName);
    midiInputButton.setTitle ("MIDI input: " + inputName);
    midiInputButton.setTooltip ("MIDI input: " + inputName + ". Click to change.");

    auto* destination = track->getOutput().getDestinationTrack();
    const auto outputName = destination != nullptr ? destination->getName() : juce::String ("Master");
    outputButton.setButtonText (juce::String::charToString (0x2192) + " " + outputName);
    outputButton.setTitle ("Output: " + outputName);
    outputButton.setTooltip ("This track goes to " + outputName + ". Click to change.");

    sends.refresh();
    repaint();
}

void ChannelStrip::showMidiInputMenu()
{
    juce::PopupMenu menu;
    const auto inputs = midiInputs::getAll (track->edit.engine);
    const auto current = midiInputs::getInputID (*track);
    const auto canChange = ! track->edit.getTransport().isRecording();

    menu.addItem (1, "No MIDI input", canChange, current.isEmpty());

    for (int i = 0; i < inputs.size(); ++i)
        menu.addItem (i + 2, inputs[i].name, canChange, inputs[i].id == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (midiInputButton),
                        [safeThis = SafePointer (this), inputs] (int result)
    {
        if (safeThis != nullptr && result > 0)
            midiInputs::setInput (*safeThis->track, result > 1 ? inputs[result - 2].id : juce::String());
    });
}

void ChannelStrip::showOutputMenu()
{
    juce::PopupMenu menu;
    auto* current = track->getOutput().getDestinationTrack();
    menu.addItem (1, "Master", true, current == nullptr);

    juce::Array<te::EditItemID> ids;

    for (auto* destination : routing::getReturns (track->edit))
    {
        const auto isPossible = routing::canFeed (*track, *destination);
        ids.add (destination->itemID);
        menu.addItem (ids.size() + 1, destination->getName() + (isPossible ? "" : " (would feed back)"),
                      isPossible, destination == current);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (outputButton),
                        [safeThis = SafePointer (this), ids] (int result)
    {
        if (safeThis == nullptr || result == 0)
            return;

        auto& strip = *safeThis;
        auto* destination = result > 1 ? te::findAudioTrackForID (strip.track->edit, ids[result - 2]) : nullptr;
        strip.commands.setOutput (*strip.track, destination);
    });
}

void ChannelStrip::paint (juce::Graphics& g)
{
    const auto isCurrent = commands.getCurrentTrack() == track.get();

    g.fillAll (isCurrent ? palette::control : palette::panel);

    if (isCurrent || routing::isReturn (*track))
    {
        g.setColour (isCurrent ? palette::accent : palette::bus);
        g.fillRect (0, 0, getWidth(), 3);
    }

    g.setColour (palette::outline);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
}

void ChannelStrip::resized()
{
    auto area = getLocalBounds().reduced (6, 6);

    name.setBounds (area.removeFromTop (kRowHeight));
    area.removeFromTop (kRowGap);
    pluginsButton.setBounds (area.removeFromTop (kRowHeight));
    area.removeFromTop (kRowGap);

    // Two rows of sends in the smallest panel, more in a taller one.
    sends.setBounds (area.removeFromTop (juce::jlimit (40, 120, getHeight() / 6)));
    area.removeFromTop (kRowGap);

    auto buttons = area.removeFromBottom (kRowHeight + 2);
    muteButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (1, 0));
    soloButton.setBounds (buttons.reduced (1, 0));
    area.removeFromBottom (kRowGap);
    outputButton.setBounds (area.removeFromBottom (kRowHeight));
    area.removeFromBottom (2);

    auto midi = area.removeFromBottom (kRowHeight);
    midiArmButton.setBounds (midi.removeFromLeft (36));
    midi.removeFromLeft (3);
    midiInputButton.setBounds (midi);
    area.removeFromBottom (2);
    audioInput.setBounds (area.removeFromBottom (AudioInputControl::kHeight));
    area.removeFromBottom (kRowGap);

    fader.setBounds (area);
}

void ChannelStrip::mouseDown (const juce::MouseEvent&)
{
    commands.setCurrentTrack (*track);
}
