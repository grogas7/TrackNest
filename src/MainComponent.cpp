#include "MainComponent.h"

#include "DarkLookAndFeel.h"

MainComponent::MainComponent (PlaybackSession& session)
    : transportBar (session.getEdit(), [&session] { session.togglePlayback(); }),
      devicePanel (session.getAudioDevice()),
      trackView (session.getTrack()),
      pluginPanel (session)
{
    addAndMakeVisible (transportBar);
    addAndMakeVisible (devicePanel);
    addAndMakeVisible (trackView);
    addAndMakeVisible (pluginPanel);

    // Opaque and filled below, so nothing behind the window can ever show through.
    setOpaque (true);
    setSize (1280, 720);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    transportBar.setBounds (area.removeFromTop (56));
    devicePanel.setBounds (area.removeFromRight (300));
    trackView.setBounds (area.removeFromTop (130));
    pluginPanel.setBounds (area);
}
