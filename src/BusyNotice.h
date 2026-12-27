#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

/** Says what the app is doing while it cannot respond, for as long as this exists.

    Plugins have to be created on the message thread, so opening a project with a few large ones
    stops the window for seconds. This is drawn at once, before the work begins.
*/
class BusyNotice final
{
public:
    explicit BusyNotice (const juce::String& message);
    ~BusyNotice();

    /** Adds what is happening right now, if there is a notice. */
    static void setDetail (const juce::String&);

private:
    class Panel;

    std::unique_ptr<Panel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BusyNotice)
};
