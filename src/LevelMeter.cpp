#include "LevelMeter.h"

#include "Theme.h"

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
    // Works in lengths along the bars and across them, for a meter that stands or lies.
    const auto isStanding = getHeight() > getWidth();
    const auto length = isStanding ? getHeight() : getWidth();
    const auto breadth = isStanding ? getWidth() : getHeight();
    constexpr int gap = 1;
    const auto barBreadth = (breadth - gap) / 2;

    constexpr int clipLight = 3;
    const auto scaleLength = length - clipLight - 1;
    const auto warningPosition = te::decibelsToVolumeFaderPosition (-9.0f), loudPosition = te::decibelsToVolumeFaderPosition (0.0f);

    for (int i = 0; i < (int) channels.size(); ++i)
    {
        const auto& channel = channels[(size_t) i];

        const auto fill = [&] (int start, int end)
        {
            const auto across = i * (barBreadth + gap);
            g.fillRect (isStanding ? juce::Rectangle<int> (across, length - end, barBreadth, end - start)
                                   : juce::Rectangle<int> (start, across, end - start, barBreadth));
        };

        const auto toLength = [scaleLength] (float position) { return juce::roundToInt (juce::jmin (1.0f, position) * (float) scaleLength); };
        const auto level = toLength (channel.level), peak = toLength (channel.peak);

        g.setColour (channel.hasClipped ? palette::record() : palette::border());
        fill (length - clipLight, length);
        g.setColour (palette::canvas());
        fill (0, scaleLength);

        // Each part of the scale has a colour, so how loud it is shows without reading it.
        const std::pair<float, Token> parts[] = { { warningPosition, Token::meter }, { loudPosition, Token::warning }, { 1.0f, Token::record } };
        auto start = 0;

        for (const auto& [upTo, colour] : parts)
        {
            const auto end = toLength (upTo);

            if (level > start)
            {
                g.setColour (theme::get (colour));
                fill (start, juce::jmin (level, end));
            }

            start = end;
        }

        if (channel.peak > 0.02f)
        {
            g.setColour (channel.peak > loudPosition ? palette::record() : channel.peak > warningPosition ? palette::warning() : palette::meter());
            fill (juce::jmax (0, peak - 1), juce::jmax (1, peak));
        }
    }
}

te::LevelMeasurer* getMasterMeasurer (te::Edit& edit)
{
    auto* context = edit.getCurrentPlaybackContext();
    return context != nullptr ? &context->masterLevels : nullptr;
}
