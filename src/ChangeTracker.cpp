#include "ChangeTracker.h"

namespace te = tracktion;

namespace
{

/** Tracktion passes on what a plugin says after half a second. */
constexpr juce::uint32 kReportDelayMs = 1500;

} // namespace

ChangeTracker::ChangeTracker (te::Edit& e)
    : edit (e)
{
    reset();
    edit.getUndoManager().addChangeListener (this);
}

ChangeTracker::~ChangeTracker()
{
    edit.getUndoManager().removeChangeListener (this);
}

void ChangeTracker::reset()
{
    // The undo history announces changes later. These belong to what was just saved.
    edit.getUndoManager().dispatchPendingMessages();
    edit.resetChangedStatus();
    isChanged = false;
}

bool ChangeTracker::isAnyPluginWindowOpen() const
{
    for (auto* plugin : te::getAllPlugins (edit, true))
        if (plugin->windowState != nullptr && plugin->windowState->isWindowShowing())
            return true;

    return false;
}

bool ChangeTracker::hasChanges()
{
    edit.getUndoManager().dispatchPendingMessages();

    const auto now = juce::Time::getMillisecondCounter();

    if (isAnyPluginWindowOpen())
        lastWindowTime = now;

    if (! isChanged && edit.hasChangedSinceSaved())
    {
        if (lastWindowTime != 0 && now - lastWindowTime < kReportDelayMs)
            isChanged = true;
        else
            edit.resetChangedStatus();
    }

    return isChanged;
}
