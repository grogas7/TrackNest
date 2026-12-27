#include "PluginChain.h"

namespace te = tracktion;

bool pluginChain::isUserPlugin (const te::Plugin& plugin)
{
    return dynamic_cast<const te::ExternalPlugin*> (&plugin) != nullptr
        || dynamic_cast<const te::FourOscPlugin*> (&plugin) != nullptr;
}

juce::Array<te::Plugin*> pluginChain::getUserPlugins (te::Track& track)
{
    juce::Array<te::Plugin*> plugins;

    for (auto* plugin : track.pluginList)
        if (isUserPlugin (*plugin))
            plugins.add (plugin);

    return plugins;
}

te::Plugin* pluginChain::getInstrument (te::Track& track)
{
    for (auto* plugin : getUserPlugins (track))
        if (plugin->isSynth())
            return plugin;

    return nullptr;
}

juce::Array<te::AutomatableParameter*> pluginChain::getParameters (te::Plugin& plugin)
{
    auto parameters = plugin.getAutomatableParameters();

    if (auto* external = dynamic_cast<te::ExternalPlugin*> (&plugin))
        parameters.removeIf ([external] (auto* p) { return p == external->dryGain.get() || p == external->wetGain.get(); });

    return parameters;
}

void pluginChain::storeSettings (te::Plugin& plugin)
{
    auto* external = dynamic_cast<te::ExternalPlugin*> (&plugin);
    auto* instance = external != nullptr ? external->getAudioPluginInstance() : nullptr;

    // One that could not be loaded keeps the settings it came with.
    if (external != nullptr && instance == nullptr)
        return;

    if (instance != nullptr)
    {
        juce::MemoryBlock data;
        instance->getStateInformation (data);

        if (! data.isEmpty())
            plugin.state.setProperty (te::IDs::state, data.toBase64Encoding(), nullptr);

        // Tracktion chooses this one before it restores the rest, or the first if there is none.
        if (instance->getNumPrograms() > 1)
            plugin.state.setProperty (te::IDs::programNum, instance->getCurrentProgram(), nullptr);
    }

    // Tracktion restores these after the plugin's own state. Some plugins leave parameters out
    // of that, as AmpliTube does with its automation slots. For Tracktion's plugins, which do
    // store their values, only those need it that automation is holding elsewhere for now.
    juce::MemoryOutputStream parameters;

    for (auto* parameter : plugin.getAutomatableParameters())
    {
        const auto value = parameter->getCurrentExplicitValue();

        if (instance != nullptr || ! juce::approximatelyEqual (value, parameter->getCurrentValue()))
        {
            parameters.writeString (parameter->paramID);
            parameters.writeFloat (value);
        }
    }

    if (parameters.getDataSize() > 0)
        plugin.state.setProperty (te::IDs::parameters, parameters.getMemoryBlock(), nullptr);
    else
        plugin.state.removeProperty (te::IDs::parameters, nullptr);
}

int pluginChain::getInsertIndex (te::Track& track, bool isInstrument)
{
    int index = 0;

    for (auto* plugin : track.pluginList)
    {
        const auto isBusInput = dynamic_cast<te::AuxReturnPlugin*> (plugin) != nullptr;

        if (! isBusInput && (isInstrument || ! isUserPlugin (*plugin)))
            break;

        ++index;
    }

    return index;
}
