#include "ParameterPanel.h"

#include "Automation.h"
#include "DarkLookAndFeel.h"
#include "ParameterSlider.h"
#include "PluginChain.h"

namespace te = tracktion;

//==============================================================================
/** One parameter. The list reuses rows as it scrolls, so a row can be moved from
    one parameter to another.
*/
class ParameterPanel::Row final : public juce::Component
{
public:
    explicit Row (EditCommands& commands)
        : slider (commands)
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
        slider.onDisplayChange = [this] { value.setText (slider.getValueText(), juce::dontSendNotification); };
        addAndMakeVisible (slider);

        automationButton.setTooltip ("Show or hide its automation lane");
        automationButton.setTitle ("Automation");
        automationButton.setWantsKeyboardFocus (false);
        automationButton.setMouseClickGrabsKeyboardFocus (false);
        automationButton.onClick = [this]
        {
            if (auto* parameter = slider.getParameter())
                if (auto* track = dynamic_cast<te::AudioTrack*> (parameter->getTrack()))
                    automation::setLaneShown (*track, *parameter, ! automation::isLaneShown (*track, *parameter));
        };
        addAndMakeVisible (automationButton);
    }

    void setParameter (te::AutomatableParameter::Ptr parameter)
    {
        name.setText (parameter != nullptr ? parameter->getParameterName() : juce::String(), juce::dontSendNotification);
        slider.setParameter (std::move (parameter));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 0);
        automationButton.setBounds (area.removeFromRight (22).withSizeKeepingCentre (22, 20));
        area.removeFromRight (6);
        name.setBounds (area.removeFromLeft (area.getWidth() * 2 / 5));
        value.setBounds (area.removeFromRight (area.getWidth() * 2 / 5));
        slider.setBounds (area.reduced (6, 0));
    }

private:
    juce::Label name, value;
    ParameterSlider slider;
    juce::TextButton automationButton { "A" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Row)
};

//==============================================================================
ParameterPanel::ParameterPanel (EditCommands& c)
    : commands (c)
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

void ParameterPanel::setPlugin (te::Plugin* plugin)
{
    parameters.clear();

    if (plugin == nullptr)
    {
        title.setText ("No plugin selected", juce::dontSendNotification);
    }
    else
    {
        for (auto* parameter : pluginChain::getParameters (*plugin))
            parameters.add (parameter);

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
        owned = std::make_unique<Row> (commands);

    static_cast<Row*> (owned.get())->setParameter (parameters[index]);
    return owned.release();
}
