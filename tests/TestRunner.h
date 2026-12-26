#pragma once

#include <juce_core/juce_core.h>

/** Runs every unit test, prints the results, and returns the number of failures.
    Needs JUCE's message thread, which is why the app runs the tests itself when
    started with --run-tests.
    @param group  the name of one group to run, or empty for all of them
*/
int runUnitTests (const juce::String& group);
