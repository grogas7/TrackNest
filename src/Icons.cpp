#include "Icons.h"

namespace
{

constexpr float kLineWidth = 0.095f;

juce::Path outline (const juce::Path& path, float width = kLineWidth)
{
    juce::Path result;
    juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (result, path);
    return result;
}

/** Straight lines through these points. */
juce::Path lines (std::initializer_list<std::initializer_list<juce::Point<float>>> shapes)
{
    juce::Path path;

    for (const auto& shape : shapes)
    {
        auto isFirst = true;

        for (const auto point : shape)
        {
            if (std::exchange (isFirst, false))
                path.startNewSubPath (point);
            else
                path.lineTo (point);
        }
    }

    return path;
}

juce::Path panel (juce::Line<float> divider, juce::Rectangle<float> filled)
{
    juce::Path path;
    path.addRoundedRectangle (0.08f, 0.16f, 0.84f, 0.68f, 0.08f);
    path.startNewSubPath (divider.getStart());
    path.lineTo (divider.getEnd());

    auto result = outline (path);
    result.addRectangle (filled);
    return result;
}

juce::Path arc (juce::Point<float> centre, float radius, float from, float to)
{
    juce::Path path;
    path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
    return path;
}

} // namespace

//==============================================================================
juce::Path icons::metronome()
{
    // A pyramid with its pendulum swung to the right.
    auto path = outline (lines ({ { { 0.38f, 0.1f }, { 0.62f, 0.1f }, { 0.84f, 0.9f }, { 0.16f, 0.9f }, { 0.38f, 0.1f } },
                                  { { 0.22f, 0.68f }, { 0.78f, 0.68f } },
                                  { { 0.5f, 0.68f }, { 0.86f, 0.22f } } }));
    path.addEllipse (0.64f, 0.32f, 0.17f, 0.17f);
    return path;
}

juce::Path icons::magnet()
{
    // A horseshoe with its ends up, where it holds on to things.
    juce::Path shape;
    shape.startNewSubPath (0.24f, 0.14f);
    shape.lineTo (0.24f, 0.52f);
    shape.addCentredArc (0.5f, 0.52f, 0.26f, 0.32f, 0.0f, juce::MathConstants<float>::pi * 1.5f, juce::MathConstants<float>::halfPi, false);
    shape.lineTo (0.76f, 0.14f);
    auto path = outline (shape, 0.19f);
    path.addPath (outline (lines ({ { { 0.08f, 0.34f }, { 0.4f, 0.34f } }, { { 0.6f, 0.34f }, { 0.92f, 0.34f } } }), 0.05f));
    return path;
}

juce::Path icons::play()
{
    juce::Path path;
    path.addTriangle (0.24f, 0.14f, 0.24f, 0.86f, 0.86f, 0.5f);
    return path.createPathWithRoundedCorners (0.06f);
}

juce::Path icons::stop()
{
    juce::Path path;
    path.addRoundedRectangle (0.2f, 0.2f, 0.6f, 0.6f, 0.06f);
    return path;
}

juce::Path icons::record()
{
    juce::Path path;
    path.addEllipse (0.18f, 0.18f, 0.64f, 0.64f);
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

juce::Path icons::toStart()
{
    juce::Path path;
    path.addTriangle (0.84f, 0.18f, 0.84f, 0.82f, 0.32f, 0.5f);
    path.addRoundedRectangle (0.16f, 0.18f, 0.12f, 0.64f, 0.03f);
    return path;
}

//==============================================================================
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

juce::Path icons::plus()        { return outline (lines ({ { { 0.5f, 0.18f }, { 0.5f, 0.82f } }, { { 0.18f, 0.5f }, { 0.82f, 0.5f } } }), 0.12f); }
juce::Path icons::minus()       { return outline (lines ({ { { 0.18f, 0.5f }, { 0.82f, 0.5f } } }), 0.12f); }
juce::Path icons::cross()       { return outline (lines ({ { { 0.24f, 0.24f }, { 0.76f, 0.76f } }, { { 0.76f, 0.24f }, { 0.24f, 0.76f } } }), 0.11f); }
juce::Path icons::tick()        { return outline (lines ({ { { 0.24f, 0.52f }, { 0.43f, 0.71f }, { 0.77f, 0.3f } } }), 0.14f); }

juce::Path icons::cut()
{
    auto line = lines ({ { { 0.3f, 0.12f }, { 0.64f, 0.66f } }, { { 0.7f, 0.12f }, { 0.36f, 0.66f } } });
    line.addEllipse (0.16f, 0.64f, 0.24f, 0.24f);
    line.addEllipse (0.6f, 0.64f, 0.24f, 0.24f);
    return outline (line, 0.085f);
}

juce::Path icons::copy()
{
    juce::Path line;
    line.addRoundedRectangle (0.34f, 0.32f, 0.5f, 0.56f, 0.06f);
    line.startNewSubPath (0.2f, 0.68f);
    line.lineTo (0.16f, 0.68f);
    line.lineTo (0.16f, 0.12f);
    line.lineTo (0.64f, 0.12f);
    line.lineTo (0.64f, 0.18f);
    return outline (line, 0.085f);
}

juce::Path icons::paste()
{
    juce::Path line;
    line.addRoundedRectangle (0.2f, 0.2f, 0.6f, 0.68f, 0.06f);
    auto path = outline (line, 0.085f);
    path.addRoundedRectangle (0.36f, 0.1f, 0.28f, 0.2f, 0.04f);
    path.addPath (outline (lines ({ { { 0.36f, 0.52f }, { 0.64f, 0.52f } }, { { 0.36f, 0.68f }, { 0.56f, 0.68f } } }), 0.07f));
    return path;
}

juce::Path icons::duplicate()
{
    juce::Path line;
    line.addRoundedRectangle (0.08f, 0.32f, 0.36f, 0.36f, 0.05f);
    auto path = outline (line, 0.085f);
    path.addRoundedRectangle (0.56f, 0.28f, 0.4f, 0.44f, 0.05f);
    return path;
}

juce::Path icons::split()
{
    auto path = outline (lines ({ { { 0.5f, 0.08f }, { 0.5f, 0.92f } } }), 0.08f);
    path.addRoundedRectangle (0.06f, 0.3f, 0.32f, 0.4f, 0.05f);
    path.addRoundedRectangle (0.62f, 0.3f, 0.32f, 0.4f, 0.05f);
    return path;
}

juce::Path icons::bin()
{
    return outline (lines ({ { { 0.16f, 0.26f }, { 0.84f, 0.26f } }, { { 0.38f, 0.24f }, { 0.4f, 0.13f }, { 0.6f, 0.13f }, { 0.62f, 0.24f } },
                             { { 0.24f, 0.28f }, { 0.3f, 0.88f }, { 0.7f, 0.88f }, { 0.76f, 0.28f } },
                             { { 0.42f, 0.42f }, { 0.43f, 0.72f } }, { { 0.58f, 0.42f }, { 0.57f, 0.72f } } }), 0.08f);
}

//==============================================================================
juce::Path icons::plug()
{
    juce::Path body;
    body.startNewSubPath (0.24f, 0.36f);
    body.lineTo (0.76f, 0.36f);
    body.lineTo (0.76f, 0.5f);
    body.quadraticTo (0.76f, 0.72f, 0.5f, 0.72f);
    body.quadraticTo (0.24f, 0.72f, 0.24f, 0.5f);
    body.closeSubPath();

    auto path = outline (lines ({ { { 0.38f, 0.1f }, { 0.38f, 0.34f } }, { { 0.62f, 0.1f }, { 0.62f, 0.34f } }, { { 0.5f, 0.72f }, { 0.5f, 0.92f } } }));
    path.addPath (body);
    path.addPath (outline (body, 0.05f));
    return path;
}

juce::Path icons::mixer()
{
    auto path = outline (lines ({ { { 0.2f, 0.1f }, { 0.2f, 0.9f } }, { { 0.5f, 0.1f }, { 0.5f, 0.9f } }, { { 0.8f, 0.1f }, { 0.8f, 0.9f } } }), 0.07f);
    path.addRoundedRectangle (0.08f, 0.56f, 0.24f, 0.15f, 0.04f);
    path.addRoundedRectangle (0.38f, 0.24f, 0.24f, 0.15f, 0.04f);
    path.addRoundedRectangle (0.68f, 0.44f, 0.24f, 0.15f, 0.04f);
    return path;
}

juce::Path icons::pianoRoll()
{
    juce::Path path;
    path.addRoundedRectangle (0.06f, 0.14f, 0.4f, 0.2f, 0.04f);
    path.addRoundedRectangle (0.3f, 0.4f, 0.44f, 0.2f, 0.04f);
    path.addRoundedRectangle (0.56f, 0.66f, 0.38f, 0.2f, 0.04f);
    return path;
}

juce::Path icons::keyboard()
{
    juce::Path frame;
    frame.addRoundedRectangle (0.06f, 0.2f, 0.88f, 0.6f, 0.06f);
    frame.addPath (lines ({ { { 0.353f, 0.56f }, { 0.353f, 0.8f } }, { { 0.647f, 0.56f }, { 0.647f, 0.8f } } }));

    auto path = outline (frame, 0.075f);
    path.addRectangle (0.28f, 0.2f, 0.15f, 0.36f);
    path.addRectangle (0.57f, 0.2f, 0.15f, 0.36f);
    return path;
}

juce::Path icons::settings()
{
    juce::Path path;
    path.addStar ({ 0.5f, 0.5f }, 8, 0.34f, 0.46f, juce::MathConstants<float>::pi / 8.0f);
    path = path.createPathWithRoundedCorners (0.05f);
    path.addEllipse (0.36f, 0.36f, 0.28f, 0.28f);
    path.setUsingNonZeroWinding (false);
    return path;
}

juce::Path icons::search()
{
    juce::Path line;
    line.addEllipse (0.14f, 0.14f, 0.5f, 0.5f);
    line.startNewSubPath (0.6f, 0.6f);
    line.lineTo (0.86f, 0.86f);
    return outline (line);
}

juce::Path icons::star()
{
    juce::Path path;
    path.addStar ({ 0.5f, 0.53f }, 5, 0.2f, 0.46f);
    return path;
}

juce::Path icons::folder()
{
    juce::Path path;
    path.startNewSubPath (0.08f, 0.8f);
    path.lineTo (0.08f, 0.2f);
    path.lineTo (0.4f, 0.2f);
    path.lineTo (0.5f, 0.32f);
    path.lineTo (0.92f, 0.32f);
    path.lineTo (0.92f, 0.8f);
    path.closeSubPath();
    return outline (path);
}

juce::Path icons::file()
{
    juce::Path path;
    path.startNewSubPath (0.2f, 0.1f);
    path.lineTo (0.58f, 0.1f);
    path.lineTo (0.8f, 0.32f);
    path.lineTo (0.8f, 0.9f);
    path.lineTo (0.2f, 0.9f);
    path.closeSubPath();
    path.addPath (lines ({ { { 0.57f, 0.12f }, { 0.57f, 0.34f }, { 0.78f, 0.34f } } }));
    return outline (path, 0.085f);
}

juce::Path icons::save()
{
    juce::Path line;
    line.startNewSubPath (0.14f, 0.14f);
    line.lineTo (0.7f, 0.14f);
    line.lineTo (0.86f, 0.3f);
    line.lineTo (0.86f, 0.86f);
    line.lineTo (0.14f, 0.86f);
    line.closeSubPath();

    auto path = outline (line, 0.085f);
    path.addRectangle (0.32f, 0.16f, 0.32f, 0.2f);
    path.addRectangle (0.3f, 0.54f, 0.4f, 0.3f);
    return path;
}

juce::Path icons::waveform()
{
    return outline (lines ({ { { 0.1f, 0.42f }, { 0.1f, 0.58f } }, { { 0.26f, 0.28f }, { 0.26f, 0.72f } }, { { 0.42f, 0.12f }, { 0.42f, 0.88f } },
                             { { 0.58f, 0.32f }, { 0.58f, 0.68f } }, { { 0.74f, 0.2f }, { 0.74f, 0.8f } }, { { 0.9f, 0.42f }, { 0.9f, 0.58f } } }), 0.08f);
}

juce::Path icons::tone()
{
    juce::Path line;
    line.startNewSubPath (0.08f, 0.5f);
    line.cubicTo (0.2f, 0.02f, 0.36f, 0.02f, 0.5f, 0.5f);
    line.cubicTo (0.64f, 0.98f, 0.8f, 0.98f, 0.92f, 0.5f);
    return outline (line);
}

juce::Path icons::notes()
{
    auto path = outline (lines ({ { { 0.36f, 0.74f }, { 0.36f, 0.18f }, { 0.82f, 0.12f }, { 0.82f, 0.66f } } }), 0.08f);
    path.addEllipse (0.14f, 0.64f, 0.26f, 0.2f);
    path.addEllipse (0.6f, 0.56f, 0.26f, 0.2f);
    return path;
}

juce::Path icons::track()
{
    juce::Path path;
    path.addRoundedRectangle (0.08f, 0.2f, 0.1f, 0.6f, 0.02f);
    juce::Path frame;
    frame.addRoundedRectangle (0.28f, 0.24f, 0.64f, 0.52f, 0.05f);
    path.addPath (outline (frame, 0.085f));
    return path;
}

juce::Path icons::returnTrack()
{
    auto path = outline (lines ({ { { 0.12f, 0.16f }, { 0.12f, 0.56f }, { 0.66f, 0.56f } } }));
    path.addTriangle (0.62f, 0.34f, 0.62f, 0.78f, 0.92f, 0.56f);
    return path;
}

juce::Path icons::speaker()
{
    juce::Path path;
    path.startNewSubPath (0.08f, 0.38f);
    path.lineTo (0.26f, 0.38f);
    path.lineTo (0.5f, 0.16f);
    path.lineTo (0.5f, 0.84f);
    path.lineTo (0.26f, 0.62f);
    path.lineTo (0.08f, 0.62f);
    path.closeSubPath();

    path.addPath (outline (arc ({ 0.5f, 0.5f }, 0.2f, 0.8f, 2.34f), 0.08f));
    path.addPath (outline (arc ({ 0.5f, 0.5f }, 0.38f, 0.8f, 2.34f), 0.08f));
    return path;
}

juce::Path icons::automation()
{
    auto path = outline (lines ({ { { 0.12f, 0.74f }, { 0.38f, 0.3f }, { 0.64f, 0.6f }, { 0.88f, 0.22f } } }), 0.08f);

    for (const auto point : { juce::Point (0.12f, 0.74f), juce::Point (0.38f, 0.3f), juce::Point (0.64f, 0.6f), juce::Point (0.88f, 0.22f) })
        path.addEllipse (juce::Rectangle<float> (0.18f, 0.18f).withCentre (point));

    return path;
}

juce::Path icons::eye()
{
    juce::Path line;
    line.startNewSubPath (0.06f, 0.5f);
    line.quadraticTo (0.5f, 0.02f, 0.94f, 0.5f);
    line.quadraticTo (0.5f, 0.98f, 0.06f, 0.5f);
    line.closeSubPath();

    auto path = outline (line, 0.08f);
    path.addEllipse (0.37f, 0.37f, 0.26f, 0.26f);
    return path;
}

juce::Path icons::power()
{
    auto line = arc ({ 0.5f, 0.54f }, 0.34f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f);
    line.addPath (lines ({ { { 0.5f, 0.1f }, { 0.5f, 0.48f } } }));
    return outline (line);
}

juce::Path icons::brush()
{
    juce::Path path;
    path.addRoundedRectangle (0.14f, 0.12f, 0.6f, 0.26f, 0.05f);
    path.addPath (outline (lines ({ { { 0.74f, 0.25f }, { 0.88f, 0.25f }, { 0.88f, 0.5f }, { 0.48f, 0.54f }, { 0.48f, 0.64f } } }), 0.075f));
    path.addRoundedRectangle (0.4f, 0.62f, 0.16f, 0.3f, 0.04f);
    return path;
}

juce::Path icons::clock()
{
    juce::Path line;
    line.addEllipse (0.12f, 0.12f, 0.76f, 0.76f);
    line.addPath (lines ({ { { 0.5f, 0.28f }, { 0.5f, 0.52f }, { 0.66f, 0.62f } } }));
    return outline (line, 0.085f);
}

juce::Path icons::exit()
{
    auto path = outline (lines ({ { { 0.46f, 0.12f }, { 0.14f, 0.12f }, { 0.14f, 0.88f }, { 0.46f, 0.88f } }, { { 0.36f, 0.5f }, { 0.7f, 0.5f } } }));
    path.addTriangle (0.66f, 0.3f, 0.66f, 0.7f, 0.92f, 0.5f);
    return path;
}

//==============================================================================
juce::Path icons::chevronRight()
{
    juce::Path path;
    path.addTriangle (0.3f, 0.18f, 0.3f, 0.82f, 0.74f, 0.5f);
    return path;
}

juce::Path icons::chevronDown()
{
    juce::Path path;
    path.addTriangle (0.18f, 0.3f, 0.82f, 0.3f, 0.5f, 0.74f);
    return path;
}

juce::Path icons::leftPanel()    { return panel ({ 0.36f, 0.16f, 0.36f, 0.84f }, { 0.12f, 0.2f, 0.24f, 0.6f }); }
juce::Path icons::rightPanel()   { return panel ({ 0.64f, 0.16f, 0.64f, 0.84f }, { 0.64f, 0.2f, 0.24f, 0.6f }); }
juce::Path icons::bottomPanel()  { return panel ({ 0.08f, 0.56f, 0.92f, 0.56f }, { 0.12f, 0.56f, 0.76f, 0.24f }); }

void icons::draw (juce::Graphics& g, const juce::Path& icon, juce::Rectangle<float> area, float size)
{
    const auto box = area.withSizeKeepingCentre (size, size);
    g.fillPath (icon, juce::AffineTransform::scale (size).translated (box.getPosition()));
}

//==============================================================================
IconButton::IconButton (const juce::String& name, juce::Path path, Style s)
    : Button (name),
      icon (std::move (path)),
      style (s)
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
    const auto isActive = (isHighlighted || isDown) && isEnabled();
    const auto onColour = theme::get (onToken);
    auto iconColour = theme::get (iconToken);

    if (style == Style::framed)
    {
        auto background = isSwitchedOn ? onColour : palette::raised();

        if (isActive)
            background = isSwitchedOn ? onColour.brighter (0.15f) : palette::hover();

        g.setColour (background.withMultipliedAlpha (isEnabled() ? 1.0f : 0.6f));
        g.fillRoundedRectangle (bounds, metrics::cornerSize);

        if (isSwitchedOn)
        {
            iconColour = theme::getContrasting (onColour);
        }
        else
        {
            g.setColour (palette::border());
            g.drawRoundedRectangle (bounds, metrics::cornerSize, 1.0f);
        }
    }
    else
    {
        if (isActive)
        {
            g.setColour (palette::hover());
            g.fillRoundedRectangle (bounds, metrics::cornerSize);
        }

        if (isSwitchedOn)
            iconColour = onColour;
    }

    g.setColour (iconColour.withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f));
    icons::draw (g, icon, bounds, juce::jmin (bounds.getWidth(), bounds.getHeight()) * iconProportion);
}
