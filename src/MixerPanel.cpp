#include "MixerPanel.h"

#include "DarkLookAndFeel.h"

#include <algorithm>

namespace te = tracktion;

namespace
{

constexpr int kAddButtonsWidth = 84;

} // namespace

MixerPanel::MixerPanel (EditCommands& c)
    : commands (c),
      master (c, c.getEdit().getMasterVolumePlugin().get(), [&edit = c.getEdit()]() -> te::LevelMeasurer*
      {
          auto* context = edit.getCurrentPlaybackContext();
          return context != nullptr ? &context->masterLevels : nullptr;
      }),
      watcher (c.getEdit(), [this] { refresh(); })
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);

    addTrackButton.onClick = [this] { commands.addTrack(); };
    addReturnButton.onClick = [this] { commands.addReturnTrack(); };
    addReturnButton.setTooltip ("Add a track that others can send to, for shared effects or grouping");

    for (auto* button : { &addTrackButton, &addReturnButton })
    {
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        content.addAndMakeVisible (button);
    }

    masterName.setText ("Master", juce::dontSendNotification);
    masterName.setFont (fonts::body());
    masterName.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (masterName);
    addAndMakeVisible (master);

    commands.addChangeListener (this);
    commands.getEdit().engine.getDeviceManager().addChangeListener (this);
    refresh();
}

MixerPanel::~MixerPanel()
{
    commands.getEdit().engine.getDeviceManager().removeChangeListener (this);
    commands.removeChangeListener (this);
}

void MixerPanel::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    // The inputs that tracks can use have changed.
    if (source != &commands)
    {
        refresh();
        return;
    }

    for (auto* strip : strips)
        strip->repaint();
}

void MixerPanel::refresh()
{
    const auto tracks = commands.getTracks();

    const auto isUnchanged = tracks.size() == strips.size()
                          && std::equal (tracks.begin(), tracks.end(), strips.begin(),
                                         [] (auto* track, auto* strip) { return &strip->getTrack() == track; });

    if (! isUnchanged)
    {
        strips.clear();

        for (auto* track : tracks)
            content.addAndMakeVisible (strips.add (new ChannelStrip (commands, *track, [this]
            {
                if (onShowPlugins != nullptr)
                    onShowPlugins();
            })));

        layOutStrips();
    }

    for (auto* strip : strips)
        strip->refresh();
}

void MixerPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
    g.setColour (palette::outline);
    g.fillRect (viewport.getRight(), 0, 2, getHeight());
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();
    auto right = area.removeFromRight (metrics::channelStripWidth);
    area.removeFromRight (2);
    viewport.setBounds (area);

    right.reduce (6, 6);
    masterName.setBounds (right.removeFromTop (20));
    master.setBounds (right);

    layOutStrips();
}

void MixerPanel::layOutStrips()
{
    const auto width = strips.size() * metrics::channelStripWidth + kAddButtonsWidth;
    const auto needsScrollBar = width > viewport.getWidth();

    content.setSize (juce::jmax (width, 1), viewport.getHeight() - (needsScrollBar ? viewport.getScrollBarThickness() : 0));

    for (int i = 0; i < strips.size(); ++i)
        strips[i]->setBounds (i * metrics::channelStripWidth, 0, metrics::channelStripWidth, content.getHeight());

    auto buttons = content.getLocalBounds().withLeft (strips.size() * metrics::channelStripWidth).withWidth (kAddButtonsWidth).reduced (6);
    addTrackButton.setBounds (buttons.removeFromTop (24));
    buttons.removeFromTop (4);
    addReturnButton.setBounds (buttons.removeFromTop (24));
}
