#include "StressProject.h"

#include "TestEdit.h"

#include "../src/Automation.h"
#include "../src/PluginChain.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace te = tracktion;

namespace
{

constexpr int kNumAudioTracks = 8, kNumMidiTracks = 2;
constexpr double kLongestFile = 30.0, kMidiClipSeconds = 16.0;     // Eight bars.

te::TimePosition at (double seconds)        { return te::TimePosition::fromSeconds (seconds); }

/** Three notes over a pulse of noise. Each file is different, so that none is shared. */
juce::Result writeAudio (const juce::File& file, int index, double seconds)
{
    const auto isEven = index % 2 == 0;
    const auto sampleRate = isEven ? 48000.0 : 44100.0;
    const auto root = 110.0 * std::exp2 (index / 12.0);
    juce::AudioBuffer<float> audio (2, juce::roundToInt (seconds * sampleRate));
    juce::Random random (index);

    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const auto time = i / sampleRate;
        const auto pulse = std::exp (-12.0 * std::fmod (time, 0.25));

        for (int channel = 0; channel < 2; ++channel)
        {
            auto sample = 0.4 * pulse * (random.nextDouble() - 0.5);

            for (const auto ratio : { 1.0, 1.5, 2.5 })
                sample += 0.06 * std::sin (juce::MathConstants<double>::twoPi * root * ratio * time + channel);

            audio.setSample (channel, i, (float) sample);
        }
    }

    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();

    if (stream == nullptr)
        return juce::Result::fail ("Could not write " + file.getFullPathName());

    const auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sampleRate)
                                                                                                         .withNumChannels (2)
                                                                                                         .withBitsPerSample (isEven ? 24 : 16));

    return writer != nullptr && writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples())
               ? juce::Result::ok() : juce::Result::fail ("Could not write " + file.getFullPathName());
}

void addNotes (te::MidiClip& clip, int track)
{
    const auto add = [&clip] (int pitch, double beat, double length)
    {
        clip.getSequence().addNote (pitch, te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (length), 90, 0, nullptr);
    };

    constexpr int chord[] = { 0, 4, 7, 11 };
    const auto numBeats = juce::roundToInt (clip.getLengthInBeats().inBeats());

    for (int beat = 0; beat < numBeats; ++beat)
    {
        if (beat % 2 == 0)
            for (const auto interval : chord)
                add (48 + 12 * track + interval, beat, 1.8);

        for (int i = 0; i < 4; ++i)
            add (72 + chord[(beat + i) % 4], beat + i * 0.25, 0.2);
    }
}

/** Moves a parameter up and down between two values, more than once a second. */
void automate (te::AutomatableParameter& parameter, float low, float high, double seconds)
{
    for (int i = 0; i * 0.4 < seconds; ++i)
        parameter.getCurve().addPoint (at (i * 0.4), i % 2 == 0 ? low : high, 0.0f, nullptr);
}

std::vector<juce::PluginDescription> findEffects (const juce::File& settings)
{
    std::vector<juce::PluginDescription> effects;

    if (const auto xml = juce::parseXML (settings))
        for (auto* value : xml->getChildWithTagNameIterator ("VALUE"))
            if (value->getStringAttribute ("name").startsWith ("knownPluginList"))
                if (auto* plugins = value->getFirstChildElement())
                    for (auto* plugin : plugins->getChildIterator())
                        if (juce::PluginDescription description; description.loadFromXml (*plugin) && ! description.isInstrument)
                            effects.push_back (description);

    std::sort (effects.begin(), effects.end(), [] (const auto& a, const auto& b) { return a.name.compareNatural (b.name) < 0; });
    return effects;
}

bool addEffect (te::AudioTrack& track, const juce::PluginDescription& description, double seconds)
{
    // Tracktion only loads plugins from this list, which a scan would have filled.
    track.edit.engine.getPluginManager().knownPluginList.addType (description);
    const auto plugin = track.edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, description);
    plugin->initialiseFully();

    if (auto* external = dynamic_cast<te::ExternalPlugin*> (plugin.get()); external == nullptr || external->getAudioPluginInstance() == nullptr)
        return false;

    track.pluginList.insertPlugin (plugin, pluginChain::getInsertIndex (track, false), nullptr);
    const auto parameters = pluginChain::getParameters (*plugin);
    const auto found = std::find_if (parameters.begin(), parameters.end(), [] (auto* parameter) { return ! parameter->isDiscrete(); });

    if (found != parameters.end())
        automate (**found, 0.4f, 0.6f, seconds);

    std::cout << "Added " << description.name << " to " << track.getName() << std::endl;
    return true;
}

} // namespace

juce::Result writeStressProject (const juce::File& folder, double seconds, const juce::File& plugins)
{
    TestEdit t;
    juce::Array<juce::File> files;

    if (const auto result = folder.createDirectory(); result.failed())
        return result;

    for (int i = 0; i < kNumAudioTracks; ++i)
    {
        files.add (folder.getChildFile ("Part " + juce::String (i + 1) + ".wav"));

        if (const auto result = writeAudio (files.getLast(), i, std::min (seconds, kLongestFile)); result.failed())
            return result;
    }

    while (t.commands.getTracks().size() < kNumAudioTracks + kNumMidiTracks)
        t.commands.addTrack();

    auto* bus = t.commands.addReturnTrack();

    for (int i = 0; i < kNumAudioTracks + kNumMidiTracks; ++i)
    {
        auto& track = t.track (i);
        auto& fader = *track.getVolumePlugin();

        if (i < kNumAudioTracks)
        {
            juce::Array<juce::File> parts;

            for (int part = 0; part * kLongestFile < seconds; ++part)
                parts.add (files[(i + part) % files.size()]);

            if (const auto result = t.commands.importFiles (parts, &track, {}); result.failed())
                return result;
        }
        else
        {
            const auto synth = t.edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {});
            track.pluginList.insertPlugin (synth, pluginChain::getInsertIndex (track, true), nullptr);

            for (auto start = 0.0; start < seconds; start += kMidiClipSeconds)
            {
                auto* clip = t.commands.insertMidiClip (track, at (start));
                t.commands.trimClipEnd (*clip, at (std::min (start + kMidiClipSeconds, seconds)));
                addNotes (*clip, i - kNumAudioTracks);
            }
        }

        t.commands.addSend (track, *bus);
        automate (*fader.volParam, te::decibelsToVolumeFaderPosition (-14.0f), te::decibelsToVolumeFaderPosition (-8.0f), seconds);
        automate (*fader.panParam, -0.5f, 0.5f, seconds);
    }

    // Two of these are shown, as the timeline has to draw them too.
    automation::setLaneShown (t.track (0), *t.track (0).getVolumePlugin()->volParam, true);
    automation::setLaneShown (t.track (1), *t.track (1).getVolumePlugin()->panParam, true);

    const auto effects = findEffects (plugins);

    if (effects.size() > 0 && ! addEffect (t.track (0), effects[0], seconds))    return juce::Result::fail ("Could not load " + effects[0].name);
    if (effects.size() > 1 && ! addEffect (*bus, effects[1], seconds))           return juce::Result::fail ("Could not load " + effects[1].name);

    t.edit->getMasterVolumePlugin()->setVolumeDb (-50.0f);
    return projectFile::write (*t.edit, folder.getChildFile ("Stress.tracktionedit"), {});
}

juce::Result writeStressProject (const juce::File& folder)
{
    const auto settings = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile (JUCE_APPLICATION_NAME_STRING).getChildFile ("Settings.xml");
    const auto result = writeStressProject (folder, 660.0, settings);
    std::cout << (result.wasOk() ? "Wrote " + folder.getChildFile ("Stress.tracktionedit").getFullPathName() : result.getErrorMessage()) << std::endl;
    return result;
}
