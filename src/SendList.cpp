#include "SendList.h"

#include "DarkLookAndFeel.h"
#include "Routing.h"

#include <algorithm>

namespace te = tracktion;

namespace
{

constexpr int kRowHeight = 20;

} // namespace

//==============================================================================
class SendList::Row final : public juce::Component
{
public:
    Row (EditCommands& c, te::AudioTrack& t, te::AuxSendPlugin& s)
        : commands (c), track (&t), send (&s), level (c)
    {
        name.onClick = [this] { showMenu(); };
        name.setWantsKeyboardFocus (false);
        name.setMouseClickGrabsKeyboardFocus (false);
        name.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
        addAndMakeVisible (name);

        level.setSliderStyle (juce::Slider::LinearHorizontal);
        level.setPopupDisplayEnabled (true, true, nullptr);
        level.setParameter (send->gain);
        addAndMakeVisible (level);

        refresh();
    }

    te::AuxSendPlugin& getSend() const      { return *send; }

    void refresh()
    {
        auto* destination = routing::findReturn (send->edit, send->getBusNumber());
        const auto destinationName = destination != nullptr ? destination->getName() : juce::String ("Nowhere");
        const auto isPre = routing::isPreFader (*track, *send);

        name.setButtonText (destinationName);
        name.setToggleState (isPre, juce::dontSendNotification);
        name.setTooltip ("Send to " + destinationName + (isPre ? ", before the fader" : ", after the fader") + ". Click for options.");
        level.setTitle ("Send to " + destinationName);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (0, 1);
        name.setBounds (area.removeFromLeft (area.getWidth() / 2));
        level.setBounds (area);
    }

private:
    void showMenu()
    {
        const auto isPre = routing::isPreFader (*track, *send);

        juce::PopupMenu menu;
        menu.addItem (1, "Before the fader", true, isPre);
        menu.addItem (2, "After the fader", true, ! isPre);
        menu.addSeparator();
        menu.addItem (3, "Remove send");

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name),
                            [safeThis = SafePointer (this)] (int result)
        {
            if (safeThis == nullptr || result == 0)
                return;

            if (result == 3)
                safeThis->commands.removeSend (*safeThis->send);
            else
                safeThis->commands.setPreFader (*safeThis->track, *safeThis->send, result == 1);
        });
    }

    EditCommands& commands;
    te::AudioTrack::Ptr track;
    juce::ReferenceCountedObjectPtr<te::AuxSendPlugin> send;

    juce::TextButton name;
    ParameterSlider level;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Row)
};

//==============================================================================
SendList::SendList (EditCommands& c, te::AudioTrack& t)
    : commands (c),
      track (&t)
{
    addButton.setTooltip ("Send some of this track to a return track");
    addButton.setWantsKeyboardFocus (false);
    addButton.setMouseClickGrabsKeyboardFocus (false);
    addButton.onClick = [this] { showAddMenu(); };
    content.addAndMakeVisible (addButton);

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);

    refresh();
}

SendList::~SendList() = default;

void SendList::refresh()
{
    const auto sends = routing::getSends (*track);

    if (! std::equal (sends.begin(), sends.end(), rows.begin(), rows.end(),
                      [] (auto* send, auto* row) { return &row->getSend() == send; }))
    {
        rows.clear();

        for (auto* send : sends)
            content.addAndMakeVisible (rows.add (new Row (commands, *track, *send)));

        resized();
    }

    for (auto* row : rows)
        row->refresh();
}

void SendList::resized()
{
    viewport.setBounds (getLocalBounds());

    const auto height = (rows.size() + 1) * kRowHeight;
    const auto needsScrollBar = height > getHeight();
    content.setSize (juce::jmax (0, getWidth() - (needsScrollBar ? viewport.getScrollBarThickness() + 2 : 0)), height);

    auto area = content.getLocalBounds();

    for (auto* row : rows)
        row->setBounds (area.removeFromTop (kRowHeight));

    addButton.setBounds (area.removeFromTop (kRowHeight).reduced (0, 1));
}

void SendList::showAddMenu()
{
    juce::PopupMenu menu;
    const auto returns = routing::getReturns (commands.getEdit());

    for (int i = 0; i < returns.size(); ++i)
    {
        auto& destination = *returns[i];
        const auto exists = routing::findSend (*track, destination) != nullptr;
        const auto isPossible = routing::canFeed (*track, destination);

        menu.addItem (i + 1, destination.getName() + (isPossible ? "" : " (would feed back)"), isPossible && ! exists, exists);
    }

    if (! returns.isEmpty())
        menu.addSeparator();

    constexpr int newReturn = 10000;
    menu.addItem (newReturn, "New return track");

    juce::Array<te::EditItemID> ids;
    for (auto* destination : returns)
        ids.add (destination->itemID);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addButton),
                        [safeThis = SafePointer (this), ids] (int result)
    {
        if (safeThis == nullptr || result == 0)
            return;

        // Adding a track replaces the strips, this one included.
        auto& commands = safeThis->commands;
        const auto source = safeThis->track;
        auto* destination = result == newReturn ? commands.addReturnTrack()
                                                : te::findAudioTrackForID (commands.getEdit(), ids[result - 1]);

        if (destination != nullptr)
            commands.addSend (*source, *destination);
    });
}
