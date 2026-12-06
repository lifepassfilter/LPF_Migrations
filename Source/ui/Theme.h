// Migrations (Life Pass Filter) — themes, palettes, fonts and the shared display settings.
// Display settings are per user (not per session) and shared by every open Migrations window.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "BinaryData.h"

namespace migrui
{

struct Theme
{
    juce::Colour bg, panel, panel2, line, text, dim, focus;
    juce::Colour space;    // positions, speakers, your settings
    juce::Colour motion;   // movement: the lead, paths, Doppler
    juce::Colour warn;     // limiter, warnings
    juce::Colour good;     // safe state
    bool light = false;
};

inline juce::StringArray themeNames()   { return { "Observatory (dark)", "Daylight", "High contrast", "Night" }; }
inline juce::StringArray paletteNames() { return { "Cyan / orange (colour-blind safe)", "Blue / yellow", "Monochrome" }; }
inline juce::StringArray fontNames()    { return { "Atkinson Hyperlegible", "OpenDyslexic", "System font" }; }
inline juce::StringArray scaleNames()   { return { "100 %", "115 %", "130 %", "150 %" }; }
inline int scaleFromIndex (int i)       { static const int s[] = { 100, 115, 130, 150 }; return s[juce::jlimit (0, 3, i)]; }

//==============================================================================
class Settings
{
public:
    Settings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "Migrations";
        o.folderName          = "LPF";
        o.filenameSuffix      = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (o);

        theme         = props->getIntValue ("theme", 0);
        palette       = props->getIntValue ("palette", 0);
        font          = props->getIntValue ("font", 0);
        scaleIndex    = props->getIntValue ("scale", 0);
        styled        = props->getBoolValue ("styledHeadings", true);
        reducedMotion = props->getBoolValue ("reducedMotion", false);
        hints         = props->getBoolValue ("hints", true);
        showHelpOnStart = props->getBoolValue ("showHelpOnStart", true);

        auto tf = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
        atkinson     = tf (BinaryData::AtkinsonHyperlegibleRegular_ttf, BinaryData::AtkinsonHyperlegibleRegular_ttfSize);
        atkinsonBold = tf (BinaryData::AtkinsonHyperlegibleBold_ttf,    BinaryData::AtkinsonHyperlegibleBold_ttfSize);
        dyslexic     = tf (BinaryData::OpenDyslexicRegular_otf,         BinaryData::OpenDyslexicRegular_otfSize);
        dyslexicBold = tf (BinaryData::OpenDyslexicBold_otf,            BinaryData::OpenDyslexicBold_otfSize);
        displayFace  = tf (BinaryData::SpaceGroteskBold_ttf,            BinaryData::SpaceGroteskBold_ttfSize);
    }

    ~Settings() { save(); }

    int  theme = 0, palette = 0, font = 0, scaleIndex = 0;
    bool styled = true, reducedMotion = false, hints = true, showHelpOnStart = true;

    struct Listener { virtual ~Listener() = default; virtual void displaySettingsChanged() = 0; };
    void addListener (Listener* l)    { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    void changed()
    {
        save();
        listeners.call ([] (Listener& l) { l.displaySettingsChanged(); });
    }

    float scale() const { return (float) scaleFromIndex (scaleIndex) / 100.0f; }

    juce::Font body (float h, bool bold = false) const
    {
        switch (font)
        {
            case 1:  return juce::Font (juce::FontOptions (bold ? dyslexicBold : dyslexic).withHeight (h * 1.25f)).withExtraKerningFactor (-0.05f);
            case 2:  return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
            default: return juce::Font (juce::FontOptions (bold ? atkinsonBold : atkinson).withHeight (h));
        }
    }

    juce::Font display (float h) const
    {
        if (styled) return juce::Font (juce::FontOptions (displayFace).withHeight (h)).withExtraKerningFactor (0.12f);
        return body (h * 0.95f, true);
    }

    juce::Font mono (float h) const { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain)); }

    Theme makeTheme() const
    {
        Theme t;
        using C = juce::Colour;
        switch (theme)
        {
            case 1:  t = { C (0xffe8ecf0), C (0xfff7f8fa), C (0xffffffff), C (0xffaab4bf), C (0xff0b0f14), C (0xff3f4a57), C (0xff000000) }; t.light = true; break;
            case 2:  t = { C (0xff000000), C (0xff000000), C (0xff000000), C (0xffffffff), C (0xffffffff), C (0xffffffff), C (0xffffff00) }; break;
            case 3:  t = { C (0xff070505), C (0xff0f0b0a), C (0xff151010), C (0xff2e2421), C (0xffd8c9ba), C (0xff9c8a7b), C (0xffffd9b0) }; break;
            default: t = { C (0xff0b0e13), C (0xff12171e), C (0xff18202a), C (0xff26303b), C (0xffe8eef4), C (0xff9aa8b6), C (0xffffffff) }; break;
        }
        struct P { juce::uint32 s, m; };
        static const P dark[3]  = { { 0xff5cc8ff, 0xffffa24c }, { 0xff6c95ff, 0xffffcf3a }, { 0xffffffff, 0xffb8c2ce } };
        static const P lightP[3] = { { 0xff006c91, 0xffa84800 }, { 0xff1f4fd1, 0xff7a5a00 }, { 0xff000000, 0xff4a5563 } };
        static const P hc[3]     = { { 0xff00ffff, 0xffffb000 }, { 0xff8fb0ff, 0xffffff00 }, { 0xffffffff, 0xffffffff } };
        static const P night[3]  = { { 0xffc9a77e, 0xffff8a3d }, { 0xffb59f86, 0xffffc070 }, { 0xffd8c9ba, 0xffd8c9ba } };
        const int pi = juce::jlimit (0, 2, palette);
        const P p = theme == 1 ? lightP[pi] : theme == 2 ? hc[pi] : theme == 3 ? night[pi] : dark[pi];
        t.space = C (p.s); t.motion = C (p.m);
        t.warn = theme == 1 ? C (0xff9a3c00) : C (0xffffb45c);
        t.good = theme == 1 ? C (0xff1d6b3e) : (theme == 2 ? C (0xff00ff66) : C (0xff7fe0a8));
        return t;
    }

private:
    void save()
    {
        props->setValue ("theme", theme);   props->setValue ("palette", palette);
        props->setValue ("font", font);     props->setValue ("scale", scaleIndex);
        props->setValue ("styledHeadings", styled);
        props->setValue ("reducedMotion", reducedMotion);
        props->setValue ("hints", hints);
        props->setValue ("showHelpOnStart", showHelpOnStart);
        props->saveIfNeeded();
    }

    std::unique_ptr<juce::PropertiesFile> props;
    juce::ListenerList<Listener> listeners;
    juce::Typeface::Ptr atkinson, atkinsonBold, dyslexic, dyslexicBold, displayFace;
};

} // namespace migrui
