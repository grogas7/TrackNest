#include "TestRunner.h"

#include <juce_core/juce_core.h>

#include <iostream>

int runUnitTests (const juce::String& group)
{
    struct Runner final : public juce::UnitTestRunner
    {
        void logMessage (const juce::String& message) override
        {
            std::cout << message << std::endl;
        }
    };

    Runner runner;
    runner.setAssertOnFailure (false);
    juce::Array<juce::UnitTest*> tests;

    for (auto* test : juce::UnitTest::getTestsInCategory ("TrackNest"))
        if (group.isEmpty() || test->getName() == group)
            tests.add (test);

    runner.runTests (tests);

    int numFailures = 0;
    int numPasses = 0;

    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        numFailures += runner.getResult (i)->failures;
        numPasses += runner.getResult (i)->passes;
    }

    std::cout << numPasses << " checks passed, " << numFailures << " failed" << std::endl;

    // Finding no tests at all must not look like success.
    return numPasses == 0 ? 1 : numFailures;
}
