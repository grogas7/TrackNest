#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Gives Tracktion the windows it asks for when a plugin's editor should appear.

    Tracktion's PluginWindowState owns each window. It can be closed and reopened
    without touching the plugin, and the Edit closes them all before it goes.
*/
class PluginWindowProvider final : public tracktion::UIBehaviour
{
public:
    PluginWindowProvider() = default;

    /** Gets the keys that a plugin's window has no use for, so that Space still plays. */
    juce::KeyListener* shortcuts = nullptr;

    std::unique_ptr<juce::Component> createPluginWindow (tracktion::PluginWindowState&) override;
    void recreatePluginWindowContentAsync (tracktion::Plugin&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindowProvider)
};
