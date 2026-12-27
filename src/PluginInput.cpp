#include "PluginInput.h"

#include <utility>

#ifdef _WIN32

// Kept apart from the JUCE code because windows.h defines macros that clash with it.
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>

namespace
{

/** Someone who typed a letter this recently is probably still typing. */
constexpr ULONGLONG kTypingPauseMs = 4000;

bool isKeyDown (int key)        { return (GetKeyState (key) & 0x8000) != 0; }

bool isCharacterKey (WPARAM key)
{
    return (key >= '0' && key <= 'Z') || (key >= VK_NUMPAD0 && key <= VK_DIVIDE) || (key >= VK_OEM_1 && key <= VK_OEM_102);
}

/** Windows' own text boxes, JUCE and Qt all have a caret while there is text to type into, even if
    they draw another one themselves.
*/
bool hasCaret()
{
    GUITHREADINFO info {};
    info.cbSize = sizeof (info);
    return GetGUIThreadInfo (GetCurrentThreadId(), &info) != FALSE && info.hwndCaret != nullptr;
}

/** One of Windows' own, such as for opening a file, where Space presses buttons. */
bool isDialog (HWND window)
{
    WCHAR name[16] {};
    return GetClassNameW (window, name, 16) > 0 && lstrcmpW (name, L"#32770") == 0;
}

} // namespace

struct PluginInput::Hook
{
    explicit Hook (Callbacks c) : callbacks (std::move (c))
    {
        active = this;
        install();
    }

    ~Hook()
    {
        remove();
        active = nullptr;
    }

    // For this thread only, which is the one that plugins' windows belong to.
    void install()      { handle = SetWindowsHookExW (WH_GETMESSAGE, &Hook::messageReceived, nullptr, GetCurrentThreadId()); }
    void remove()       { if (handle != nullptr) UnhookWindowsHookEx (std::exchange (handle, nullptr)); }

    static LRESULT CALLBACK messageReceived (int code, WPARAM action, LPARAM message)
    {
        if (code == HC_ACTION && action == PM_REMOVE && active != nullptr)
            active->examine (*reinterpret_cast<MSG*> (message));

        return CallNextHookEx (nullptr, code, action, message);
    }

    void examine (MSG& message)
    {
        switch (message.message)
        {
            case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_LBUTTONDBLCLK:
            case WM_POINTERDOWN: case WM_MOUSEWHEEL: case WM_KEYDOWN: case WM_KEYUP:
                break;

            default:
                return;
        }

        // A plugin's menus and dialogs are windows of their own, which belong to its first one.
        auto* const root = GetAncestor (message.hwnd, GA_ROOT);
        auto* window = root;

        if (! callbacks.isPluginWindow (window))
            window = GetAncestor (message.hwnd, GA_ROOTOWNER);

        if (! callbacks.isPluginWindow (window))
            return;

        if (message.message == WM_KEYUP)
        {
            // Without the press before it, a release would only confuse the plugin.
            if (message.wParam == VK_SPACE && std::exchange (hasTakenSpace, false))
                message.message = WM_NULL;

            return;
        }

        if (message.message == WM_KEYDOWN)
        {
            const auto hasModifier = isKeyDown (VK_CONTROL) || isKeyDown (VK_MENU) || isKeyDown (VK_SHIFT) || isKeyDown (VK_LWIN) || isKeyDown (VK_RWIN);

            if (message.wParam == VK_SPACE && ! hasModifier && ! isTyping() && ! isDialog (root))
            {
                // Holding it down repeats it.
                if (const auto isRepeat = (message.lParam & (1 << 30)) != 0; ! isRepeat)
                    callbacks.onSpace();

                hasTakenSpace = true;
                message.message = WM_NULL;
                return;
            }

            if (isCharacterKey (message.wParam) && ! isKeyDown (VK_CONTROL))
                lastCharacterTime = GetTickCount64();
            else if (message.wParam == VK_RETURN || message.wParam == VK_ESCAPE)
                lastCharacterTime = 0;
        }
        else
        {
            lastCharacterTime = 0;
        }

        callbacks.onUse (window);
    }

    bool isTyping() const
    {
        return hasCaret() || (lastCharacterTime != 0 && GetTickCount64() - lastCharacterTime < kTypingPauseMs);
    }

    // The function that Windows calls gets no context, and there is one message thread.
    static inline Hook* active = nullptr;

    const Callbacks callbacks;
    HHOOK handle = nullptr;
    ULONGLONG lastCharacterTime = 0;
    bool hasTakenSpace = false;
};

PluginInput::PluginInput (Callbacks callbacks) : hook (std::make_unique<Hook> (std::move (callbacks))) {}

void PluginInput::moveToFront()
{
    hook->remove();
    hook->install();
}

#else

struct PluginInput::Hook {};

PluginInput::PluginInput (Callbacks) {}
void PluginInput::moveToFront() {}

#endif

PluginInput::~PluginInput() = default;
