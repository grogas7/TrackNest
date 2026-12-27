#include "MixerPanel.h"

#include "PluginChain.h"
#include "Widgets.h"

#include <algorithm>

namespace te = tracktion;

namespace
{

constexpr int kAddButtonsWidth = 84;

} // namespace

MixerPanel::MixerPanel (EditCommands& c)
    : commands (c),
      master (c, c.getEdit().getMasterVolumePlugin().get(), [&edit = c.getEdit()] { return getMasterMeasurer (edit); }),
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
        widgets::keepFocusAway (*button);
        content.addAndMakeVisible (button);
    }

    masterName.setText ("Master", juce::dontSendNotification);
    widgets::style (masterName, fonts::body().withStyle ("Semibold"), Token::text);
    masterName.setJustificationType (juce::Justification::centred);
    masterName.addMouseListener (this, false);
    addAndMakeVisible (masterName);

    masterPlugins.setTitle ("Plugins on the master");
    masterPlugins.onClick = [this]
    {
        selectMaster();

        if (onShowPlugins != nullptr)
            onShowPlugins();
    };
    widgets::keepFocusAway (masterPlugins);
    addAndMakeVisible (masterPlugins);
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

    repaint();
}

void MixerPanel::selectMaster()
{
    if (auto* channel = commands.getEdit().getMasterTrack())
        commands.setCurrentTrack (*channel);
}

void MixerPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.getEventRelativeTo (this).x >= viewport.getRight())
        selectMaster();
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

    if (auto* channel = commands.getEdit().getMasterTrack())
        ChannelStrip::describePlugins (*channel, masterPlugins);
}

void MixerPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::canvas());

    const auto strip = getLocalBounds().withLeft (viewport.getRight() + 2);
    auto* channel = commands.getEdit().getMasterTrack();
    const auto isCurrent = channel != nullptr && commands.isCurrent (*channel);
    g.setColour (isCurrent ? palette::raised().interpolatedWith (palette::selection(), 0.15f) : palette::header());
    g.fillRect (strip);
    g.setColour (palette::accent());
    g.fillRect (strip.withHeight (4));
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();
    auto right = area.removeFromRight (metrics::channelStripWidth);
    area.removeFromRight (2);
    viewport.setBounds (area);

    right.reduce (6, 6);
    masterName.setBounds (right.removeFromTop (20));
    right.removeFromTop (3);
    masterPlugins.setBounds (right.removeFromTop (20));
    right.removeFromTop (6);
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
