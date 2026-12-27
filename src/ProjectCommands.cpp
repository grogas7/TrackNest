#include "ProjectCommands.h"

#include "BusyNotice.h"
#include "Log.h"
#include "MissingAudio.h"
#include "ProjectFile.h"

namespace te = tracktion;

namespace
{

const juce::String kFilePattern ("*" + juce::String (projectFile::kExtension));
constexpr int kMaxNamesShown = 8;

/** One name to a line, but not more than fit on a screen. */
juce::String listNames (juce::StringArray names)
{
    if (const auto numLeft = names.size() - kMaxNamesShown; numLeft > 1)
    {
        names.removeRange (kMaxNamesShown, numLeft);
        names.add ("and " + juce::String (numLeft) + " more");
    }

    return names.joinIntoString ("\n");
}

} // namespace

ProjectCommands::ProjectCommands (PlaybackSession& s, Preferences& p, const juce::File& autosaveFolder)
    : session (s),
      preferences (p),
      autosave (s, p, autosaveFolder),
      shownTitle (getTitle())
{
    // Tracktion does not announce that the Edit has changed.
    startTimerHz (4);
}

juce::String ProjectCommands::getTitle() const
{
    return session.getProjectName() + (session.isModified() ? "*" : "");
}

void ProjectCommands::timerCallback()
{
    if (const auto title = getTitle(); title != shownTitle)
    {
        shownTitle = title;
        sendChangeMessage();
    }

    // A plugin that seems to be missing may only not have been found yet.
    if (hasToReport && ! isAsking && ! session.getPluginScanner().isScanning())
        reportProblems();
}

//==============================================================================
void ProjectCommands::runLater (std::function<void()> action)
{
    juce::MessageManager::callAsync ([self = juce::WeakReference (this), action = std::move (action)]
    {
        if (self != nullptr)
            action();
    });
}

void ProjectCommands::ask (juce::MessageBoxIconType icon, const juce::String& title, const juce::String& message,
                           const juce::StringArray& buttons, std::function<void (int)> callback)
{
    auto options = juce::MessageBoxOptions().withIconType (icon).withTitle (title).withMessage (message);

    for (const auto& button : buttons)
        options = options.withButton (button);

    isAsking = true;

    juce::AlertWindow::showAsync (options, [self = juce::WeakReference (this), callback = std::move (callback),
                                            numButtons = buttons.size()] (int result)
    {
        if (self == nullptr)
            return;

        self->isAsking = false;

        // JUCE numbers the buttons from 1 and calls the last one 0, which is also what
        // pressing Escape gives.
        callback ((result + numButtons - 1) % numButtons);
    });
}

void ProjectCommands::showError (const juce::String& message)
{
    ask (juce::MessageBoxIconType::WarningIcon, JUCE_APPLICATION_NAME_STRING, message, { "OK" }, [] (int) {});
}

//==============================================================================
void ProjectCommands::closeThen (std::function<void()> action)
{
    // Closing the window again while the question is up must not ask it twice.
    if (isAsking)
        return;

    // Keeps what was recorded so far, which then counts as a change.
    session.getEdit().getTransport().stopIfRecording();

    if (! session.isModified())
    {
        runLater (std::move (action));
        return;
    }

    ask (juce::MessageBoxIconType::QuestionIcon, "Unsaved changes",
         "Save the changes to \"" + session.getProjectName() + "\" first?\n\nThey will be lost if you do not.",
         { "Save", "Don't save", "Cancel" },
         [this, action = std::move (action)] (int button)
         {
             if (button == 0)
                 save ([this, action] (bool wasSaved) { if (wasSaved) runLater (action); });
             else if (button == 1)
                 runLater (action);
         });
}

void ProjectCommands::createNew()
{
    closeThen ([this]
    {
        autosave.discard();
        session.newProject();
    });
}

void ProjectCommands::open()
{
    const auto current = session.getProjectFile();
    chooser = std::make_unique<juce::FileChooser> ("Open project", current != juce::File() ? current.getParentDirectory()
                                                                                          : preferences.getProjectFolder(), kFilePattern);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& c)
                          {
                              if (const auto file = c.getResult(); file != juce::File())
                                  open (file);
                          });
}

void ProjectCommands::open (const juce::File& file)
{
    // Checked before asking about unsaved changes, which there would be no need to.
    if (! file.existsAsFile())
    {
        preferences.removeRecentProject (file);
        showError ("This project does not exist any more. It may have been moved or deleted.\n\n" + file.getFullPathName());
        return;
    }

    closeThen ([this, file] { load (file); });
}

void ProjectCommands::openLastProject()
{
    const auto file = preferences.getRecentProjects().getFirst();

    if (! preferences.getStartsWithLastProject() || ! file.existsAsFile())
        return;

    if (preferences.getProjectBeingOpened() != file)
    {
        load (file);
        return;
    }

    ask (juce::MessageBoxIconType::WarningIcon, "Open the last project",
         JUCE_APPLICATION_NAME_STRING " stopped while it was opening \"" + file.getFileNameWithoutExtension()
             + "\" last time. One of the project's plugins may be the reason.\n\nOpen it again?",
         { "Open", "Start a new project" },
         [this, file] (int button)
         {
             // If not, it asks again the next time, until this or another project has opened.
             if (button == 0)
                 runLater ([this, file] { load (file); });
         });
}

void ProjectCommands::load (const juce::File& file)
{
    const BusyNotice notice ("Opening " + file.getFileNameWithoutExtension());

    // A plugin can take the whole app down when it is loaded, and there would be no way in if the
    // app went on to do the same every time it starts.
    preferences.setProjectBeingOpened (file);
    const auto result = session.openProject (file);
    preferences.setProjectBeingOpened ({});

    if (result.failed())
    {
        showError (result.getErrorMessage());
        return;
    }

    autosave.discard();
    preferences.addRecentProject (file);
    hasToReport = true;
}

//==============================================================================
void ProjectCommands::save()        { save ({}); }
void ProjectCommands::saveAs()      { saveAs ({}); }

void ProjectCommands::save (Callback callback)
{
    if (const auto file = session.getProjectFile(); file != juce::File())
        saveTo (file, callback);
    else
        saveAs (std::move (callback));
}

void ProjectCommands::saveAs (Callback callback)
{
    const auto folder = preferences.getProjectFolder();
    auto suggested = session.getProjectFile();

    if (suggested == juce::File())
    {
        // The dialog cannot start in a folder that does not exist.
        folder.createDirectory();

        // Not the name of a project that is there already: it would look like the same one.
        suggested = folder.getNonexistentChildFile ("Untitled", projectFile::kExtension);
    }

    chooser = std::make_unique<juce::FileChooser> ("Save project as", suggested, kFilePattern);

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, folder, callback = std::move (callback)] (const juce::FileChooser& c)
                          {
                              const auto chosen = c.getResult();

                              // Only works if it is empty, so if it was made for nothing. Saving
                              // there makes it again.
                              folder.deleteFile();

                              if (chosen == juce::File())
                              {
                                  if (callback != nullptr)
                                      callback (false);

                                  return;
                              }

                              const auto file = chosen.hasFileExtension (projectFile::kExtension)
                                                    ? chosen : juce::File (chosen.getFullPathName() + projectFile::kExtension);

                              // The dialog has asked about replacing the file, but not about this one.
                              if (file == chosen || ! file.existsAsFile())
                              {
                                  saveTo (file, callback);
                                  return;
                              }

                              ask (juce::MessageBoxIconType::QuestionIcon, "Save project as",
                                   file.getFileName() + " already exists. Replace it?", { "Replace", "Cancel" },
                                   [this, file, callback] (int button)
                                   {
                                       if (button == 0)
                                           saveTo (file, callback);
                                       else if (callback != nullptr)
                                           callback (false);
                                   });
                          });
}

void ProjectCommands::saveTo (const juce::File& file, const Callback& callback)
{
    const auto result = session.saveProject (file);

    if (result.wasOk())
    {
        autosave.discard();
        preferences.addRecentProject (file);
    }
    else
    {
        showError (result.getErrorMessage());
    }

    if (callback != nullptr)
        callback (result.wasOk());
}

//==============================================================================
void ProjectCommands::reportProblems()
{
    hasToReport = false;
    session.loadFoundPlugins();

    juce::StringArray plugins, files;

    for (auto* plugin : session.getMissingPlugins())
        plugins.add (plugin->getName() + (plugin->getOwnerTrack() != nullptr ? " on " + plugin->getOwnerTrack()->getName() : juce::String()));

    for (const auto& file : missingAudio::find (session.getEdit()))
        files.add (file.getFullPathName());

    if (plugins.isEmpty() && files.isEmpty())
        return;

    juce::String message;

    if (! plugins.isEmpty())
    {
        logMessage ("Missing plugins: " + plugins.joinIntoString (", "));
        message << "These plugins could not be loaded:\n\n" << listNames (plugins)
                << "\n\nThe project keeps their settings. They come back when the plugins are installed and scanned.";
    }

    if (! files.isEmpty())
    {
        logMessage ("Missing audio: " + files.joinIntoString (", "));
        message << (message.isEmpty() ? "" : "\n\n") << "These audio files are missing:\n\n" << listNames (files)
                << "\n\nTheir clips stay in the project, silent. You can look for the files now, or later with "
                   "File > Find missing audio.";
    }

    ask (juce::MessageBoxIconType::WarningIcon, "Some things are missing", message,
         files.isEmpty() ? juce::StringArray ("OK") : juce::StringArray ("Locate...", "Leave offline"),
         [this, canLocate = ! files.isEmpty()] (int button)
         {
             if (canLocate && button == 0)
                 locateMissingAudio();
         });
}

void ProjectCommands::locateMissingAudio()
{
    const auto missing = missingAudio::find (session.getEdit()).getFirst();

    if (missing == juce::File())
        return;

    auto folder = missing.getParentDirectory();

    if (! folder.isDirectory())
        folder = session.getProjectFile() != juce::File() ? session.getProjectFile().getParentDirectory() : preferences.getProjectFolder();

    chooser = std::make_unique<juce::FileChooser> ("Where is " + missing.getFileName() + "?", folder,
                                                   session.getCommands().getImportPattern());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, missing] (const juce::FileChooser& c)
    {
        const auto found = c.getResult();

        if (found == juce::File())
            return;

        if (! te::AudioFile (session.getEdit().engine, found).isValid())
        {
            ask (juce::MessageBoxIconType::WarningIcon, "Find missing audio", found.getFileName() + " could not be read as audio.",
                 { "Try again", "Cancel" }, [this] (int button) { if (button == 0) locateMissingAudio(); });
            return;
        }

        const auto numFound = missingAudio::replace (session.getCommands(), missing, found);
        const auto numLeft = missingAudio::find (session.getEdit()).size();

        if (numLeft > 0)
            ask (juce::MessageBoxIconType::QuestionIcon, "Find missing audio",
                 juce::String (numFound) + (numFound == 1 ? " file was" : " files were") + " found. "
                     + juce::String (numLeft) + (numLeft == 1 ? " is" : " are") + " still missing.",
                 { "Locate the next", "Leave offline" }, [this] (int button) { if (button == 0) locateMissingAudio(); });
    });
}

//==============================================================================
void ProjectCommands::offerRecovery (std::function<void()> otherwise)
{
    const auto backup = autosave.getFile();

    if (! backup.existsAsFile())
    {
        otherwise();
        return;
    }

    ask (juce::MessageBoxIconType::QuestionIcon, "Recover unsaved changes",
         JUCE_APPLICATION_NAME_STRING " did not close properly last time.\n\nThere are unsaved changes from "
             + backup.getLastModificationTime().toString (true, true, false) + ". Recover them?",
         { "Recover", "Don't recover" },
         [this, backup, otherwise = std::move (otherwise)] (int button)
         {
             if (button != 0)
             {
                 autosave.setAside();
                 otherwise();
                 return;
             }

             runLater ([this, backup]
             {
                 const BusyNotice notice ("Recovering your changes");

                 // The backup stays until the recovered project is saved.
                 if (const auto result = session.recoverProject (backup); result.failed())
                     showError (result.getErrorMessage());
                 else
                     hasToReport = true;
             });
         });
}
