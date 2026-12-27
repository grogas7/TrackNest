#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** A track here can also be the master, whose plugins come before its fader.

    A track's plugin list holds more than the plugins the user added. In order:

    the bus input of a return track, the user's plugins (an instrument first), sends that
    come before the fader, volume and pan, sends that come after it, and the level meter.
*/
namespace pluginChain
{
    /** Whether the user added it: a VST3, or the built-in synth. */
    bool isUserPlugin (const tracktion::Plugin&);

    juce::Array<tracktion::Plugin*> getUserPlugins (tracktion::Track&);

    /** The plugin that turns the track's MIDI into sound, if there is one. */
    tracktion::Plugin* getInstrument (tracktion::Track&);

    /** The plugin's own parameters, without the dry and wet levels Tracktion adds. */
    juce::Array<tracktion::AutomatableParameter*> getParameters (tracktion::Plugin&);

    /** Writes a plugin's settings to the Edit, which only has them from when it was last done.

        Tracktion can do this too, but records it as an undo step of its own. That would look
        like an undo that does nothing, and wipe out whatever could be redone.
    */
    void storeSettings (tracktion::Plugin&);

    /** Where in the list a new one goes: an instrument first, an effect last. */
    int getInsertIndex (tracktion::Track&, bool isInstrument);
}
