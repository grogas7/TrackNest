#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** The app's logo, drawn from assets/logo.svg, which is built into the app. */
class AppLogo final : public juce::Component
{
public:
    AppLogo();

    void paint (juce::Graphics&) override;

private:
    std::unique_ptr<juce::Drawable> logo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppLogo)
};

namespace appLogo
{
    std::unique_ptr<juce::Drawable> create();

    /** A square image with sides of this many pixels. */
    juce::Image render (int size);

    /** For the title bar and the taskbar: 32, 64 or 128 pixels, whichever the display needs. */
    juce::Image renderForWindow (double displayScale);
}
