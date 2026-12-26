#include "DevicePanel.h"

#include "DarkLookAndFeel.h"

#include <set>

namespace
{

constexpr int kNoInputId = 1;
constexpr int kFirstDeviceId = 2;

// Always listed, so it is visible which of the usual sizes a device refuses.
constexpr int kStandardBufferSizes[] = { 64, 128, 256, 512, 1024 };

void fillWithNames (juce::ComboBox& box, const juce::StringArray& names, const juce::String& selected)
{
    box.clear (juce::dontSendNotification);
    box.addItemList (names, kFirstDeviceId);

    const auto index = names.indexOf (selected);
    box.setSelectedId (index >= 0 ? index + kFirstDeviceId : 0, juce::dontSendNotification);
}

} // namespace

DevicePanel::DevicePanel (AudioDeviceSettings& s)
    : settings (s)
{
    const auto addLabel = [this] (juce::Label& label, const juce::String& text, float height, juce::Colour colour)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::FontOptions (height));
        label.setColour (juce::Label::textColourId, colour);
        label.setBorderSize ({});
        addAndMakeVisible (label);
    };

    addLabel (title, "Audio device", 16.0f, palette::text);
    addLabel (latencyTitle, "Round-trip latency", 13.0f, palette::mutedText);
    addLabel (latencyValue, {}, 28.0f, palette::text);
    addLabel (latencyDetail, {}, 13.0f, palette::mutedText);
    addLabel (sharing, {}, 13.0f, palette::mutedText);
    addLabel (message, {}, 13.0f, palette::warning);
    message.setJustificationType (juce::Justification::topLeft);

    addRow (mode, "Mode", [this] { changeMode (mode.box.getText()); });
    addRow (output, "Output", [this] { showResult (settings.setOutputDevice (output.box.getText())); });
    addRow (input, "Input", [this]
    {
        const auto isNone = input.box.getSelectedId() == kNoInputId;
        showResult (settings.setInputDevice (isNone ? juce::String() : input.box.getText()));
    });
    addRow (sampleRate, "Sample rate", [this] { showResult (settings.setSampleRate (sampleRate.box.getSelectedId())); });
    addRow (bufferSize, "Buffer size", [this] { showResult (settings.setBufferSize (bufferSize.box.getSelectedId())); });

    settings.getChangeBroadcaster().addChangeListener (this);
    refresh();
}

DevicePanel::~DevicePanel()
{
    settings.getChangeBroadcaster().removeChangeListener (this);
}

void DevicePanel::addRow (Row& row, const juce::String& name, std::function<void()> onChange)
{
    row.label.setText (name, juce::dontSendNotification);
    row.label.setFont (juce::FontOptions (13.0f));
    row.label.setColour (juce::Label::textColourId, palette::mutedText);
    row.label.setBorderSize ({});
    addAndMakeVisible (row.label);

    row.box.setTitle (name);
    row.box.onChange = std::move (onChange);
    addAndMakeVisible (row.box);
}

//==============================================================================
void DevicePanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
    g.setColour (palette::outline);
    g.fillRect (getLocalBounds().removeFromLeft (1));
}

void DevicePanel::resized()
{
    auto area = getLocalBounds().reduced (16, 14);

    title.setBounds (area.removeFromTop (22));
    area.removeFromTop (10);

    for (auto* row : { &mode, &output, &input, &sampleRate, &bufferSize })
    {
        row->label.setBounds (area.removeFromTop (18));
        row->box.setBounds (area.removeFromTop (28));
        area.removeFromTop (10);
    }

    area.removeFromTop (8);
    latencyTitle.setBounds (area.removeFromTop (18));
    latencyValue.setBounds (area.removeFromTop (36));
    latencyDetail.setBounds (area.removeFromTop (20));
    sharing.setBounds (area.removeFromTop (20));
    area.removeFromTop (8);
    message.setBounds (area.removeFromTop (juce::jmin (90, area.getHeight())));
}

//==============================================================================
void DevicePanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void DevicePanel::refresh()
{
    fillWithNames (mode.box, settings.getModes(), settings.getMode());
    fillWithNames (output.box, settings.getOutputDevices(), settings.getOutputDevice());
    fillWithNames (input.box, settings.getInputDevices(), settings.getInputDevice());

    input.box.addItem ("None", kNoInputId);

    if (settings.getInputDevice().isEmpty())
        input.box.setSelectedId (kNoInputId, juce::dontSendNotification);

    refreshSampleRates();
    refreshBufferSizes();
    refreshLatency();
}

void DevicePanel::refreshSampleRates()
{
    sampleRate.box.clear (juce::dontSendNotification);

    for (const auto rate : settings.getSampleRates())
        sampleRate.box.addItem (juce::String (juce::roundToInt (rate)) + " Hz", juce::roundToInt (rate));

    sampleRate.box.setSelectedId (juce::roundToInt (settings.getSampleRate()), juce::dontSendNotification);
}

void DevicePanel::refreshBufferSizes()
{
    const auto offered = settings.getBufferSizes();
    const auto current = settings.getBufferSize();

    std::set<int> sizes (std::begin (kStandardBufferSizes), std::end (kStandardBufferSizes));
    sizes.insert (current);

    // The smallest is what matters for latency, and often falls between the usual sizes.
    if (! offered.isEmpty())
        sizes.insert (offered.getFirst());

    bufferSize.box.clear (juce::dontSendNotification);

    for (const auto size : sizes)
    {
        if (size <= 0)
            continue;

        bufferSize.box.addItem (juce::String (size) + " samples", size);
        bufferSize.box.setItemEnabled (size, offered.contains (size));
    }

    bufferSize.box.setSelectedId (current, juce::dontSendNotification);
}

void DevicePanel::refreshLatency()
{
    const auto latency = settings.getLatency();
    const auto description = settings.getSharingDescription();
    sharing.setText (description.isEmpty() ? juce::String() : "Device access: " + description,
                     juce::dontSendNotification);

    if (! latency.has_value())
    {
        latencyTitle.setText ("Round-trip latency", juce::dontSendNotification);
        latencyValue.setText ("No device", juce::dontSendNotification);
        latencyDetail.setText ({}, juce::dontSendNotification);
        return;
    }

    const auto ms = [&latency] (int samples) { return juce::String (latency->toMs (samples), 1) + " ms"; };

    // Without an input there is no round trip, and calling it one would flatter the figure.
    latencyTitle.setText (latency->hasInput ? "Round-trip latency" : "Output latency (no input)",
                          juce::dontSendNotification);
    latencyValue.setText (ms (latency->total()), juce::dontSendNotification);
    latencyDetail.setText (juce::String (latency->total()) + " samples"
                               + (latency->hasInput ? "  (in " + ms (latency->input) + ", out " + ms (latency->output) + ")"
                                                    : juce::String()),
                           juce::dontSendNotification);
}

//==============================================================================
void DevicePanel::changeMode (const juce::String& newMode)
{
    message.setText ("Switching...", juce::dontSendNotification);

    // The switch blocks for over a second, so let the message appear first.
    juce::Timer::callAfterDelay (60, [safeThis = juce::Component::SafePointer (this), newMode]
    {
        if (safeThis != nullptr)
            safeThis->showResult (safeThis->settings.setMode (newMode));
    });
}

void DevicePanel::showResult (const juce::Result& result)
{
    message.setText (result.wasOk() ? juce::String()
                                    : result.getErrorMessage() + "\nThe previous settings were kept.",
                     juce::dontSendNotification);

    // A refused change leaves the box showing the refused choice.
    refresh();
}
