#include "ProjectFile.h"

#include "Automation.h"
#include "HostBehaviour.h"
#include "Log.h"
#include "PluginChain.h"
#include "TrackColours.h"

namespace te = tracktion;

namespace
{

/** Only backups have it. */
const juce::Identifier kOriginalFile ("trackNestOriginalFile");
const juce::Identifier kIsBackup ("trackNestIsBackup");

const juce::String kRecordingsSuffix (" Recordings");

template <typename Function>
void visitAll (juce::ValueTree tree, const Function& visit)
{
    visit (tree);

    for (auto child : tree)
        visitAll (child, visit);
}

/** Calls change (path) for everything in the Edit that refers to an audio file. */
template <typename Function>
void changePaths (const juce::ValueTree& state, const Function& change)
{
    visitAll (state, [&change] (juce::ValueTree tree)
    {
        if (const auto path = tree[te::IDs::source].toString(); path.isNotEmpty() && ! te::ProjectItemID (path).isValid())
            tree.setProperty (te::IDs::source, change (path), nullptr);
    });
}

void storePlugins (te::Edit& edit)
{
    for (auto* plugin : te::getAllPlugins (edit, true))
    {
        pluginChain::storeSettings (*plugin);

        if (const auto& bounds = plugin->windowState->lastWindowBounds; bounds.has_value() && ! bounds->isEmpty())
        {
            plugin->state.setProperty (te::IDs::windowX, bounds->getX(), nullptr);
            plugin->state.setProperty (te::IDs::windowY, bounds->getY(), nullptr);
        }
    }
}

juce::ValueTree copyState (te::Edit& edit)
{
    storePlugins (edit);

    for (auto* track : te::getAudioTracks (edit))
        track->getOutput().flushStateToValueTree();

    auto state = edit.state.createCopy();
    state.setProperty (te::IDs::appVersion, edit.engine.getPropertyStorage().getApplicationVersion(), nullptr);
    return state;
}

juce::Result writeXml (const juce::ValueTree& state, const juce::File& file)
{
    const auto fail = [&file] (const juce::String& reason)
    {
        logMessage ("ERROR: could not save " + file.getFullPathName() + ": " + reason);
        return juce::Result::fail ("Could not save to " + file.getFullPathName() + "\n\n" + reason);
    };

    if (const auto result = file.getParentDirectory().createDirectory(); result.failed())
        return fail (result.getErrorMessage());

    if (file.isDirectory() || ! file.hasWriteAccess())
        return fail ("The file or its folder is read-only.");

    const auto xml = state.createXml();

    // Written beside it first, so that a full disk or a crash cannot ruin the old file.
    const juce::TemporaryFile temporary (file);

    if (xml == nullptr || ! xml->writeTo (temporary.getFile()))
        return fail ("The disk may be full.");

    if (! temporary.overwriteTargetFileWithTemporary())
        return fail ("Another program may be using the file.");

    return juce::Result::ok();
}

/** Clips can be pasted from another project, and should not depend on it from then on. */
bool isRecordingOfAProject (const juce::File& audio)
{
    const auto folder = audio.getParentDirectory();
    const auto project = folder.getFileName().upToLastOccurrenceOf (kRecordingsSuffix, false, false);

    return folder.getFileName().endsWith (kRecordingsSuffix) && folder.getSiblingFile (project + projectFile::kExtension).existsAsFile();
}

/** The project's own copy of a recording, which is made if there is none yet. */
juce::File collectRecording (const juce::File& recording, const juce::File& folder)
{
    auto copy = folder.getChildFile (recording.getFileName());

    // Names contain the time to the second, so the same name and size is the same recording.
    if (copy.existsAsFile() && copy.getSize() == recording.getSize())
        return copy;

    if (copy.exists())
        copy = copy.getNonexistentSibling();

    if (folder.createDirectory().wasOk() && recording.copyFileTo (copy))
        return copy;

    // Nothing is lost: the project refers to the original instead.
    logMessage ("ERROR: could not copy the recording " + recording.getFullPathName() + " to " + folder.getFullPathName());
    copy.deleteFile();
    return recording;
}

} // namespace

std::unique_ptr<te::Edit> projectFile::createNew (te::Engine& engine)
{
    auto edit = te::Edit::createSingleTrackEdit (engine);
    edit->ensureNumberOfAudioTracks (2);

    for (auto* track : te::getAudioTracks (*edit))
        trackColours::assign (*track, nullptr);

    // Tracktion starts with it on.
    automation::setWriteMode (*edit, automation::WriteMode::off);

    // Tracktion refuses to loop over nothing, so start with a region to adjust.
    edit->getTransport().setLoopRange ({ te::TimePosition(), te::TimeDuration::fromSeconds (4.0) });
    return edit;
}

juce::File projectFile::getRecordingsFolder (const juce::File& project)
{
    return project.getSiblingFile (project.getFileNameWithoutExtension() + kRecordingsSuffix);
}

//==============================================================================
juce::Result projectFile::read (const juce::File& file, Contents& contents)
{
    const auto fail = [&file] (const juce::String& reason)
    {
        logMessage ("ERROR: could not open " + file.getFullPathName() + ": " + reason);
        return juce::Result::fail ("Could not open " + file.getFullPathName() + "\n\n" + reason);
    };

    if (! file.existsAsFile())
        return fail ("The file does not exist. It may have been moved or deleted.");

    const auto xml = juce::parseXML (file);

    if (xml == nullptr)
        return fail ("It is not a project, or it is damaged.");

    if (! xml->hasTagName (te::IDs::EDIT.toString()))
        return fail ("It is not a project.");

    te::updateLegacyEdit (*xml);
    contents.state = juce::ValueTree::fromXml (*xml);

    changePaths (contents.state, [&file] (const juce::String& path)
    {
        return juce::File::isAbsolutePath (path) ? path : file.getSiblingFile (path).getFullPathName();
    });

    // A project should not open with a microphone on. Older versions saved which tracks were armed.
    visitAll (contents.state, [] (juce::ValueTree tree)
    {
        if (tree.hasType (te::IDs::INPUTDEVICEDESTINATION))
            tree.setProperty (te::IDs::armed, false, nullptr);
    });

    const auto original = contents.state[kOriginalFile].toString();
    contents.original = juce::File::isAbsolutePath (original) ? juce::File (original) : juce::File();

    if (! contents.state.hasProperty (kIsBackup))
        contents.original = file;

    contents.state.removeProperty (kOriginalFile, nullptr);
    contents.state.removeProperty (kIsBackup, nullptr);
    return juce::Result::ok();
}

std::unique_ptr<te::Edit> projectFile::createEdit (te::Engine& engine, const Contents& contents)
{
    auto id = te::ProjectItemID::fromProperty (contents.state, te::IDs::projectID);

    if (! id.isValid())
        id = te::ProjectItemID::createNewID (te::ProjectID {});

    // Tracktion is not told where the file is. If it knew, it would use relative paths in
    // memory too, and lose the audio when the project is saved to another folder.
    te::Edit::Options options { engine, contents.state.createCopy(), id };
    options.numAudioTracks = 0;
    auto edit = te::Edit::createEdit (std::move (options));

    // As with armed tracks, nobody should find out about this by accident.
    if (edit != nullptr)
        automation::setWriteMode (*edit, automation::WriteMode::off);

    return edit;
}

//==============================================================================
juce::Result projectFile::write (te::Edit& edit, const juce::File& newFile, const juce::File& currentFile)
{
    auto state = copyState (edit);
    const auto folder = newFile.getParentDirectory();
    const auto recordings = getRecordingsFolder (newFile);

    changePaths (state, [&] (const juce::String& path)
    {
        if (! juce::File::isAbsolutePath (path))
            return path;

        juce::File audio (path);

        const auto isRecording = audio.isAChildOf (HostBehaviour::getUnsavedRecordingsFolder (edit.engine))
                              || (currentFile != juce::File() && audio.isAChildOf (getRecordingsFolder (currentFile)))
                              || isRecordingOfAProject (audio);

        if (isRecording && ! audio.isAChildOf (recordings) && audio.existsAsFile())
            audio = collectRecording (audio, recordings);

        // Forward slashes work on every platform.
        return audio.isAChildOf (folder) ? audio.getRelativePathFrom (folder).replaceCharacter ('\\', '/')
                                         : audio.getFullPathName();
    });

    return writeXml (state, newFile);
}

juce::Result projectFile::writeBackup (te::Edit& edit, const juce::File& backup, const juce::File& currentFile)
{
    auto state = copyState (edit);
    state.setProperty (kIsBackup, true, nullptr);

    if (currentFile != juce::File())
        state.setProperty (kOriginalFile, currentFile.getFullPathName(), nullptr);

    return writeXml (state, backup);
}
