#include "DarkLookAndFeel.h"
#include "MainComponent.h"
#include "NativeTitleBar.h"
#include "PlaybackSession.h"

#if DAW_INCLUDE_TESTS
 #include "../tests/TestRunner.h"
#endif

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace
{

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow (const juce::String& title, PlaybackSession& session)
        : DocumentWindow (title, palette::background, DocumentWindow::allButtons)
    {
        auto content = std::make_unique<MainComponent> (session);

        // On the window rather than the content, so they work wherever the focus is.
        addKeyListener (content->getShortcuts());

        setUsingNativeTitleBar (true);
        setContentOwned (content.release(), true);
        setResizable (true, false);
        setResizeLimits (960, 600, 32768, 32768);
        centreWithSize (getWidth(), getHeight());
        setWantsKeyboardFocus (true);

        if (auto* peer = getPeer())
            useDarkTitleBar (peer->getNativeHandle());

        // Shown last, once there is something to paint.
        setVisible (true);
        grabKeyboardFocus();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class DawApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }

    // Scanning plugins starts a second copy of this app, which has to be let through.
    // So do the tests, which should run even if the app is open.
    bool moreThanOneInstanceAllowed() override
    {
        const auto parameters = getCommandLineParameters();
        return parameters.contains ("PluginScan") || parameters.contains ("--run-tests");
    }

    void initialise (const juce::String& commandLine) override
    {
        // In that copy this call takes over: it scans plugins, shows no window and
        // exits when the main app is finished with it.
        if (tracktion::PluginManager::startChildProcessPluginScan (commandLine))
            return;

       #if DAW_INCLUDE_TESTS
        if (commandLine.contains ("--run-tests"))
        {
            setApplicationReturnValue (runUnitTests() == 0 ? 0 : 1);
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

        session = std::make_unique<PlaybackSession>();
        mainWindow = std::make_unique<MainWindow> (getApplicationName(), *session);
    }

    void shutdown() override
    {
        mainWindow.reset();
        session.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);

        juce::Logger::writeToLog ("[DAW] Shutdown complete");
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

private:
    DarkLookAndFeel lookAndFeel;
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<PlaybackSession> session;
    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace

START_JUCE_APPLICATION (DawApplication)
