#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <map>
#include <vector>

/** What a colour is for. Nothing in the app names a colour directly, only its purpose. */
enum class Token
{
    canvas,         /**< The deepest background, behind everything. */
    lane,           /**< Tracks in the timeline and rows of the piano roll. */
    panel,
    header,         /**< Bars and the headers of tracks. */
    raised,         /**< Buttons, cards and other things that sit on a panel. */
    well,           /**< Sunken fields: text boxes, menus' boxes, meters. */
    border,
    hover,
    selection, onSelection,
    text, secondaryText, mutedText,
    accent, onAccent,
    playhead, waveform,
    play, record, meter, warning, bus,
    numTokens
};

/** The colours a scheme is made of. Every other token follows from these, so changing one
    cannot leave the rest behind.
*/
struct ColourScheme
{
    static constexpr int kNumTrackColours = 8;

    juce::Colour background, panel, accent, selection, playhead, waveform;
    std::array<juce::Colour, kNumTrackColours> tracks;

    // Signals keep their meaning, so the colour editor leaves these alone.
    juce::Colour text { 0xffe9e9ee }, play { 0xff3fbf6f }, record { 0xffe5484d }, meter { 0xff55c27a },
                 warning { 0xffe5a84b }, bus { 0xff9a87d8 };

    // How far borders and buttons stand out from the panel.
    float contrast = 1.0f;

    bool operator== (const ColourScheme&) const = default;
};

/** Everything the user can choose about how the app looks. */
struct Appearance
{
    /** The user's own colours, by the IDs in theme::getEditableColours(). */
    using Changes = std::map<juce::String, juce::Colour>;

    juce::String preset { "Default Dark" };

    /** For each preset, so that trying another one does not lose them. */
    std::map<juce::String, Changes> changes;

    bool showWaveforms = true, showClipNames = true, linkClipsToTracks = true, colourNewTracks = true;
    bool animatePanels = true, isSimplified = false;
    bool rulerShowsBars = true;
    bool browserOnLeft = false, groupPluginsByMaker = true;

    /** Those made to the preset in use. */
    const Changes& getChanges() const;
    void setChanges (const Changes&);

    bool operator== (const Appearance&) const = default;
};

namespace theme
{
    struct Preset
    {
        const char* name;
        ColourScheme colours;
    };

    const std::vector<Preset>& getPresets();

    struct EditableColour
    {
        juce::String id, name, purpose;
    };

    const std::vector<EditableColour>& getEditableColours();

    /** The colour with one of those IDs. */
    juce::Colour getColour (const ColourScheme&, const juce::String& id);

    /** The preset with the user's changes. */
    ColourScheme getScheme (const Appearance&);

    //==============================================================================
    /** What the app looks like now. Only ThemeManager changes it. */
    const Appearance& getAppearance();
    const ColourScheme& getScheme();
    void setAppearance (const Appearance&);

    juce::Colour get (Token);

    /** The colours of a scheme that has not been put to use. */
    std::array<juce::Colour, (size_t) Token::numTokens> resolve (const ColourScheme&);

    juce::Colour getTrackColour (int index);

    /** Black or white, whichever is easier to read on this. */
    juce::Colour getContrasting (juce::Colour background);

    /** From 1 to 21, as the accessibility guidelines define it. 4.5 is enough for text. */
    float getContrastRatio (juce::Colour, juce::Colour);

    //==============================================================================
    // Standard widgets are told what their colours are for, rather than which they are, so
    // that they follow when the scheme changes. DarkLookAndFeel looks these up.
    void setTextToken (juce::Component&, Token);

    /** The colour of a button that is switched on. */
    void setOnToken (juce::Component&, Token);

    juce::Colour getTextColour (const juce::Component&, juce::Colour otherwise);
    juce::Colour getOnColour (const juce::Component&);
}

/** Short names for custom painting. */
namespace palette
{
    inline juce::Colour canvas()            { return theme::get (Token::canvas); }
    inline juce::Colour lane()              { return theme::get (Token::lane); }
    inline juce::Colour panel()             { return theme::get (Token::panel); }
    inline juce::Colour header()            { return theme::get (Token::header); }
    inline juce::Colour raised()            { return theme::get (Token::raised); }
    inline juce::Colour well()              { return theme::get (Token::well); }
    inline juce::Colour border()            { return theme::get (Token::border); }
    inline juce::Colour hover()             { return theme::get (Token::hover); }
    inline juce::Colour selection()         { return theme::get (Token::selection); }
    inline juce::Colour onSelection()       { return theme::get (Token::onSelection); }
    inline juce::Colour text()              { return theme::get (Token::text); }
    inline juce::Colour secondaryText()     { return theme::get (Token::secondaryText); }
    inline juce::Colour mutedText()         { return theme::get (Token::mutedText); }
    inline juce::Colour accent()            { return theme::get (Token::accent); }
    inline juce::Colour onAccent()          { return theme::get (Token::onAccent); }
    inline juce::Colour playhead()          { return theme::get (Token::playhead); }
    inline juce::Colour waveform()          { return theme::get (Token::waveform); }
    inline juce::Colour play()              { return theme::get (Token::play); }
    inline juce::Colour record()            { return theme::get (Token::record); }
    inline juce::Colour meter()             { return theme::get (Token::meter); }
    inline juce::Colour warning()           { return theme::get (Token::warning); }
    inline juce::Colour bus()               { return theme::get (Token::bus); }
}

/** Sizes shared between components, in pixels. */
namespace metrics
{
    inline constexpr int padding                = 12;
    inline constexpr int gap                    = 8;
    inline constexpr int controlHeight          = 26;
    inline constexpr int rowHeight              = 24;
    inline constexpr int splitterWidth          = 4;
    inline constexpr int topBarHeight           = 34;
    inline constexpr int transportHeight        = 58;
    inline constexpr int trackHeight            = 78;
    inline constexpr int trackHeaderWidth       = 216;
    inline constexpr int trackStripWidth        = 178;
    inline constexpr int globalRowHeight        = 26;
    inline constexpr int channelStripWidth      = 112;
    inline constexpr int automationLaneHeight   = 60;
    inline constexpr float cornerSize           = 3.0f;
    inline constexpr float cardCornerSize       = 6.0f;
}

namespace fonts
{
    juce::FontOptions caption();
    juce::FontOptions body();
    juce::FontOptions title();
    juce::FontOptions display();

    /** Small capitals with space between them, above a group of things. */
    juce::FontOptions section();

    /** Every digit is the same width, so numbers do not jitter as they change. */
    juce::FontOptions digits (float height);

    /** The system's own sans-serif. No font files are shipped with the app. */
    juce::String getSansName();
}
