#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Knows whether the user has changed the project since it was opened or saved.

    Tracktion keeps track of this too, but believes plugins that say they have changed. Many
    do so on their own, a moment after being loaded, and every project with one of them would
    seem to have unsaved changes. So a plugin is only believed while its window is open, and
    parameters moved in this app are reported with touch().
*/
class ChangeTracker final : private juce::ChangeListener
{
public:
    explicit ChangeTracker (tracktion::Edit&);
    ~ChangeTracker() override;

    /** Call this a few times a second, as that is how it notices plugin windows. */
    bool hasChanges();

    /** Notes a change that is not in the undo history. */
    void touch()                { isChanged = true; }

    /** Call when the project has been saved. */
    void reset();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override     { isChanged = true; }
    bool isAnyPluginWindowOpen() const;

    tracktion::Edit& edit;
    bool isChanged = false;
    juce::uint32 lastWindowTime = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChangeTracker)
};
