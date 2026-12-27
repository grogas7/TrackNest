#pragma once

#include <juce_core/juce_core.h>

/** Writes Stress.tracktionedit and the audio it needs into a folder: a project that is hard
    work to play, to see how the app copes. Open it in the release build.

    It has eight tracks of audio clips in two sample rates, two of MIDI for the built-in
    synth, a return that all of them send to, automation on each, and the first two VST3
    effects the app has found. It is quiet, so that it can be left playing.

    @param seconds  how long it plays
    @param plugins  the settings of the app, for the plugins it has found. None are used if
                    there is no such file.
*/
juce::Result writeStressProject (const juce::File& folder, double seconds, const juce::File& plugins);

/** Eleven minutes, with the plugins that this computer's TrackNest has found. */
juce::Result writeStressProject (const juce::File& folder);
