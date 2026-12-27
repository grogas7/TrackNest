#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Clears the space of clips that were just put somewhere, so that no two on a track play at once
    by accident. Whatever was there is cut back, split around the new clip, or removed if nothing
    of it is left. Part of the undo step that is open.

    Only among clips of the same kind. Audio and MIDI go different ways on a track, and can be
    recorded onto it together. The clips given are left as they are, also where they overlap each
    other.
*/
void makeRoomForClips (tracktion::Edit&, const juce::Array<tracktion::EditItemID>&);
