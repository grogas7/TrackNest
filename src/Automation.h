#pragma once

#include "EditCommands.h"

/** Automation curves on Tracktion's parameters, and which of them the timeline shows. */
namespace automation
{
    using Parameter = tracktion::AutomatableParameter;

    /** Whether a curve is setting the parameter, so that moving it by hand has no effect.
        Tracktion lets a single point follow the hand instead.
    */
    bool isControlling (const Parameter&);

    bool isEnabled (const Parameter&);
    bool hasPoints (const Parameter&);

    //==============================================================================
    // Each of these is one undo step.
    void addPoint (EditCommands&, Parameter&, tracktion::TimePosition, float value);
    void movePoint (EditCommands&, Parameter&, int index, tracktion::TimePosition, float value);
    void removePoint (EditCommands&, Parameter&, int index);
    void setEnabled (EditCommands&, Parameter&, bool);

    /** Makes the parameters show the value their curves have at the playhead. Tracktion
        does this by itself only while playing.
    */
    void followCurves (tracktion::Edit&);

    //==============================================================================
    /** Volume, pan and send levels. */
    juce::Array<Parameter*> getMixerParameters (tracktion::AudioTrack&);
    juce::String getName (Parameter&);

    /** The lanes are stored with the track but not in the undo history, as opening one
        changes nothing that can be heard.
    */
    juce::Array<Parameter*> getShownLanes (tracktion::AudioTrack&);
    bool isLaneShown (tracktion::AudioTrack&, Parameter&);
    void setLaneShown (tracktion::AudioTrack&, Parameter&, bool);
}
