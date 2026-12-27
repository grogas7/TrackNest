#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Recordings that nothing uses any more: takes that were deleted or undone, and those of projects
    that have copies of their own by now.
*/
namespace unusedRecordings
{
    struct Places
    {
        /** Searched for recordings. */
        juce::Array<juce::File> recordingFolders;

        /** Projects that may use them, and folders with more, which are searched with what is below. */
        juce::Array<juce::File> projects, projectFolders;

        /** Later ones are left alone, as undoing in the open project can bring them back. */
        juce::Time madeBefore;
    };

    /** Leaves out whatever the open project uses, or any of the others mentions by name. */
    juce::Array<juce::File> find (const tracktion::Edit&, const Places&);

    juce::int64 getTotalSize (const juce::Array<juce::File>&);

    /** Puts them in the recycle bin, where they can be got back from. Returns those it could not. */
    juce::Array<juce::File> moveToBin (const juce::Array<juce::File>&);
}
