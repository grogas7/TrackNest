#pragma once

#include "UpdateChecker.h"
#include "Widgets.h"

/** A few words in the top bar that there is a newer version, and what to do about it. It is only
    there when there is something to say, and nothing has to wait for it.
*/
class UpdateNotice final : public juce::Component
{
public:
    explicit UpdateNotice (UpdateChecker&);

    /** Shows or hides it. The top bar calls this when anything changes. */
    void refresh();

    /** The width it needs for all its words, or for fewer. */
    int getBestWidth() const                    { return getWidthFor (text); }
    int getSmallestWidth() const                { return getWidthFor (shortText); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static int getWidthFor (const juce::String&);

    UpdateChecker& updates;
    juce::String text, shortText;
    juce::TextButton downloadButton { "Download" }, dismissButton { "Dismiss" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateNotice)
};
