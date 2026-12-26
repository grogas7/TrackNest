#include "PluginChain.h"

namespace te = tracktion;

bool pluginChain::isUserPlugin (const te::Plugin& plugin)
{
    return dynamic_cast<const te::ExternalPlugin*> (&plugin) != nullptr
        || dynamic_cast<const te::FourOscPlugin*> (&plugin) != nullptr;
}

juce::Array<te::Plugin*> pluginChain::getUserPlugins (te::AudioTrack& track)
{
    juce::Array<te::Plugin*> plugins;

    for (auto* plugin : track.pluginList)
        if (isUserPlugin (*plugin))
            plugins.add (plugin);

    return plugins;
}

te::Plugin* pluginChain::getInstrument (te::AudioTrack& track)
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

int pluginChain::getInsertIndex (te::AudioTrack& track, bool isInstrument)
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
