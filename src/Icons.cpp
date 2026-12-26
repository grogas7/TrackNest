#include "Icons.h"

#include "DarkLookAndFeel.h"

namespace
{

constexpr float kLineWidth = 0.11f;

juce::Path outline (const juce::Path& path)
{
    juce::Path result;
    juce::PathStrokeType (kLineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
        .createStrokedPath (result, path);
    return result;
}

juce::Path panel (juce::Line<float> divider, juce::Rectangle<float> filled)
{
    juce::Path lines;
    lines.addRoundedRectangle (0.08f, 0.16f, 0.84f, 0.68f, 0.08f);
    lines.startNewSubPath (divider.getStart());
    lines.lineTo (divider.getEnd());

    auto result = outline (lines);
    result.addRectangle (filled);
    return result;
}

} // namespace

juce::Path icons::play()
{
    juce::Path path;
    path.addTriangle (0.24f, 0.12f, 0.24f, 0.88f, 0.88f, 0.5f);
    return path;
}

juce::Path icons::stop()
{
    juce::Path path;
    path.addRoundedRectangle (0.2f, 0.2f, 0.6f, 0.6f, 0.06f);
    return path;
}

juce::Path icons::loop()
{
    juce::Path line;
    line.startNewSubPath (0.68f, 0.24f);
    line.lineTo (0.3f, 0.24f);
    line.quadraticTo (0.1f, 0.24f, 0.1f, 0.5f);
    line.quadraticTo (0.1f, 0.76f, 0.3f, 0.76f);
    line.lineTo (0.7f, 0.76f);
    line.quadraticTo (0.9f, 0.76f, 0.9f, 0.5f);

    auto path = outline (line);
    path.addTriangle (0.64f, 0.06f, 0.64f, 0.42f, 0.9f, 0.24f);
    return path;
}

juce::Path icons::record()
{
    juce::Path path;
    path.addEllipse (0.18f, 0.18f, 0.64f, 0.64f);
    return path;
}

juce::Path icons::undo()
{
    juce::Path line;
    line.startNewSubPath (0.26f, 0.34f);
    line.lineTo (0.62f, 0.34f);
    line.quadraticTo (0.88f, 0.34f, 0.88f, 0.58f);
    line.quadraticTo (0.88f, 0.82f, 0.62f, 0.82f);
    line.lineTo (0.36f, 0.82f);

    auto path = outline (line);
    path.addTriangle (0.34f, 0.12f, 0.34f, 0.56f, 0.06f, 0.34f);
    return path;
}

juce::Path icons::redo()
{
    auto path = undo();
    path.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (1.0f, 0.0f));
    return path;
}

juce::Path icons::plus()
{
    auto path = minus();
    path.addRoundedRectangle (0.44f, 0.16f, 0.12f, 0.68f, 0.03f);
    return path;
}

juce::Path icons::minus()
{
    juce::Path path;
    path.addRoundedRectangle (0.16f, 0.44f, 0.68f, 0.12f, 0.03f);
    return path;
}

juce::Path icons::cross()
{
    juce::Path line;
    line.startNewSubPath (0.24f, 0.24f);
    line.lineTo (0.76f, 0.76f);
    line.startNewSubPath (0.76f, 0.24f);
    line.lineTo (0.24f, 0.76f);
    return outline (line);
}

juce::Path icons::leftPanel()    { return panel ({ 0.36f, 0.16f, 0.36f, 0.84f }, { 0.12f, 0.2f, 0.24f, 0.6f }); }
juce::Path icons::rightPanel()   { return panel ({ 0.64f, 0.16f, 0.64f, 0.84f }, { 0.64f, 0.2f, 0.24f, 0.6f }); }
juce::Path icons::bottomPanel()  { return panel ({ 0.08f, 0.56f, 0.92f, 0.56f }, { 0.12f, 0.56f, 0.76f, 0.24f }); }

//==============================================================================
IconButton::IconButton (const juce::String& name, juce::Path path)
    : Button (name),
      icon (std::move (path))
{
    setTooltip (name);

    // Keeps the spacebar with the transport rather than the last button clicked.
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
}

void IconButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
{
    const auto isSwitchedOn = getToggleState();
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    auto background = isSwitchedOn ? onColour.value_or (palette::accent) : palette::control;

    if (isDown || isHighlighted)
        background = background.brighter (isDown ? 0.2f : 0.1f);

    g.setColour (background);
    g.fillRoundedRectangle (bounds, metrics::cornerSize);
    g.setColour (palette::outline);
    g.drawRoundedRectangle (bounds, metrics::cornerSize, 1.0f);

    const auto size = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.56f;
    const auto box = bounds.withSizeKeepingCentre (size, size);

    g.setColour ((isSwitchedOn ? palette::onAccent : palette::text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f));
    g.fillPath (icon, juce::AffineTransform::scale (size).translated (box.getPosition()));
}
