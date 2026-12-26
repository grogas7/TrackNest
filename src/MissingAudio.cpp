#include "MissingAudio.h"

#include "Log.h"

namespace te = tracktion;

namespace
{

juce::Array<te::AudioClipBase*> getAudioClips (te::Edit& edit)
{
    juce::Array<te::AudioClipBase*> clips;

    for (auto* track : te::getAudioTracks (edit))
        for (auto* clip : track->getClips())
            if (auto* audioClip = dynamic_cast<te::AudioClipBase*> (clip))
                clips.add (audioClip);

    return clips;
}

} // namespace

bool missingAudio::isMissing (te::Clip& clip)
{
    auto* audioClip = dynamic_cast<te::AudioClipBase*> (&clip);
    return audioClip != nullptr && ! audioClip->getOriginalFile().existsAsFile();
}

juce::Array<juce::File> missingAudio::find (te::Edit& edit)
{
    juce::Array<juce::File> files;

    for (auto* clip : getAudioClips (edit))
        if (isMissing (*clip))
            files.addIfNotAlreadyThere (clip->getOriginalFile());

    return files;
}

int missingAudio::replace (EditCommands& commands, const juce::File& missing, const juce::File& found)
{
    auto& edit = commands.getEdit();
    int numReplaced = 0;

    commands.perform ("Find missing audio", [&]
    {
        for (const auto& file : find (edit))
        {
            const auto replacement = file == missing ? found : found.getSiblingFile (file.getFileName());

            if (! te::AudioFile (edit.engine, replacement).isValid())
                continue;

            for (auto* clip : getAudioClips (edit))
                if (clip->getOriginalFile() == file)
                    clip->getSourceFileReference().setToFile (replacement, te::SourceFileReference::PathStyle::alwaysAbsolute, false);

            logMessage ("Found " + file.getFileName() + ": " + replacement.getFullPathName());
            ++numReplaced;
        }
    });

    return numReplaced;
}
