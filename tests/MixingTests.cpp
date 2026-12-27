#include "FakeDevice.h"
#include "TestEdit.h"
#include "TestPlugin.h"

#include "../src/Automation.h"
#include "../src/ParameterSlider.h"
#include "../src/PluginChain.h"
#include "../src/Routing.h"
#include "../src/TrackRows.h"

namespace te = tracktion;

/** The master's plugins and automation, soloed returns, and writing automation while playing. */
class MixingTests final : public juce::UnitTest
{
public:
    MixingTests() : UnitTest ("Mixing", "TrackNest") {}

    void runTest() override
    {
        testMaster();
        testMasterAutomation();
        testSolo();
        testWriting();
        testPluginUndo();
    }

private:
    static te::TimePosition seconds (double s)      { return te::TimePosition::fromSeconds (s); }
    static float level (TestEdit& t)                { return t.getPeakDb (t.render(), 0.5, 1.5); }

    static te::Plugin& insertEffect (te::Track& track)
    {
        auto plugin = track.edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, TestPlugin::describe (false));
        track.edit.getUndoManager().beginNewTransaction ("Add plugin");
        track.pluginList.insertPlugin (plugin, pluginChain::getInsertIndex (track, false), nullptr);
        return *plugin;
    }

    //==============================================================================
    void testMaster()
    {
        beginTest ("Plugins on the master change everything, and can be bypassed, removed and undone");
        TestEdit t;
        TestPlugin::makeAvailable (t.engine);
        auto& master = *t.edit->getMasterTrack();
        t.addTone (0, 0.0);
        t.addTone (1, 0.0);
        const auto before = level (t);

        auto& effect = insertEffect (master);
        expectEquals (pluginChain::getUserPlugins (master).size(), 1);
        expect (pluginChain::getUserPlugins (t.track (0)).isEmpty());
        pluginChain::getParameters (effect)[0]->setNormalisedParameter (0.5f, juce::sendNotification);
        expectWithinAbsoluteError (level (t), before - 6.02f, 0.1f);
        t.commands.setPluginBypassed (effect, true);
        expectWithinAbsoluteError (level (t), before, 0.1f, "bypassed");
        t.commands.setPluginBypassed (effect, false);
        t.commands.removePlugin (effect);
        expect (pluginChain::getUserPlugins (master).isEmpty());
        expectWithinAbsoluteError (level (t), before, 0.1f, "removed");
        t.commands.undo();
        expectEquals (pluginChain::getUserPlugins (master).size(), 1);
        expectWithinAbsoluteError (level (t), before - 6.02f, 0.1f, "back again");

        beginTest ("They are saved with the project");
        TestPlugin::get (pluginChain::getUserPlugins (master)[0])->preset = "Glue";
        const auto project = t.folder.getChildFile ("Master.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit o ([&] (te::Engine& engine)
        {
            TestPlugin::makeAvailable (engine);
            projectFile::Contents contents;
            return projectFile::read (project, contents).wasOk() ? projectFile::createEdit (engine, contents) : nullptr;
        });
        const auto plugins = pluginChain::getUserPlugins (*o.edit->getMasterTrack());
        expectEquals (plugins.size(), 1);
        expect (plugins.size() == 1 && TestPlugin::get (plugins[0]) != nullptr && TestPlugin::get (plugins[0])->preset == "Glue");
        expectWithinAbsoluteError (level (o), before - 6.02f, 0.1f);

        beginTest ("The master can be the current channel, without changing where clips go");
        t.commands.setCurrentTrack (t.track (1));
        t.commands.setCurrentTrack (master);
        expect (t.commands.getCurrentChannel() == &master && t.commands.isCurrent (master) && ! t.commands.isCurrent (t.track (1)));
        expect (t.commands.getCurrentTrack() == &t.track (1));
        expect (te::findTrackForID (*t.edit, master.itemID) == &master, "it can be found by its ID, as adding a plugin does");
        t.commands.setCurrentTrack (t.track (1));
        expect (t.commands.getCurrentChannel() == &t.track (1));
    }

    void testMasterAutomation()
    {
        beginTest ("The master's fader can be automated, with lanes above the first track");
        TestEdit t;
        t.edit->getMasterVolumePlugin()->setVolumeDb (0.0f);
        t.addTone (0, 0.0);
        auto& master = *t.edit->getMasterTrack();
        auto& volume = *t.edit->getMasterVolumePlugin()->volParam;
        const auto before = t.getPeakDb (t.render(), 0.1, 0.4);
        expect (automation::getMixerParameters (master).contains (&volume));
        expect (automation::getTrack (volume) == &master && automation::getTrack (*t.track (0).getVolumePlugin()->volParam) == &t.track (0));
        automation::addPoint (t.commands, volume, seconds (0.5), volume.getCurrentValue());
        automation::addPoint (t.commands, volume, seconds (1.0), te::decibelsToVolumeFaderPosition (-24.0f));
        expect (automation::hasPoints (master) && ! automation::hasPoints (t.track (0)));
        const auto audio = t.render();
        expectWithinAbsoluteError (t.getPeakDb (audio, 0.1, 0.4), before, 0.2f);
        expectWithinAbsoluteError (t.getPeakDb (audio, 1.2, 1.8), before - 24.0f, 0.3f);

        automation::setLaneShown (master, volume, true);
        expect (automation::isLaneShown (master, volume));
        expectEquals (automation::getShownLanes (master).size(), 1);
        const TrackRows rows (t.commands.getTracks());
        expectEquals (rows.getTop (0), (int) metrics::automationLaneHeight);
        expectEquals (rows.getTop (1), metrics::automationLaneHeight + metrics::trackHeight);
        expectEquals (rows.getIndexAt (5), 0, "nothing can be dropped there, so it is the first track");
        expectEquals (rows.getIndexAt (metrics::automationLaneHeight + metrics::trackHeight + 5), 1);

        const auto project = t.folder.getChildFile ("Automated.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit o (project);
        expectEquals (automation::getShownLanes (*o.edit->getMasterTrack()).size(), 1, "saved");
        expectEquals (o.edit->getMasterVolumePlugin()->volParam->getCurve().getNumPoints(), 2);
        t.commands.undo();
        t.commands.undo();
        expect (! automation::hasPoints (master), "and undone");
    }

    //==============================================================================
    void testSolo()
    {
        beginTest ("A soloed return plays what is sent to it, and only that");
        TestEdit t;
        t.edit->getMasterVolumePlugin()->setVolumeDb (0.0f);
        t.addTone (0, 0.0);
        t.addTone (1, 0.0);
        const auto single = [&]
        {
            t.commands.setMuted (t.track (1), true);
            const auto result = level (t);
            t.commands.setMuted (t.track (1), false);
            return result;
        }();

        auto& bus = *t.commands.addReturnTrack();
        t.commands.addSend (t.track (0), bus);
        routing::getSends (t.track (0)).getFirst()->setGainDb (-6.0f);
        const auto all = level (t);
        t.commands.setSoloed (bus, true);
        expectWithinAbsoluteError (level (t), single - 6.0f, 0.2f, "the send without the track itself, or the other one");
        t.commands.setMuted (t.track (0), true);
        expect (level (t) < -90.0f, "a muted track still sends nothing");
        t.commands.setMuted (t.track (0), false);
        t.commands.setMuted (bus, true);
        expect (level (t) < -90.0f, "nor is a muted return heard");
        t.commands.setMuted (bus, false);
        expectWithinAbsoluteError (level (t), single - 6.0f, 0.2f);

        beginTest ("The other ways to a return work too");
        t.commands.setOutput (t.track (1), &bus);
        expect (level (t) > single - 1.0f, "a track that has it as its output");
        t.commands.undo();
        auto& second = *t.commands.addReturnTrack();
        t.commands.setSoloed (bus, false);
        t.commands.setOutput (bus, &second);
        t.commands.setSoloed (second, true);
        expectWithinAbsoluteError (level (t), single - 6.0f, 0.2f, "through another return");
        t.commands.setSoloed (second, false);
        expectWithinAbsoluteError (level (t), all, 0.2f, "and everything is as before");

        beginTest ("Undo and redo take it along");
        t.commands.setSoloed (bus, true);
        t.commands.undo();
        expectWithinAbsoluteError (level (t), all, 0.2f);
        t.commands.redo();
        expectWithinAbsoluteError (level (t), single - 6.0f, 0.2f);
        t.commands.setSoloed (t.track (1), true);
        expect (level (t) > single - 1.0f, "a soloed track beside it is heard as well");
    }

    //==============================================================================
    /** What a mouse does with a fader. */
    static void drag (ParameterSlider& slider, FakeDevice& device, std::initializer_list<double> values)
    {
        slider.onDragStart();

        for (const auto value : values)
        {
            slider.setValue (value, juce::sendNotificationSync);
            device.run (0.2);
        }

        slider.onDragEnd();
    }

    void testWriting()
    {
        beginTest ("Nothing is written unless it is switched on, which it never is in a new or opened project");
        TestEdit t;
        FakeDevice device (t.engine);
        auto& transport = t.edit->getTransport();
        transport.ensureContextAllocated();
        auto& volume = *t.track (0).getVolumePlugin()->volParam;
        auto& curve = volume.getCurve();
        ParameterSlider slider (t.commands);
        slider.setParameter (&volume);
        expect (! automation::isWriting (*t.edit));
        transport.play (false);
        device.run (0.1);
        drag (slider, device, { 0.5, 0.4 });
        expectEquals (curve.getNumPoints(), 0);

        beginTest ("Touch writes while the fader is held");
        automation::setWriteMode (*t.edit, automation::WriteMode::touch);
        expect (automation::getWriteMode (*t.edit) == automation::WriteMode::touch);
        t.edit->getUndoManager().clearUndoHistory();
        const auto start = t.edit->getCurrentPlaybackContext()->getPosition().inSeconds();
        drag (slider, device, { 0.6, 0.7, 0.8 });
        const auto end = t.edit->getCurrentPlaybackContext()->getPosition().inSeconds();
        expect (curve.getNumPoints() >= 3, juce::String (curve.getNumPoints()) + " points");
        expectWithinAbsoluteError (curve.getPointTime (0).inSeconds(), start, 0.15, "from where it was grabbed");
        expectWithinAbsoluteError (curve.getValueAt (seconds (end - 0.1), 0.0f), 0.8f, 0.02f);
        expect (automation::isLaneShown (t.track (0), volume), "in a lane that can be seen");
        const auto length = curve.getLength().inSeconds();
        device.run (0.5);
        slider.setValue (0.8, juce::dontSendNotification);
        expectWithinAbsoluteError (curve.getLength().inSeconds(), length, 0.0001, "and not after it was let go");

        beginTest ("What was written plays back, and is one undo step");
        expect (slider.isEnabled(), "the fader stays free while writing is on");
        const auto numPoints = curve.getNumPoints();
        transport.stop (false, false);
        t.commands.undo();
        expectEquals (curve.getNumPoints(), 0);
        expect (! t.commands.canUndo());
        t.commands.redo();
        expectEquals (curve.getNumPoints(), numPoints);
        automation::setWriteMode (*t.edit, automation::WriteMode::off);
        expect (! slider.isEnabled(), "it follows again");
        t.movePlayhead (start + 0.5);
        automation::followCurves (*t.edit);
        expectWithinAbsoluteError (volume.getCurrentValue(), 0.8f, 0.05f);

        beginTest ("Moved while stopped, a fader with automation goes back to its curve");
        automation::setWriteMode (*t.edit, automation::WriteMode::touch);
        const auto held = volume.getCurrentValue();
        slider.onDragStart();
        slider.setValue (0.1, juce::sendNotificationSync);
        slider.onDragEnd();
        expectWithinAbsoluteError (volume.getCurrentValue(), held, 0.01f);
        expectEquals (curve.getNumPoints(), numPoints);

        beginTest ("Latch goes on until playback stops, also on the master, a new track and a plugin");
        TestPlugin::makeAvailable (t.engine);
        automation::setWriteMode (*t.edit, automation::WriteMode::latch);
        auto& effect = insertEffect (t.track (1));
        auto& masterEffect = insertEffect (*t.edit->getMasterTrack());
        t.commands.addTrack();

        for (auto* parameter : { t.edit->getMasterVolumePlugin()->volParam.get(), t.commands.getTracks().getLast()->getVolumePlugin()->panParam.get(),
                                 pluginChain::getParameters (effect)[0], pluginChain::getParameters (masterEffect)[1] })
        {
            t.movePlayhead (0.0);
            transport.ensureContextAllocated (true);
            transport.play (false);
            transport.dispatchPendingMessages();
            device.run (0.2);
            ParameterSlider other (t.commands);
            other.setParameter (parameter);
            drag (other, device, { 0.3, 0.6 });
            device.run (0.6);
            transport.stop (false, false);
            transport.dispatchPendingMessages();
            const auto fullName = parameter->getFullName();
            expect (parameter->getCurve().getNumPoints() >= 2, fullName);
            expect (parameter->getCurve().getLength().inSeconds() > 0.95, fullName + " until " + juce::String (parameter->getCurve().getLength().inSeconds(), 2) + " s");
        }

        beginTest ("A track that comes back by undoing writes like the others");
        t.commands.removeTrack (*t.commands.getTracks().getLast());
        automation::setWriteMode (*t.edit, automation::WriteMode::touch);
        t.commands.undo();
        expect (t.commands.getTracks().getLast()->automationMode == te::AutomationMode::touch);

        const auto project = t.folder.getChildFile ("Writing.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit o (project);
        expect (! automation::isWriting (*o.edit), "off in an opened project");
    }

    //==============================================================================
    void testPluginUndo()
    {
        beginTest ("Moving a parameter of a VST3 plugin can be undone and redone");
        TestEdit t;
        TestPlugin::makeAvailable (t.engine);
        auto& effect = insertEffect (t.track (0));
        auto& gain = *pluginChain::getParameters (effect)[0];
        ParameterSlider slider (t.commands);
        slider.setParameter (&gain);
        t.edit->getUndoManager().clearUndoHistory();
        slider.onDragStart();

        for (const auto value : { 0.9, 0.6, 0.3 })
            slider.setValue (value, juce::sendNotificationSync);

        slider.onDragEnd();
        expectWithinAbsoluteError (TestPlugin::get (&effect)->getParameters()[0]->getValue(), 0.3f, 0.001f);
        t.commands.undo();
        expectWithinAbsoluteError (TestPlugin::get (&effect)->getParameters()[0]->getValue(), 1.0f, 0.001f, "the plugin itself goes back");
        expectWithinAbsoluteError (slider.getValue(), 1.0, 0.001, "and the slider");
        expect (! t.commands.canUndo(), "one step for the whole drag");
        t.commands.redo();
        expectWithinAbsoluteError (TestPlugin::get (&effect)->getParameters()[0]->getValue(), 0.3f, 0.001f);

        beginTest ("Also after the plugin was removed and brought back");
        t.commands.removePlugin (effect);
        t.commands.undo();
        auto* restored = pluginChain::getUserPlugins (t.track (0)).getFirst();
        expect (restored != nullptr);
        t.commands.undo();
        expectWithinAbsoluteError (TestPlugin::get (restored)->getParameters()[0]->getValue(), 1.0f, 0.001f);
        slider.setParameter (nullptr);
    }
};

static MixingTests mixingTests;
