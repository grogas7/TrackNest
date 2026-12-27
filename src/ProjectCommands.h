#pragma once

#include "Autosave.h"

#include <functional>

/** Everything in the File menu that has to do with projects, with the questions it asks.

    Sends a change message when the title of the window should change. Everything here is
    asynchronous: opening a project replaces the main window's content, which is where these
    commands come from.
*/
class ProjectCommands final : public juce::ChangeBroadcaster,
                              private juce::Timer
{
public:
    ProjectCommands (PlaybackSession&, Preferences&, const juce::File& autosaveFolder);

    void createNew();
    void open();
    void open (const juce::File&);

    /** For the start of the app: opens the latest project, if the user wants that. */
    void openLastProject();

    void save();
    void saveAs();

    /** Asks whether to save changes, then calls back unless the user cancelled. */
    void closeThen (std::function<void()>);

    /** Asks where the missing audio is, one file at a time. */
    void locateMissingAudio();

    /** If the last run did not end well, offers what it left behind. Calls back if there is
        nothing to offer, or if the user does not want it.
    */
    void offerRecovery (std::function<void()> otherwise);

    /** Call when the app is about to quit normally. */
    void finish()                               { autosave.discard(); }

    /** The project's name, with a star if it has unsaved changes. */
    juce::String getTitle() const;

private:
    using Callback = std::function<void (bool wasSaved)>;

    void timerCallback() override;
    void save (Callback);
    void saveAs (Callback);
    void saveTo (const juce::File&, const Callback&);
    void load (const juce::File&);
    void reportProblems();
    void ask (juce::MessageBoxIconType, const juce::String& title, const juce::String& message,
              const juce::StringArray& buttons, std::function<void (int button)>);
    void showError (const juce::String&);
    void runLater (std::function<void()>);

    PlaybackSession& session;
    Preferences& preferences;
    Autosave autosave;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String shownTitle;
    bool isAsking = false, hasToReport = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (ProjectCommands)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProjectCommands)
};
