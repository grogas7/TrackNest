#include "TestRunner.h"

#include <juce_core/juce_core.h>

#include <iostream>

int runUnitTests()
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
    runner.runTestsInCategory ("DAW");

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
