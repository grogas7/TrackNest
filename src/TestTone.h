#pragma once

#include <juce_core/juce_core.h>

/** Writes a 2 s, 440 Hz, 48 kHz, mono, 16-bit WAV to the given file, unless the
    file already exists.
*/
juce::Result createTestToneIfMissing (const juce::File&);
