#include "UnusedRecordings.h"

#include "Log.h"
#include "ProjectFile.h"

namespace te = tracktion;

juce::Array<juce::File> unusedRecordings::find (const te::Edit& edit, const Places& places)
{
    auto projects = places.projects;

    for (const auto& folder : places.projectFolders)
        for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*" + juce::String (projectFile::kExtension), juce::File::findFiles))
            projects.addIfNotAlreadyThere (entry.getFile());

    // Their names have the date and time in them, so looking for the name alone is enough. If it
    // is wrong, it keeps a file too many.
    juce::StringArray texts { edit.state.toXmlString() };

    for (const auto& project : projects)
        texts.add (project.loadFileAsString());

    juce::Array<juce::File> unused;

    for (const auto& folder : places.recordingFolders)
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.wav"))
            if (file.getLastModificationTime() < places.madeBefore
                && std::none_of (texts.begin(), texts.end(), [&] (const auto& text) { return text.contains (file.getFileName()); }))
                unused.addIfNotAlreadyThere (file);

    return unused;
}

juce::int64 unusedRecordings::getTotalSize (const juce::Array<juce::File>& files)
{
    juce::int64 total = 0;

    for (const auto& file : files)
        total += file.getSize();

    return total;
}

juce::Array<juce::File> unusedRecordings::moveToBin (const juce::Array<juce::File>& files)
{
    juce::Array<juce::File> left;

    for (const auto& file : files)
        if (! file.moveToTrash())
            left.add (file);

    logMessage ("Moved " + juce::String (files.size() - left.size()) + " unused recordings to the recycle bin"
                + (left.isEmpty() ? juce::String() : ", could not move " + juce::String (left.size())));
    return left;
}
