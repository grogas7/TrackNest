#include "DevicePanel.h"

#include "BusyNotice.h"
#include "Widgets.h"

#include <set>

namespace
{

constexpr int kLabelWidth = 88;
constexpr int kCardPadding = 12;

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
    const auto addLabel = [this] (juce::Label& label, const juce::String& text, const juce::FontOptions& font, Token colour)
    {
        label.setText (text, juce::dontSendNotification);
        widgets::style (label, font, colour);
        addAndMakeVisible (label);
    };

    addLabel (title, "Audio device", fonts::title(), Token::text);
    addLabel (latencyTitle, "Round-trip latency", fonts::body(), Token::secondaryText);
    addLabel (latencyValue, {}, fonts::display(), Token::text);
    addLabel (latencyDetail, {}, fonts::caption(), Token::secondaryText);
    addLabel (sharing, {}, fonts::caption(), Token::secondaryText);
    addLabel (loadTitle, "Audio load", fonts::body(), Token::secondaryText);
    addLabel (loadValue, {}, fonts::display(), Token::text);
    addLabel (loadDetail, {}, fonts::caption(), Token::secondaryText);

    for (auto* label : { &loadTitle, &loadValue, &loadDetail })
        label->setTooltip ("How much of the time there is for each block of audio is spent making it. At 100 %, the sound "
                           "breaks up, and a larger buffer helps. An input gap is a moment of the input that was lost, "
                           "which only matters for a recording. Counted since playback last started.");
    addLabel (message, {}, fonts::body(), Token::warning);
    message.setJustificationType (juce::Justification::topLeft);

    addRow (mode, "Mode", [this] { changeSlowly ([this, name = mode.box.getText()] { return settings.setMode (name); }); });
    addRow (output, "Output", [this]
    {
        const auto name = output.box.getText();

        if (settings.isAsio())
            changeSlowly ([this, name] { return settings.setOutputDevice (name); });
        else
            showResult (settings.setOutputDevice (name));
    });

    controlPanelButton.setTooltip ("Opens the driver's own window. Some drivers only let you change the buffer size there.");
    controlPanelButton.onClick = [this] { showResult (settings.showControlPanel()); };
    addChildComponent (controlPanelButton);

    addRow (input, "Input", [this]
    {
        const auto isNone = input.box.getSelectedId() == kNoInputId;
        showResult (settings.setInputDevice (isNone ? juce::String() : input.box.getText()));
    });
    monitorButton.setTooltip ("Plays audio inputs through their tracks while armed. A microphone near speakers will feed back.");
    monitorButton.onClick = [this] { settings.setMonitoring (monitorButton.getToggleState()); };
    addAndMakeVisible (monitorButton);

    addRow (sampleRate, "Sample rate", [this] { showResult (settings.setSampleRate (sampleRate.box.getSelectedId())); });
    addRow (bufferSize, "Buffer size", [this] { showResult (settings.setBufferSize (bufferSize.box.getSelectedId())); });

    settings.getChangeBroadcaster().addChangeListener (this);
    showResult (juce::Result::ok());
    timerCallback();
    startTimerHz (4);
}

DevicePanel::~DevicePanel()
{
    settings.getChangeBroadcaster().removeChangeListener (this);
}

void DevicePanel::addRow (Row& row, const juce::String& name, std::function<void()> onChange)
{
    row.label.setText (name, juce::dontSendNotification);
    widgets::style (row.label, fonts::body(), Token::secondaryText);
    addAndMakeVisible (row.label);

    row.box.setTitle (name);
    row.box.onChange = std::move (onChange);
    addAndMakeVisible (row.box);
}

//==============================================================================
void DevicePanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
    widgets::drawCard (g, deviceCard);
    widgets::drawCard (g, latencyCard);

    if (! shownLatency.has_value() || shownLatency->total() <= 0)
        return;

    // How much of the delay is on the way in, and how much on the way out.
    const auto bar = latencyBar.toFloat();
    juce::Path shape;
    shape.addRoundedRectangle (bar, 3.0f);
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (shape);
    g.setColour (palette::accent());
    g.fillRect (bar);

    if (shownLatency->hasInput)
    {
        const auto inputWidth = bar.getWidth() * (float) shownLatency->input / (float) shownLatency->total();
        g.setColour (palette::bus());
        g.fillRect (bar.withWidth (inputWidth));
        g.setColour (palette::header());
        g.fillRect (bar.withX (bar.getX() + inputWidth - 1.0f).withWidth (2.0f));
    }
}

void DevicePanel::resized()
{
    auto area = getLocalBounds().reduced (metrics::padding, 10);

    title.setBounds (area.removeFromTop (22));
    area.removeFromTop (8);

    latencyCard = area.removeFromTop (135);
    auto inner = latencyCard.reduced (kCardPadding, 8);
    auto titles = inner.removeFromTop (18), values = inner.removeFromTop (34);
    const auto loadWidth = inner.getWidth() / 3;
    loadTitle.setBounds (titles.removeFromRight (loadWidth));
    loadValue.setBounds (values.removeFromRight (loadWidth));
    latencyTitle.setBounds (titles);
    latencyValue.setBounds (values);
    inner.removeFromTop (3);
    latencyBar = inner.removeFromTop (6);
    inner.removeFromTop (4);
    latencyDetail.setBounds (inner.removeFromTop (17));
    sharing.setBounds (inner.removeFromTop (17));
    loadDetail.setBounds (inner.removeFromTop (17));
    area.removeFromTop (8);

    const auto numRows = controlPanelButton.isVisible() ? 6 : 5;
    deviceCard = area.removeFromTop (numRows * (metrics::controlHeight + 8) + 30 + 2 * kCardPadding - 8);
    inner = deviceCard.reduced (kCardPadding);

    for (auto* row : { &mode, &output, &input, &sampleRate, &bufferSize })
    {
        auto line = inner.removeFromTop (metrics::controlHeight);
        row->label.setBounds (line.removeFromLeft (kLabelWidth));
        row->box.setBounds (line);
        inner.removeFromTop (8);

        if (row == &output && controlPanelButton.isVisible())
        {
            controlPanelButton.setBounds (inner.removeFromTop (metrics::controlHeight).withTrimmedLeft (kLabelWidth));
            inner.removeFromTop (8);
        }

        if (row == &input)
            monitorButton.setBounds (inner.removeFromTop (30).withTrimmedBottom (8));
    }

    area.removeFromTop (8);
    message.setBounds (area.removeFromTop (juce::jmin (90, area.getHeight())));
}

//==============================================================================
void DevicePanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void DevicePanel::timerCallback()
{
    // The first time, it fills in the labels before they are seen.
    if (! isShowing() && loadValue.getText().isNotEmpty())
        return;

    const auto load = settings.getLoad();
    const auto percent = [] (double proportion) { return juce::String (juce::roundToInt (proportion * 100.0)) + " %"; };

    loadValue.setText (percent (load.now), juce::dontSendNotification);

    const auto count = [] (int number, const juce::String& what)
    {
        return (number == 0 ? juce::String ("no ") : juce::String (number) + " ") + what + (number == 1 ? "" : "s");
    };

    auto detail = "Load at most " + percent (load.highest) + ", " + count (load.dropouts, "dropout");

    if (load.inputGaps > 0)
        detail << ", " << count (load.inputGaps, "input gap");

    if (detail != loadDetail.getText())
    {
        loadDetail.setText (detail, juce::dontSendNotification);
        theme::setTextToken (loadDetail, load.dropouts > 0 ? Token::warning : Token::secondaryText);
    }
}

void DevicePanel::refresh()
{
    const auto modes = settings.getModes();
    fillWithNames (mode.box, modes, settings.getMode());

    for (int i = 0; i < modes.size(); ++i)
        mode.box.setItemEnabled (i + kFirstDeviceId, settings.canUseMode (modes[i]));

    output.label.setText (settings.isAsio() ? "Driver" : "Output", juce::dontSendNotification);
    output.box.setTitle (output.label.getText());

    if (const auto isAsio = settings.isAsio() && settings.hasControlPanel(); isAsio != controlPanelButton.isVisible())
    {
        controlPanelButton.setVisible (isAsio);
        resized();
        repaint();
    }

    fillWithNames (output.box, settings.getOutputDevices(), settings.getOutputDevice());
    fillWithNames (input.box, settings.getInputDevices(), settings.getInputDevice());

    input.box.addItem ("None", kNoInputId);

    if (settings.getInputDevice().isEmpty())
        input.box.setSelectedId (kNoInputId, juce::dontSendNotification);

    monitorButton.setToggleState (settings.isMonitoring(), juce::dontSendNotification);
    refreshSampleRates();
    refreshBufferSizes();
    refreshLatency();
    refreshMessage();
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
    const auto description = settings.isAsio() ? juce::String ("ASIO driver") : settings.getSharingDescription();
    sharing.setText ((description.isEmpty() ? juce::String() : "Device access: " + description)
                         + (settings.isAsioDriverMissing() ? ". No ASIO driver found, using WASAPI" : ""),
                     juce::dontSendNotification);

    shownLatency = latency;
    repaint();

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
void DevicePanel::changeSlowly (std::function<juce::Result()> makeChange)
{
    message.setText ("Switching...", juce::dontSendNotification);

    // The switch blocks for over a second, so let the message appear first.
    juce::Timer::callAfterDelay (60, [safeThis = juce::Component::SafePointer (this), makeChange = std::move (makeChange)]
    {
        if (safeThis == nullptr)
            return;

        const auto result = [&]
        {
            const BusyNotice notice ("Switching the audio device");
            return makeChange();
        }();

        safeThis->showResult (result);
    });
}

void DevicePanel::showResult (const juce::Result& result)
{
    refusal = result.getErrorMessage();

    // A refused change leaves the box showing the refused choice.
    refresh();
}

void DevicePanel::refreshMessage()
{
    // An input that opens can still be one that Windows keeps silent.
    message.setText (refusal.isNotEmpty()                 ? refusal + "\nThe previous settings were kept."
                     : settings.getProblem().isNotEmpty() ? settings.getProblem()
                                                          : settings.findInputProblem(),
                     juce::dontSendNotification);
}
