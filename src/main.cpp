#include "AppLogo.h"
#include "MainComponent.h"
#include "NativeTitleBar.h"
#include "PlaybackSession.h"
#include "Preferences.h"
#include "ProjectCommands.h"
#include "ProjectFile.h"
#include "ThemeManager.h"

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
    MainWindow (PlaybackSession& s, ProjectCommands& p, Preferences& prefs, ThemeManager& t)
        : DocumentWindow (JUCE_APPLICATION_NAME_STRING, palette::canvas(), DocumentWindow::allButtons),
          session (s),
          projects (p),
          preferences (prefs),
          themes (t)
    {
        applyInterfaceScale();
        setUsingNativeTitleBar (true);
        createContent (true);
        setResizable (true, false);
        setResizeLimits (960, 600, 32768, 32768);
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
        deleteContent();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    void createContent (bool shouldSetWindowSize)
    {
        auto content = std::make_unique<MainComponent> (session, projects, preferences, themes, view);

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
            view = content->getView();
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
    MainComponent::View view;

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
            || parameters.contains ("--write-stress-project");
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

        // A windowed app has no console, so the log needs a file to be readable
        // outside a debugger. Tracktion logs through the same logger.
        logger.reset (juce::FileLogger::createDefaultAppLogger (
            getApplicationName(), getApplicationName() + ".log",
            getApplicationName() + " " + getApplicationVersion()));
        juce::Logger::setCurrentLogger (logger.get());

        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        const auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (getApplicationName());
        preferences = std::make_unique<Preferences> (folder);
        themes = std::make_unique<ThemeManager> (*preferences, lookAndFeel);
        session = std::make_unique<PlaybackSession> (*preferences);
        projects = std::make_unique<ProjectCommands> (*session, *preferences, folder.getChildFile ("Autosave"));
        mainWindow = std::make_unique<MainWindow> (*session, *projects, *preferences, *themes);

        // Once the window is there to show questions and progress in.
        juce::MessageManager::callAsync ([this, commandLine]
        {
            if (projects != nullptr)
                projects->offerRecovery ([this, commandLine] { openFromCommandLine (commandLine); });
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
    void openFromCommandLine (const juce::String& commandLine)
    {
        const auto path = commandLine.trim().unquoted();

        if (projects != nullptr && juce::File::isAbsolutePath (path) && path.endsWithIgnoreCase (projectFile::kExtension))
            projects->open (juce::File (path));
    }

    DarkLookAndFeel lookAndFeel;
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<Preferences> preferences;
    std::unique_ptr<ThemeManager> themes;
    std::unique_ptr<PlaybackSession> session;
    std::unique_ptr<ProjectCommands> projects;
    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace

START_JUCE_APPLICATION (TrackNestApplication)
