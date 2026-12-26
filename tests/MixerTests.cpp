#include "TestEdit.h"

#include "../src/MixerPanel.h"
#include "../src/PluginChain.h"

namespace te = tracktion;

class MixerTests final : public juce::UnitTest
{
public:
    MixerTests() : UnitTest ("Mixer", "TrackNest") {}

    void runTest() override
    {
        testParameterUndo();
        testLevels();
        testStrips();
    }

private:
    void testParameterUndo()
    {
        beginTest ("Pan, master and synth parameters are one undo step per drag");
        TestEdit t;
        auto synth = t.edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {});
        t.track (0).pluginList.insertPlugin (synth, 0, nullptr);
        t.edit->getUndoManager().clearUndoHistory();

        auto* fourOsc = dynamic_cast<te::FourOscPlugin*> (synth.get());
        expect (fourOsc != nullptr);

        for (auto parameter : { t.track (0).getVolumePlugin()->panParam,
                                t.edit->getMasterVolumePlugin()->volParam,
                                t.edit->getMasterVolumePlugin()->panParam,
                                fourOsc->filterFreq })
        {
            const auto title = parameter->getParameterName();
            const auto before = parameter->getCurrentNormalisedValue();
            t.commands.beginParameterChange (*parameter);

            for (const auto value : { 0.3f, 0.35f, 0.2f })
                parameter->setNormalisedParameter (value, juce::sendNotification);

            t.commands.undo();
            expectWithinAbsoluteError (parameter->getCurrentNormalisedValue(), before, 0.001f, title + " undone");
            expect (t.commands.canRedo(), title + " can be redone");
            t.commands.redo();
            expectWithinAbsoluteError (parameter->getCurrentNormalisedValue(), 0.2f, 0.001f, title + " redone");
            t.commands.undo();
        }

        beginTest ("The slider makes the same undo step");
        ParameterSlider slider (t.commands);
        auto volume = t.track (1).getVolumePlugin()->volParam;
        const auto before = volume->getCurrentValue();
        slider.setParameter (volume);
        slider.setValue (0.4, juce::sendNotificationSync);
        expectWithinAbsoluteError (volume->getCurrentValue(), 0.4f, 0.001f);
        t.commands.undo();
        expectWithinAbsoluteError (volume->getCurrentValue(), before, 0.001f);
    }

    void testLevels()
    {
        beginTest ("Faders, pan, mute and solo change what is heard");
        TestEdit t;
        t.edit->getMasterVolumePlugin()->setVolumeDb (0.0f);
        t.addTone (0, 0.0);
        const auto level = t.getPeakDb (t.render(), 0.5, 1.5);
        expect (level > -30.0f, "the tone is audible");

        t.track (0).getVolumePlugin()->setVolumeDb (-12.0f);
        expectWithinAbsoluteError (t.getPeakDb (t.render(), 0.5, 1.5), level - 12.0f, 0.1f, "track fader");

        t.edit->getMasterVolumePlugin()->setVolumeDb (-6.0f);
        expectWithinAbsoluteError (t.getPeakDb (t.render(), 0.5, 1.5), level - 18.0f, 0.1f, "master fader");

        t.track (0).getVolumePlugin()->setPan (-1.0f);
        const auto panned = t.render();
        expect (t.getPeakDb (panned, 0.5, 1.5, 0) > -60.0f, "left is heard");
        expect (t.getPeakDb (panned, 0.5, 1.5, 1) < -90.0f, "right is silent");

        t.commands.setMuted (t.track (0), true);
        expect (t.getPeakDb (t.render(), 0.5, 1.5) < -90.0f, "muted");
        t.commands.setMuted (t.track (0), false);

        t.commands.setSoloed (t.track (1), true);
        expect (t.getPeakDb (t.render(), 0.5, 1.5) < -90.0f, "silent while another is soloed");
    }

    void testStrips()
    {
        beginTest ("The mixer has a strip for each track");
        TestEdit t;
        MixerPanel mixer (t.commands);
        mixer.setSize (900, 320);
        expectEquals (countStrips (mixer), 2);

        t.commands.addTrack();
        mixer.refresh();
        expectEquals (countStrips (mixer), 3);
        t.commands.undo();
        mixer.refresh();
        expectEquals (countStrips (mixer), 2);
    }

    static int countStrips (juce::Component& parent)
    {
        int count = dynamic_cast<ChannelStrip*> (&parent) != nullptr ? 1 : 0;

        for (auto* child : parent.getChildren())
            count += countStrips (*child);

        return count;
    }
};

static MixerTests mixerTests;
