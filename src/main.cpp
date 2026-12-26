#include "DarkLookAndFeel.h"
#include "MainComponent.h"
#include "NativeTitleBar.h"
#include "PlaybackSession.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace
{

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow (const juce::String& title, PlaybackSession& s)
        : DocumentWindow (title, palette::background, DocumentWindow::allButtons),
          session (s)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (session), true);
        setResizable (true, false);
        setResizeLimits (820, 600, 32768, 32768);
        centreWithSize (getWidth(), getHeight());
        setWantsKeyboardFocus (true);

        if (auto* peer = getPeer())
            useDarkTitleBar (peer->getNativeHandle());

        // Shown last, once there is something to paint.
        setVisible (true);
        grabKeyboardFocus();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key != juce::KeyPress::spaceKey)
            return DocumentWindow::keyPressed (key);

        session.togglePlayback();
        return true;
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    PlaybackSession& session;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class DawApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }

    // Scanning plugins starts a second copy of this app, which has to be let through.
    bool moreThanOneInstanceAllowed() override             { return getCommandLineParameters().contains ("PluginScan"); }

    void initialise (const juce::String& commandLine) override
    {
        // In that copy this call takes over: it scans plugins, shows no window and
        // exits when the main app is finished with it.
        if (tracktion::PluginManager::startChildProcessPluginScan (commandLine))
            return;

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
