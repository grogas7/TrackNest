#pragma once

#include <juce_core/juce_core.h>

/** Marks our own lines in the log, which Tracktion writes to as well.
    Never call this from an audio callback.
*/
inline void logMessage (const juce::String& message)
{
    juce::Logger::writeToLog ("[TrackNest] " + message);
}
