#pragma once

#include "EditCommands.h"

/** Lets the user choose a track's colour: one of the scheme's, or any other.

    @param owner  where to show it, which must belong to something that keeps the track alive
*/
void showTrackColourMenu (EditCommands&, tracktion::AudioTrack&, juce::Component& owner);
