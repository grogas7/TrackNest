#include "PluginBrowser.h"

#include "PluginAdding.h"
#include "PluginChain.h"
#include "Widgets.h"

namespace
{

constexpr int kCategoriesWidth = 112;
constexpr int kStarWidth = 24;

} // namespace

//==============================================================================
PluginBrowser::PluginBrowser (PlaybackSession& s, Preferences& p)
    : session (s),
      preferences (p),
      scanner (s.getPluginScanner()),
      favourites (p.getFavouritePlugins())
{
    search.setTitle ("Search plugins");
    search.setTextToShowWhenEmpty ("Search plugins", palette::mutedText());
    search.setFont (fonts::body());
    search.setIndents (28, 4);
    search.setEscapeAndReturnKeysConsumed (true);
    search.onTextChange = [this] { refresh(); };
    search.onEscapeKey = [this] { search.clear(); search.giveAwayKeyboardFocus(); refresh(); };
    search.onReturnKey = [this] { search.giveAwayKeyboardFocus(); };
    addAndMakeVisible (search);

    const std::tuple<const char*, Category, juce::Path (*)()> categories[] = { { "All plugins", Category::all, icons::plug },
                                                                               { "Favourites", Category::favourites, icons::star },
                                                                               { "Instruments", Category::instruments, icons::notes },
                                                                               { "Effects", Category::effects, icons::waveform },
                                                                               { "Built in", Category::builtIn, icons::tone } };

    for (const auto& [name, c, icon] : categories)
    {
        auto* button = categoryButtons.add (new widgets::SideButton (name, icon()));
        button->setToggleState (c == category, juce::dontSendNotification);
        button->onClick = [this, button, chosen = c]
        {
            category = chosen;

            for (auto* other : categoryButtons)
                other->setToggleState (other == button, juce::dontSendNotification);

            refresh();
        };
        addAndMakeVisible (button);
    }

    list.setTitle ("Plugins");
    list.setRowHeight (metrics::rowHeight);
    list.setWantsKeyboardFocus (false);
    list.setMouseClickGrabsKeyboardFocus (false);
    addAndMakeVisible (list);

    addButton.onClick = [this] { addSelected(); };
    scanButton.setTooltip ("Look for plugins again, including any that failed before");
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
        widgets::keepFocusAway (*button);
        addAndMakeVisible (button);
    }

    widgets::style (status, fonts::caption(), Token::secondaryText);
    status.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (status);

    scanner.addChangeListener (this);
    session.getCommands().addChangeListener (this);

    // A text box keeps the keyboard until something else takes it, and nothing here does. The
    // spacebar should play again once the user clicks elsewhere.
    juce::Desktop::getInstance().addGlobalMouseListener (this);

    entries = pluginCatalogue::getAll (scanner);
    refresh();
    wasScanning = true;
    refreshScanStatus();
    startTimerHz (4);
}

PluginBrowser::~PluginBrowser()
{
    juce::Desktop::getInstance().removeGlobalMouseListener (this);
    session.getCommands().removeChangeListener (this);
    scanner.removeChangeListener (this);
}

void PluginBrowser::mouseDown (const juce::MouseEvent& e)
{
    if (search.hasKeyboardFocus (true) && e.eventComponent != &search && ! search.isParentOf (e.eventComponent))
        search.giveAwayKeyboardFocus();
}

//==============================================================================
void PluginBrowser::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &scanner)
        refreshScanStatus();
    else
        refreshAddButton();
}

void PluginBrowser::timerCallback()
{
    // The scan thread ends just after its last message.
    refreshScanStatus();

    // A track's name can change, and whether it has an instrument.
    refreshAddButton();
}

void PluginBrowser::refreshScanStatus()
{
    const auto isScanning = scanner.isScanning();
    scanButton.setButtonText (isScanning ? "Cancel" : "Rescan");

    if (isScanning)
    {
        showStatus ("Scanning " + scanner.getCurrentPlugin() + "...", false);
    }
    else if (wasScanning)
    {
        entries = pluginCatalogue::getAll (scanner);
        refresh();

        const auto numFailed = scanner.getNumFailed();
        showStatus (juce::String ((int) entries.size()) + (entries.size() == 1 ? " plugin" : " plugins")
                        + (numFailed > 0 ? ", " + juce::String (numFailed) + " failed to scan" : juce::String()), numFailed > 0);
    }

    wasScanning = isScanning;
}

void PluginBrowser::showStatus (const juce::String& message, bool isProblem)
{
    status.setText (message, juce::dontSendNotification);
    theme::setTextToken (status, isProblem ? Token::warning : Token::secondaryText);
}

void PluginBrowser::refresh()
{
    const auto selected = juce::isPositiveAndBelow (list.getSelectedRow(), (int) rows.size()) ? rows[(size_t) list.getSelectedRow()] : Row();
    const auto isGrouped = theme::getAppearance().groupPluginsByMaker;
    const auto isSearching = search.getText().trim().isNotEmpty();
    rows.clear();

    for (const auto& entry : pluginCatalogue::filter (entries, category, search.getText(), favourites))
    {
        const auto maker = entry.description.manufacturerName.isEmpty() ? juce::String ("Unknown maker") : entry.description.manufacturerName;

        if (isGrouped && (rows.empty() || rows.back().maker != maker))
            rows.push_back ({ maker, {}, 0 });

        if (isGrouped)
        {
            // The title counts them, whether or not they are shown below it.
            for (auto row = rows.rbegin(); row != rows.rend(); ++row)
            {
                if (! row->entry.has_value())
                {
                    ++row->numPlugins;
                    break;
                }
            }
        }

        // What a search finds should not stay hidden.
        if (! isGrouped || isSearching || closedMakers.count (maker) == 0)
            rows.push_back ({ maker, entry, 0 });
    }

    list.updateContent();
    list.deselectAllRows();

    for (int i = 0; i < (int) rows.size(); ++i)
        if (const auto& row = rows[(size_t) i]; row.entry.has_value() && selected.entry.has_value()
                                                && row.entry->getIdentifier() == selected.entry->getIdentifier())
            list.selectRow (i);

    list.repaint();
    repaint();
    refreshAddButton();
}

void PluginBrowser::refreshAddButton()
{
    auto* track = session.getCommands().getCurrentChannel();
    const auto row = list.getSelectedRow();
    const auto* entry = juce::isPositiveAndBelow (row, (int) rows.size()) && rows[(size_t) row].entry.has_value() ? &*rows[(size_t) row].entry : nullptr;

    // A second instrument would be fed the first one's sound, and usually drop it.
    const auto hasInstrument = track != nullptr && pluginChain::getInstrument (*track) != nullptr;
    const auto isMaster = track != nullptr && track->isMasterTrack();
    const auto isPossible = track != nullptr && entry != nullptr && ! ((hasInstrument || isMaster) && entry->description.isInstrument);

    addButton.setEnabled (isPossible);
    addButton.setButtonText (track != nullptr ? "Add to " + track->getName() : juce::String ("No track"));
    addButton.setTooltip (track == nullptr                      ? juce::String ("Add a track first")
                          : entry == nullptr                    ? juce::String ("Choose a plugin first")
                          : isPossible                          ? "Add " + entry->description.name + " to " + track->getName()
                          : isMaster                            ? juce::String ("Instruments go on a track, not on the master")
                                                                : track->getName() + " already has an instrument");
}

//==============================================================================
void PluginBrowser::paintListBoxItem (int index, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (! juce::isPositiveAndBelow (index, (int) rows.size()))
        return;

    const auto& row = rows[(size_t) index];
    auto area = juce::Rectangle<int> (width, height).reduced (4, 0);

    if (! row.entry.has_value())
    {
        const auto isClosed = closedMakers.count (row.maker) > 0 && search.getText().trim().isEmpty();
        g.setColour (palette::mutedText());
        icons::draw (g, isClosed ? icons::chevronRight() : icons::chevronDown(), area.removeFromLeft (14).toFloat(), 9.0f);
        g.setColour (palette::secondaryText());
        icons::draw (g, icons::folder(), area.removeFromLeft (20).toFloat(), 14.0f);
        g.setFont (fonts::caption());
        g.setColour (palette::mutedText());
        g.drawText (juce::String (row.numPlugins), area.removeFromRight (28), juce::Justification::centred);
        g.setFont (fonts::body());
        g.setColour (palette::text());
        g.drawFittedText (row.maker, area.withTrimmedLeft (4), juce::Justification::centredLeft, 1);
        return;
    }

    if (isSelected)
    {
        g.setColour (palette::selection());
        g.fillRoundedRectangle (juce::Rectangle<int> (width, height).reduced (2, 1).toFloat(), metrics::cornerSize);
    }

    if (theme::getAppearance().groupPluginsByMaker)
        area.removeFromLeft (18);

    const auto& entry = *row.entry;
    const auto star = area.removeFromRight (kStarWidth).toFloat();
    const auto isFavourite = favourites.contains (entry.getIdentifier());
    g.setColour (isFavourite ? palette::warning() : (isSelected ? palette::onSelection() : palette::mutedText()).withAlpha (0.7f));

    if (isFavourite)
        icons::draw (g, icons::star(), star, 14.0f);
    else
        g.strokePath (icons::star(), juce::PathStrokeType (0.08f), juce::AffineTransform::scale (13.0f).translated (star.withSizeKeepingCentre (13.0f, 13.0f).getPosition()));

    const auto colour = isSelected ? palette::onSelection() : palette::text();
    g.setColour (isSelected ? colour : palette::secondaryText());
    icons::draw (g, entry.description.isInstrument ? icons::notes() : icons::plug(), area.removeFromLeft (18).toFloat(), 13.0f);
    g.setColour (colour);
    g.setFont (fonts::body());
    g.drawFittedText (entry.description.name, area.withTrimmedLeft (6), juce::Justification::centredLeft, 1);
}

juce::String PluginBrowser::getNameForRow (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) rows.size()))
        return {};

    const auto& row = rows[(size_t) index];
    return row.entry.has_value() ? row.entry->description.name : row.maker;
}

juce::String PluginBrowser::getTooltipForRow (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) rows.size()) || ! rows[(size_t) index].entry.has_value())
        return {};

    const auto& description = rows[(size_t) index].entry->description;
    return description.name + " by " + description.manufacturerName + (description.version.isNotEmpty() ? ", version " + description.version : juce::String())
         + "\nDouble-click to add it. Click the star to keep it in Favourites.";
}

void PluginBrowser::listBoxItemClicked (int index, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (index, (int) rows.size()))
        return;

    const auto row = rows[(size_t) index];

    if (! row.entry.has_value())
    {
        if (closedMakers.erase (row.maker) == 0)
            closedMakers.insert (row.maker);

        refresh();
    }
    else if (e.x >= e.eventComponent->getWidth() - kStarWidth - 4)
    {
        const auto identifier = row.entry->getIdentifier();
        preferences.setFavouritePlugin (identifier, ! favourites.contains (identifier));
        favourites = preferences.getFavouritePlugins();
        refresh();
    }
}

void PluginBrowser::listBoxItemDoubleClicked (int index, const juce::MouseEvent& e)
{
    // Twice on the star is two changes of mind, not a plugin to add.
    if (juce::isPositiveAndBelow (index, (int) rows.size()) && rows[(size_t) index].entry.has_value()
        && e.x < e.eventComponent->getWidth() - kStarWidth - 4 && addButton.isEnabled())
        addSelected();
}

void PluginBrowser::addSelected()
{
    auto* track = session.getCommands().getCurrentChannel();
    const auto index = list.getSelectedRow();

    if (track == nullptr || ! juce::isPositiveAndBelow (index, (int) rows.size()) || ! rows[(size_t) index].entry.has_value())
        return;

    const auto entry = *rows[(size_t) index].entry;

    if (entry.isBuiltIn)
    {
        if (auto* audioTrack = dynamic_cast<tracktion::AudioTrack*> (track))
            session.addBuiltInSynth (*audioTrack);

        showStatus ("Added the 4OSC synth. Press MIDI on the track to play it.", false);
        return;
    }

    addPluginSoon (*this, session, *track, entry.description, [this] (const auto& message, bool hasFailed) { showStatus (message, hasFailed); });
}

//==============================================================================
void PluginBrowser::lookAndFeelChanged()
{
    search.setTextToShowWhenEmpty ("Search plugins", palette::mutedText());
    search.applyColourToAllText (palette::text());
    refresh();
}

void PluginBrowser::paint (juce::Graphics& g)
{
    g.fillAll (palette::panel());
}

void PluginBrowser::paintOverChildren (juce::Graphics& g)
{
    g.setColour (palette::mutedText());
    icons::draw (g, icons::search(), search.getBounds().withWidth (28).toFloat(), 14.0f);
}

void PluginBrowser::resized()
{
    auto area = getLocalBounds().reduced (8, 8);

    search.setBounds (area.removeFromTop (28));
    area.removeFromTop (8);

    auto bottom = area.removeFromBottom (62);
    auto buttons = bottom.removeFromTop (metrics::controlHeight);
    scanButton.setBounds (buttons.removeFromRight (76));
    buttons.removeFromRight (6);
    addButton.setBounds (buttons);
    bottom.removeFromTop (5);
    status.setBounds (bottom);
    area.removeFromBottom (8);

    auto categories = area.removeFromLeft (kCategoriesWidth);
    area.removeFromLeft (6);

    for (auto* button : categoryButtons)
        button->setBounds (categories.removeFromTop (metrics::rowHeight + 2));

    list.setBounds (area);
}
