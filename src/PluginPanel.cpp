#include "PluginPanel.h"

#include "DarkLookAndFeel.h"
#include "PluginChain.h"

namespace te = tracktion;

namespace
{

constexpr int kStripHeight = 66;
constexpr int kStripGap = 6;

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
    Strip (PluginPanel& p, te::Plugin& e)
        : panel (p), plugin (&e)
    {
        name.setText (plugin->getName(), juce::dontSendNotification);
        name.setFont (fonts::body());
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);

        editorButton.onClick = [this] { plugin->showWindowExplicitly(); };
        bypassButton.onClick = [this] { panel.commands.setPluginBypassed (*plugin, plugin->isEnabled()); };

        // This strip goes when the chain updates, which happens later.
        removeButton.onClick = [this] { panel.commands.removePlugin (*plugin); };

        for (auto* button : { &editorButton, &bypassButton, &removeButton })
        {
            keepFocusAway (*button);
            addAndMakeVisible (button);
        }

        refresh();
    }

    te::Plugin& getPlugin() const       { return *plugin; }

    void refresh()
    {
        auto* external = dynamic_cast<te::ExternalPlugin*> (plugin.get());
        auto* instance = external != nullptr ? external->getAudioPluginInstance() : nullptr;
        editorButton.setEnabled (instance != nullptr && instance->hasEditor());
        isMissing = external != nullptr && external->isMissing();

        bypassButton.setToggleState (! plugin->isEnabled(), juce::dontSendNotification);
        name.setText (plugin->getName() + (isMissing ? " (not found)" : ""), juce::dontSendNotification);
        name.setColour (juce::Label::textColourId, isMissing ? palette::warning : plugin->isEnabled() ? palette::text : palette::mutedText);
        repaint();
    }

    /** Whether the plugin has been loaded since the last refresh(), or the reverse. */
    bool isOutOfDate() const            { return isMissing != plugin->isMissing(); }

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
    te::Plugin::Ptr plugin;
    juce::Label name;
    bool isMissing = false;
    juce::TextButton editorButton { "Editor" }, bypassButton { "Bypass" }, removeButton { "Remove" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Strip)
};

//==============================================================================
PluginPanel::PluginPanel (PlaybackSession& s, EditCommands& c)
    : session (s),
      commands (c),
      scanner (s.getPluginScanner()),
      parameterPanel (c)
{
    title.setFont (fonts::title());

    for (auto* label : { &title, &status, &latency })
    {
        label->setBorderSize ({});
        addAndMakeVisible (label);
    }

    for (auto* label : { &status, &latency })
    {
        label->setFont (fonts::body());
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
    commands.addChangeListener (this);
    trackChanged();
    timerCallback();
    startTimerHz (4);
}

PluginPanel::~PluginPanel()
{
    commands.removeChangeListener (this);
    scanner.removeChangeListener (this);
}

//==============================================================================
void PluginPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel);
}

void PluginPanel::resized()
{
    auto area = getLocalBounds();
    auto chain = area.reduced (metrics::padding, 12);

    title.setBounds (chain.removeFromTop (22));
    chain.removeFromTop (metrics::gap);

    auto buttons = chain.removeFromTop (metrics::controlHeight);
    addButton.setBounds (buttons.removeFromLeft (buttons.getWidth() * 3 / 5));
    scanButton.setBounds (buttons.withTrimmedLeft (metrics::gap));
    chain.removeFromTop (metrics::gap);

    status.setBounds (chain.removeFromTop (34));

    for (auto* strip : strips)
    {
        strip->setBounds (chain.removeFromTop (kStripHeight));
        chain.removeFromTop (kStripGap);
    }

    latency.setBounds (chain.removeFromTop (36));

    // Whatever the chain leaves over.
    parameterPanel.setBounds (area.withTop (juce::jmin (chain.getY(), area.getBottom())));
}

//==============================================================================
void PluginPanel::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &scanner)
        refreshScanStatus();
    else
        trackChanged();
}

void PluginPanel::trackChanged()
{
    auto* current = commands.getCurrentTrack();

    if (track.get() != current)
    {
        trackListener.reset();
        track = current;

        if (track != nullptr)
            trackListener = std::make_unique<te::LambdaValueTreeAllEventListener> (track->state, [this] { triggerAsyncUpdate(); });
    }

    refreshChain();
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

    // A project's plugins can turn up later, when a scan finds them.
    for (auto* strip : strips)
    {
        if (strip->isOutOfDate())
        {
            strip->refresh();

            if (&strip->getPlugin() == selected)
                parameterPanel.setPlugin (selected);
        }
    }

    // An unnamed track is called after its place in the list, so its name can change
    // when another track comes or goes.
    title.setText (track != nullptr ? "Plugins on " + track->getName() : "No track", juce::dontSendNotification);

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
    addButton.setEnabled (track != nullptr);

    const auto plugins = track != nullptr ? pluginChain::getUserPlugins (*track) : juce::Array<te::Plugin*>();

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

void PluginPanel::select (te::Plugin* plugin)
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
    const auto numInstruments = scanner.getInstruments().size();
    status.setText (juce::String (scanner.getEffects().size()) + " effects found"
                        + (numInstruments > 0 ? ", " + juce::String (numInstruments) + " instruments" : juce::String())
                        + (numFailed > 0 ? ", " + juce::String (numFailed) + " failed to scan" : juce::String()),
                    juce::dontSendNotification);
}

void PluginPanel::showAddMenu()
{
    const auto instruments = scanner.getInstruments(), effects = scanner.getEffects();
    const auto hasInstrument = track != nullptr && pluginChain::getInstrument (*track) != nullptr;
    juce::PopupMenu menu;

    // A second instrument would be fed the first one's sound, and usually drop it.
    menu.addSectionHeader (hasInstrument ? "Instruments (this track has one)" : "Instruments");

    constexpr int builtInSynth = 1, firstInstrument = 1000, firstEffect = 10000;
    menu.addItem (builtInSynth, "4OSC synth  (built in)", ! hasInstrument);

    for (int i = 0; i < instruments.size(); ++i)
        menu.addItem (firstInstrument + i, instruments[i].name + "  (" + instruments[i].manufacturerName + ")", ! hasInstrument);

    menu.addSectionHeader ("Effects");

    for (int i = 0; i < effects.size(); ++i)
        menu.addItem (firstEffect + i, effects[i].name + "  (" + effects[i].manufacturerName + ")");

    if (effects.isEmpty())
        menu.addItem (-1, scanner.isScanning() ? "Still scanning..." : "No VST3 effects found", false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addButton),
                        [safeThis = juce::Component::SafePointer (this), instruments, effects] (int result)
    {
        if (safeThis == nullptr || result <= 0 || safeThis->track == nullptr)
            return;

        if (result >= firstEffect)
        {
            safeThis->addPlugin (effects[result - firstEffect]);
        }
        else if (result >= firstInstrument)
        {
            safeThis->addPlugin (instruments[result - firstInstrument]);
        }
        else
        {
            safeThis->session.addBuiltInSynth (*safeThis->track);
            safeThis->status.setText ("Added the 4OSC synth. Press MIDI on the track to play it.", juce::dontSendNotification);
        }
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
        if (safeThis == nullptr || safeThis->track == nullptr)
            return;

        const auto result = safeThis->session.addPlugin (*safeThis->track, description);
        safeThis->status.setColour (juce::Label::textColourId, result.wasOk() ? palette::mutedText : palette::warning);
        safeThis->status.setText (result.wasOk() ? "Added " + description.name : result.getErrorMessage(),
                                  juce::dontSendNotification);
    });
}
