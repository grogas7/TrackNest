#include "TestEdit.h"
#include "TestPlugin.h"

#include "../src/PluginChain.h"
#include "../src/PluginWindow.h"

namespace te = tracktion;

namespace
{

static te::ExternalPlugin& insert (te::AudioTrack& track, const juce::PluginDescription& description)
{
    auto plugin = track.edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, description);
    track.pluginList.insertPlugin (plugin, pluginChain::getInsertIndex (track, description.isInstrument), nullptr);
    return dynamic_cast<te::ExternalPlugin&> (*plugin);
}

static std::unique_ptr<TestEdit> open (const juce::File& project, const std::function<void (te::Engine&)>& prepare)
{
    return std::make_unique<TestEdit> ([&] (te::Engine& engine)
    {
        prepare (engine);
        projectFile::Contents contents;
        return projectFile::read (project, contents).wasOk() ? projectFile::createEdit (engine, contents) : nullptr;
    });
}

} // namespace

/** Whether plugins and everything about them survive saving a project and opening it again. */
class PluginProjectTests final : public juce::UnitTest
{
public:
    PluginProjectTests() : UnitTest ("Plugins in projects", "TrackNest") {}

    void runTest() override
    {
        testRoundTrip();
        testPluginFoundLater();
        testBypass();
        testReports();
    }

private:
    //==============================================================================
    void testRoundTrip()
    {
        beginTest ("Plugins come back in order, with their settings, bypassed or not, and make the same sound");
        TestEdit t;
        TestPlugin::makeAvailable (t.engine);
        t.addTone (0, 0.0);
        auto& first = insert (t.track (0), TestPlugin::describe (false));
        auto& second = insert (t.track (0), TestPlugin::describe (false));
        auto& synth = insert (t.track (1), TestPlugin::describe (true));
        expect (TestPlugin::get (&first) != nullptr && TestPlugin::get (&second) != nullptr && TestPlugin::get (&synth) != nullptr);

        TestPlugin::get (&first)->preset = "Loud \"and\" clear";
        pluginChain::getParameters (first)[0]->setNormalisedParameter (0.5f, juce::sendNotification);
        pluginChain::getParameters (first)[1]->setNormalisedParameter (0.25f, juce::sendNotification);
        pluginChain::getParameters (second)[0]->setNormalisedParameter (0.125f, juce::sendNotification);
        t.commands.setPluginBypassed (second, true);
        const auto level = t.getPeakDb (t.render(), 0.5, 1.5);

        const auto project = t.folder.getChildFile ("Plugins.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());

        const auto o = open (project, [] (auto& engine) { TestPlugin::makeAvailable (engine); });
        const auto plugins = pluginChain::getUserPlugins (o->track (0));
        expectEquals (plugins.size(), 2);

        if (plugins.size() != 2)
            return;

        expect (TestPlugin::get (plugins[0]) != nullptr && TestPlugin::get (plugins[1]) != nullptr);
        expectEquals (TestPlugin::get (plugins[0])->preset, juce::String ("Loud \"and\" clear"));
        expectEquals (TestPlugin::get (plugins[1])->preset, juce::String ("Init"));
        expectWithinAbsoluteError (pluginChain::getParameters (*plugins[0])[0]->getCurrentValue(), 0.5f, 0.001f);
        expectWithinAbsoluteError (pluginChain::getParameters (*plugins[0])[1]->getCurrentValue(), 0.25f, 0.001f, "not part of the plugin's own state");
        expectWithinAbsoluteError (TestPlugin::get (plugins[0])->getParameters()[1]->getValue(), 0.25f, 0.001f, "and the plugin knows");
        expectWithinAbsoluteError (pluginChain::getParameters (*plugins[1])[0]->getCurrentValue(), 0.125f, 0.001f);
        expect (plugins[0]->isEnabled() && ! plugins[1]->isEnabled());
        expect (TestPlugin::get (pluginChain::getInstrument (o->track (1))) != nullptr);
        expectWithinAbsoluteError (o->getPeakDb (o->render(), 0.5, 1.5), level, 0.1f);
    }

    void testPluginFoundLater()
    {
        beginTest ("A project opened before its plugin was found keeps everything about it");
        TestEdit t;
        TestPlugin::makeAvailable (t.engine);
        auto& effect = insert (t.track (0), TestPlugin::describe (false));
        TestPlugin::get (&effect)->preset = "Mine";
        pluginChain::getParameters (effect)[1]->setNormalisedParameter (0.75f, juce::sendNotification);
        const auto project = t.folder.getChildFile ("First.tracktionedit"), again = t.folder.getChildFile ("Second.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());

        // Saved again by someone who does not have it.
        const auto without = open (project, [] (auto&) {});
        const auto missing = pluginChain::getUserPlugins (without->track (0));
        expect (missing.size() == 1 && missing[0]->isMissing());
        expect (projectFile::write (*without->edit, again, project).wasOk());

        const auto o = open (again, [] (auto&) {});
        TestPlugin::makeAvailable (o->engine);
        auto* found = dynamic_cast<te::ExternalPlugin*> (pluginChain::getUserPlugins (o->track (0)).getFirst());
        expect (found != nullptr);

        if (found == nullptr)
            return;

        found->forceFullReinitialise();
        expect (TestPlugin::get (found) != nullptr && ! found->isMissing());
        expectEquals (TestPlugin::get (found)->preset, juce::String ("Mine"));
        expectWithinAbsoluteError (pluginChain::getParameters (*found)[1]->getCurrentValue(), 0.75f, 0.001f);
    }

    void testBypass()
    {
        beginTest ("A plugin can be bypassed before it was ever prepared to play");
        TestEdit t;
        TestPlugin::makeAvailable (t.engine);
        auto& effect = insert (t.track (0), TestPlugin::describe (false));
        auto& plugin = *TestPlugin::get (&effect);
        expect (! plugin.isPrepared);
        t.commands.setPluginBypassed (effect, true);
        expect (! effect.isEnabled());
        t.commands.setPluginBypassed (effect, false);
        expect (effect.isEnabled());
        expect (! plugin.wasResetTooEarly, "which makes AmpliTube crash");
        t.commands.undo();
        expect (! effect.isEnabled(), "undo");
        t.commands.redo();
        expect (effect.isEnabled(), "redo");

        beginTest ("One that has played forgets what it heard");
        t.addTone (0, 0.0);
        t.render();
        expect (plugin.isPrepared);
        plugin.numResets = 0;
        t.commands.setPluginBypassed (effect, true);
        expectEquals (plugin.numResets, effect.baseClassNeedsInitialising() ? 0 : 1);
        t.commands.setPluginBypassed (effect, true);
        expect (t.commands.canUndo());
        t.commands.undo();
        expect (effect.isEnabled(), "bypassing it twice is one step");
    }

    void testReports()
    {
        beginTest ("What a plugin reports counts once the user has touched its window, or after a while");
        PluginWindowProvider::Use use;
        use.openedAt = 0xffffff00;      // The counter starts again at 0 every 49 days.
        expect (! use.explainsChangeAt (0xffffff00 + 100));
        expect (! use.explainsChangeAt (0xffffff00 + 4000), "Guitar Rig takes up to two seconds");
        expect (use.explainsChangeAt (0xffffff00 + 6000));
        expect (! use.takeSilentChange());
        use.touch();
        expect (use.explainsChangeAt (0xffffff00 + 100));
        expect (use.takeSilentChange(), "AmpliTube does not report that its knobs were turned");
        expect (! use.takeSilentChange(), "once is enough");
        use.report();
        use.touch();
        expect (! use.takeSilentChange(), "one that does report is waited for");
        expect (! PluginWindowProvider().isUserChangingPlugins(), "with no window open");
    }
};

static PluginProjectTests pluginProjectTests;

//==============================================================================
/** With the plugins this computer has, as they are the ones that matter. There are none where
    GitHub runs the tests.
*/
class InstalledPluginTests final : public juce::UnitTest
{
public:
    InstalledPluginTests() : UnitTest ("Installed plugins", "TrackNest") {}

    void runTest() override
    {
        beginTest ("The same with installed VST3 plugins");
        const auto settings = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                  .getChildFile (JUCE_APPLICATION_NAME_STRING).getChildFile ("Settings.xml");
        juce::KnownPluginList known;

        if (const auto xml = juce::parseXML (settings))
            for (auto* value : xml->getChildWithTagNameIterator ("VALUE"))
                if (value->getStringAttribute ("name").startsWith ("knownPluginList") && value->getFirstChildElement() != nullptr)
                    known.recreateFromXml (*value->getFirstChildElement());

        for (const auto& description : known.getTypes())
        {
            TestEdit t;
            t.engine.getPluginManager().knownPluginList.addType (description);
            auto& plugin = insert (t.track (0), description);
            expect (plugin.getAudioPluginInstance() != nullptr, description.name);

            if (plugin.getAudioPluginInstance() == nullptr)
                continue;

            const auto parameters = pluginChain::getParameters (plugin);
            const auto changed = juce::jmin (3, parameters.size() - 1);

            if (changed >= 0)
                parameters[changed]->setNormalisedParameter (0.3f, juce::sendNotification);

            const auto value = changed >= 0 ? parameters[changed]->getCurrentValue() : 0.0f;
            t.commands.setPluginBypassed (plugin, true);
            const auto project = t.folder.getChildFile ("Installed.tracktionedit");
            expect (projectFile::write (*t.edit, project, {}).wasOk());

            const auto o = open (project, [&] (auto& engine) { engine.getPluginManager().knownPluginList.addType (description); });
            const auto plugins = pluginChain::getUserPlugins (o->track (0));
            auto* opened = dynamic_cast<te::ExternalPlugin*> (plugins.getFirst());
            expect (opened != nullptr && opened->getAudioPluginInstance() != nullptr, description.name + " is there");

            if (opened == nullptr || opened->getAudioPluginInstance() == nullptr)
                continue;

            expect (! opened->isEnabled(), description.name + " is still bypassed");

            if (changed >= 0)
                expectWithinAbsoluteError (pluginChain::getParameters (*opened)[changed]->getCurrentValue(), value, 0.01f, description.name);

            logMessage ("Checked " + description.name + ": " + (changed >= 0 ? parameters[changed]->getParameterName() + " = " + juce::String (value, 3) : "no parameters")
                        + ", state " + juce::String (plugin.state[te::IDs::state].toString().length()) + " characters");
        }
    }
};

static InstalledPluginTests installedPluginTests;
