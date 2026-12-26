#include "AppLogo.h"

#include <TrackNestAssets.h>

std::unique_ptr<juce::Drawable> appLogo::create()
{
    return juce::Drawable::createFromImageData (TrackNestAssets::logo_svg, (size_t) TrackNestAssets::logo_svgSize);
}

juce::Image appLogo::render (int size)
{
    juce::Image image (juce::Image::ARGB, size, size, true, juce::SoftwareImageType());

    if (const auto logo = create())
    {
        juce::Graphics g (image);
        logo->drawWithin (g, image.getBounds().toFloat(), juce::RectanglePlacement::centred, 1.0f);
    }

    return image;
}

juce::Image appLogo::renderForWindow (double displayScale)
{
    // Windows shows it at up to 32 pixels on the taskbar, times the scale of the display.
    const auto needed = 32.0 * displayScale;
    return render (needed <= 32.0 ? 32 : needed <= 64.0 ? 64 : 128);
}

//==============================================================================
AppLogo::AppLogo()
    : logo (appLogo::create())
{
    setTitle (JUCE_APPLICATION_NAME_STRING " logo");
}

void AppLogo::paint (juce::Graphics& g)
{
    if (logo != nullptr)
        logo->drawWithin (g, getLocalBounds().toFloat(), juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, 1.0f);
}
