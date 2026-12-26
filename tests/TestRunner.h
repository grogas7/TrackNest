#pragma once

/** Runs every unit test, prints the results, and returns the number of failures.
    Needs JUCE's message thread, which is why the app runs the tests itself when
    started with --run-tests.
*/
int runUnitTests();
