#include "PluginAdding.h"

#include "BusyNotice.h"

void addPluginSoon (juce::Component& owner, PlaybackSession& session, tracktion::Track& track, const juce::PluginDescription& description,
                    std::function<void (const juce::String& message, bool hasFailed)> report)
{
    report ("Loading " + description.name + "...", false);

    // A VST3 has to be created on this thread, and a big one takes a while, so let the
    // message appear first.
    juce::Timer::callAfterDelay (60, [safeOwner = juce::Component::SafePointer (&owner), &session, trackID = track.itemID, description,
                                      report = std::move (report)]
    {
        if (safeOwner == nullptr)
            return;

        // Looked up again, as the track can have been removed since.
        auto* found = tracktion::findTrackForID (session.getEdit(), trackID);

        if (found == nullptr)
            return;

        const auto result = [&]
        {
            const BusyNotice notice ("Loading " + description.name);
            return session.addPlugin (*found, description);
        }();

        report (result.wasOk() ? "Added " + description.name + " to " + found->getName() : result.getErrorMessage(), result.failed());
    });
}
