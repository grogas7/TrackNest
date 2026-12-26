#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <memory>

/** Reads and writes projects.

    A project is one .tracktionedit file: the Edit as XML, in Tracktion's own format. Audio is
    not inside it, only the paths to it.

    In memory those paths are always absolute. In the file, audio in the project's folder or
    below gets a relative one, so that the folder can be moved or copied as a whole.
*/
namespace projectFile
{
    inline constexpr auto kExtension = ".tracktionedit";

    /** An Edit with two empty tracks. */
    std::unique_ptr<tracktion::Edit> createNew (tracktion::Engine&);

    //==============================================================================
    struct Contents
    {
        juce::ValueTree state;

        /** For a backup, the project it was made from, or no file if that was never saved. */
        juce::File original;
    };

    /** Reads a file without changing anything else. Fails with a reason to show the user. */
    juce::Result read (const juce::File&, Contents&);

    /** Null if Tracktion cannot make sense of it. Plugins are loaded here, which can take a
        few seconds.
    */
    std::unique_ptr<tracktion::Edit> createEdit (tracktion::Engine&, const Contents&);

    //==============================================================================
    /** Saves the Edit as it is now, without adding to its undo history. If it fails, a file
        that was there before is left as it was.

        Recordings that are not in the new project's own folder are copied there, so that the
        project keeps working if the originals are deleted. The Edit goes on using the
        originals until it is opened again.
        @param currentFile  where the project was saved until now, if anywhere
    */
    juce::Result write (tracktion::Edit&, const juce::File& newFile, const juce::File& currentFile);

    /** Saves a copy to recover after a crash. Audio is left where it is. */
    juce::Result writeBackup (tracktion::Edit&, const juce::File& backup, const juce::File& currentFile);

    /** Where a saved project's recordings go: beside it, in "<name> Recordings". */
    juce::File getRecordingsFolder (const juce::File& project);
}
