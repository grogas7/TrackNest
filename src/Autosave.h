#pragma once

#include "PlaybackSession.h"
#include "Preferences.h"

/** Keeps a backup of unsaved changes, to recover from if the app or the computer crashes.

    There is one backup, in the app's data folder; the project's own file only changes when
    the user saves. It is deleted once the changes are saved or thrown away, so if there is
    one when the app starts, the last run did not end well.
*/
class Autosave final : private juce::Timer
{
public:
    Autosave (PlaybackSession&, Preferences&, const juce::File& folder);

    /** The backup left by an earlier run, or by this one. It may not exist. */
    const juce::File& getFile() const           { return file; }

    /** Saves the changes made since the last backup, if there are any. */
    void saveNow();

    /** Call when the changes in the backup are not needed any more. */
    void discard();

    /** Keeps the backup under another name, in case turning it down was a mistake. */
    void setAside();

private:
    void timerCallback() override;

    PlaybackSession& session;
    Preferences& preferences;
    juce::File file;
    juce::Time lastSave { juce::Time::getCurrentTime() };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Autosave)
};
