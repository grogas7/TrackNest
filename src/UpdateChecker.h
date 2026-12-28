#pragma once

#include "AppRelease.h"
#include "Preferences.h"
#include "ReleaseRequest.h"

/** Finds out from GitHub whether there is a newer version of the app.

    By itself it asks when the app starts, unless it had an answer within the last day or the user
    does not want it to. The request says which version is asking, and nothing else.

    A thread of its own waits for the answer. Everything else happens on the message thread. What
    was found is kept in the Preferences, so this only knows what it is doing right now. Sends a
    change message when any of that changes.
*/
class UpdateChecker final : public juce::ChangeBroadcaster,
                            private juce::Thread,
                            private juce::Timer
{
public:
    /** @param source  where the latest release is described, or an empty address for GitHub */
    explicit UpdateChecker (Preferences&, const juce::URL& source = {}, const juce::String& currentVersion = JUCE_APPLICATION_VERSION_STRING);
    ~UpdateChecker() override;

    /** Call this once the window is there. It returns at once. */
    void checkAtStart();

    /** Asks now, however long ago the last time was. */
    void check();

    bool isChecking() const                     { return isWaiting; }

    /** Why the last check in this session went wrong, for the user to read, or empty. */
    juce::String getProblem() const             { return problem; }

    /** When there was an answer the last time, or 0. */
    juce::Time getLastCheck() const             { return preferences.getLatestRelease().checked; }

    /** The newer version, if there is one that this knows about. */
    std::optional<AppRelease> getUpdate() const;

    /** The same, unless the user does not want to hear about it. */
    std::optional<AppRelease> getUpdateToAnnounce() const;

    /** Says no more about this version. The next one is announced again. */
    void dismissUpdate();

    /** Opens the page to download it from in the browser. */
    void openDownloadPage() const;

    /** Whether to ask when the app starts. */
    bool isEnabled() const                      { return preferences.getChecksForUpdates(); }
    void setEnabled (bool);

    juce::String getCurrentVersion() const      { return currentVersion; }

    /** Takes note of an answer. The thread's end up here. */
    void handleAnswer (const ReleaseRequest::Answer&);

private:
    void run() override;
    void timerCallback() override;
    bool isDue() const;

    JUCE_DECLARE_WEAK_REFERENCEABLE (UpdateChecker)

    Preferences& preferences;
    const juce::URL source;
    const juce::String currentVersion;

    // Only replaced while the thread is not running.
    std::unique_ptr<ReleaseRequest> request;

    // Made here, as the first one to be made has to be on the message thread.
    const juce::WeakReference<UpdateChecker> weakThis { this };

    bool hasStarted = false, isWaiting = false, tookTooLong = false;
    juce::String problem;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateChecker)
};
