#pragma once

#include "Preferences.h"

#include <tracktion_engine/tracktion_engine.h>

/** Finds installed VST3 plugins without blocking the window.

    A background thread drives the scan, and Tracktion loads each plugin in a
    separate child process, so one that crashes while being scanned cannot take the
    app with it. Results go into Tracktion's KnownPluginList, which it saves.

    Sends a change message as the scan progresses and when it ends.
*/
class PluginScanner final : public juce::ChangeBroadcaster,
                            private juce::Thread
{
public:
    PluginScanner (tracktion::Engine&, Preferences&);
    ~PluginScanner() override;

    enum class Scope
    {
        newOrChanged,   /**< Skips plugins already known, and those that failed before. */
        everything
    };

    /** Plugins outside the folders searched, or gone from them, are forgotten. */
    void start (Scope);
    void cancel();
    bool isScanning() const                     { return isThreadRunning(); }

    /** Where to look: the folders the user has chosen, or else the usual ones. */
    juce::FileSearchPath getFolders() const;

    /** The plugin being examined, for display. */
    juce::String getCurrentPlugin() const;

    /** Every known VST3 of one kind, by name. */
    juce::Array<juce::PluginDescription> getEffects() const         { return getPlugins (false); }
    juce::Array<juce::PluginDescription> getInstruments() const     { return getPlugins (true); }

    /** Files that crashed or could not be read when scanned. */
    int getNumFailed() const;

private:
    void run() override;
    juce::Array<juce::PluginDescription> getPlugins (bool instruments) const;
    void setCurrentPlugin (const juce::String&);
    void logResults (juce::AudioPluginFormat&) const;

    tracktion::Engine& engine;
    Preferences& preferences;
    Scope scope = Scope::newOrChanged;
    juce::FileSearchPath folders;

    juce::CriticalSection currentPluginLock;
    juce::String currentPlugin;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginScanner)
};
