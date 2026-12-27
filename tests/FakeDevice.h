#pragma once

#include <tracktion_engine/tracktion_engine.h>

#include <cmath>

/** An audio device with two inputs, which the test feeds and runs by hand. */
class FakeDevice final
{
public:
    explicit FakeDevice (tracktion::Engine& e)
        : engine (e)
    {
        auto& manager = engine.getDeviceManager();
        parameters.sampleRate = 48000.0;
        parameters.blockSize = 480;
        device.initialise (parameters);
        device.prepareToPlay (parameters.sampleRate, parameters.blockSize);
        manager.setCpuLimitBeforeMuting (1000.0);

        // Tracktion splits the inputs of a hosted device into single ones. Whatever layout
        // it is asked to apply, it takes the one that HostBehaviour describes.
        manager.applyWaveDeviceLayout (juce::XmlElement ("LAYOUT"));
        manager.dispatchPendingUpdates();
        ((juce::Timer&) manager).timerCallback();       // Lists the MIDI devices. See MidiTests.
        previousOutput.clear();
    }

    ~FakeDevice()
    {
        engine.getDeviceManager().deviceManager.closeAudioDevice();
        engine.getDeviceManager().removeHostedAudioDeviceInterface();
    }

    /** Levels of the tones going into the two inputs. */
    float left = 0, right = 0;

    /** Instead of the tones, sends the output back in, as a cable between them would. */
    bool isLoopedBack = false;

    /** Runs the audio callback, and returns the highest level that came out. */
    float run (double seconds)
    {
        juce::AudioBuffer<float> audio (2, parameters.blockSize);
        juce::MidiBuffer midi;
        auto loudest = 0.0f;

        for (int block = 0; block < juce::roundToInt (seconds * parameters.sampleRate / parameters.blockSize); ++block)
        {
            if (isLoopedBack)
            {
                audio.makeCopyOf (previousOutput, true);
            }
            else
            {
                for (int i = 0; i < parameters.blockSize; ++i)
                {
                    const auto sample = (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * (double) time++ / parameters.sampleRate);
                    audio.setSample (0, i, sample * left);
                    audio.setSample (1, i, sample * right);
                }
            }

            device.processBlock (audio, midi);
            previousOutput.makeCopyOf (audio, true);
            loudest = juce::jmax (loudest, audio.getMagnitude (0, audio.getNumSamples()));

            // Lets the thread that writes the file keep up.
            juce::Thread::sleep (1);
        }

        return loudest;
    }

private:
    tracktion::Engine& engine;
    tracktion::HostedAudioDeviceInterface& device { engine.getDeviceManager().getHostedAudioDeviceInterface() };
    tracktion::HostedAudioDeviceInterface::Parameters parameters;
    juce::AudioBuffer<float> previousOutput { 2, 480 };
    juce::int64 time = 0;
};
