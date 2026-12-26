#pragma once

#include "PluginScanner.h"

#include <vector>

/** The plugins that can be added, and choosing between them. */
namespace pluginCatalogue
{
    struct Entry
    {
        juce::PluginDescription description;
        bool isBuiltIn = false;     // Part of the app, so there is nothing to load.

        juce::String getIdentifier() const      { return isBuiltIn ? "builtin:" + description.name : description.createIdentifierString(); }
    };

    enum class Category { all, favourites, instruments, effects, builtIn };

    /** Everything the last scan found, and the app's own synth. By maker, then by name. */
    std::vector<Entry> getAll (const PluginScanner&);

    /** Those in a category whose name or maker has every word of the search in it. */
    std::vector<Entry> filter (const std::vector<Entry>&, Category, const juce::String& search, const juce::StringArray& favourites);
}
