#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

/** Made-up mouse events on one component, from pressing a button until letting it go. As from JUCE,
    the component hears of them first. After it come its listeners, which have to be named here.

    Positions are relative to a component that stays where it is.
*/
class TestMouse final
{
public:
    TestMouse (juce::Component& relativeTo, juce::Component& pressed, std::vector<juce::MouseListener*> othersToTell,
               juce::Point<int> from, juce::ModifierKeys modifiers = juce::ModifierKeys::leftButtonModifier, int numClicks = 1)
        : origin (relativeTo), target (&pressed), listeners (std::move (othersToTell)),
          start (from), position (from), mods (modifiers), clicks (numClicks)
    {
        listeners.insert (listeners.begin(), &pressed);
        tell (&juce::MouseListener::mouseDown);
    }

    void moveTo (juce::Point<int> to)
    {
        position = to;
        tell (&juce::MouseListener::mouseDrag);
    }

    void letGo()
    {
        tell (&juce::MouseListener::mouseUp);

        if (clicks > 1)
            tell (&juce::MouseListener::mouseDoubleClick);
    }

    /** Turns the wheel over a component, without a button. */
    static void turnWheel (juce::Component& over, juce::Point<int> position, juce::ModifierKeys modifiers, float deltaX, float deltaY)
    {
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent event (juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), modifiers, 0.0f, 0.0f,
                                      0.0f, 0.0f, 0.0f, &over, &over, now, position.toFloat(), now, 0, false);
        juce::MouseWheelDetails wheel {};
        wheel.deltaX = deltaX;
        wheel.deltaY = deltaY;
        over.mouseWheelMove (event, wheel);
    }

private:
    void tell (void (juce::MouseListener::*what) (const juce::MouseEvent&))
    {
        const auto now = juce::Time::getCurrentTime();

        for (auto* listener : listeners)
        {
            // The one before can have removed it.
            if (target == nullptr)
                return;

            // Worked out each time, as the target can move along with the mouse.
            (listener->*what) ({ juce::Desktop::getInstance().getMainMouseSource(), target->getLocalPoint (&origin, position).toFloat(), mods,
                                 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, target, target, now,
                                 target->getLocalPoint (&origin, start).toFloat(), now, clicks, start != position });
        }
    }

    juce::Component& origin;
    juce::Component::SafePointer<juce::Component> target;
    std::vector<juce::MouseListener*> listeners;
    juce::Point<int> start, position;
    juce::ModifierKeys mods;
    int clicks;
};
