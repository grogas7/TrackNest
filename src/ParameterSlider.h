#pragma once

#include "EditCommands.h"

/** A slider that follows and sets one of Tracktion's parameters. A whole drag is one
    undo step, for the parameters Tracktion keeps in the undo history.

    While automation controls the parameter, the slider follows it and cannot be moved.
*/
class ParameterSlider final : public juce::Slider,
                              private tracktion::AutomatableParameter::Listener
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

    void currentValueChanged (tracktion::AutomatableParameter&) override    { refresh(); }
    void curveHasChanged (tracktion::AutomatableParameter&) override        { refresh(); }

    EditCommands& commands;
    tracktion::Plugin::Ptr plugin;      // A parameter does not keep its plugin alive.
    tracktion::AutomatableParameter::Ptr parameter;
    bool isDragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterSlider)
};
