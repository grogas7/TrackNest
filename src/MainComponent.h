#pragma once

#include "DevicePanel.h"
#include "PlaybackSession.h"
#include "PluginPanel.h"
#include "TrackView.h"
#include "TransportBar.h"

/** Transport bar across the top and device panel on the right. The rest is the track
    view, with its plugins underneath.
*/
class MainComponent final : public juce::Component
{
public:
    explicit MainComponent (PlaybackSession&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    TransportBar transportBar;
    DevicePanel devicePanel;
    TrackView trackView;
    PluginPanel pluginPanel;
    juce::TooltipWindow tooltipWindow { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
