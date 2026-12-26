#pragma once

#include "PlaybackSession.h"

/** Loads a plugin onto a track, and reports how it goes: first that it is loading, then
    whether it worked. Nothing is reported once the owner is gone.
*/
void addPluginSoon (juce::Component& owner, PlaybackSession&, tracktion::AudioTrack&, const juce::PluginDescription&,
                    std::function<void (const juce::String& message, bool hasFailed)> report);
