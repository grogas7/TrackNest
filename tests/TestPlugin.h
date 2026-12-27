#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Stands in for VST3 plugins, which a computer that runs the tests need not have. Tracktion
    treats it like any other: only the last step, loading the file, is replaced.

    The effect multiplies what comes in by its gain. The instrument plays a square wave for the
    notes it gets. Both have a setting that is not a parameter, as many plugins do.
*/
class TestPlugin final : public juce::AudioPluginInstance
{
public:
    /** Has the engine make these for descriptions that come from here. */
    static void makeAvailable (tracktion::Engine& engine)
    {
        auto& manager = engine.getPluginManager();

        for (const auto isInstrument : { false, true })
            manager.knownPluginList.addType (describe (isInstrument));

        manager.createPluginInstance = [] (const juce::PluginDescription& description, double, int, juce::String&)
        {
            return std::make_unique<TestPlugin> (description);
        };
    }

    static juce::PluginDescription describe (bool isInstrument)
    {
        juce::PluginDescription description;
        description.name = isInstrument ? "Test synth" : "Test effect";
        description.pluginFormatName = "VST3";
        description.manufacturerName = "TrackNest tests";
        description.version = "1.0";
        description.fileOrIdentifier = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                           .getChildFile (description.name + ".vst3").getFullPathName();
        description.uniqueId = isInstrument ? 0x7e570001 : 0x7e570002;
        description.isInstrument = isInstrument;
        description.numInputChannels = isInstrument ? 0 : 2;
        description.numOutputChannels = 2;
        return description;
    }

    explicit TestPlugin (const juce::PluginDescription& d)
        : AudioPluginInstance (d.isInstrument ? BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo())
                                              : BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                                                 .withOutput ("Out", juce::AudioChannelSet::stereo())),
          description (d)
    {
        for (const auto* name : { "Gain", "Tone" })
            addHostedParameter (std::make_unique<Parameter> (name));
    }

    static TestPlugin* get (tracktion::Plugin* plugin)
    {
        auto* external = dynamic_cast<tracktion::ExternalPlugin*> (plugin);
        return external != nullptr ? dynamic_cast<TestPlugin*> (external->getAudioPluginInstance()) : nullptr;
    }

    juce::String preset { "Init" };

    /** Some crash if they are reset before they were ever prepared. */
    void reset() override       { wasResetTooEarly = wasResetTooEarly || ! isPrepared; ++numResets; }
    bool isPrepared = false, wasResetTooEarly = false;
    int numResets = 0;

    /** Says that something has changed, as plugins do for reasons of their own. */
    void announceChange()       { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }

    //==============================================================================
    void fillInPluginDescription (juce::PluginDescription& d) const override        { d = description; }
    const juce::String getName() const override                                     { return description.name; }
    void prepareToPlay (double rate, int) override                                  { sampleRate = rate; isPrepared = true; }
    void releaseResources() override                                                {}
    bool acceptsMidi() const override                                               { return description.isInstrument; }
    bool producesMidi() const override                                              { return false; }
    double getTailLengthSeconds() const override                                    { return 0; }
    juce::AudioProcessorEditor* createEditor() override                             { return new juce::GenericAudioProcessorEditor (*this); }
    bool hasEditor() const override                                                 { return true; }
    int getNumPrograms() override                                                   { return 1; }
    int getCurrentProgram() override                                                { return 0; }
    void setCurrentProgram (int) override                                           {}
    const juce::String getProgramName (int) override                                { return {}; }
    void changeProgramName (int, const juce::String&) override                      {}

    void processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        const auto gain = getParameters()[0]->getValue();

        if (! description.isInstrument)
        {
            audio.applyGain (gain);
            return;
        }

        audio.clear();
        auto message = midi.cbegin();

        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            for (; message != midi.cend() && (*message).samplePosition <= i; ++message)
            {
                if (const auto m = (*message).getMessage(); m.isNoteOn())
                    increment = m.getMidiNoteInHertz (m.getNoteNumber()) / sampleRate;
                else if (m.isNoteOff() || m.isAllNotesOff())
                    increment = 0;
            }

            phase = std::fmod (phase + increment, 1.0);

            if (increment > 0)
                for (int channel = 0; channel < audio.getNumChannels(); ++channel)
                    audio.setSample (channel, i, phase < 0.5 ? gain : -gain);
        }
    }

    void getStateInformation (juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream stream (data, false);
        stream.writeString (preset);
        stream.writeFloat (getParameters()[0]->getValue());

        // Leaves its other parameter out, as AmpliTube does with some of its own.
    }

    void setStateInformation (const void* data, int size) override
    {
        juce::MemoryInputStream stream (data, (size_t) size, false);
        preset = stream.readString();
        getParameters()[0]->setValue (stream.readFloat());
    }

private:
    struct Parameter final : public juce::HostedAudioProcessorParameter
    {
        explicit Parameter (juce::String n) : name (std::move (n)) {}

        juce::String getParameterID() const override                        { return name; }
        float getValue() const override                                     { return value; }
        void setValue (float v) override                                    { value = v; }
        float getDefaultValue() const override                              { return 1.0f; }
        juce::String getName (int length) const override                    { return name.substring (0, length); }
        juce::String getLabel() const override                              { return {}; }
        float getValueForText (const juce::String& text) const override     { return text.getFloatValue(); }

        const juce::String name;
        std::atomic<float> value { 1.0f };
    };

    const juce::PluginDescription description;
    double sampleRate = 44100.0, phase = 0, increment = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TestPlugin)
};
