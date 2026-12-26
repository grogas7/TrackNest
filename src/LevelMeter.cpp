#include "LevelMeter.h"

#include "DarkLookAndFeel.h"

namespace te = tracktion;

namespace
{

constexpr int kRefreshHz = 30;
constexpr float kFallPerFrame = 0.022f;
constexpr juce::uint32 kPeakHoldMs = 1500;

} // namespace

LevelMeter::LevelMeter (std::function<te::LevelMeasurer*()> find)
    : findMeasurer (std::move (find))
{
    setTitle ("Level");
    startTimerHz (kRefreshHz);
}

LevelMeter::~LevelMeter()
{
    attachTo (nullptr);
}

void LevelMeter::attachTo (te::LevelMeasurer* newMeasurer)
{
    if (measurer.get() == newMeasurer)
        return;

    if (measurer != nullptr)
        measurer->removeClient (client);

    measurer = newMeasurer;
    client.reset();

    if (newMeasurer != nullptr)
        newMeasurer->addClient (client);
}

void LevelMeter::timerCallback()
{
    attachTo (findMeasurer());

    const auto now = juce::Time::getMillisecondCounter();
    auto needsRepaint = false;

    for (int i = 0; i < (int) channels.size(); ++i)
    {
        auto& channel = channels[(size_t) i];
        const auto before = channel;

        // A mono track has one channel, which is what both sides hear.
        const auto db = client.getAndClearAudioLevel (i < client.getNumChannelsUsed() ? i : 0).dB;
        const auto position = measurer != nullptr && db > -100.0f ? te::decibelsToVolumeFaderPosition (db) : 0.0f;

        channel.level = juce::jmax (position, channel.level - kFallPerFrame, 0.0f);
        channel.hasClipped = channel.hasClipped || (measurer != nullptr && db > 0.0f);

        if (channel.level >= channel.peak || now - channel.peakTime > kPeakHoldMs)
        {
            channel.peak = channel.level;
            channel.peakTime = now;
        }

        needsRepaint = needsRepaint || channel.level != before.level || channel.peak != before.peak
                                    || channel.hasClipped != before.hasClipped;
    }

    if (needsRepaint)
        repaint();
}

void LevelMeter::mouseDown (const juce::MouseEvent&)
{
    for (auto& channel : channels)
        channel.hasClipped = false;

    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    const auto gap = 2;
    const auto width = (area.getWidth() - gap) / 2;
    const auto warningPosition = te::decibelsToVolumeFaderPosition (-9.0f);

    for (const auto& channel : channels)
    {
        auto bar = area.removeFromLeft (width);
        area.removeFromLeft (gap);

        g.setColour (channel.hasClipped ? palette::record : palette::outline);
        g.fillRect (bar.removeFromTop (4));
        bar.removeFromTop (1);

        g.setColour (palette::background);
        g.fillRect (bar);

        const auto yFor = [&bar] (float position) { return bar.getBottom() - juce::roundToInt (position * (float) bar.getHeight()); };
        const auto warningY = yFor (warningPosition);

        g.setColour (palette::meter);
        g.fillRect (bar.withTop (juce::jmax (warningY, yFor (juce::jmin (1.0f, channel.level)))));

        if (channel.level > warningPosition)
        {
            g.setColour (palette::warning);
            g.fillRect (bar.withTop (yFor (juce::jmin (1.0f, channel.level))).withBottom (warningY));
        }

        if (channel.peak > 0.02f)
        {
            g.setColour (channel.peak > warningPosition ? palette::warning : palette::meter);
            g.fillRect (bar.getX(), yFor (juce::jmin (1.0f, channel.peak)), bar.getWidth(), 1);
        }
    }
}
