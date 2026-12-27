#include "EditWatcher.h"

#include "StoredView.h"

namespace te = tracktion;

EditWatcher::EditWatcher (te::Edit& edit, std::function<void()> onChange)
    : editState (edit.state),
      callback (std::move (onChange))
{
    editState.addListener (this);
}

EditWatcher::~EditWatcher()
{
    editState.removeListener (this);
}

void EditWatcher::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    // Nearly all of a plugin's properties are parameter values.
    if (tree.hasType (te::IDs::PLUGIN) && property != te::IDs::enabled && property != te::IDs::busNum)
        return;

    treeChanged (tree);
}

void EditWatcher::treeChanged (const juce::ValueTree& tree)
{
    // The transport writes its position to the Edit many times a second.
    if (tree.hasType (te::IDs::TRANSPORT) || tree.hasType (te::IDs::MASTERVOLUME)
        || tree.hasType (te::IDs::POINT) || tree.hasType (StoredView::kType))
        return;

    triggerAsyncUpdate();
}
