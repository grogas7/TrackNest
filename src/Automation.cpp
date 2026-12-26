#include "Automation.h"

#include "Routing.h"

namespace te = tracktion;

namespace
{

const juce::Identifier kShownLanes ("shownAutomationLanes");

/** Tracktion keeps the values of a VST3 plugin's parameters out of the Edit, so undoing
    has to be told what they were.
*/
class RestoreValue final : public juce::UndoableAction
{
public:
    explicit RestoreValue (te::AutomatableParameter& p)
        : plugin (p.getPlugin()), parameter (&p), value (p.getCurrentValue()) {}

    bool perform() override     { return true; }

    bool undo() override
    {
        parameter->setParameter (value, juce::sendNotification);
        return true;
    }

private:
    te::Plugin::Ptr plugin;
    te::AutomatableParameter::Ptr parameter;
    float value;
};

juce::String getLaneID (te::AutomatableParameter& parameter)
{
    return parameter.getOwnerID().toString() + "/" + parameter.paramID;
}

juce::StringArray getLaneIDs (te::AudioTrack& track)
{
    return juce::StringArray::fromLines (track.state[kShownLanes].toString());
}

} // namespace

//==============================================================================
// Read from the state and not from the curve's cached copy, which may not have caught up
// yet when a listener asks.
bool automation::isEnabled (const Parameter& parameter)
{
    return ! static_cast<bool> (parameter.getCurve().state[te::IDs::bypass]);
}

bool automation::hasPoints (const Parameter& parameter)
{
    return parameter.getCurve().getNumPoints() > 0;
}

bool automation::isControlling (const Parameter& parameter)
{
    return parameter.getCurve().getNumPoints() > 1 && isEnabled (parameter);
}

//==============================================================================
void automation::addPoint (EditCommands& commands, Parameter& parameter, te::TimePosition time, float value)
{
    auto* undoManager = &commands.getEdit().getUndoManager();
    value = parameter.getValueRange().clipValue (parameter.snapToState (value));

    const auto isFirst = ! hasPoints (parameter);
    const auto isStoredInEdit = dynamic_cast<te::ExternalPlugin*> (parameter.getPlugin()) == nullptr;

    if (isFirst && isStoredInEdit)
        commands.beginParameterChange (parameter);

    commands.perform ("Add automation point", [&]
    {
        // The curve takes the parameter over from here. Taking its value in the same step
        // means that undoing this also brings back what the user had set.
        if (isFirst)
        {
            if (! isStoredInEdit)
                undoManager->perform (new RestoreValue (parameter));

            parameter.setParameter (value, juce::sendNotification);
        }

        parameter.getCurve().addPoint (time, value, 0.0f, undoManager);
    });

    followCurves (commands.getEdit());
}

void automation::movePoint (EditCommands& commands, Parameter& parameter, int index, te::TimePosition time, float value)
{
    commands.perform ("Move automation point", [&]
    {
        parameter.getCurve().movePoint (parameter, index, time, value, false, &commands.getEdit().getUndoManager());
    });

    followCurves (commands.getEdit());
}

void automation::removePoint (EditCommands& commands, Parameter& parameter, int index)
{
    commands.perform ("Remove automation point", [&]
    {
        parameter.getCurve().removePoint (index, &commands.getEdit().getUndoManager());
    });

    followCurves (commands.getEdit());
}

void automation::setEnabled (EditCommands& commands, Parameter& parameter, bool shouldBeEnabled)
{
    // AutomationCurve::bypass leaves the undo history out, so set the same property with it.
    commands.perform (shouldBeEnabled ? "Enable automation" : "Disable automation", [&]
    {
        parameter.getCurve().state.setProperty (te::IDs::bypass, ! shouldBeEnabled, &commands.getEdit().getUndoManager());
    });

    followCurves (commands.getEdit());
}

void automation::followCurves (te::Edit& edit)
{
    const auto position = edit.getTransport().getPosition();

    for (auto* plugin : te::getAllPlugins (edit, true))
        for (auto* parameter : plugin->getAutomatableParameters())
            if (hasPoints (*parameter) && isEnabled (*parameter))
                parameter->updateToFollowCurve (position);
}

//==============================================================================
juce::Array<automation::Parameter*> automation::getMixerParameters (te::AudioTrack& track)
{
    juce::Array<Parameter*> parameters;

    if (auto* volume = track.getVolumePlugin())
    {
        parameters.add (volume->volParam.get());
        parameters.add (volume->panParam.get());
    }

    for (auto* send : routing::getSends (track))
        parameters.add (send->gain.get());

    return parameters;
}

juce::String automation::getName (Parameter& parameter)
{
    if (auto* send = dynamic_cast<te::AuxSendPlugin*> (parameter.getPlugin()))
        if (auto* destination = routing::findReturn (send->edit, send->getBusNumber()))
            return "Send to " + destination->getName();

    return parameter.getParameterName();
}

juce::Array<automation::Parameter*> automation::getShownLanes (te::AudioTrack& track)
{
    juce::Array<Parameter*> parameters;

    for (const auto& id : getLaneIDs (track))
    {
        const auto pluginID = id.upToFirstOccurrenceOf ("/", false, false);
        const auto parameterID = id.fromFirstOccurrenceOf ("/", false, false);

        // One that is not found belongs to a removed plugin, which undoing can bring back.
        for (auto* plugin : track.pluginList)
            if (plugin->itemID.toString() == pluginID)
                if (auto parameter = plugin->getAutomatableParameterByID (parameterID))
                    parameters.add (parameter.get());
    }

    return parameters;
}

bool automation::isLaneShown (te::AudioTrack& track, Parameter& parameter)
{
    return getLaneIDs (track).contains (getLaneID (parameter));
}

void automation::setLaneShown (te::AudioTrack& track, Parameter& parameter, bool shouldBeShown)
{
    auto ids = getLaneIDs (track);

    if (shouldBeShown)
        ids.addIfNotAlreadyThere (getLaneID (parameter));
    else
        ids.removeString (getLaneID (parameter));

    ids.removeEmptyStrings();
    track.state.setProperty (kShownLanes, ids.joinIntoString ("\n"), nullptr);
}
