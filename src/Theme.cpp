#include "Theme.h"

#include <cmath>

namespace
{

const juce::Identifier kTextToken ("textToken"), kOnToken ("onToken");

using Tokens = std::array<juce::Colour, (size_t) Token::numTokens>;

struct Current
{
    Appearance appearance;
    ColourScheme scheme = theme::getScheme (Appearance());
    Tokens tokens = theme::resolve (scheme);
};

Current& current()
{
    static Current instance;
    return instance;
}

juce::Colour mix (juce::Colour from, juce::Colour to, float proportion)
{
    return from.interpolatedWith (to, proportion);
}

float getLuminance (juce::Colour colour)
{
    const auto linear = [] (float c) { return c <= 0.04045f ? c / 12.92f : std::pow ((c + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * linear (colour.getFloatRed()) + 0.7152f * linear (colour.getFloatGreen()) + 0.0722f * linear (colour.getFloatBlue());
}

juce::Colour rgb (juce::uint32 value)       { return juce::Colour (0xff000000u | value); }

/** Moves a colour towards black or white until it can be read on every one of these. */
juce::Colour makeReadable (juce::Colour colour, std::initializer_list<juce::Colour> backgrounds, float ratio)
{
    const auto target = theme::getContrasting (*backgrounds.begin());

    const auto isReadable = [&] (juce::Colour candidate)
    {
        for (const auto background : backgrounds)
            if (theme::getContrastRatio (candidate, background) < ratio)
                return false;

        return true;
    };

    for (auto amount = 0.0f; amount < 1.0f; amount += 0.1f)
        if (const auto candidate = mix (colour, target, amount); isReadable (candidate))
            return candidate;

    return target;
}

} // namespace

//==============================================================================
const Appearance::Changes& Appearance::getChanges() const
{
    static const Changes none;
    const auto found = changes.find (preset);
    return found != changes.end() ? found->second : none;
}

void Appearance::setChanges (const Changes& newChanges)
{
    if (newChanges.empty())
        changes.erase (preset);
    else
        changes[preset] = newChanges;
}

//==============================================================================
const std::vector<theme::Preset>& theme::getPresets()
{
    static const auto presets = []
    {
        const std::array<juce::Colour, 8> bright { rgb (0x2fbfa6), rgb (0x3d9be0), rgb (0x8a7af0), rgb (0xdd6fb0),
                                                   rgb (0xe2c044), rgb (0xe08a45), rgb (0x56b660), rgb (0x3fc1d8) };

        std::vector<Preset> list;

        ColourScheme dark;
        dark.background = rgb (0x0d0e10);
        dark.panel = rgb (0x18191c);
        dark.accent = rgb (0x47b5b0);
        dark.selection = rgb (0x2e6f73);
        dark.playhead = rgb (0xf4f5f7);
        dark.waveform = rgb (0xe8edf0);
        dark.tracks = bright;
        list.push_back ({ "Default Dark", dark });

        ColourScheme midnight;
        midnight.background = rgb (0x080c16);
        midnight.panel = rgb (0x111827);
        midnight.accent = rgb (0x5b9dff);
        midnight.selection = rgb (0x2b4f94);
        midnight.playhead = rgb (0xffd166);
        midnight.waveform = rgb (0xd6e4ff);
        midnight.text = rgb (0xe4eaf6);
        midnight.tracks = { rgb (0x4f8ff7), rgb (0x35b9d6), rgb (0x37c9a0), rgb (0x8f7df5),
                            rgb (0xc774e0), rgb (0xe8739a), rgb (0xeaa655), rgb (0x7fa6d9) };
        list.push_back ({ "Midnight Blue", midnight });

        ColourScheme charcoal;
        charcoal.background = rgb (0x1b1b1b);
        charcoal.panel = rgb (0x292929);
        charcoal.accent = rgb (0xe39a4b);
        charcoal.selection = rgb (0x7a5530);
        charcoal.playhead = rgb (0xffffff);
        charcoal.waveform = rgb (0xf2ede6);
        charcoal.tracks = { rgb (0xc9a066), rgb (0x8fae7e), rgb (0x7aa3b8), rgb (0xb98a9b),
                            rgb (0xa396c4), rgb (0xc98468), rgb (0x74b0a4), rgb (0xb5b06a) };
        list.push_back ({ "Charcoal", charcoal });

        ColourScheme contrast;
        contrast.background = rgb (0x000000);
        contrast.panel = rgb (0x0a0a0a);
        contrast.accent = rgb (0xffd400);
        contrast.selection = rgb (0x0060d0);
        contrast.playhead = rgb (0xff3b3b);
        contrast.waveform = rgb (0xffffff);
        contrast.text = rgb (0xffffff);
        contrast.play = rgb (0x2de36b);
        contrast.record = rgb (0xff5058);
        contrast.meter = rgb (0x2de36b);
        contrast.warning = rgb (0xffb020);
        contrast.tracks = { rgb (0x00e5c0), rgb (0x4db2ff), rgb (0xb59cff), rgb (0xff7fd0),
                            rgb (0xffe600), rgb (0xff9a3c), rgb (0x5cf06a), rgb (0x3ff0ff) };
        contrast.contrast = 2.0f;
        list.push_back ({ "High Contrast", contrast });

        ColourScheme mauve;
        mauve.background = rgb (0x09080b);
        mauve.panel = rgb (0x18161c);
        mauve.accent = rgb (0xd79be0);
        mauve.selection = rgb (0x7d5585);
        mauve.playhead = rgb (0xffffff);
        mauve.waveform = rgb (0xefe6f2);
        mauve.tracks = bright;
        list.push_back ({ "Mauve", mauve });

        return list;
    }();

    return presets;
}

const std::vector<theme::EditableColour>& theme::getEditableColours()
{
    static const auto colours = []
    {
        std::vector<EditableColour> list { { "background", "Background", "Behind the tracks and panels" },
                                           { "panel", "Panels", "Panels, bars, buttons and headers" },
                                           { "accent", "Accent", "Faders, switches and headings" },
                                           { "selection", "Selection", "The chosen tab, row or category" },
                                           { "playhead", "Playhead", "The line that follows playback" },
                                           { "waveform", "Waveforms", "Audio and notes inside clips" } };

        for (int i = 1; i <= ColourScheme::kNumTrackColours; ++i)
            list.push_back ({ "track" + juce::String (i), "Track colour " + juce::String (i), "Given to new tracks in turn" });

        return list;
    }();

    return colours;
}

namespace
{

juce::Colour* findColour (ColourScheme& scheme, const juce::String& id)
{
    if (id == "background")     return &scheme.background;
    if (id == "panel")          return &scheme.panel;
    if (id == "accent")         return &scheme.accent;
    if (id == "selection")      return &scheme.selection;
    if (id == "playhead")       return &scheme.playhead;
    if (id == "waveform")       return &scheme.waveform;

    if (id.startsWith ("track"))
        if (const auto index = id.getTrailingIntValue() - 1; juce::isPositiveAndBelow (index, ColourScheme::kNumTrackColours))
            return &scheme.tracks[(size_t) index];

    return nullptr;
}

} // namespace

juce::Colour theme::getColour (const ColourScheme& scheme, const juce::String& id)
{
    auto copy = scheme;
    const auto* colour = findColour (copy, id);
    return colour != nullptr ? *colour : juce::Colour();
}

ColourScheme theme::getScheme (const Appearance& appearance)
{
    // One that a later version of the app no longer has falls back to the first.
    auto scheme = getPresets().front().colours;

    for (const auto& preset : getPresets())
        if (appearance.preset == preset.name)
            scheme = preset.colours;

    for (const auto& [id, colour] : appearance.getChanges())
        if (auto* target = findColour (scheme, id))
            *target = colour.withAlpha (1.0f);

    return scheme;
}

//==============================================================================
std::array<juce::Colour, (size_t) Token::numTokens> theme::resolve (const ColourScheme& scheme)
{
    Tokens tokens;
    const auto set = [&tokens] (Token token, juce::Colour colour) { tokens[(size_t) token] = colour; };

    // Whatever panel colour is chosen, what lies on it stands out in the same way.
    const auto towards = getContrasting (scheme.panel);
    const auto lift = [&] (float amount) { return mix (scheme.panel, towards, juce::jmin (0.6f, amount * scheme.contrast)); };

    const auto header = lift (0.035f), raised = lift (0.085f);
    const auto lane = mix (scheme.background, scheme.panel, 0.75f);
    const auto text = makeReadable (scheme.text, { scheme.panel, raised, header, lane }, 7.0f);

    set (Token::canvas, scheme.background);
    set (Token::lane, lane);
    set (Token::panel, scheme.panel);
    set (Token::header, header);
    set (Token::raised, raised);
    set (Token::well, mix (scheme.background, scheme.panel, 0.2f));
    set (Token::border, lift (0.15f));
    set (Token::hover, lift (0.14f));
    set (Token::selection, scheme.selection);
    set (Token::onSelection, makeReadable (text, { scheme.selection }, 4.5f));
    set (Token::text, text);
    set (Token::secondaryText, makeReadable (mix (text, scheme.panel, 0.28f), { scheme.panel, raised, header, lane }, 4.5f));
    set (Token::mutedText, makeReadable (mix (text, scheme.panel, 0.48f), { scheme.panel, header, lane }, 4.0f));
    set (Token::accent, scheme.accent);
    set (Token::onAccent, getContrasting (scheme.accent));
    set (Token::playhead, scheme.playhead);
    set (Token::waveform, scheme.waveform);
    set (Token::play, scheme.play);
    set (Token::record, scheme.record);
    set (Token::meter, scheme.meter);
    set (Token::warning, scheme.warning);
    set (Token::bus, scheme.bus);
    return tokens;
}

//==============================================================================
const Appearance& theme::getAppearance()        { return current().appearance; }
const ColourScheme& theme::getScheme()          { return current().scheme; }
juce::Colour theme::get (Token token)           { return current().tokens[(size_t) token]; }

void theme::setAppearance (const Appearance& appearance)
{
    auto& now = current();
    now.appearance = appearance;
    now.scheme = getScheme (appearance);
    now.tokens = resolve (now.scheme);
}

juce::Colour theme::getTrackColour (int index)
{
    const auto& tracks = getScheme().tracks;
    return tracks[(size_t) juce::negativeAwareModulo (index, (int) tracks.size())];
}

float theme::getContrastRatio (juce::Colour a, juce::Colour b)
{
    const auto lighter = juce::jmax (getLuminance (a), getLuminance (b)), darker = juce::jmin (getLuminance (a), getLuminance (b));
    return (lighter + 0.05f) / (darker + 0.05f);
}

juce::Colour theme::getContrasting (juce::Colour background)
{
    const auto dark = rgb (0x0b0c0e), light = rgb (0xffffff);
    return getContrastRatio (dark, background) > getContrastRatio (light, background) ? dark : light;
}

//==============================================================================
void theme::setTextToken (juce::Component& component, Token token)
{
    component.getProperties().set (kTextToken, (int) token);
    component.repaint();
}

void theme::setOnToken (juce::Component& component, Token token)
{
    component.getProperties().set (kOnToken, (int) token);
}

juce::Colour theme::getTextColour (const juce::Component& component, juce::Colour otherwise)
{
    if (const auto* token = component.getProperties().getVarPointer (kTextToken))
        return get ((Token) (int) *token);

    return otherwise;
}

juce::Colour theme::getOnColour (const juce::Component& component)
{
    const auto* token = component.getProperties().getVarPointer (kOnToken);
    return get (token != nullptr ? (Token) (int) *token : Token::accent);
}

//==============================================================================
juce::String fonts::getSansName()
{
   #if JUCE_WINDOWS
    return "Segoe UI";
   #elif JUCE_MAC
    return "Helvetica Neue";
   #else
    return juce::Font::getDefaultSansSerifFontName();
   #endif
}

juce::FontOptions fonts::caption()      { return juce::FontOptions (13.0f); }
juce::FontOptions fonts::body()         { return juce::FontOptions (14.5f); }
juce::FontOptions fonts::title()        { return juce::FontOptions (17.0f).withStyle ("Semibold"); }
juce::FontOptions fonts::display()      { return digits (30.0f); }
juce::FontOptions fonts::section()      { return juce::FontOptions (12.5f).withStyle ("Semibold").withKerningFactor (0.12f); }

juce::FontOptions fonts::digits (float height)
{
   #if JUCE_WINDOWS
    return juce::FontOptions ("Consolas", height, juce::Font::plain);
   #elif JUCE_MAC
    return juce::FontOptions ("Menlo", height, juce::Font::plain);
   #else
    return juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain);
   #endif
}
