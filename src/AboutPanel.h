#pragma once

#include "AppLogo.h"

/** What this is, whose it is, and what anyone may do with it. The app's licence asks for
    these to be easy to find in it.
*/
class AboutPanel final : public juce::Component
{
public:
    static constexpr int kWidth = 480, kHeight = 292;

    AboutPanel();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AppLogo logo;
    juce::Label name, version, copyright, terms;
    juce::HyperlinkButton sourceLink, licenceLink, noticesLink;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutPanel)
};
