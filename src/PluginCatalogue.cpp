#include "PluginCatalogue.h"

#include <algorithm>

std::vector<pluginCatalogue::Entry> pluginCatalogue::getAll (const PluginScanner& scanner)
{
    std::vector<Entry> entries;

    Entry synth;
    synth.description.name = "4OSC synth";
    synth.description.manufacturerName = "Built in";
    synth.description.isInstrument = true;
    synth.isBuiltIn = true;
    entries.push_back (synth);

    for (const auto& list : { scanner.getInstruments(), scanner.getEffects() })
        for (const auto& description : list)
            entries.push_back ({ description });

    std::stable_sort (entries.begin(), entries.end(), [] (const auto& a, const auto& b)
    {
        if (a.isBuiltIn != b.isBuiltIn)
            return a.isBuiltIn;

        if (const auto order = a.description.manufacturerName.compareNatural (b.description.manufacturerName); order != 0)
            return order < 0;

        return a.description.name.compareNatural (b.description.name) < 0;
    });

    return entries;
}

std::vector<pluginCatalogue::Entry> pluginCatalogue::filter (const std::vector<Entry>& entries, Category category, const juce::String& search,
                                                             const juce::StringArray& favourites)
{
    const auto words = juce::StringArray::fromTokens (search, true);
    std::vector<Entry> chosen;

    for (const auto& entry : entries)
    {
        const auto isInCategory = [&]
        {
            switch (category)
            {
                case Category::all:             return true;
                case Category::favourites:      return favourites.contains (entry.getIdentifier());
                case Category::instruments:     return entry.description.isInstrument;
                case Category::effects:         return ! entry.description.isInstrument;
                case Category::builtIn:         return entry.isBuiltIn;
            }

            return false;
        }();

        const auto text = entry.description.name + " " + entry.description.manufacturerName;

        if (isInCategory && std::all_of (words.begin(), words.end(), [&] (const auto& word) { return text.containsIgnoreCase (word); }))
            chosen.push_back (entry);
    }

    return chosen;
}
