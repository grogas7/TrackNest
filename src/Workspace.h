#pragma once

#include <juce_core/juce_core.h>

#include <array>

/** Which parts of the main window are shown and how large. Belongs to the user and not to a
    project, so it stays the same when another one is opened, and when the app starts again.
*/
struct Workspace
{
    struct Panels
    {
        bool actions = true, browser = true, bottom = false;
    };

    Panels panels;
    std::array<double, 3> sizes { 214, 350, 400 };      // Actions, browser, bottom panel.
    int browserTab = 0, bottomTab = 0;

    /** The size and place of the window, as JUCE describes it. Empty for the first time. */
    juce::String window;
};
