#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Lets the user choose which of a track's parameters have an automation lane. The track can be
    the master.
*/
void showAutomationMenu (tracktion::Track&, juce::Component& target);
