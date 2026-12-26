#pragma once

#include "EditCommands.h"

/** Clips whose audio file is not where the project says it is. They stay in the project,
    silent, until the file is found.
*/
namespace missingAudio
{
    bool isMissing (tracktion::Clip&);

    /** The files that are missing, each one once. */
    juce::Array<juce::File> find (tracktion::Edit&);

    /** Makes every clip that used the missing file use another one. Other missing files are
        looked for by name in the same folder. One undo step.
        @returns how many missing files were replaced
    */
    int replace (EditCommands&, const juce::File& missing, const juce::File& found);
}
