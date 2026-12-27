#pragma once

#include "PluginInput.h"

#include <tracktion_engine/tracktion_engine.h>

#include <atomic>
#include <memory>

/** Gives Tracktion the windows it asks for when a plugin's editor should appear.

    Tracktion's PluginWindowState owns each window. It can be closed and reopened
    without touching the plugin, and the Edit closes them all before it goes.
*/
class PluginWindowProvider final : public tracktion::UIBehaviour
{
public:
    PluginWindowProvider();
    ~PluginWindowProvider() override;

    /** Whether a change that a plugin reports now is the user's doing.

        Many report changes on their own. Guitar Rig does so several times just after its window
        opens. So the user has to have used the window first, or it has to have been open for a
        while, in case that is not noticed.
    */
    bool isUserChangingPlugins() const;

    /** Whether the user has used the window of a plugin that never reports anything, since this
        was last called. AmpliTube is one: its knobs can be turned without it saying a word, and
        the project would seem to have nothing to save.
    */
    bool takeSilentChange();

    /** What is known about one window, with times in milliseconds. */
    struct Use
    {
        juce::uint32 openedAt = 0;

        void touch()                                        { wasTouched = true; isTouchNew = true; }
        void report()                                       { hasReported = true; }

        bool explainsChangeAt (juce::uint32 now) const      { return wasTouched || now - openedAt > 5000; }
        bool takeSilentChange()                             { return isTouchNew.exchange (false) && ! hasReported; }

    private:
        // Plugins report from any thread.
        std::atomic<bool> wasTouched { false }, isTouchNew { false }, hasReported { false };
    };

    /** Called when the user has moved one of a plugin's parameters in its own window, if the plugin
        says when that begins and ends. Many do not.
    */
    std::function<void (tracktion::AutomatableParameter&)> onMoveBegin;
    std::function<void (tracktion::AutomatableParameter&, float valueBefore)> onMoveEnd;

    /** Gets Space from plugins' windows, and the other keys that they have no use for. */
    juce::KeyListener* shortcuts = nullptr;

    std::unique_ptr<juce::Component> createPluginWindow (tracktion::PluginWindowState&) override;
    void recreatePluginWindowContentAsync (tracktion::Plugin&) override;

private:
    class Window;

    Window* findWindow (void* nativeWindow) const;
    void windowOpened (Window&);
    void windowClosing (Window&);

    juce::Array<Window*> windows;
    juce::uint32 lastExplainedChange = 0;       // By a window that has been closed since.
    bool hasSilentChange = false;
    std::unique_ptr<PluginInput> input;         // Only while there are any.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindowProvider)
};
