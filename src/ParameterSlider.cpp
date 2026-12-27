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
    onDragEnd = [this] { endDrag(); };

    onValueChange = [this]
    {
        if (parameter == nullptr)
            return;

        const auto newValue = (float) getValue();

        // Not every change is part of a drag: a screen reader sets the value directly.
        const auto isSingleChange = ! isDragging;

        if (isSingleChange)
            beginDrag();

        parameter->setNormalisedParameter (newValue, juce::sendNotification);

        if (isSingleChange)
            endDrag();
    };

    commands.getEdit().getAutomationRecordManager().addListener (this);
    setEnabled (false);
}

ParameterSlider::~ParameterSlider()
{
    commands.getEdit().getAutomationRecordManager().removeListener (this);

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
    valueBeforeDrag = parameter->getCurrentExplicitValue();
    commands.beginParameterChange (*parameter);

    // So that what is about to be written can be seen.
    if (auto& edit = commands.getEdit(); edit.getTransport().isPlaying() && automation::isWriting (edit))
        if (auto* track = automation::getTrack (*parameter))
            automation::setLaneShown (*track, *parameter, true);

    parameter->parameterChangeGestureBegin();
}

void ParameterSlider::endDrag()
{
    if (! std::exchange (isDragging, false))
        return;

    parameter->parameterChangeGestureEnd();
    commands.endParameterChange (*parameter, valueBeforeDrag);

    // Moved while stopped, it goes back to where its curve has it.
    if (auto& edit = commands.getEdit(); ! edit.getTransport().isPlaying() && automation::isControlling (*parameter))
        automation::followCurves (edit);
}

void ParameterSlider::refresh()
{
    const auto isAutomated = parameter != nullptr && automation::isControlling (*parameter)
                          && ! automation::isWriting (commands.getEdit());
    setEnabled (parameter != nullptr && ! isAutomated);
    setTooltip (isAutomated ? "Follows its automation. To move this by hand, write automation while playing, or switch the automation off in its lane." : juce::String());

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
