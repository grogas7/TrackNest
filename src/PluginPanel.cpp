#include "PluginPanel.h"

#include "DarkLookAndFeel.h"

namespace te = tracktion;

namespace
{

constexpr int kChainWidth = 250;
constexpr int kStripHeight = 66;

// Keeps the spacebar with the window rather than the last button clicked.
void keepFocusAway (juce::Button& button)
{
    button.setWantsKeyboardFocus (false);
    button.setMouseClickGrabsKeyboardFocus (false);
}

} // namespace

//==============================================================================
/** One plugin in the chain. */
class PluginPanel::Strip final : public juce::Component
{
public:
    Strip (PluginPanel& p, te::ExternalPlugin& e)
        : panel (p), plugin (&e)
    {
        name.setText (plugin->getName(), juce::dontSendNotification);
        name.setFont (juce::FontOptions (14.0f));
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);

        editorButton.onClick = [this] { plugin->showWindowExplicitly(); };
        bypassButton.onClick = [this]
        {
            plugin->edit.getUndoManager().beginNewTransaction ("Bypass " + plugin->getName());
            plugin->setEnabled (! plugin->isEnabled());
        };
        removeButton.onClick = [this]
        {
            plugin->edit.getUndoManager().beginNewTransaction ("Remove " + plugin->getName());

            // This strip goes when the chain updates, which happens later.
            plugin->deleteFromParent();
        };

        for (auto* button : { &editorButton, &bypassButton, &removeButton })
        {
            keepFocusAway (*button);
            addAndMakeVisible (button);
        }

        auto* instance = plugin->getAudioPluginInstance();
        editorButton.setEnabled (instance != nullptr && instance->hasEditor());
        refresh();
    }

    te::ExternalPlugin& getPlugin() const       { return *plugin; }

    void refresh()
    {
        bypassButton.setToggleState (! plugin->isEnabled(), juce::dontSendNotification);
        name.setColour (juce::Label::textColourId, plugin->isEnabled() ? palette::text : palette::mutedText);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (palette::control);
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (panel.selected == plugin.get() ? palette::accent : palette::outline);
        g.drawRoundedRectangle (box, 4.0f, 1.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6);
        name.setBounds (area.removeFromTop (24));

        const auto width = area.getWidth() / 3;
        editorButton.setBounds (area.removeFromLeft (width).reduced (1, 0));
        bypassButton.setBounds (area.removeFromLeft (width).reduced (1, 0));
        removeButton.setBounds (area.reduced (1, 0));
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        panel.select (plugin.get());
    }

private:
    PluginPanel& panel;
    te::ExternalPlugin::Ptr plugin;
    juce::Label name;
    juce::TextButton editorButton { "Editor" }, bypassButton { "Bypass" }, removeButton { "Remove" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Strip)
};

//==============================================================================
PluginPanel::PluginPanel (PlaybackSession& s)
    : session (s),
      scanner (s.getPluginScanner()),
      trackListener (s.getTrack().state, [this] { triggerAsyncUpdate(); })
{
    title.setText ("Plugins", juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f));

    for (auto* label : { &title, &status, &latency })
    {
        label->setBorderSize ({});
        addAndMakeVisible (label);
    }

    for (auto* label : { &status, &latency })
    {
        label->setFont (juce::FontOptions (13.0f));
        label->setColour (juce::Label::textColourId, palette::mutedText);
        label->setJustificationType (juce::Justification::topLeft);
    }

    addButton.onClick = [this] { showAddMenu(); };
    scanButton.onClick = [this]
    {
        if (scanner.isScanning())
            scanner.cancel();
        else
            scanner.start (PluginScanner::Scope::everything);

        refreshScanStatus();
    };

    for (auto* button : { &addButton, &scanButton })
    {
        keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    addAndMakeVisible (parameterPanel);

    scanner.addChangeListener (this);
    refreshChain();
    refreshScanStatus();
    startTimerHz (4);
}

PluginPanel::~PluginPanel()
{
    scanner.removeChangeListener (this);
}

//==============================================================================
void PluginPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
    g.setColour (palette::outline);
    g.fillRect (getLocalBounds().removeFromTop (1));
    g.fillRect (kChainWidth, 0, 1, getHeight());
}

void PluginPanel::resized()
{
    auto area = getLocalBounds();
    auto chain = area.removeFromLeft (kChainWidth).reduced (14, 12);

    parameterPanel.setBounds (area.withTrimmedLeft (1).withTrimmedTop (1));

    title.setBounds (chain.removeFromTop (22));
    chain.removeFromTop (8);

    auto buttons = chain.removeFromTop (28);
    addButton.setBounds (buttons.removeFromLeft (buttons.getWidth() * 3 / 5));
    scanButton.setBounds (buttons.withTrimmedLeft (8));
    chain.removeFromTop (8);

    status.setBounds (chain.removeFromTop (34));
    latency.setBounds (chain.removeFromBottom (36));

    for (auto* strip : strips)
    {
        strip->setBounds (chain.removeFromTop (kStripHeight));
        chain.removeFromTop (6);
    }
}

//==============================================================================
void PluginPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshScanStatus();
}

// The Edit announces a change part-way through making it, so wait until it is done.
void PluginPanel::handleAsyncUpdate()
{
    refreshChain();
}

void PluginPanel::timerCallback()
{
    // The scan thread ends just after its last message.
    refreshScanStatus();

    const auto pluginSamples = session.getPluginLatencySamples();
    const auto device = session.getAudioDevice().getLatency();

    // A plugin only knows its latency once Tracktion has prepared it for playback,
    // which is some time after it was added.
    if (pluginSamples != loggedLatency)
    {
        loggedLatency = pluginSamples;
        session.logPluginLatency();
    }

    juce::String text ("Plugin delay: " + juce::String (pluginSamples) + " samples");

    if (device.has_value())
        text << "\n" << (device->hasInput ? "Total round trip: " : "Total output delay: ")
             << juce::String (device->toMs (device->total() + pluginSamples), 1) << " ms";

    latency.setText (text, juce::dontSendNotification);
}

void PluginPanel::refreshChain()
{
    const auto plugins = session.getTrack().pluginList.getPluginsOfType<te::ExternalPlugin>();

    const auto isUnchanged = [&]
    {
        if (plugins.size() != strips.size())
            return false;

        for (int i = 0; i < plugins.size(); ++i)
            if (&strips[i]->getPlugin() != plugins[i])
                return false;

        return true;
    }();

    if (! isUnchanged)
    {
        const auto wasAdded = plugins.size() > strips.size();

        // Let go of the parameters before the strips let go of their plugins.
        if (! plugins.contains (selected))
            select (nullptr);

        strips.clear();

        for (auto* plugin : plugins)
            addAndMakeVisible (strips.add (new Strip (*this, *plugin)));

        if (wasAdded || selected == nullptr)
            select (plugins.getLast());

        resized();
    }

    for (auto* strip : strips)
        strip->refresh();
}

void PluginPanel::select (te::ExternalPlugin* plugin)
{
    if (selected == plugin)
        return;

    selected = plugin;
    parameterPanel.setPlugin (plugin);

    for (auto* strip : strips)
        strip->repaint();
}

//==============================================================================
void PluginPanel::refreshScanStatus()
{
    const auto isScanning = scanner.isScanning();
    scanButton.setButtonText (isScanning ? "Cancel" : "Rescan");

    if (isScanning)
    {
        status.setText ("Scanning " + scanner.getCurrentPlugin() + "...", juce::dontSendNotification);
        status.setColour (juce::Label::textColourId, palette::mutedText);
        isShowingScanProgress = true;
        return;
    }

    if (! isShowingScanProgress)
        return;

    isShowingScanProgress = false;

    const auto numFailed = scanner.getNumFailed();
    status.setText (juce::String (scanner.getEffects().size()) + " effects found"
                        + (numFailed > 0 ? ", " + juce::String (numFailed) + " failed to scan" : juce::String()),
                    juce::dontSendNotification);
}

void PluginPanel::showAddMenu()
{
    const auto effects = scanner.getEffects();
    juce::PopupMenu menu;

    for (int i = 0; i < effects.size(); ++i)
        menu.addItem (i + 1, effects[i].name + "  (" + effects[i].manufacturerName + ")");

    if (effects.isEmpty())
        menu.addItem (-1, scanner.isScanning() ? "Still scanning..." : "No VST3 effects found", false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addButton),
                        [safeThis = juce::Component::SafePointer (this), effects] (int result)
                        {
                            if (safeThis != nullptr && result > 0)
                                safeThis->addPlugin (effects[result - 1]);
                        });
}

void PluginPanel::addPlugin (const juce::PluginDescription& description)
{
    status.setText ("Loading " + description.name + "...", juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, palette::mutedText);

    // A VST3 has to be created on this thread, and a big one takes a while, so let the
    // message appear first.
    juce::Timer::callAfterDelay (60, [safeThis = juce::Component::SafePointer (this), description]
    {
        if (safeThis == nullptr)
            return;

        const auto result = safeThis->session.addPlugin (description);
        safeThis->status.setColour (juce::Label::textColourId, result.wasOk() ? palette::mutedText : palette::warning);
        safeThis->status.setText (result.wasOk() ? "Added " + description.name : result.getErrorMessage(),
                                  juce::dontSendNotification);
    });
}
