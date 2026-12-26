#include "ParameterPanel.h"

#include "DarkLookAndFeel.h"

namespace te = tracktion;

//==============================================================================
/** One parameter. The list reuses rows as it scrolls, so a row can be moved from
    one parameter to another.
*/
class ParameterPanel::Row final : public juce::Component,
                                  private te::AutomatableParameter::Listener
{
public:
    Row()
    {
        name.setColour (juce::Label::textColourId, palette::text);
        value.setColour (juce::Label::textColourId, palette::mutedText);
        value.setJustificationType (juce::Justification::centredRight);

        for (auto* label : { &name, &value })
        {
            label->setFont (fonts::caption());
            label->setBorderSize ({});
            addAndMakeVisible (label);
        }

        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setScrollWheelEnabled (false);

        // Tracktion passes the value on to the plugin. The gesture calls tell it, and
        // the plugin, where one drag starts and ends.
        slider.onValueChange = [this] { parameter->setNormalisedParameter ((float) slider.getValue(), juce::sendNotification); };
        slider.onDragStart = [this] { parameter->parameterChangeGestureBegin(); };
        slider.onDragEnd = [this] { parameter->parameterChangeGestureEnd(); };
        addAndMakeVisible (slider);
    }

    ~Row() override
    {
        setParameter (nullptr);
    }

    void setParameter (te::AutomatableParameter::Ptr newParameter)
    {
        if (parameter == newParameter)
            return;

        if (parameter != nullptr)
            parameter->removeListener (this);

        parameter = std::move (newParameter);

        if (parameter != nullptr)
        {
            parameter->addListener (this);
            name.setText (parameter->getParameterName(), juce::dontSendNotification);
            slider.setRange (0.0, 1.0);
            slider.setTitle (parameter->getParameterName());
            refresh();
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 0);
        name.setBounds (area.removeFromLeft (area.getWidth() * 2 / 5));
        value.setBounds (area.removeFromRight (area.getWidth() * 2 / 5));
        slider.setBounds (area.reduced (6, 0));
    }

private:
    void refresh()
    {
        slider.setValue (parameter->getCurrentNormalisedValue(), juce::dontSendNotification);
        value.setText (parameter->getCurrentValueAsStringWithLabel(), juce::dontSendNotification);
    }

    // Reached for every change, whether made here, in the plugin's own window or by
    // the plugin itself. Tracktion delivers it on the message thread.
    void currentValueChanged (te::AutomatableParameter&) override    { refresh(); }
    void curveHasChanged (te::AutomatableParameter&) override        {}

    te::AutomatableParameter::Ptr parameter;
    juce::Label name, value;
    juce::Slider slider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Row)
};

//==============================================================================
ParameterPanel::ParameterPanel()
{
    title.setFont (fonts::caption());
    title.setColour (juce::Label::textColourId, palette::mutedText);
    addAndMakeVisible (title);

    list.setModel (this);
    list.setRowHeight (28);
    list.setColour (juce::ListBox::backgroundColourId, palette::background);
    list.setTitle ("Parameters");
    addAndMakeVisible (list);

    setPlugin (nullptr);
}

void ParameterPanel::setPlugin (te::ExternalPlugin* plugin)
{
    parameters.clear();

    if (plugin == nullptr)
    {
        title.setText ("No plugin selected", juce::dontSendNotification);
    }
    else
    {
        for (auto* parameter : plugin->getAutomatableParameters())
        {
            // Tracktion's own dry and wet levels, which are not the plugin's.
            if (parameter != plugin->dryGain.get() && parameter != plugin->wetGain.get())
                parameters.add (parameter);
        }

        title.setText (plugin->getName() + ": " + juce::String (parameters.size()) + " parameters",
                       juce::dontSendNotification);
    }

    list.updateContent();
    list.scrollToEnsureRowIsOnscreen (0);
}

void ParameterPanel::resized()
{
    auto area = getLocalBounds();
    title.setBounds (area.removeFromTop (30).withTrimmedLeft (6));
    list.setBounds (area);
}

int ParameterPanel::getNumRows()
{
    return parameters.size();
}

juce::Component* ParameterPanel::refreshComponentForRow (int index, bool, juce::Component* existing)
{
    std::unique_ptr<juce::Component> owned (existing);

    if (! juce::isPositiveAndBelow (index, parameters.size()))
        return nullptr;

    if (dynamic_cast<Row*> (owned.get()) == nullptr)
        owned = std::make_unique<Row>();

    static_cast<Row*> (owned.get())->setParameter (parameters[index]);
    return owned.release();
}
