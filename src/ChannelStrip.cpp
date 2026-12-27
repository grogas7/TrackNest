#include "ChannelStrip.h"

#include "DarkLookAndFeel.h"
#include "MidiInputs.h"
#include "PluginChain.h"
#include "Routing.h"
#include "TrackColourMenu.h"
#include "TrackColours.h"
#include "Widgets.h"

namespace te = tracktion;

namespace
{

constexpr int kRowHeight = 20;
constexpr int kRowGap = 3;
constexpr int kMinHeightForKnobAbove = 130;
constexpr int kLowStripHeight = 310;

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

    widgets::style (level, fonts::digits (12.5f), Token::text);
    level.setJustificationType (juce::Justification::centred);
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

void FaderSection::paint (juce::Graphics& g)
{
    g.setColour (palette::well());
    g.fillRoundedRectangle (level.getBounds().toFloat(), metrics::cornerSize);
}

void FaderSection::resized()
{
    auto area = getLocalBounds();

    // In a low panel, the knob goes beside the fader to leave it some travel.
    const auto isLow = getHeight() < kMinHeightForKnobAbove;

    if (isLow)
        pan.setBounds (area.removeFromRight (28).withTrimmedBottom (20).withSizeKeepingCentre (28, 28));
    else
        pan.setBounds (area.removeFromTop (34).withSizeKeepingCentre (34, 34));

    level.setBounds (area.removeFromBottom (18).withSizeKeepingCentre (juce::jmin (area.getWidth(), 72), 18));
    area.removeFromBottom (2);

    auto column = area.withSizeKeepingCentre (juce::jmin (70, area.getWidth()), area.getHeight());
    fader.setBounds (column.removeFromLeft (48));

    // Between the ends of the fader's travel, so that the two line up. The light for clipping
    // sticks out at the top.
    column.removeFromLeft (8);
    meter.setBounds (column.withTrimmedTop (DarkLookAndFeel::kFaderCapRadius - 4).withTrimmedBottom (DarkLookAndFeel::kFaderCapRadius));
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
    widgets::style (name, fonts::body().withStyle ("Semibold"), Token::text);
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
    theme::setOnToken (midiArmButton, Token::record);
    midiArmButton.onClick = [this] { midiInputs::setArmed (*track, ! midiInputs::isArmed (*track)); };

    muteButton.setTooltip ("Mute");
    muteButton.setTitle ("Mute");
    theme::setOnToken (muteButton, Token::warning);
    muteButton.onClick = [this] { commands.setMuted (*track, ! track->isMuted (false)); };

    soloButton.setTooltip ("Solo");
    soloButton.setTitle ("Solo");
    soloButton.onClick = [this] { commands.setSoloed (*track, ! track->isSolo (false)); };

    for (auto* button : { &pluginsButton, &midiInputButton, &outputButton, &muteButton, &soloButton, &midiArmButton })
    {
        widgets::keepFocusAway (*button);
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

void ChannelStrip::describePlugins (te::Track& track, juce::TextButton& button)
{
    const auto plugins = pluginChain::getUserPlugins (track);
    juce::StringArray names;

    for (auto* plugin : plugins)
        names.add (plugin->getName() + (plugin->isEnabled() ? "" : " (bypassed)"));

    theme::setTextToken (button, names.isEmpty() ? Token::mutedText : Token::text);
    button.setButtonText (names.isEmpty() ? "No plugins"
                                          : names[0] + (names.size() > 1 ? " +" + juce::String (names.size() - 1) : juce::String()));
    button.setTooltip (names.isEmpty() ? "Add plugins to this track" : names.joinIntoString ("\n"));
}

void ChannelStrip::refresh()
{
    name.setText (track->getName(), juce::dontSendNotification);
    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);

    describePlugins (*track, pluginsButton);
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
    const auto isCurrent = commands.isCurrent (*track);
    const auto colour = trackColours::get (*track);
    const auto background = isCurrent ? palette::raised().interpolatedWith (palette::selection(), 0.15f) : palette::panel();

    g.fillAll (background);

    // The name sits on the track's colour, as it does on its clips.
    const auto top = getLocalBounds().withTrimmedRight (2).withHeight (30);
    g.setGradientFill ({ background.interpolatedWith (colour, 0.38f), 0.0f, 4.0f, background, 0.0f, 30.0f, false });
    g.fillRect (top);
    g.setColour (colour);
    g.fillRect (top.withHeight (4));

    g.setColour (palette::canvas());
    g.fillRect (getLocalBounds().removeFromRight (2));
}

void ChannelStrip::resized()
{
    auto area = getLocalBounds().withTrimmedRight (2).reduced (6, 6);

    name.setBounds (area.removeFromTop (kRowHeight));
    area.removeFromTop (kRowGap);
    pluginsButton.setBounds (area.removeFromTop (kRowHeight));
    area.removeFromTop (kRowGap);

    // One row of sends in the lowest panel, more in a higher one. The rest can be scrolled to.
    sends.setBounds (area.removeFromTop (getHeight() < kLowStripHeight ? 20 : juce::jlimit (40, 120, getHeight() / 9)));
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

void ChannelStrip::mouseDown (const juce::MouseEvent& e)
{
    commands.setCurrentTrack (*track);

    if (e.mods.isPopupMenu())
        showTrackColourMenu (commands, *track, name);
}
