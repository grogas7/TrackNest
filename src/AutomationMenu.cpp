#include "AutomationMenu.h"

#include "Automation.h"
#include "PluginChain.h"

namespace te = tracktion;

void showAutomationMenu (te::Track& track, juce::Component& target)
{
    auto offered = std::make_shared<juce::ReferenceCountedArray<te::AutomatableParameter>>();

    // The ones with a lane are ticked. A star marks those with points, shown or not.
    const auto addItem = [&] (juce::PopupMenu& menu, te::AutomatableParameter& parameter)
    {
        offered->add (&parameter);
        menu.addItem (offered->size(), automation::getName (parameter) + (automation::hasPoints (parameter) ? " *" : ""),
                      true, automation::isLaneShown (track, parameter));
    };

    juce::PopupMenu menu;

    for (auto* parameter : automation::getMixerParameters (track))
        addItem (menu, *parameter);

    for (auto* plugin : pluginChain::getUserPlugins (track))
    {
        constexpr int perMenu = 30;
        const auto parameters = pluginChain::getParameters (*plugin);
        juce::PopupMenu pluginMenu;

        for (int start = 0; start < parameters.size(); start += perMenu)
        {
            const auto end = juce::jmin (start + perMenu, parameters.size());
            juce::PopupMenu part;

            for (int i = start; i < end; ++i)
                addItem (parameters.size() > perMenu ? part : pluginMenu, *parameters[i]);

            if (parameters.size() > perMenu)
                pluginMenu.addSubMenu (juce::String (start + 1) + " to " + juce::String (end), part);
        }

        menu.addSubMenu (plugin->getName(), pluginMenu, ! parameters.isEmpty());
    }

    // The target belongs to the project, so while it is there the track is too.
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                        [safeTarget = juce::Component::SafePointer (&target), t = te::Track::Ptr (&track), offered] (int result)
    {
        if (safeTarget == nullptr || result == 0)
            return;

        auto& parameter = *(*offered)[result - 1];
        automation::setLaneShown (*t, parameter, ! automation::isLaneShown (*t, parameter));
    });
}
