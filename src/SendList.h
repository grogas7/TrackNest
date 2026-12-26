#pragma once

#include "ParameterSlider.h"

/** A track's sends, one level each, and a button to add more. Scrolls if they do not fit. */
class SendList final : public juce::Component
{
public:
    SendList (EditCommands&, tracktion::AudioTrack&);
    ~SendList() override;

    /** Updates everything from the track. */
    void refresh();

    void resized() override;

private:
    class Row;

    void showAddMenu();

    EditCommands& commands;
    tracktion::AudioTrack::Ptr track;

    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<Row> rows;
    juce::TextButton addButton { "+ Send" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SendList)
};
