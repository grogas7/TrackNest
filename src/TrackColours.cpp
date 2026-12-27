#include "TrackColours.h"

#include "Routing.h"
#include "Theme.h"

#include <array>

namespace te = tracktion;

namespace
{

const juce::Identifier kPlace ("paletteIndex");

} // namespace

int trackColours::getPlace (te::Track& track)
{
    if (! track.getColour().isTransparent())
        return -1;

    if (const auto* place = track.state.getPropertyPointer (kPlace))
        return juce::jlimit (0, ColourScheme::kNumTrackColours - 1, (int) *place);

    // From before tracks had colours. By its position, so that they still differ.
    if (auto* audioTrack = dynamic_cast<te::AudioTrack*> (&track); audioTrack != nullptr && theme::getAppearance().colourNewTracks)
        return te::getAudioTracks (track.edit).indexOf (audioTrack) % ColourScheme::kNumTrackColours;

    return -1;
}

juce::Colour trackColours::get (te::Track& track)
{
    if (const auto colour = track.getColour(); ! colour.isTransparent())
        return colour.withAlpha (1.0f);

    if (auto* audioTrack = dynamic_cast<te::AudioTrack*> (&track); audioTrack != nullptr && ! track.state.hasProperty (kPlace)
                                                                    && routing::isReturn (*audioTrack))
        return palette::bus();

    if (track.isMasterTrack())
        return palette::accent();

    const auto place = getPlace (track);
    return place >= 0 ? theme::getTrackColour (place) : palette::mutedText();
}

juce::Colour trackColours::getForClip (te::Clip& clip)
{
    if (auto* track = clip.getTrack(); track != nullptr && theme::getAppearance().linkClipsToTracks)
        return get (*track);

    return palette::accent();
}

void trackColours::assign (te::AudioTrack& track, juce::UndoManager* undoManager)
{
    if (! theme::getAppearance().colourNewTracks)
        return;

    std::array<int, ColourScheme::kNumTrackColours> numTracks {};

    for (auto* other : te::getAudioTracks (track.edit))
        if (const auto place = getPlace (*other); other != &track && place >= 0)
            ++numTracks[(size_t) place];

    const auto least = std::min_element (numTracks.begin(), numTracks.end());
    track.state.setProperty (kPlace, (int) std::distance (numTracks.begin(), least), undoManager);
}

void trackColours::setPlace (te::AudioTrack& track, int place, juce::UndoManager* undoManager)
{
    track.state.removeProperty (te::IDs::colour, undoManager);
    track.state.setProperty (kPlace, place, undoManager);
}

void trackColours::setColour (te::AudioTrack& track, juce::Colour colour, juce::UndoManager* undoManager)
{
    track.state.setProperty (te::IDs::colour, colour.toString(), undoManager);
}
