#include "AppLogo.h"
#include "MainComponent.h"
#include "NativeTitleBar.h"
#include "PlaybackSession.h"
#include "Preferences.h"
#include "ProjectCommands.h"
#include "ProjectFile.h"
#include "ThemeManager.h"
#include "UpdateChecker.h"

#if TRACKNEST_INCLUDE_TESTS
 #include "../tests/StressProject.h"
 #include "../tests/TestRunner.h"
#endif

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace
{

/** Shows the open project. Its content is replaced along with the project. */
class MainWindow final : public juce::DocumentWindow,
                         private juce::ChangeListener
{
public:
    MainWindow (PlaybackSession& s, ProjectCommands& p, Preferences& prefs, ThemeManager& t, UpdateChecker& u)
        : DocumentWindow (JUCE_APPLICATION_NAME_STRING, palette::canvas(), DocumentWindow::allButtons),
          session (s),
          projects (p),
          preferences (prefs),
          themes (t),
          updates (u),
          workspace (prefs.getWorkspace())
    {
        applyInterfaceScale();
        setUsingNativeTitleBar (true);
        createContent (true);
        setResizable (true, false);
        setResizeLimits (960, 600, 32768, 32768);

        if (! restoreWindowStateFromString (workspace.window))
            centreWithSize (getWidth(), getHeight());

        setWantsKeyboardFocus (true);

        if (auto* peer = getPeer())
        {
            useDarkTitleBar (peer->getNativeHandle());
            peer->setIcon (appLogo::renderForWindow (peer->getPlatformScaleFactor()));
        }

        session.onEditClosing = [this] { deleteContent(); };
        session.onEditOpened = [this] { createContent (false); };
        projects.addChangeListener (this);
        preferences.addChangeListener (this);
        refreshTitle();

        // Shown last, once there is something to paint.
        setVisible (true);
        grabKeyboardFocus();
    }

    ~MainWindow() override
    {
        preferences.removeChangeListener (this);
        projects.removeChangeListener (this);
        session.onEditClosing = nullptr;
        session.onEditOpened = nullptr;
        workspace.window = getWindowStateAsString();
        deleteContent();
        preferences.setWorkspace (workspace);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    void createContent (bool shouldSetWindowSize)
    {
        auto content = std::make_unique<MainComponent> (session, projects, preferences, themes, updates, workspace);

        // On the window rather than the content, so they work wherever the focus is.
        addKeyListener (content->getShortcuts());
        session.setShortcuts (content->getShortcuts());

        setContentOwned (content.release(), shouldSetWindowSize);
        refreshTitle();

        if (isShowing())
            grabKeyboardFocus();
    }

    void deleteContent()
    {
        if (auto* content = dynamic_cast<MainComponent*> (getContentComponent()))
        {
            const auto window = workspace.window;
            workspace = content->getWorkspace();
            workspace.window = window;
            session.setShortcuts (nullptr);
            removeKeyListener (content->getShortcuts());
            clearContentComponent();
        }
    }

    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (source == &preferences)
            applyInterfaceScale();
        else
            refreshTitle();
    }

    void refreshTitle()
    {
        setName (projects.getTitle() + " - " JUCE_APPLICATION_NAME_STRING);
    }

    void applyInterfaceScale()
    {
        auto& desktop = juce::Desktop::getInstance();

        if (const auto scale = (float) preferences.getInterfaceScale(); ! juce::approximatelyEqual (desktop.getGlobalScaleFactor(), scale))
        {
            desktop.setGlobalScaleFactor (scale);

            // The same number of larger pixels may not fit on the screen any more.
            if (isShowing())
                if (const auto* display = desktop.getDisplays().getDisplayForRect (getBounds()))
                    setBounds (getBounds().constrainedWithin (display->userBounds.getSmallestIntegerContainer()));
        }
    }

    PlaybackSession& session;
    ProjectCommands& projects;
    Preferences& preferences;
    ThemeManager& themes;
    UpdateChecker& updates;
    Workspace workspace;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class TrackNestApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }

    // Scanning plugins starts a second copy of this app, which has to be let through.
    // So do the tests, which should run even if the app is open.
    bool moreThanOneInstanceAllowed() override
    {
        const auto parameters = getCommandLineParameters();
        return parameters.contains ("PluginScan") || parameters.contains ("--run-tests")
            || parameters.contains ("--write-stress-project") || parameters.contains (kDataFolderOption);
    }

    void initialise (const juce::String& commandLine) override
    {
        // In that copy this call takes over: it scans plugins, shows no window and
        // exits when the main app is finished with it.
        if (tracktion::PluginManager::startChildProcessPluginScan (commandLine))
            return;

       #if TRACKNEST_INCLUDE_TESTS
        const auto getValue = [&commandLine] (const char* option)
        {
            return commandLine.fromFirstOccurrenceOf (option, false, false).removeCharacters ("\"").trim();
        };

        if (commandLine.contains ("--run-tests"))
        {
            setApplicationReturnValue (runUnitTests (getValue ("--run-tests=")) == 0 ? 0 : 1);
            quit();
            return;
        }

        if (const auto path = getValue ("--write-stress-project="); juce::File::isAbsolutePath (path))
        {
            setApplicationReturnValue (writeStressProject (juce::File (path)).wasOk() ? 0 : 1);
            quit();
            return;
        }
       #endif

        const auto chosenFolder = getDataFolder (commandLine);
        const auto folder = chosenFolder != juce::File() ? chosenFolder
                                : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (getApplicationName());

        // A windowed app has no console, so the log needs a file to be readable
        // outside a debugger. Tracktion logs through the same logger.
        const auto logName = getApplicationName() + ".log", logTitle = getApplicationName() + " " + getApplicationVersion();
        logger.reset (chosenFolder != juce::File() ? new juce::FileLogger (folder.getChildFile (logName), logTitle)
                                                   : juce::FileLogger::createDefaultAppLogger (getApplicationName(), logName, logTitle));
        juce::Logger::setCurrentLogger (logger.get());

        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        preferences = std::make_unique<Preferences> (folder);
        themes = std::make_unique<ThemeManager> (*preferences, lookAndFeel);
        session = std::make_unique<PlaybackSession> (*preferences, folder);
        projects = std::make_unique<ProjectCommands> (*session, *preferences, folder.getChildFile ("Autosave"));
        updates = std::make_unique<UpdateChecker> (*preferences, getUpdateSource (commandLine));
        mainWindow = std::make_unique<MainWindow> (*session, *projects, *preferences, *themes, *updates);

        // Once the window is there to show questions and progress in.
        juce::MessageManager::callAsync ([this, commandLine]
        {
            // Before the project, which can take seconds to open. This does not wait for its answer.
            if (updates != nullptr)
                updates->checkAtStart();

            if (projects != nullptr)
                projects->offerRecovery ([this, commandLine]
                {
                    if (! openFromCommandLine (commandLine))
                        projects->openLastProject();
                });
        });
    }

    // The project may be opened with the app from the file manager, whether or not the app
    // is running already.
    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (mainWindow != nullptr)
            mainWindow->toFront (true);

        openFromCommandLine (commandLine);
    }

    void systemRequestedQuit() override
    {
        if (projects == nullptr)
        {
            quit();
            return;
        }

        projects->closeThen ([this]
        {
            projects->finish();
            quit();
        });
    }

    void shutdown() override
    {
        mainWindow.reset();
        updates.reset();
        projects.reset();
        session.reset();
        themes.reset();
        preferences.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);

        juce::Logger::writeToLog ("[TrackNest] Shutdown complete");
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

private:
    /** Keeps the settings, the log and unsaved recordings somewhere else. The app can then run
        beside another copy of itself, which is how it is tested without touching the user's.
    */
    static constexpr auto kDataFolderOption = "--data-folder=";

    /** Looks for a newer version somewhere else than on GitHub: at a web address, or in a file with
        the same content. That shows what the app does with an answer that GitHub does not give now.
    */
    static constexpr auto kUpdateSourceOption = "--update-source=";

    static juce::String getOption (const juce::String& commandLine, const char* option)
    {
        for (const auto& argument : juce::StringArray::fromTokens (commandLine, true))
            if (const auto value = argument.unquoted().fromFirstOccurrenceOf (option, false, false).unquoted(); value.isNotEmpty())
                return value;

        return {};
    }

    static juce::File getDataFolder (const juce::String& commandLine)
    {
        const auto path = getOption (commandLine, kDataFolderOption);
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }

    static juce::URL getUpdateSource (const juce::String& commandLine)
    {
        const auto address = getOption (commandLine, kUpdateSourceOption);
        return juce::File::isAbsolutePath (address) ? juce::URL (juce::File (address)) : juce::URL (address);
    }

    /** False if there is no project in it. */
    bool openFromCommandLine (const juce::String& commandLine)
    {
        // The path may come without quotation marks, so only take away what is known.
        auto rest = commandLine;

        for (const auto& argument : juce::StringArray::fromTokens (commandLine, true))
            if (argument.contains (kDataFolderOption) || argument.contains (kUpdateSourceOption))
                rest = rest.replace (argument, {});

        const auto path = rest.trim().unquoted();

        if (projects == nullptr || ! juce::File::isAbsolutePath (path) || ! path.endsWithIgnoreCase (projectFile::kExtension))
            return false;

        projects->open (juce::File (path));
        return true;
    }

    DarkLookAndFeel lookAndFeel;
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<Preferences> preferences;
    std::unique_ptr<ThemeManager> themes;
    std::unique_ptr<PlaybackSession> session;
    std::unique_ptr<ProjectCommands> projects;
    std::unique_ptr<UpdateChecker> updates;
    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace

START_JUCE_APPLICATION (TrackNestApplication)
