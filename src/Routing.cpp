#include "Routing.h"

#include "HostBehaviour.h"

#include <algorithm>

namespace te = tracktion;

namespace
{

bool reaches (te::AudioTrack& from, te::AudioTrack& target, juce::Array<te::AudioTrack*>& visited)
{
    if (&from == &target)
        return true;

    if (! visited.addIfNotAlreadyThere (&from))
        return false;

    if (auto* next = from.getOutput().getDestinationTrack(); next != nullptr && reaches (*next, target, visited))
        return true;

    for (auto* send : routing::getSends (from))
        if (auto* next = routing::findReturn (from.edit, send->getBusNumber()); next != nullptr && reaches (*next, target, visited))
            return true;

    return false;
}

} // namespace

te::AuxReturnPlugin* routing::getBusInput (te::AudioTrack& track)
{
    return track.pluginList.findFirstPluginOfType<te::AuxReturnPlugin>();
}

bool routing::isReturn (te::AudioTrack& track)
{
    return getBusInput (track) != nullptr;
}

juce::Array<te::AudioTrack*> routing::getReturns (te::Edit& edit)
{
    auto tracks = te::getAudioTracks (edit);
    tracks.removeIf ([] (auto* track) { return ! isReturn (*track); });
    return tracks;
}

te::AudioTrack* routing::findReturn (te::Edit& edit, int busNumber)
{
    for (auto* track : getReturns (edit))
        if (getBusInput (*track)->busNumber == busNumber)
            return track;

    return nullptr;
}

int routing::getFreeBusNumber (te::Edit& edit)
{
    int number = 0;

    while (findReturn (edit, number) != nullptr)
        ++number;

    return number;
}

juce::Array<te::AuxSendPlugin*> routing::getSends (te::AudioTrack& track)
{
    return track.pluginList.getPluginsOfType<te::AuxSendPlugin>();
}

te::AuxSendPlugin* routing::findSend (te::AudioTrack& from, te::AudioTrack& toReturn)
{
    if (auto* input = getBusInput (toReturn))
        for (auto* send : getSends (from))
            if (send->getBusNumber() == input->busNumber)
                return send;

    return nullptr;
}

bool routing::isPreFader (te::AudioTrack& track, const te::AuxSendPlugin& send)
{
    return track.pluginList.indexOf (&send) < track.pluginList.indexOf (track.getVolumePlugin());
}

bool routing::canFeed (te::AudioTrack& from, te::AudioTrack& to)
{
    juce::Array<te::AudioTrack*> visited;
    return ! reaches (to, from, visited);
}

void routing::refreshOutputs (te::Edit& edit)
{
    // Twice, because an output is refused while a later one still has its old target and
    // so appears to lead back to it.
    for (int pass = 0; pass < 2; ++pass)
        for (auto* track : te::getAudioTracks (edit))
            if (auto& output = track->getOutput(); ! output.usesDefaultAudioOut() && ! output.outputsToNone())
                output.updateOutput();
}

bool routing::isNeededForSolo (te::AuxSendPlugin& send)
{
    auto* source = dynamic_cast<te::AudioTrack*> (send.getOwnerTrack());
    auto* destination = findReturn (send.edit, send.getBusNumber());

    if (source == nullptr || destination == nullptr || source->isMuted (true))
        return false;

    // The return it goes to, or one further on.
    for (auto* track : getReturns (send.edit))
        if (juce::Array<te::AudioTrack*> visited; track->isSolo (false) && reaches (*destination, *track, visited))
            return true;

    return false;
}

void routing::updateSolo (te::Edit& edit)
{
    // Tracktion does this for solo and mute, but not when a track gets another output.
    edit.updateMuteSoloStatuses();

    const auto returns = getReturns (edit);
    const auto isAnySolo = std::any_of (returns.begin(), returns.end(), [] (auto* track) { return track->isSolo (false); });
    const auto wasAnySolo = HostBehaviour::keepMutedTracksRunning (edit.engine, isAnySolo);

    // Tracktion only asks isNeededForSolo() when it builds what it plays.
    if (isAnySolo || wasAnySolo)
        edit.restartPlayback();
}
