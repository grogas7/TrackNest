#include "NativeTitleBar.h"

// Kept apart from the JUCE code because windows.h defines macros that clash with it.
#ifdef _WIN32

 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>

 #include <dwmapi.h>

void useDarkTitleBar (void* nativeWindow)
{
    // Older builds of Windows 10 do not know the attribute and simply refuse it.
    const BOOL enabled = TRUE;
    DwmSetWindowAttribute (static_cast<HWND> (nativeWindow), DWMWA_USE_IMMERSIVE_DARK_MODE,
                           &enabled, sizeof (enabled));
}

#else

void useDarkTitleBar (void*) {}

#endif
