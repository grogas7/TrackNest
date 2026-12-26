#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Shows one audio track and its clips as plain blocks. Display only: waveforms
    and editing belong to a later milestone.
*/
class TrackView final : public juce::Component
{
public:
    explicit TrackView (tracktion::AudioTrack&);

    void paint (juce::Graphics&) override;

private:
    tracktion::AudioTrack::Ptr track;
    tracktion::LambdaValueTreeAllEventListener trackListener;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackView)
};
