#include "StressProject.h"
#include "TestEdit.h"

#include "../src/AboutPanel.h"
#include "../src/AudioDeviceSettings.h"
#include "../src/MissingAudio.h"

#include <cmath>

namespace te = tracktion;

/** What a release has to get right: a project of some size, and saying what the app is. */
class StressTests final : public juce::UnitTest
{
public:
    StressTests() : UnitTest ("Stress", "TrackNest") {}

    void runTest() override
    {
        testLargeProject();
        testLoad();
        testAbout();
    }

private:
    void testLargeProject()
    {
        beginTest ("The stress project can be written, opened and played");
        const TestEdit writer;
        const auto folder = writer.folder.getChildFile ("Stress");
        const auto result = writeStressProject (folder, 4.0, {});
        expect (result.wasOk(), result.getErrorMessage());

        TestEdit t (folder.getChildFile ("Stress.tracktionedit"));
        expect (t.edit != nullptr);
        expectEquals (t.commands.getTracks().size(), 11);
        expectEquals (missingAudio::find (*t.edit).size(), 0);
        t.edit->getMasterVolumePlugin()->setVolumeDb (0.0f);

        // Every track on its own, so that a silent one cannot hide behind the others.
        for (int i = 0; i < 10; ++i)
        {
            auto& track = t.track (i);
            expect (track.getClips().size() == 1 && track.getVolumePlugin()->volParam->getCurve().getNumPoints() == 10, track.getName());

            track.setSolo (true);
            const auto audio = t.render();
            track.setSolo (false);
            const auto level = t.getPeakDb (audio, 1.0, 3.0);
            expect (std::isfinite (level) && level > -40.0f && level < 6.0f, track.getName() + " peaks at " + juce::String (level, 1) + " dB");
        }
    }

    void testLoad()
    {
        beginTest ("Without an audio device there is no load");
        TestEdit t;
        AudioDeviceSettings settings (t.engine);
        settings.resetLoad();
        const auto load = settings.getLoad();
        expectEquals (load.dropouts + load.inputGaps, 0);
        expect (load.now + load.average + load.highest == 0.0);
    }

    void testAbout()
    {
        beginTest ("The About page has the version, the copyright, the licence, no warranty, and the source code");
        AboutPanel panel;
        juce::StringArray text, links;

        for (auto* child : panel.getChildren())
        {
            if (auto* label = dynamic_cast<juce::Label*> (child))
                text.add (label->getText());

            if (auto* link = dynamic_cast<juce::HyperlinkButton*> (child))
            {
                links.add (link->getURL().toString (true));
                expect (link->getURL().isWellFormed(), links[links.size() - 1]);
            }

            expect (panel.getLocalBounds().contains (child->getBounds()) && ! child->getBounds().isEmpty(), child->getName() + " is visible");
        }

        const auto all = text.joinIntoString ("\n");

        for (const auto* needed : { JUCE_APPLICATION_VERSION_STRING, "Copyright (C) ", "GNU Affero General Public License, version 3", "no warranty" })
            expect (all.contains (needed), needed);

        expect (links.contains ("https://github.com/grogas7/TrackNest"), "source code");
        expect (links.contains ("https://www.gnu.org/licenses/agpl-3.0.html"), "licence");
    }
};

static StressTests stressTests;
