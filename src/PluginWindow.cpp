#include "PluginWindow.h"

#include "DarkLookAndFeel.h"
#include "NativeTitleBar.h"

namespace te = tracktion;

namespace
{

class PluginWindow final : public juce::DocumentWindow
{
public:
    PluginWindow (te::Plugin& p, PluginWindowProvider& w)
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
    }

    ~PluginWindow() override
    {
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

private:
    te::Plugin& plugin;
    PluginWindowProvider& provider;
    bool isPositioned = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindow)
};

} // namespace

std::unique_ptr<juce::Component> PluginWindowProvider::createPluginWindow (te::PluginWindowState& state)
{
    auto* pluginState = dynamic_cast<te::Plugin::WindowState*> (&state);

    if (pluginState == nullptr)
        return {};

    auto window = std::make_unique<PluginWindow> (pluginState->plugin, *this);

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
        if (auto* pluginWindow = dynamic_cast<PluginWindow*> (window.getComponent()))
            pluginWindow->createEditor();
    });
}
