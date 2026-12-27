#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <functional>

/** Knows whether the user has changed the project since it was opened or saved.

    Tracktion keeps track of this too, but believes plugins that say they have changed. Many
    do so on their own, a moment after being loaded or when their window opens, and every
    project with one of them would seem to have unsaved changes. So a plugin is only believed
    when the user can be the reason. Parameters moved in this app are reported with touch().
*/
class ChangeTracker final : private juce::ChangeListener
{
public:
    /** What the user does in plugins' windows. PluginWindowProvider explains both. */
    struct PluginUse
    {
        std::function<bool()> isUserChangingPlugins, takeSilentChange;
    };

    ChangeTracker (tracktion::Edit&, PluginUse);
    ~ChangeTracker() override;

    /** Call this a few times a second, so that it can tell when a plugin reported something. */
    bool hasChanges();

    /** Notes a change that is not in the undo history. */
    void touch()                { isChanged = true; }

    /** Call when the project has been saved. */
    void reset();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override     { isChanged = true; }

    tracktion::Edit& edit;
    const PluginUse pluginUse;
    bool isChanged = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChangeTracker)
};
