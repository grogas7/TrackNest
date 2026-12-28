#include "FakeDrivers.h"

#include "../src/AppStorage.h"
#include "../src/AudioDeviceSettings.h"
#include "../src/AudioInputs.h"
#include "../src/DevicePanel.h"
#include "../src/HostBehaviour.h"
#include "../src/Preferences.h"
#include "../src/ProjectFile.h"

namespace te = tracktion;

/** Choosing between Windows' own audio and ASIO, on a computer whose drivers are made up. */
class AudioDeviceTests final : public juce::UnitTest
{
public:
    AudioDeviceTests() : UnitTest ("Audio devices", "TrackNest") {}

    void runTest() override
    {
        testChoosingAsio();
        testReturning();
        testDriverChoice();
        testBrokenDrivers();
        testWithoutDriver();
        testStarting();
        testMissingDriver();
        testDriverThatFails();
        testCrash();
        testDriversOwnSettings();
        testUnplugging();
        testPanel();
        testSystemTypes();
    }

private:
    static constexpr auto kAsio = "ASIO";
    static constexpr auto kWindows = "Windows Audio";

    struct Computer
    {
        Computer()      { folder.createDirectory(); }
        ~Computer()     { folder.deleteRecursively(); }

        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("TrackNest device tests " + juce::Uuid().toString());

        FakeDrivers windows { kWindows, { "Speakers", "Headphones" }, { "Microphone", "Line in" } };
        FakeDrivers asio { kAsio, { "Interface", "Another one" }, {}, false };
    };

    /** The part of the app that has to do with devices, from starting it until it ends. */
    struct App
    {
        struct Behaviour final : public HostBehaviour
        {
            bool addSystemAudioIODeviceTypes() override     { return false; }
            bool canScanPluginsOutOfProcess() override      { return false; }
        };

        explicit App (Computer& c)
            : preferences (c.folder),
              engine (std::make_unique<AppStorage> (c.folder), std::make_unique<te::UIBehaviour>(), std::make_unique<Behaviour>()),
              settings (engine)
        {
            manager().addAudioDeviceType (std::make_unique<FakeDriverType> (c.windows));
            manager().addAudioDeviceType (std::make_unique<FakeDriverType> (c.asio));
            settings.openAtStart (preferences);
            update();
        }

        ~App()
        {
            update();
            manager().closeAudioDevice();
            engine.getPropertyStorage().flushSettingsToDisk();
        }

        /** What the message loop would do. */
        void update()
        {
            manager().dispatchPendingMessages();
            engine.getDeviceManager().dispatchPendingUpdates();
        }

        juce::AudioDeviceManager& manager()     { return engine.getDeviceManager().deviceManager; }
        FakeAudioDevice& device()               { return dynamic_cast<FakeAudioDevice&> (*manager().getCurrentAudioDevice()); }

        juce::String getSaved (const char* attribute)
        {
            const auto xml = engine.getPropertyStorage().getXmlProperty (te::SettingID::audio_device_setup);
            return xml != nullptr ? xml->getStringAttribute (attribute) : juce::String();
        }

        Preferences preferences;
        te::Engine engine;
        AudioDeviceSettings settings;
    };

    /** As if the user had chosen this in an earlier session. */
    static void save (Computer& computer, const juce::String& mode, const juce::String& output, const juce::String& input, int size, double rate)
    {
        juce::XmlElement xml ("DEVICESETUP");
        xml.setAttribute ("deviceType", mode);
        xml.setAttribute ("audioOutputDeviceName", output);
        xml.setAttribute ("audioInputDeviceName", input);
        xml.setAttribute ("audioDeviceBufferSize", size);
        xml.setAttribute ("audioDeviceRate", rate);
        AppStorage storage (computer.folder);
        storage.setXmlProperty (te::SettingID::audio_device_setup, xml);
        storage.flushSettingsToDisk();
    }

    static void saveAsio (Computer& computer)       { save (computer, kAsio, "Interface", "Interface", 128, 48000.0); }

    /** The transport finds out in one of them that Tracktion has stopped. */
    static void letTimersRun()
    {
        for (int i = 0; i < 4; ++i)
        {
            juce::Thread::sleep (60);
            juce::Timer::callPendingTimersSynchronously();
        }
    }

    void expectOpen (App& app, const juce::String& mode, const juce::String& output, const juce::String& input)
    {
        expectEquals (app.settings.getMode(), mode);
        expectEquals (app.settings.getOutputDevice(), output);
        expectEquals (app.settings.getInputDevice(), input);
        expect (app.settings.getLatency().has_value(), "something is open");
    }

    //==============================================================================
    void testChoosingAsio()
    {
        beginTest ("ASIO is only used once the user chooses it");
        Computer computer;
        App app (computer);
        expectOpen (app, kWindows, "Speakers", "Microphone");
        expect (computer.asio.opened.isEmpty(), "no driver was touched");
        expect (app.settings.getModes() == juce::StringArray ({ kWindows, kAsio }) && app.settings.canUseMode (kAsio));
        expect (! app.settings.isAsio() && ! app.settings.isAsioDriverMissing() && ! app.settings.hasControlPanel());

        beginTest ("Switching to ASIO while playing goes on playing");
        auto edit = projectFile::createNew (app.engine);
        edit->getTransport().play (false);
        expect (edit->getTransport().isPlaying());
        expect (app.settings.setMode (kAsio).wasOk());
        expectOpen (app, kAsio, "Interface", "Interface");
        expect (edit->getTransport().isPlaying(), "playing");
        expect (app.settings.isAsio() && app.settings.hasControlPanel());
        expect (app.settings.getSharingDescription().isEmpty(), "Windows does not share it");
        expectEquals (app.getSaved ("deviceType"), juce::String (kAsio));

        beginTest ("The driver's inputs are there to record from, one by one and in pairs");
        expectEquals (audioInputs::getAll (app.engine).size(), 6);
        expect (audioInputs::findAccessProblem (app.engine).isEmpty(), "Windows' privacy settings have no say");

        beginTest ("The latency is the driver's own");
        const auto latency = app.settings.getLatency().value_or (AudioDeviceSettings::Latency());
        expect (latency.hasInput && latency.input == app.settings.getBufferSize() + 20 && latency.output == app.settings.getBufferSize() + 10);

        beginTest ("Late blocks that a driver counts are dropouts, and not gaps in the input");
        app.settings.resetLoad();
        computer.asio.numLateBlocks = 3;
        expectEquals (app.settings.getLoad().dropouts, 3);
        expectEquals (app.settings.getLoad().inputGaps, 0);
        edit->getTransport().stop (false, true);
    }

    void testReturning()
    {
        beginTest ("Going back from ASIO brings back the devices that were used before");
        Computer computer;
        save (computer, kWindows, "Headphones", "Line in", 256, 44100.0);
        App app (computer);
        expectOpen (app, kWindows, "Headphones", "Line in");
        expect (app.settings.setMode (kAsio).wasOk());
        expect (app.settings.setMode (kWindows).wasOk());
        expectOpen (app, kWindows, "Headphones", "Line in");
        computer.windows.numLateBlocks = 2;
        app.settings.resetLoad();
        computer.windows.numLateBlocks = 4;
        expectEquals (app.settings.getLoad().inputGaps, 2, "Windows counts lost input");
    }

    void testDriverChoice()
    {
        beginTest ("The input goes along with the driver");
        Computer computer;
        saveAsio (computer);
        App app (computer);
        expect (app.settings.getOutputDevices() == juce::StringArray ({ "Interface", "Another one" }));
        expect (app.settings.getInputDevices() == juce::StringArray ("Interface"));
        expect (app.settings.setOutputDevice ("Another one").wasOk());
        expectOpen (app, kAsio, "Another one", "Another one");
        expect (app.settings.getInputDevices() == juce::StringArray ("Another one"));

        beginTest ("Unless there is to be none");
        expect (app.settings.setInputDevice ({}).wasOk());
        expect (app.settings.setOutputDevice ("Interface").wasOk());
        expectOpen (app, kAsio, "Interface", {});
        expect (app.settings.setInputDevice ("Interface").wasOk());
        expectOpen (app, kAsio, "Interface", "Interface");

        beginTest ("A driver that refuses leaves the other one in use");
        computer.asio.broken = { "Another one" };
        const auto result = app.settings.setOutputDevice ("Another one");
        expect (result.failed() && result.getErrorMessage().contains ("Another one") && result.getErrorMessage().contains ("Nothing is connected"),
                result.getErrorMessage());
        expectOpen (app, kAsio, "Interface", "Interface");

        beginTest ("Buffer sizes and sample rates of the driver");
        expect (app.settings.setBufferSize (512).wasOk() && app.settings.setSampleRate (44100.0).wasOk());
        expectEquals (app.settings.getBufferSize(), 512);
        expectEquals (app.settings.getSampleRate(), 44100.0);
        expect (app.getSaved ("audioDeviceBufferSize") == "512" && app.getSaved ("audioDeviceRate").getDoubleValue() == 44100.0);
    }

    void testBrokenDrivers()
    {
        beginTest ("If the first driver does not work, the next one is tried");
        Computer computer;
        App app (computer);
        computer.asio.broken = { "Interface" };
        expect (app.settings.setMode (kAsio).wasOk());
        expectOpen (app, kAsio, "Another one", "Another one");

        beginTest ("If none does, everything stays as it was");
        expect (app.settings.setMode (kWindows).wasOk());
        computer.asio.broken = { "Interface", "Another one" };
        const auto result = app.settings.setMode (kAsio);
        expect (result.failed() && result.getErrorMessage().contains ("ASIO driver"), result.getErrorMessage());
        expectOpen (app, kWindows, "Speakers", "Microphone");
        expectEquals (app.getSaved ("deviceType"), juce::String (kWindows));
    }

    void testWithoutDriver()
    {
        beginTest ("Without a driver ASIO cannot be chosen, and nothing is interrupted to find out");
        Computer computer;
        computer.asio.outputs.clear();
        App app (computer);
        expect (app.settings.isAsioDriverMissing() && ! app.settings.canUseMode (kAsio));
        expect (app.settings.getProblem().isEmpty(), "which is no problem");
        const auto numOpened = computer.windows.opened.size();
        const auto result = app.settings.setMode (kAsio);
        expect (result.failed() && result.getErrorMessage().contains ("No ASIO driver"));
        expectEquals (computer.windows.opened.size(), numOpened);
        expectOpen (app, kWindows, "Speakers", "Microphone");

        DevicePanel panel (app.settings);
        expect (shows (panel, "No ASIO driver found, using WASAPI"), "the panel says so");
        auto* mode = findBox (panel, "Mode");
        expect (mode != nullptr && mode->getNumItems() == 2 && mode->isItemEnabled (mode->getItemId (0)) && ! mode->isItemEnabled (mode->getItemId (1)));
        expect (! isShown (panel, "ASIO control panel"));
    }

    //==============================================================================
    void testStarting()
    {
        beginTest ("The driver and its settings are kept for the next start");
        Computer computer;

        {
            saveAsio (computer);
            App app (computer);
            expectOpen (app, kAsio, "Interface", "Interface");
            expect (app.settings.setOutputDevice ("Another one").wasOk() && app.settings.setBufferSize (512).wasOk());
            expect (app.settings.setSampleRate (44100.0).wasOk());
        }

        computer.asio.opened.clear();
        App app (computer);
        expectOpen (app, kAsio, "Another one", "Another one");
        expectEquals (app.settings.getBufferSize(), 512);
        expectEquals (app.settings.getSampleRate(), 44100.0);
        expect (app.settings.getProblem().isEmpty() && ! computer.asio.opened.contains ("Interface"));
        expect (app.preferences.getAudioDriverBeingOpened().isEmpty());
    }

    void testMissingDriver()
    {
        beginTest ("If the driver is gone, Windows' own audio is used for now");
        Computer computer;
        saveAsio (computer);
        computer.asio.outputs = { "Another one" };

        {
            App app (computer);
            expectOpen (app, kWindows, "Speakers", "Microphone");
            expect (app.settings.getProblem().contains ("Interface") && app.settings.getProblem().contains ("not installed"), app.settings.getProblem());
            expect (! app.settings.getProblem().contains ("choose ASIO"), "that would not help");
            expect (computer.asio.opened.isEmpty(), "another driver is not what the user chose");
            expectEquals (app.getSaved ("audioOutputDeviceName"), juce::String ("Interface"));
        }

        beginTest ("And used again as soon as it is back");
        computer.asio.outputs = { "Interface" };
        App app (computer);
        expectOpen (app, kAsio, "Interface", "Interface");
        expectEquals (app.settings.getBufferSize(), 128);

        beginTest ("Also when it was the last one");
        Computer other;
        saveAsio (other);
        other.asio.outputs.clear();
        App without (other);
        expectOpen (without, kWindows, "Speakers", "Microphone");
        expect (without.settings.getProblem().isNotEmpty() && without.settings.isAsioDriverMissing());
    }

    void testDriverThatFails()
    {
        beginTest ("If the device is not connected, Windows' own audio is used for now");
        Computer computer;
        saveAsio (computer);
        computer.asio.broken = { "Interface" };

        {
            App app (computer);
            expectOpen (app, kWindows, "Speakers", "Microphone");
            expect (app.settings.getProblem().contains ("Nothing is connected") && app.settings.getProblem().contains ("choose ASIO"), app.settings.getProblem());
            expect (! computer.asio.opened.contains ("Another one"), "another driver is not what the user chose");
        }

        beginTest ("A choice made then counts");
        {
            App app (computer);
            expect (app.settings.setOutputDevice ("Headphones").wasOk());
            expect (app.settings.getProblem().isEmpty(), "and the matter is settled");
        }

        computer.asio.broken.clear();
        App app (computer);
        expectOpen (app, kWindows, "Headphones", "Microphone");
    }

    void testCrash()
    {
        beginTest ("A driver that brought the app down is not opened again by itself");
        Computer computer;
        saveAsio (computer);
        Preferences (computer.folder).setAudioDriverBeingOpened ("Interface");

        {
            App app (computer);
            expectOpen (app, kWindows, "Speakers", "Microphone");
            expect (app.settings.getProblem().contains ("ended unexpectedly"), app.settings.getProblem());
            expect (computer.asio.opened.isEmpty());
        }

        App app (computer);
        expectOpen (app, kWindows, "Speakers", "Microphone");
        expect (app.settings.getProblem().isEmpty() && computer.asio.opened.isEmpty(), "nor the time after that");
    }

    //==============================================================================
    void testDriversOwnSettings()
    {
        beginTest ("Playback goes on when the driver asks to be opened again");
        Computer computer;
        saveAsio (computer);

        {
            App app (computer);
            auto edit = projectFile::createNew (app.engine);
            app.update();
            edit->getTransport().play (false);
            letTimersRun();
            expect (edit->getTransport().isPlaying(), "before");
            app.device().restartByItself();
            app.update();
            letTimersRun();
            expect (edit->getTransport().isPlaying(), "after");
            edit->getTransport().stop (false, true);
            app.device().restartByItself();
            app.update();
            expect (! edit->getTransport().isPlaying(), "but it does not begin to");
        }

        beginTest ("A buffer size that the driver changes by itself is kept");

        {
            App app (computer);
            computer.asio.suggestedSize = 512;
            app.device().restartByItself();
            app.update();
            expectEquals (app.settings.getBufferSize(), 512);
            expectEquals (app.getSaved ("audioDeviceBufferSize"), juce::String ("512"));
        }

        App app (computer);
        expectEquals (app.settings.getBufferSize(), 512, "for the next start as well");

        beginTest ("So is one that the user chooses in the driver's window");
        computer.asio.sizeChosenInWindow = 256;
        computer.asio.isWindowWaiting = true;
        expect (app.settings.showControlPanel().wasOk());
        expectEquals (computer.asio.numTimesShown, 1);
        expectEquals (app.settings.getBufferSize(), 256);
        expectEquals (app.getSaved ("audioDeviceBufferSize"), juce::String ("256"));

        beginTest ("Only looking at the window changes nothing");
        expect (app.settings.setBufferSize (128).wasOk());
        expect (app.settings.showControlPanel().wasOk());
        expectEquals (app.settings.getBufferSize(), 128);

        beginTest ("A driver that does not wait has nothing to say yet");
        computer.asio.isWindowWaiting = false;
        computer.asio.sizeChosenInWindow = 0;
        const auto numOpened = computer.asio.opened.size();
        expect (app.settings.showControlPanel().wasOk());
        expectEquals (computer.asio.opened.size(), numOpened);
    }

    void testUnplugging()
    {
        beginTest ("If the driver stops working, Windows' own audio takes over");
        Computer computer;
        saveAsio (computer);
        App app (computer);
        auto edit = projectFile::createNew (app.engine);
        edit->getTransport().play (false);
        computer.asio.broken = { "Interface" };
        app.device().restartByItself();
        app.update();
        expectOpen (app, kWindows, "Speakers", "Microphone");
        expect (app.settings.getProblem().contains ("Interface"), app.settings.getProblem());
        expect (edit->getTransport().isPlaying(), "still playing");
        expectEquals (app.getSaved ("deviceType"), juce::String (kAsio), "the choice stays");
        edit->getTransport().stop (false, true);
    }

    //==============================================================================
    static juce::ComboBox* findBox (juce::Component& panel, const juce::String& title)
    {
        for (auto* child : panel.getChildren())
            if (auto* box = dynamic_cast<juce::ComboBox*> (child); box != nullptr && box->getTitle() == title)
                return box;

        return nullptr;
    }

    static bool shows (juce::Component& panel, const juce::String& words)
    {
        for (auto* child : panel.getChildren())
            if (auto* label = dynamic_cast<juce::Label*> (child); label != nullptr && label->getText().contains (words))
                return true;

        return false;
    }

    static bool isShown (juce::Component& panel, const juce::String& buttonText)
    {
        for (auto* child : panel.getChildren())
            if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getButtonText() == buttonText)
                return button->isVisible();

        return false;
    }

    void testPanel()
    {
        beginTest ("The panel has one box for the driver, and a button for its window");
        Computer computer;
        saveAsio (computer);
        App app (computer);
        DevicePanel panel (app.settings);
        panel.setSize (333, DevicePanel::kHeight);
        auto* driver = findBox (panel, "Driver");
        auto* input = findBox (panel, "Input");
        expect (driver != nullptr && driver->getText() == "Interface" && driver->getNumItems() == 2);
        expect (input != nullptr && input->getText() == "Interface" && input->getNumItems() == 2, "itself, or none");
        expect (isShown (panel, "ASIO control panel") && shows (panel, "Device access: ASIO driver") && ! shows (panel, "No ASIO driver"));

        beginTest ("Sizes that the driver refuses are greyed out");
        auto* size = findBox (panel, "Buffer size");
        expect (size != nullptr && size->getSelectedId() == 128);

        for (const auto number : { 64, 128, 256, 512, 1024 })
            expect (size != nullptr && size->isItemEnabled (number) == computer.asio.bufferSizes.contains (number), juce::String (number));

        auto* rate = findBox (panel, "Sample rate");
        expect (rate != nullptr && rate->getNumItems() == 2 && rate->getSelectedId() == 48000);

        beginTest ("Everything has its place");
        for (auto* child : panel.getChildren())
            if (child->isVisible())
                expect (panel.getLocalBounds().contains (child->getBounds()) && ! child->getBounds().isEmpty(), child->getName() + child->getTitle());

        beginTest ("The latency follows the driver");
        expect (shows (panel, "286 samples"), "2 x 128 + 10 + 20");
        expect (app.settings.setBufferSize (512).wasOk());
        expect (shows (panel, "1054 samples"), "2 x 512 + 10 + 20");

        beginTest ("If the driver stops, the panel says why, and is as it always was");
        computer.asio.broken = { "Interface" };
        app.device().restartByItself();
        app.update();
        expect (shows (panel, "could not be used") && ! isShown (panel, "ASIO control panel"));
        expect (findBox (panel, "Output") != nullptr && findBox (panel, "Driver") == nullptr);
    }

    void testSystemTypes()
    {
        beginTest ("The app is built with ASIO on Windows, and only there");
        const std::unique_ptr<juce::AudioIODeviceType> asio (juce::AudioIODeviceType::createAudioIODeviceType_ASIO());

        // JUCE does not define this as 0 elsewhere, but not at all.
       #if JUCE_WINDOWS
        expect (asio != nullptr);
        expect (asio != nullptr && asio->getTypeName() == kAsio && ! asio->hasSeparateInputsAndOutputs());
       #else
        expect (asio == nullptr);
       #endif
    }
};

static AudioDeviceTests audioDeviceTests;
