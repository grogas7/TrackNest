#pragma once

#include "LevelMeter.h"

/** Chooses a track's audio input and arms it, and shows the level coming in while it is
    armed. The track headers and the mixer share it.
*/
class AudioInputControl final : public juce::Component
{
public:
    static constexpr int kHeight = 24;

    explicit AudioInputControl (tracktion::AudioTrack&);

    /** Updates everything from the track. */
    void refresh();

    void resized() override;

private:
    void showMenu();

    tracktion::AudioTrack::Ptr track;
    juce::TextButton armButton { "R" }, inputButton;
    LevelMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioInputControl)
};
