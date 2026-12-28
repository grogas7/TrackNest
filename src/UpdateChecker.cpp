#include "UpdateChecker.h"

#include "Log.h"

#include <utility>

namespace
{

constexpr int kHoursBetweenChecks = 24;

// The connection has a limit for each step. This one is for all of them together.
constexpr int kLongestCheckMs = 25000;
constexpr int kStopTimeoutMs = 5000;

constexpr auto kRepository = TRACKNEST_SOURCE_URL;

/** Whoever publishes a version of their own names their repository in CMakeLists.txt, and this follows. */
juce::URL getLatestReleaseAddress()
{
    return juce::URL (juce::String (kRepository).replace ("https://github.com/", "https://api.github.com/repos/") + "/releases/latest");
}

} // namespace

UpdateChecker::UpdateChecker (Preferences& p, const juce::URL& address, const juce::String& version)
    : Thread ("Update check"),
      preferences (p),
      source (address.isEmpty() ? getLatestReleaseAddress() : address),
      currentVersion (version)
{
}

UpdateChecker::~UpdateChecker()
{
    if (request != nullptr)
        request->cancel();

    stopThread (kStopTimeoutMs);
}

//==============================================================================
void UpdateChecker::checkAtStart()
{
    if (! std::exchange (hasStarted, true) && isEnabled() && isDue())
        check();
}

bool UpdateChecker::isDue() const
{
    const auto hours = (juce::Time::getCurrentTime() - getLastCheck()).inHours();

    // Below zero, the computer's clock has been put back since.
    return hours < 0.0 || hours >= kHoursBetweenChecks;
}

void UpdateChecker::check()
{
    if (isWaiting)
        return;

    // It has given its answer, so it is at its end if it has not ended yet.
    stopThread (kStopTimeoutMs);

    request = std::make_unique<ReleaseRequest> (source);
    problem = {};
    tookTooLong = false;
    isWaiting = startThread (Priority::low);

    if (isWaiting)
        startTimer (kLongestCheckMs);
    else
        problem = "The check could not be started.";

    sendChangeMessage();
}

void UpdateChecker::run()
{
    const auto answer = request->get();

    if (! threadShouldExit())
        juce::MessageManager::callAsync ([self = weakThis, answer]
        {
            if (self != nullptr)
                self->handleAnswer (answer);
        });
}

void UpdateChecker::timerCallback()
{
    stopTimer();
    tookTooLong = true;
    request->cancel();
}

void UpdateChecker::handleAnswer (const ReleaseRequest::Answer& answer)
{
    stopTimer();
    isWaiting = false;
    problem = {};

    if (const auto release = answer.status == 200 ? AppRelease::parse (answer.body, kRepository) : std::nullopt)
    {
        preferences.setLatestRelease ({ juce::Time::getCurrentTime(), release->version, release->page });
        logMessage ("Update check: this is " + currentVersion + ", the latest release is " + release->version);
    }
    else
    {
        problem = tookTooLong            ? "GitHub took too long to answer."
                : answer.status == 0     ? "GitHub could not be reached."
                : answer.isRateLimited   ? "Too many requests to GitHub. Try again in an hour."
                : answer.status == 200   ? "GitHub's answer could not be understood."
                                         : "GitHub answered with error " + juce::String (answer.status) + ".";
        logMessage ("Update check failed: " + problem);
    }

    sendChangeMessage();
}

//==============================================================================
std::optional<AppRelease> UpdateChecker::getUpdate() const
{
    const auto latest = preferences.getLatestRelease();
    const AppRelease release { latest.version, AppRelease::getSafePage (latest.page, kRepository) };
    return release.isNewerThan (currentVersion) ? std::make_optional (release) : std::nullopt;
}

std::optional<AppRelease> UpdateChecker::getUpdateToAnnounce() const
{
    auto update = getUpdate();
    return update.has_value() && isEnabled() && update->version != preferences.getDismissedUpdate() ? update : std::nullopt;
}

void UpdateChecker::dismissUpdate()
{
    if (const auto update = getUpdate())
        preferences.setDismissedUpdate (update->version);

    sendChangeMessage();
}

void UpdateChecker::openDownloadPage() const
{
    if (const auto update = getUpdate())
        juce::URL (update->page).launchInDefaultBrowser();
}

void UpdateChecker::setEnabled (bool should)
{
    preferences.setChecksForUpdates (should);
    sendChangeMessage();
}
