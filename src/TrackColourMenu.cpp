#include "TrackColourMenu.h"

#include "TrackColours.h"
#include "Widgets.h"

#include <juce_gui_extra/juce_gui_extra.h>

namespace te = tracktion;

namespace
{

/** Any colour. Applied when it closes, so that trying several is one step to undo. */
class ColourPicker final : public juce::Component
{
public:
    ColourPicker (EditCommands& c, te::AudioTrack& t, juce::Component& o)
        : commands (c), track (t), owner (&o)
    {
        selector.setCurrentColour (trackColours::get (t));
        first = selector.getCurrentColour();
        addAndMakeVisible (selector);
        setSize (240, 260);
    }

    ~ColourPicker() override
    {
        // The component this belongs to keeps the track alive. Both can go first, such as when
        // another project opens.
        if (owner != nullptr && selector.getCurrentColour() != first)
            commands.setTrackColour (track, selector.getCurrentColour());
    }

    void resized() override     { selector.setBounds (getLocalBounds()); }

private:
    EditCommands& commands;
    te::AudioTrack& track;
    SafePointer<juce::Component> owner;
    juce::Colour first;
    juce::ColourSelector selector { juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour
                                    | juce::ColourSelector::showColourspace, 8, 4 };
};

} // namespace

void showTrackColourMenu (EditCommands& commands, te::AudioTrack& track, juce::Component& owner)
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Track colour");
    const auto current = trackColours::getPlace (track);

    for (int i = 0; i < ColourScheme::kNumTrackColours; ++i)
    {
        juce::PopupMenu::Item item ("Colour " + juce::String (i + 1) + (i == current ? "  (now)" : ""));
        item.itemID = i + 1;
        item.image = widgets::createSwatch (theme::getTrackColour (i));
        menu.addItem (std::move (item));
    }

    menu.addSeparator();
    constexpr int other = 100;
    menu.addItem (other, "Another colour...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (owner).withMinimumWidth (150),
                        [&commands, &track, safeTarget = juce::Component::SafePointer (&owner)] (int result)
    {
        if (safeTarget == nullptr || result == 0)
            return;

        if (result == other)
            juce::CallOutBox::launchAsynchronously (std::make_unique<ColourPicker> (commands, track, *safeTarget), safeTarget->getScreenBounds(), nullptr);
        else
            commands.setTrackColour (track, result - 1);
    });
}
