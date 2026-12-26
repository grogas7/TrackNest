#include "PlaybackSession.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace
{

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow (const juce::String& title, std::function<void()> onSpacebarPressed)
        : DocumentWindow (title, juce::Colours::darkgrey, DocumentWindow::allButtons),
          onSpacebar (std::move (onSpacebarPressed))
    {
        setUsingNativeTitleBar (true);
        setResizable (true, true);
        centreWithSize (1280, 720);
        setWantsKeyboardFocus (true);
        setVisible (true);
        grabKeyboardFocus();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key != juce::KeyPress::spaceKey)
            return DocumentWindow::keyPressed (key);

        onSpacebar();
        return true;
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    std::function<void()> onSpacebar;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class DawApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override             { return false; }

    void initialise (const juce::String&) override
    {
        // A windowed app has no console, so the log needs a file to be readable
        // outside a debugger. Tracktion logs through the same logger.
        logger.reset (juce::FileLogger::createDefaultAppLogger (
            getApplicationName(), getApplicationName() + ".log",
            getApplicationName() + " " + getApplicationVersion()));
        juce::Logger::setCurrentLogger (logger.get());

        session = std::make_unique<PlaybackSession>();
        mainWindow = std::make_unique<MainWindow> (getApplicationName(),
                                                   [this] { session->togglePlayback(); });
    }

    void shutdown() override
    {
        mainWindow.reset();
        session.reset();

        juce::Logger::writeToLog ("[DAW] Shutdown complete");
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

private:
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<PlaybackSession> session;
    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace

START_JUCE_APPLICATION (DawApplication)
