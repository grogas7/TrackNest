#pragma once

#include <juce_core/juce_core.h>

/** Whether the system lets this app hear anything. Windows opens an input that the user has
    blocked in the privacy settings as if nothing were wrong, and it stays silent.
*/
namespace microphoneAccess
{
    /** What is in the way, for the user to read. Empty if nothing is, as far as this can tell. */
    juce::String findProblem();

    /** The same from what Windows has stored: "Allow", "Deny" or nothing. */
    juce::String describe (const juce::String& forTheComputer, const juce::String& forTheUser, const juce::String& forDesktopApps);

    /** Opens the page of the system's settings where it can be changed. */
    void openSettings();
}
