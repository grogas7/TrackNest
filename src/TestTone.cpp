#include "TestTone.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <memory>

namespace
{

// The file's own rate, unrelated to the device's: Tracktion resamples on playback.
constexpr double kFileSampleRate = 48000.0;

// 440 Hz for exactly 2 s is a whole number of cycles, so it loops without a click.
constexpr double kFrequency = 440.0;
constexpr int kNumSamples = 96000;

// About -14 dBFS: clearly audible without being startling on headphones.
constexpr float kAmplitude = 0.2f;

juce::AudioBuffer<float> renderTone()
{
    juce::AudioBuffer<float> buffer (1, kNumSamples);

    for (int i = 0; i < kNumSamples; ++i)
    {
        const auto phase = juce::MathConstants<double>::twoPi * kFrequency * i / kFileSampleRate;
        buffer.setSample (0, i, kAmplitude * (float) std::sin (phase));
    }

    return buffer;
}

} // namespace

juce::Result createTestToneIfMissing (const juce::File& file)
{
    if (file.existsAsFile())
        return juce::Result::ok();

    if (const auto result = file.getParentDirectory().createDirectory(); result.failed())
        return result;

    // Written elsewhere and then moved, so a crash part-way through cannot leave a
    // truncated file that later launches would accept.
    juce::TemporaryFile temporary (file);

    {
        std::unique_ptr<juce::OutputStream> stream = temporary.getFile().createOutputStream();

        if (stream == nullptr)
            return juce::Result::fail ("Could not write " + temporary.getFile().getFullPathName());

        const auto writer = juce::WavAudioFormat().createWriterFor (
            stream,
            juce::AudioFormatWriterOptions().withSampleRate (kFileSampleRate)
                                            .withNumChannels (1)
                                            .withBitsPerSample (16));

        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (renderTone(), 0, kNumSamples))
            return juce::Result::fail ("Could not write the test tone");
    }

    if (! temporary.overwriteTargetFileWithTemporary())
        return juce::Result::fail ("Could not create " + file.getFullPathName());

    return juce::Result::ok();
}
