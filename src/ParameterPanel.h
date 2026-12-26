#pragma once

#include "EditCommands.h"

/** Lists a plugin's automatable parameters, each with a slider that follows and
    sets Tracktion's parameter object.
*/
class ParameterPanel final : public juce::Component,
                             private juce::ListBoxModel
{
public:
    explicit ParameterPanel (EditCommands&);

    /** Shows this plugin's parameters, or none. */
    void setPlugin (tracktion::Plugin*);

    void resized() override;

private:
    class Row;

    int getNumRows() override;
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int, bool, juce::Component*) override;

    EditCommands& commands;
    juce::ReferenceCountedArray<tracktion::AutomatableParameter> parameters;
    juce::Label title;
    juce::ListBox list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterPanel)
};
