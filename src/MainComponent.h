#pragma once

#include "DevicePanel.h"
#include "PlaybackSession.h"
#include "TrackView.h"
#include "TransportBar.h"

/** Transport bar across the top, device panel on the right, track view in the rest. */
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
    juce::TooltipWindow tooltipWindow { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
