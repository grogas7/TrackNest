#pragma once

#include "TimelineScale.h"

/** Draws one clip. TrackArea places it and handles the mouse. */
class ClipComponent final : public juce::Component
{
public:
    ClipComponent (tracktion::Clip&, const TimelineScale&);

    tracktion::Clip& getClip() const                        { return *clip; }

    /** The position to draw, which differs from the clip's own during a drag. */
    void setShownPosition (tracktion::ClipPosition);
    void setAppearance (bool isSelected, bool isSilent);

    /** Call when the clip may be using another audio file. */
    void refreshSource();

    void paint (juce::Graphics&) override;

private:
    juce::Colour getColour() const;
    void drawMissing (juce::Graphics&, juce::Rectangle<int>);
    void drawWaveform (juce::Graphics&, juce::Rectangle<int>);
    void drawNotes (juce::Graphics&, juce::Rectangle<int>, tracktion::MidiClip&);

    tracktion::Clip::Ptr clip;
    const TimelineScale& scale;
    tracktion::ClipPosition shownPosition;
    bool isSelected = false, isSilent = false, isOffline = false;

    // Reads the file on a background thread, and repaints this as it goes.
    std::unique_ptr<tracktion::SmartThumbnail> thumbnail;
    juce::File shownFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClipComponent)
};
