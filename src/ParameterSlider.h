#pragma once

#include "EditCommands.h"

/** A slider that follows and sets one of Tracktion's parameters. A whole drag is one
    undo step.

    While automation controls the parameter, the slider follows it and cannot be moved, unless
    automation is being written. Moving it while playing then changes the automation.
*/
class ParameterSlider final : public juce::Slider,
                              private tracktion::AutomatableParameter::Listener,
                              private tracktion::AutomationRecordManager::Listener
{
public:
    explicit ParameterSlider (EditCommands&);
    ~ParameterSlider() override;

    /** Null for none. */
    void setParameter (tracktion::AutomatableParameter::Ptr);
    tracktion::AutomatableParameter* getParameter() const       { return parameter.get(); }

    /** The value as the parameter describes it, such as "-6.0 dB". */
    juce::String getValueText() const;

    /** Called when the value shown changes, whatever changed it. */
    std::function<void()> onDisplayChange;

    juce::String getTextFromValue (double) override             { return getValueText(); }

private:
    void refresh();
    void beginDrag();
    void endDrag();

    void currentValueChanged (tracktion::AutomatableParameter&) override    { refresh(); }
    void curveHasChanged (tracktion::AutomatableParameter&) override        { refresh(); }
    void automationModeChanged() override                                   { refresh(); }

    EditCommands& commands;
    tracktion::Plugin::Ptr plugin;      // A parameter does not keep its plugin alive.
    tracktion::AutomatableParameter::Ptr parameter;
    bool isDragging = false;
    float valueBeforeDrag = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterSlider)
};
