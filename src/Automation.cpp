#include "Automation.h"

#include "Routing.h"

#include <algorithm>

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

juce::StringArray getLaneIDs (te::Track& track)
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

bool automation::hasPoints (te::Track& track)
{
    auto parameters = getMixerParameters (track);

    for (auto* plugin : track.pluginList)
        parameters.addArray (plugin->getAutomatableParameters());

    return std::any_of (parameters.begin(), parameters.end(), [] (auto* parameter) { return hasPoints (*parameter); });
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
void automation::setWriteMode (te::Edit& edit, WriteMode mode)
{
    const auto trackMode = mode == WriteMode::off ? te::AutomationMode::read
                         : mode == WriteMode::touch ? te::AutomationMode::touch : te::AutomationMode::latch;

    // Tracktion has one switch for all, and a mode for each track. Neither is something to undo.
    const auto setMode = [value = juce::VariantConverter<te::AutomationMode>::toVar (trackMode)] (te::Track& track)
    {
        track.state.setProperty (te::IDs::automationMode, value, nullptr);
    };

    for (auto* track : te::getAudioTracks (edit))
        setMode (*track);

    if (auto* master = edit.getMasterTrack())
        setMode (*master);

    edit.getAutomationRecordManager().setWritingAutomation (mode != WriteMode::off);
}

automation::WriteMode automation::getWriteMode (te::Edit& edit)
{
    auto* master = isWriting (edit) ? edit.getMasterTrack() : nullptr;

    if (master == nullptr)
        return WriteMode::off;

    switch (master->automationMode.get())
    {
        case te::AutomationMode::touch:     return WriteMode::touch;
        case te::AutomationMode::latch:
        case te::AutomationMode::write:     return WriteMode::latch;
        case te::AutomationMode::read:      break;
    }

    return WriteMode::off;
}

//==============================================================================
juce::Array<te::Track*> automation::getChannels (te::Edit& edit)
{
    juce::Array<te::Track*> channels;

    if (auto* master = edit.getMasterTrack())
        channels.add (master);

    for (auto* track : te::getAudioTracks (edit))
        channels.add (track);

    return channels;
}

te::Track* automation::getTrack (Parameter& parameter)
{
    if (auto* track = parameter.getTrack())
        return track;

    return parameter.getEdit().getMasterTrack();
}

juce::Array<automation::Parameter*> automation::getMixerParameters (te::Track& track)
{
    juce::Array<Parameter*> parameters;
    auto* audioTrack = dynamic_cast<te::AudioTrack*> (&track);
    auto* volume = audioTrack != nullptr ? audioTrack->getVolumePlugin() : track.edit.getMasterVolumePlugin().get();

    if (volume != nullptr)
    {
        parameters.add (volume->volParam.get());
        parameters.add (volume->panParam.get());
    }

    if (audioTrack != nullptr)
        for (auto* send : routing::getSends (*audioTrack))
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

juce::Array<automation::Parameter*> automation::getShownLanes (te::Track& track)
{
    juce::Array<Parameter*> parameters;
    auto plugins = track.pluginList.getPlugins();

    // The master's fader is not in its list.
    if (track.isMasterTrack())
        plugins.add (track.edit.getMasterVolumePlugin().get());

    for (const auto& id : getLaneIDs (track))
    {
        const auto pluginID = id.upToFirstOccurrenceOf ("/", false, false);
        const auto parameterID = id.fromFirstOccurrenceOf ("/", false, false);

        // One that is not found belongs to a removed plugin, which undoing can bring back.
        for (auto* plugin : plugins)
            if (plugin->itemID.toString() == pluginID)
                if (auto parameter = plugin->getAutomatableParameterByID (parameterID))
                    parameters.add (parameter.get());
    }

    return parameters;
}

bool automation::isLaneShown (te::Track& track, Parameter& parameter)
{
    return getLaneIDs (track).contains (getLaneID (parameter));
}

void automation::setLaneShown (te::Track& track, Parameter& parameter, bool shouldBeShown)
{
    auto ids = getLaneIDs (track);

    if (shouldBeShown)
        ids.addIfNotAlreadyThere (getLaneID (parameter));
    else
        ids.removeString (getLaneID (parameter));

    ids.removeEmptyStrings();
    track.state.setProperty (kShownLanes, ids.joinIntoString ("\n"), nullptr);
}
