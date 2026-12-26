#include "ParameterSlider.h"

#include "Automation.h"

ParameterSlider::ParameterSlider (EditCommands& c)
    : commands (c)
{
    // Works in the 0 to 1 range every parameter has. For a level, that is the position
    // of a fader, which gives the useful range the most room.
    setRange (0.0, 1.0);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setScrollWheelEnabled (false);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);

    onDragStart = [this] { beginDrag(); };
    onDragEnd = [this]
    {
        if (std::exchange (isDragging, false))
            parameter->parameterChangeGestureEnd();
    };

    onValueChange = [this]
    {
        if (parameter == nullptr)
            return;

        const auto newValue = (float) getValue();

        // Not every change is part of a drag: a screen reader sets the value directly.
        if (! isDragging)
            commands.beginParameterChange (*parameter);

        parameter->setNormalisedParameter (newValue, juce::sendNotification);
    };

    setEnabled (false);
}

ParameterSlider::~ParameterSlider()
{
    // Without telling onDisplayChange, as what it updates may be gone already.
    if (parameter != nullptr)
        parameter->removeListener (this);
}

void ParameterSlider::setParameter (tracktion::AutomatableParameter::Ptr newParameter)
{
    if (parameter == newParameter)
        return;

    if (parameter != nullptr)
        parameter->removeListener (this);

    isDragging = false;
    parameter = std::move (newParameter);
    plugin = parameter != nullptr ? parameter->getPlugin() : nullptr;

    if (parameter != nullptr)
    {
        parameter->addListener (this);
        setTitle (parameter->getParameterName());

        const auto standard = parameter->getDefaultValue();
        setDoubleClickReturnValue (standard.has_value(),
                                   standard.has_value() ? parameter->valueRange.convertTo0to1 (*standard) : 0.0);
    }

    refresh();
}

void ParameterSlider::beginDrag()
{
    if (parameter == nullptr)
        return;

    isDragging = true;
    commands.beginParameterChange (*parameter);
    parameter->parameterChangeGestureBegin();
}

void ParameterSlider::refresh()
{
    const auto isAutomated = parameter != nullptr && automation::isControlling (*parameter);
    setEnabled (parameter != nullptr && ! isAutomated);
    setTooltip (isAutomated ? "Follows its automation. Switch that off in its lane to move this by hand." : juce::String());

    if (parameter != nullptr)
        setValue (parameter->getCurrentNormalisedValue(), juce::dontSendNotification);

    updateText();

    if (onDisplayChange != nullptr)
        onDisplayChange();
}

juce::String ParameterSlider::getValueText() const
{
    return parameter != nullptr ? parameter->getCurrentValueAsStringWithLabel() : juce::String();
}
