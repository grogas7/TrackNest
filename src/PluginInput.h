#pragma once

#include <functional>
#include <memory>

/** Sees the mouse and the keyboard before a plugin's window does. JUCE cannot: a plugin's editor
    is a window of its own, and takes what it gets.

    Only on Windows. Elsewhere this does nothing, and the callbacks are never called.
*/
class PluginInput final
{
public:
    struct Callbacks
    {
        /** Whether this native window is a plugin's. */
        std::function<bool (void* nativeWindow)> isPluginWindow;

        /** A mouse button, the wheel or a key was used in one. */
        std::function<void (void* nativeWindow)> onUse;

        /** Space was pressed in one, and not to type it. The plugin does not get it. */
        std::function<void()> onSpace;
    };

    explicit PluginInput (Callbacks);
    ~PluginInput();

    /** Goes to the front again. Some plugins do the same as this when their window opens, and the
        last one to do so is asked first.
    */
    void moveToFront();

private:
    struct Hook;
    std::unique_ptr<Hook> hook;
};
