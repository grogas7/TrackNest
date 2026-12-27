#include "AboutPanel.h"

#include "Widgets.h"

AboutPanel::AboutPanel()
    : sourceLink ("Source code", juce::URL (TRACKNEST_SOURCE_URL)),
      licenceLink ("Licence", juce::URL ("https://www.gnu.org/licenses/agpl-3.0.html")),
      noticesLink ("Third-party notices", juce::URL (TRACKNEST_SOURCE_URL "/blob/master/THIRD-PARTY-NOTICES.txt"))
{
    addAndMakeVisible (logo);

    const auto addText = [this] (juce::Label& label, const juce::String& text, const juce::FontOptions& font, Token colour)
    {
        label.setText (text, juce::dontSendNotification);
        widgets::style (label, font, colour);
        addAndMakeVisible (label);
    };

    addText (name, JUCE_APPLICATION_NAME_STRING, fonts::title(), Token::text);
    addText (version, "Version " JUCE_APPLICATION_VERSION_STRING, fonts::body(), Token::secondaryText);
    addText (copyright, TRACKNEST_COPYRIGHT, fonts::body(), Token::text);
    addText (terms, "This is free software: you may pass it on and change it under the terms of the GNU Affero General Public "
                    "License, version 3. It comes with absolutely no warranty, as far as the law allows.",
             fonts::body(), Token::secondaryText);
    terms.setJustificationType (juce::Justification::topLeft);

    for (auto* link : { &sourceLink, &licenceLink, &noticesLink })
    {
        link->setFont (juce::Font (fonts::body()), false, juce::Justification::centredLeft);
        addAndMakeVisible (link);
    }

    setSize (kWidth, kHeight);
}

void AboutPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
}

void AboutPanel::resized()
{
    auto area = getLocalBounds().reduced (20, 16);

    auto top = area.removeFromTop (72);
    logo.setBounds (top.removeFromLeft (72));
    top.removeFromLeft (16);
    top.reduce (0, 12);
    name.setBounds (top.removeFromTop (26));
    version.setBounds (top.removeFromTop (20));

    area.removeFromTop (14);
    copyright.setBounds (area.removeFromTop (22));
    area.removeFromTop (4);
    terms.setBounds (area.removeFromTop (62));
    area.removeFromTop (8);

    for (auto* link : { &sourceLink, &licenceLink, &noticesLink })
    {
        link->setBounds (area.removeFromTop (24));
        link->changeWidthToFitText();
    }
}
