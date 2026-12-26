#include "TestEdit.h"

#include "../src/AppLogo.h"
#include "../src/PluginCatalogue.h"
#include "../src/Preferences.h"
#include "../src/ThemeManager.h"
#include "../src/TimeGrid.h"
#include "../src/TrackColours.h"

#include <algorithm>
#include <set>

namespace te = tracktion;

/** Colour schemes, the colours of tracks, and what the ruler and the plugin browser show. */
class AppearanceTests final : public juce::UnitTest
{
public:
    AppearanceTests() : UnitTest ("Appearance", "TrackNest") {}

    void runTest() override
    {
        testPresets();
        testChanges();
        testStoring();
        testManager();
        testTrackColours();
        testTimeGrid();
        testCatalogue();
        testLogo();
        theme::setAppearance ({});
    }

private:
    static juce::Colour get (const ColourScheme& scheme, Token token)
    {
        return theme::resolve (scheme)[(size_t) token];
    }

    /** Whether everything that is written can be read on what it is written on. */
    void expectReadable (const ColourScheme& scheme, const juce::String& presetName)
    {
        const auto expectRatio = [&] (Token text, Token background, float ratio)
        {
            const auto actual = theme::getContrastRatio (get (scheme, text), get (scheme, background));
            expect (actual >= ratio - 0.01f, presetName + ": " + juce::String ((int) text) + " on " + juce::String ((int) background)
                                                 + " has a contrast of " + juce::String (actual, 2));
        };

        for (const auto background : { Token::panel, Token::header, Token::raised, Token::lane })
        {
            expectRatio (Token::text, background, 4.5f);
            expectRatio (Token::secondaryText, background, 4.5f);
        }

        expectRatio (Token::mutedText, Token::panel, 4.0f);
        expectRatio (Token::onSelection, Token::selection, 4.5f);
        expectRatio (Token::onAccent, Token::accent, 4.5f);
    }

    void testPresets()
    {
        beginTest ("Every preset can be read");
        expect (theme::getPresets().size() >= 5);
        expectEquals (juce::String (theme::getPresets().front().name), Appearance().preset);

        for (const auto& preset : theme::getPresets())
        {
            expectReadable (preset.colours, preset.name);

            for (const auto& other : theme::getPresets())
                expect (&other == &preset || ! (other.colours == preset.colours), "they differ");
        }

        beginTest ("So can any panel colour the user might choose");
        for (const auto colour : { 0xffffffff, 0xff000000, 0xff808080, 0xffff0000, 0xffffff00, 0xff0000ff, 0xffb0b0b0 })
        {
            auto scheme = theme::getPresets().front().colours;
            scheme.panel = scheme.selection = scheme.accent = juce::Colour ((juce::uint32) colour);
            scheme.background = scheme.panel.darker (0.2f);
            expectRatioOnPanel (scheme);
        }
    }

    void expectRatioOnPanel (const ColourScheme& scheme)
    {
        const auto ratio = theme::getContrastRatio (get (scheme, Token::text), get (scheme, Token::panel));
        expect (ratio >= 4.5f, scheme.panel.toString() + " has a contrast of " + juce::String (ratio, 2));
        expect (theme::getContrastRatio (get (scheme, Token::onSelection), scheme.selection) >= 4.5f);
        expect (theme::getContrastRatio (get (scheme, Token::onAccent), scheme.accent) >= 4.5f);
    }

    void testChanges()
    {
        beginTest ("Every colour in the editor can be changed, one at a time");
        const auto red = juce::Colour (0xffff0102);

        for (const auto& item : theme::getEditableColours())
        {
            Appearance appearance;
            const auto original = theme::getScheme (appearance);
            appearance.setChanges ({ { item.id, red } });
            const auto changed = theme::getScheme (appearance);

            for (const auto& other : theme::getEditableColours())
                expect (theme::getColour (changed, other.id) == (other.id == item.id ? red : theme::getColour (original, other.id)), other.id);
        }

        beginTest ("Changes belong to the preset they were made to");
        Appearance appearance;
        appearance.setChanges ({ { "accent", red } });
        appearance.preset = "Charcoal";
        expect (appearance.getChanges().empty());
        expect (theme::getScheme (appearance).accent != red);
        appearance.preset = Appearance().preset;
        expect (theme::getScheme (appearance).accent == red);
        appearance.setChanges ({});
        expect (appearance == Appearance(), "nothing is left behind");

        beginTest ("A preset that does not exist gives the first one");
        appearance.preset = "From a later version";
        expect (theme::getScheme (appearance) == theme::getPresets().front().colours);
        appearance.setChanges ({ { "nothing", red }, { "track0", red }, { "track9", red } });
        expect (theme::getScheme (appearance) == theme::getPresets().front().colours, "nor do unknown colours do anything");
    }

    void testStoring()
    {
        beginTest ("The appearance is kept");
        TestEdit t;
        Appearance chosen;
        chosen.preset = "Mauve";
        chosen.setChanges ({ { "accent", juce::Colour (0xff123456) }, { "track8", juce::Colour (0xffabcdef) } });
        chosen.changes["High Contrast"] = { { "playhead", juce::Colour (0xff00ff00) } };
        chosen.showWaveforms = chosen.colourNewTracks = chosen.rulerShowsBars = false;
        chosen.isSimplified = chosen.browserOnLeft = true;

        {
            Preferences preferences (t.folder);
            expect (preferences.getAppearance() == Appearance(), "the usual one to begin with");
            preferences.setAppearance (chosen);
            preferences.setFavouritePlugin ("VST3-One", true);
            preferences.setFavouritePlugin ("VST3-Two", true);
            preferences.setFavouritePlugin ("VST3-One", false);
        }

        Preferences preferences (t.folder);
        expect (preferences.getAppearance() == chosen);
        expect (preferences.getFavouritePlugins() == juce::StringArray { "VST3-Two" });

        beginTest ("Nonsense in the file is ignored");
        const auto file = t.folder.getChildFile ("Preferences.xml");
        file.replaceWithText (file.loadFileAsString().replace ("Mauve/accent=ff123456", "Mauve/accent=red&#10;accent&#10;/=&#10;Mauve/panel=12"));
        Preferences damaged (t.folder);
        expect (damaged.getAppearance().getChanges() == Appearance::Changes { { "track8", juce::Colour (0xffabcdef) } });
    }

    void testManager()
    {
        beginTest ("A preview is not kept, and a choice is");
        TestEdit t;
        Preferences preferences (t.folder);
        DarkLookAndFeel lookAndFeel;
        ThemeManager themes (preferences, lookAndFeel);

        auto appearance = themes.get();
        appearance.setChanges ({ { "accent", juce::Colours::orange } });
        themes.preview (appearance);
        expect (palette::accent() == juce::Colours::orange, "in use at once");
        expect (lookAndFeel.findColour (juce::Slider::trackColourId) == juce::Colours::orange, "by the standard widgets too");
        expect (preferences.getAppearance() == Appearance());
        themes.endPreview();
        expect (palette::accent() == theme::getPresets().front().colours.accent);

        themes.set (appearance);
        expect (preferences.getAppearance() == appearance);
        themes.endPreview();
        expect (palette::accent() == juce::Colours::orange);

        juce::Label label;
        theme::setTextToken (label, Token::accent);
        expect (theme::getTextColour (label, juce::Colours::black) == juce::Colours::orange);
        themes.set ({});
        expect (theme::getTextColour (label, juce::Colours::black) != juce::Colours::orange, "labels follow without being told");
    }

    void testTrackColours()
    {
        theme::setAppearance ({});

        beginTest ("New tracks get different colours, which stay with them");
        TestEdit t;
        expectEquals (trackColours::getPlace (t.track (0)), 0);
        expectEquals (trackColours::getPlace (t.track (1)), 1);
        expect (! t.commands.canUndo(), "the first ones are not an edit");

        t.commands.addTrack();
        expectEquals (trackColours::getPlace (t.track (2)), 2);
        t.commands.removeTrack (t.track (1));
        expectEquals (trackColours::getPlace (t.track (1)), 2, "not by its position");
        t.commands.addTrack();
        expectEquals (trackColours::getPlace (t.track (2)), 1, "the one that is free again");

        beginTest ("Adding a track is still one step to undo");
        t.commands.undo();
        expectEquals (t.commands.getTracks().size(), 2);
        t.commands.redo();
        expectEquals (trackColours::getPlace (t.track (2)), 1);

        beginTest ("Colours can be chosen, and undone");
        t.commands.setTrackColour (t.track (0), 5);
        expect (trackColours::get (t.track (0)) == theme::getTrackColour (5));
        t.commands.setTrackColour (t.track (0), juce::Colours::hotpink);
        expect (trackColours::get (t.track (0)) == juce::Colours::hotpink);
        expectEquals (trackColours::getPlace (t.track (0)), -1);
        t.commands.undo();
        expect (trackColours::get (t.track (0)) == theme::getTrackColour (5));
        t.commands.undo();
        expect (trackColours::get (t.track (0)) == theme::getTrackColour (0));
        t.commands.redo();
        t.commands.redo();

        beginTest ("They are saved with the project");
        const auto project = t.folder.getChildFile ("Colours.tracktionedit");
        expect (projectFile::write (*t.edit, project, {}).wasOk());
        TestEdit opened (project);
        expect (trackColours::get (opened.track (0)) == juce::Colours::hotpink);
        expectEquals (trackColours::getPlace (opened.track (1)), 2);

        beginTest ("They follow the scheme, but for the ones chosen by hand");
        Appearance appearance;
        appearance.setChanges ({ { "track3", juce::Colours::lime } });
        theme::setAppearance (appearance);
        expect (trackColours::get (t.track (1)) == juce::Colours::lime);
        expect (trackColours::get (t.track (0)) == juce::Colours::hotpink);

        beginTest ("Clips follow their track, unless that is switched off");
        auto& clip = t.addTone (1, 0.0);
        expect (trackColours::getForClip (clip) == juce::Colours::lime);
        appearance.linkClipsToTracks = false;
        theme::setAppearance (appearance);
        expect (trackColours::getForClip (clip) == palette::accent());

        beginTest ("Tracks from before there were colours have some, unless that is switched off");
        for (auto* track : t.commands.getTracks())
            track->state.removeProperty ("paletteIndex", nullptr);

        expectEquals (trackColours::getPlace (t.track (2)), 2);
        appearance.colourNewTracks = false;
        theme::setAppearance (appearance);
        expectEquals (trackColours::getPlace (t.track (2)), -1);
        t.commands.addTrack();
        expect (trackColours::get (t.track (3)) == palette::mutedText());
        theme::setAppearance ({});
    }

    static const timeGrid::Line* findLabel (const std::vector<timeGrid::Line>& lines, const juce::String& label)
    {
        for (const auto& line : lines)
            if (line.label == label)
                return &line;

        return nullptr;
    }

    void testTimeGrid()
    {
        TestEdit t;
        auto& tempo = t.edit->tempoSequence;
        TimelineScale scale;

        beginTest ("Bars are where the tempo puts them");
        auto lines = timeGrid::getLines (scale, tempo, timeGrid::Unit::bars, { 0, 1000 });     // 2 s a bar, at 100 pixels per second.
        const auto expectAt = [&] (const juce::String& label, int x)
        {
            const auto* line = findLabel (lines, label);
            expect (line != nullptr && line->x == x, label + " at " + (line != nullptr ? juce::String (line->x) : juce::String ("nowhere")));
        };

        expectAt ("1", 0);
        expectAt ("2", 200);
        expectAt ("6", 1000);

        scale.firstVisibleSecond = 101.0;
        lines = timeGrid::getLines (scale, tempo, timeGrid::Unit::bars, { 0, 1000 });
        expectAt ("52", 100);

        beginTest ("Beats get labels when there is room, and bars lose some when there is not");
        scale.firstVisibleSecond = 0.0;
        scale.pixelsPerSecond = 400.0;
        lines = timeGrid::getLines (scale, tempo, timeGrid::Unit::bars, { 0, 1000 });
        expectAt ("1.1", 0);
        expectAt ("1.3", 400);
        expectAt ("2.1", 800);

        scale.pixelsPerSecond = 4.0;
        lines = timeGrid::getLines (scale, tempo, timeGrid::Unit::bars, { 0, 1000 });
        expect (findLabel (lines, "2") == nullptr);
        expectAt ("9", 64);

        beginTest ("There are never too many lines, however far in or out");
        for (const auto unit : { timeGrid::Unit::bars, timeGrid::Unit::seconds })
        {
            for (auto pixels = TimelineScale::kMinPixelsPerSecond; pixels <= TimelineScale::kMaxPixelsPerSecond; pixels *= 1.7)
            {
                for (const auto start : { 0.0, 0.37, 1234.5 })
                {
                    scale.pixelsPerSecond = pixels;
                    scale.firstVisibleSecond = start;
                    lines = timeGrid::getLines (scale, tempo, unit, { 0, 1000 });
                    expect (lines.size() < 120, juce::String (lines.size()) + " lines at " + juce::String (pixels) + " pixels per second");
                    expect (! lines.empty());

                    expect (std::adjacent_find (lines.begin(), lines.end(), [] (const auto& a, const auto& b) { return b.x <= a.x; }) == lines.end(),
                            "in order");
                }
            }
        }

        beginTest ("Parts of the view that are drawn separately fit together");
        for (const auto unit : { timeGrid::Unit::bars, timeGrid::Unit::seconds })
        {
            for (const auto pixels : { 3.0, 47.0, 100.0, 611.0, 3900.0 })
            {
                scale.pixelsPerSecond = pixels;
                scale.firstVisibleSecond = 12.3;
                std::set<int> whole, parts;

                for (const auto& line : timeGrid::getLines (scale, tempo, unit, { 0, 1000 }))
                    if (juce::Range<int> (0, 1000).contains (line.x))
                        whole.insert (line.isMajor ? line.x : -line.x);

                for (int x = 0; x < 1000; x += 13)
                    for (const auto& line : timeGrid::getLines (scale, tempo, unit, { x, juce::jmin (1000, x + 13) }))
                        if (juce::Range<int> (x, juce::jmin (1000, x + 13)).contains (line.x))
                            parts.insert (line.isMajor ? line.x : -line.x);

                expect (whole == parts && ! whole.empty(), juce::String (pixels) + " pixels per second");
            }
        }

        beginTest ("Seconds");
        scale = {};
        lines = timeGrid::getLines (scale, tempo, timeGrid::Unit::seconds, { 0, 1000 });
        expectAt ("0:00", 0);
        expectAt ("0:07", 700);
    }

    void testCatalogue()
    {
        using namespace pluginCatalogue;
        beginTest ("Plugins can be found by kind, star, name and maker");

        const auto make = [] (const char* pluginName, const char* maker, bool isInstrument, bool isBuiltIn)
        {
            Entry entry;
            entry.description.name = pluginName;
            entry.description.manufacturerName = maker;
            entry.description.isInstrument = isInstrument;
            entry.isBuiltIn = isBuiltIn;
            return entry;
        };

        const std::vector<Entry> all { make ("4OSC synth", "Built in", true, true), make ("AmpliTube 5", "IK Multimedia", false, false),
                                       make ("Guitar Rig 7", "Native Instruments", false, false), make ("Piano", "Native Instruments", true, false) };

        const auto expectFound = [&] (Category kind, const juce::String& search, const juce::StringArray& names)
        {
            juce::StringArray found;

            for (const auto& entry : filter (all, kind, search, { all[2].getIdentifier() }))
                found.add (entry.description.name);

            expect (found == names, "found " + found.joinIntoString (", "));
        };

        expectFound (Category::all, "", { "4OSC synth", "AmpliTube 5", "Guitar Rig 7", "Piano" });
        expectFound (Category::instruments, "", { "4OSC synth", "Piano" });
        expectFound (Category::effects, "", { "AmpliTube 5", "Guitar Rig 7" });
        expectFound (Category::builtIn, "", { "4OSC synth" });
        expectFound (Category::favourites, "", { "Guitar Rig 7" });
        expectFound (Category::all, "  NATIVE  rig ", { "Guitar Rig 7" });
        expectFound (Category::instruments, "rig", {});
    }

    void testLogo()
    {
        beginTest ("The logo is built in, and can be drawn at the sizes a window needs");
        expect (appLogo::create() != nullptr);

        for (const auto& [scale, size] : { std::pair (1.0, 32), std::pair (1.5, 64), std::pair (2.0, 64), std::pair (3.0, 128) })
        {
            const auto image = appLogo::renderForWindow (scale);
            expectEquals (image.getWidth(), size);
            expectEquals (image.getHeight(), size);

            // The bar of the T, which is well inside a shape of one colour.
            const auto colour = image.getPixelAt (size * 3 / 10, size * 5 / 16);
            expect (colour.getAlpha() == 255 && colour.getBlue() > 200 && colour.getGreen() < 160, colour.toString());
            expect (image.getPixelAt (0, 0).isTransparent() && image.getPixelAt (size - 1, size - 1).isTransparent(), "nothing outside the rounded shape");
        }
    }
};

static AppearanceTests appearanceTests;
