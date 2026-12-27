#include "ChangeTracker.h"

namespace te = tracktion;

ChangeTracker::ChangeTracker (te::Edit& e, PluginUse u)
    : edit (e),
      pluginUse (std::move (u))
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
    pluginUse.takeSilentChange();
    isChanged = false;
}

bool ChangeTracker::hasChanges()
{
    edit.getUndoManager().dispatchPendingMessages();

    if (pluginUse.takeSilentChange())
    {
        // Tells the autosave when it was, too.
        edit.markAsChanged();
        isChanged = true;
    }

    if (! isChanged && edit.hasChangedSinceSaved())
    {
        if (pluginUse.isUserChangingPlugins())
            isChanged = true;
        else
            edit.resetChangedStatus();
    }

    return isChanged;
}
