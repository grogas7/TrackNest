#include "BusyNotice.h"

#include "Theme.h"

namespace
{

constexpr int kWidth = 380, kHeight = 84;

} // namespace

/** A small window over the middle of the main one, whose content is replaced meanwhile. */
class BusyNotice::Panel final : public juce::Component
{
public:
    Panel (juce::String m, juce::Component& over)
        : message (std::move (m))
    {
        setOpaque (true);
        setInterceptsMouseClicks (false, false);
        setTitle (message);
        setBounds (juce::Rectangle<int> (kWidth, kHeight).withCentre (over.getScreenBounds().getCentre()));
        setAlwaysOnTop (true);
        addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses);

        // Direct2D only draws along with the screen, for which the message loop has to run.
        if (auto* peer = getPeer())
            peer->setCurrentRenderingEngine (0);

        setVisible (true);
        paintNow();
        current = this;
    }

    ~Panel() override       { current = nullptr; }

    void setDetail (const juce::String& newDetail)
    {
        detail = newDetail;
        repaint();
        paintNow();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (palette::raised());
        g.setColour (palette::accent());
        g.drawRect (getLocalBounds());
        auto area = getLocalBounds().reduced (18, 14);

        g.setColour (palette::text());
        g.setFont (fonts::title());
        g.drawFittedText (message, area.removeFromTop (30), juce::Justification::centred, 1);
        g.setColour (palette::secondaryText());
        g.setFont (fonts::body());
        g.drawFittedText (detail, area, juce::Justification::centred, 1);
    }

    static inline Panel* current = nullptr;

private:
    void paintNow()
    {
        // The message loop, which would do it, does not run again before the work is done.
        if (auto* peer = getPeer())
            peer->performAnyPendingRepaintsNow();
    }

    const juce::String message;
    juce::String detail { "This can take a few seconds" };
};

BusyNotice::BusyNotice (const juce::String& message)
{
    auto* window = juce::TopLevelWindow::getActiveTopLevelWindow();

    for (int i = 0; window == nullptr && i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
        if (auto* other = juce::TopLevelWindow::getTopLevelWindow (i); other->isShowing())
            window = other;

    // One is enough, and with no window, as in the tests, there is nowhere to put it.
    if (window != nullptr && window->isShowing() && Panel::current == nullptr)
        panel = std::make_unique<Panel> (message, *window);
}

BusyNotice::~BusyNotice() = default;

void BusyNotice::setDetail (const juce::String& detail)
{
    if (Panel::current != nullptr)
        Panel::current->setDetail (detail);
}
