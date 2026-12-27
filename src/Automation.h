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

    /** Whether anything on the track is automated. */
    bool hasPoints (tracktion::Track&);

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
    /** How moving a control while playing is recorded.

        Touch writes for as long as the control is held, then goes back to the curve that was
        there. Latch carries on with the last value until playback stops.
    */
    enum class WriteMode { off, touch, latch };

    /** For the whole project, the master and tracks added later included. Not saved with it. */
    void setWriteMode (tracktion::Edit&, WriteMode);
    WriteMode getWriteMode (tracktion::Edit&);

    /** Quick enough for faders to ask each time they move. */
    inline bool isWriting (tracktion::Edit& edit)       { return edit.getAutomationRecordManager().isWritingAutomation(); }

    //==============================================================================
    // Here too, a track can be the master.

    /** All that can have lanes: the master first, then the tracks. */
    juce::Array<tracktion::Track*> getChannels (tracktion::Edit&);

    /** The track a parameter belongs to. Tracktion says none for the master's fader. */
    tracktion::Track* getTrack (Parameter&);

    /** Volume, pan and send levels. */
    juce::Array<Parameter*> getMixerParameters (tracktion::Track&);
    juce::String getName (Parameter&);

    /** The lanes are stored with the track but not in the undo history, as opening one
        changes nothing that can be heard.
    */
    juce::Array<Parameter*> getShownLanes (tracktion::Track&);
    bool isLaneShown (tracktion::Track&, Parameter&);
    void setLaneShown (tracktion::Track&, Parameter&, bool);
}
