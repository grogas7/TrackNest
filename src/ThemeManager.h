#pragma once

#include "DarkLookAndFeel.h"
#include "Preferences.h"

/** Changes how the app looks, at once and everywhere.

    Sends a change message afterwards. Components need not listen for it: they ask for their
    colours when they draw, and lookAndFeelChanged() is called on all of them.
*/
class ThemeManager final : public juce::ChangeBroadcaster
{
public:
    /** Starts with what was chosen last. */
    ThemeManager (Preferences&, DarkLookAndFeel&);

    const Appearance& get() const               { return theme::getAppearance(); }

    /** Applies and remembers it. */
    void set (const Appearance&);

    /** Applies it until the next call, or until the app closes. */
    void preview (const Appearance&);

    /** Back to what is remembered. */
    void endPreview()                           { preview (preferences.getAppearance()); }

private:
    Preferences& preferences;
    DarkLookAndFeel& lookAndFeel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeManager)
};
