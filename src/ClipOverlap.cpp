#include "ClipOverlap.h"

namespace te = tracktion;

namespace
{

/** Clips that only touch can overlap by a rounding error. */
const auto kTolerance = te::TimeDuration::fromSeconds (0.001);

bool isMidi (te::Clip& clip)        { return dynamic_cast<te::MidiClip*> (&clip) != nullptr; }

void clearRange (te::Clip& clip, te::TimeRange range)
{
    const auto position = clip.getPosition().time;

    if (position.getEnd() <= range.getStart() + kTolerance || position.getStart() >= range.getEnd() - kTolerance)
        return;

    const auto startsBefore = position.getStart() < range.getStart() - kTolerance;
    const auto endsAfter = position.getEnd() > range.getEnd() + kTolerance;

    // The parts that stay keep playing what they played.
    if (startsBefore && endsAfter)
    {
        if (auto* rest = te::split (clip, range.getStart()))
            rest->setStart (range.getEnd(), true, false);
    }
    else if (startsBefore)
    {
        clip.setEnd (range.getStart(), true);
    }
    else if (endsAfter)
    {
        clip.setStart (range.getEnd(), true, false);
    }
    else
    {
        clip.removeFromParent();
    }
}

} // namespace

void makeRoomForClips (te::Edit& edit, const juce::Array<te::EditItemID>& ids)
{
    for (const auto& id : ids)
    {
        auto* clip = te::findClipForID (edit, id);
        auto* track = clip != nullptr ? dynamic_cast<te::ClipTrack*> (clip->getTrack()) : nullptr;

        if (track == nullptr)
            continue;

        const auto range = clip->getPosition().time;
        juce::ReferenceCountedArray<te::Clip> others;

        for (auto* other : track->getClips())
            if (isMidi (*other) == isMidi (*clip) && ! ids.contains (other->itemID))
                others.add (other);

        for (auto* other : others)
            clearRange (*other, range);
    }
}
