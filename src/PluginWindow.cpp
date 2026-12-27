#include "PluginWindow.h"

#include "DarkLookAndFeel.h"
#include "NativeTitleBar.h"
#include "PluginChain.h"

#include <map>

namespace te = tracktion;

namespace
{

/** Tracktion passes on what a plugin reports after half a second. */
constexpr juce::uint32 kReportDelayMs = 1500;

} // namespace

class PluginWindowProvider::Window final : public juce::DocumentWindow,
                                           private juce::AudioProcessorListener
{
public:
    Window (te::Plugin& p, PluginWindowProvider& w)
        : DocumentWindow (p.getName(), palette::canvas(), DocumentWindow::closeButton),
          plugin (p),
          provider (w)
    {
        setUsingNativeTitleBar (true);

        if (auto* peer = getPeer())
            useDarkTitleBar (peer->getNativeHandle());

        createEditor();
        setTopLeftPosition (plugin.windowState->choosePositionForPluginWindow());
        isPositioned = true;

        if (auto* external = dynamic_cast<te::ExternalPlugin*> (&plugin))
            if (auto* instance = external->getAudioPluginInstance())
                instance->addListener (this);

        use.openedAt = juce::Time::getMillisecondCounter();
        provider.windowOpened (*this);
    }

    ~Window() override
    {
        provider.windowClosing (*this);

        if (auto* external = dynamic_cast<te::ExternalPlugin*> (&plugin))
            if (auto* instance = external->getAudioPluginInstance())
                instance->removeListener (this);

        // The plugin's settings are not saved to the Edit here: Tracktion would record
        // that as an undo step, and undoing it would seem to do nothing.
        clearContentComponent();
    }

    bool hasEditor() const      { return getContentComponent() != nullptr; }

    void createEditor()
    {
        // Some plugins allow only one editor at a time, so drop the old one first.
        clearContentComponent();

        if (auto editor = plugin.createEditor())
        {
            const auto canResize = editor->allowWindowResizing();
            setContentOwned (editor.release(), true);
            setResizable (canResize, false);
        }
    }

    // Deletes this window, but not the plugin.
    void closeButtonPressed() override
    {
        plugin.windowState->closeWindowExplicitly();
    }

    // Only gets here if the plugin did not take the key, for example to type in a text box.
    bool keyPressed (const juce::KeyPress& key) override
    {
        return (provider.shortcuts != nullptr && provider.shortcuts->keyPressed (key, this))
            || DocumentWindow::keyPressed (key);
    }

    void moved() override
    {
        DocumentWindow::moved();

        if (isPositioned)
            plugin.windowState->lastWindowBounds = getBounds();
    }

    void activeWindowStatusChanged() override
    {
        DocumentWindow::activeWindowStatusChanged();

        if (isActiveWindow() && provider.input != nullptr)
            provider.input->moveToFront();
    }

    Use use;

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override        {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override       { use.report(); }

    // The plugin says that the user has taken hold of a control.
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor* processor, int index) override
    {
        use.report();
        use.touch();

        if (auto* parameter = processor->getParameters()[index])
            moveLater (index, parameter->getValue(), true);
    }

    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override     { moveLater (index, 0.0f, false); }

    void moveLater (int index, float value, bool isBeginning)
    {
        juce::MessageManager::callAsync ([safeThis = SafePointer (this), index, value, isBeginning]
        {
            if (safeThis != nullptr)
                safeThis->parameterMoved (index, value, isBeginning);
        });
    }

    void parameterMoved (int index, float value, bool isBeginning)
    {
        // Tracktion calls a VST3 plugin's parameters by their number.
        for (auto* parameter : pluginChain::getParameters (plugin))
        {
            if (parameter->paramID != juce::String (index))
                continue;

            if (isBeginning)
            {
                valuesBefore[index] = value;

                if (provider.onMoveBegin != nullptr)
                    provider.onMoveBegin (*parameter);
            }
            else if (const auto before = valuesBefore.find (index); before != valuesBefore.end())
            {
                if (provider.onMoveEnd != nullptr)
                    provider.onMoveEnd (*parameter, before->second);

                valuesBefore.erase (before);
            }

            return;
        }
    }

    te::Plugin& plugin;
    PluginWindowProvider& provider;
    bool isPositioned = false;
    std::map<int, float> valuesBefore;      // Of the parameters the user is moving.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};

//==============================================================================
PluginWindowProvider::PluginWindowProvider() = default;
PluginWindowProvider::~PluginWindowProvider() = default;

PluginWindowProvider::Window* PluginWindowProvider::findWindow (void* nativeWindow) const
{
    for (auto* window : windows)
        if (auto* peer = window->getPeer(); peer != nullptr && peer->getNativeHandle() == nativeWindow)
            return window;

    return nullptr;
}

void PluginWindowProvider::windowOpened (Window& window)
{
    windows.add (&window);

    if (input == nullptr)
        input = std::make_unique<PluginInput> (PluginInput::Callbacks {
            [this] (void* native) { return findWindow (native) != nullptr; },
            [this] (void* native) { if (auto* used = findWindow (native)) used->use.touch(); },
            [this]
            {
                // Not in the middle of the message that brought it.
                juce::MessageManager::callAsync ([safeWindow = juce::Component::SafePointer<juce::Component> (windows.getLast()), this]
                {
                    if (safeWindow != nullptr && shortcuts != nullptr)
                        shortcuts->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey), safeWindow);
                });
            } });
    else
        input->moveToFront();
}

void PluginWindowProvider::windowClosing (Window& window)
{
    const auto now = juce::Time::getMillisecondCounter();

    if (window.use.explainsChangeAt (now))
        lastExplainedChange = now;

    hasSilentChange = window.use.takeSilentChange() || hasSilentChange;

    windows.removeFirstMatchingValue (&window);

    if (windows.isEmpty())
        input.reset();
}

bool PluginWindowProvider::isUserChangingPlugins() const
{
    const auto now = juce::Time::getMillisecondCounter();

    for (auto* window : windows)
        if (window->use.explainsChangeAt (now))
            return true;

    return lastExplainedChange != 0 && now - lastExplainedChange < kReportDelayMs;
}

bool PluginWindowProvider::takeSilentChange()
{
    auto isChanged = std::exchange (hasSilentChange, false);

    for (auto* window : windows)
        isChanged = window->use.takeSilentChange() || isChanged;

    return isChanged;
}

std::unique_ptr<juce::Component> PluginWindowProvider::createPluginWindow (te::PluginWindowState& state)
{
    auto* pluginState = dynamic_cast<te::Plugin::WindowState*> (&state);

    if (pluginState == nullptr)
        return {};

    auto window = std::make_unique<Window> (pluginState->plugin, *this);

    if (! window->hasEditor())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, JUCE_APPLICATION_NAME_STRING,
                                                pluginState->plugin.getName() + " has no window of its own. "
                                                "Its parameters are in the Plugins tab.");
        return {};
    }

    return window;
}

void PluginWindowProvider::recreatePluginWindowContentAsync (te::Plugin& plugin)
{
    juce::MessageManager::callAsync ([window = juce::Component::SafePointer (plugin.windowState->pluginWindow.get())]
    {
        if (auto* pluginWindow = dynamic_cast<Window*> (window.getComponent()))
            pluginWindow->createEditor();
    });
}
