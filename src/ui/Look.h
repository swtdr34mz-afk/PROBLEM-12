/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* The desktop panel (1.6.0, as REEVES and TREEGONE): a deep black sheet, amber section frames, knobs and buttons
 * rendered with Render.h, red lights, anodised aluminium cheeks, LIGHT and GRAPHICS HQ. The parts below (the MPC
 * skin's) are the earlier graphite look:
 * PROBLEM 12's own look, as it sits on a studio desk under one lamp: a graphite aluminium sheet, bead-blasted and
 * anodised (a fine grain with a faint brushing across it), cream legends, the section names engraved in amber between
 * hairlines, black anodised end cheeks with screws, dark rubber caps on the buttons that glow amber when lit, knobs
 * with a black ribbed skirt and a turned aluminium top (each one a little different: worn, dusty, turned its own
 * way), fader caps with an amber line, amber LEDs, an amber display behind glass. Fonts embedded (Fira Sans,
 * Anonymous Pro: SIL OFL, fonts/).
 *
 * The light: one lamp above and to the right. Its reflection shows on the panel only where the sheet is smooth
 * enough to catch it (a broken streak, not a sheet), on the knobs' tops and the buttons' edges, on the glass. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace p12ui
{
namespace col
{
/* graphite and amber: a bead-blasted graphite aluminium sheet, cream legends, amber for what speaks (the section
 * names, the LEDs, the lit buttons, the display) */
const juce::Colour panel{0xff303236}, amberLed{0xffffa020}, cap{0xffc3c4c6}, dim{0xffa8a196};
/* (the colours a look changes: the desktop's STUDIO look by default; RADIO sets its own, setTheme) */
inline juce::Colour amber{0xffffa733}, amberPrint{0xffe39a3b}, legend{0xffe9e2d2}, accent{0xffd49a3c}, frameTitle{0xffe9e2d2},
    oledBg{0xff0b0603}, oled{0xffffb648}, oledDim{0xff8c5a20};
/* (the old names, for the MPC skin's code) */
inline const juce::Colour red{0xffffa733}, redPrint{0xffe39a3b}, redLed{0xffffa020};
}
/* the desktop panel's look: STUDIO (black, amber frames) or RADIO (a 90s car radio: black plastic, silver trim, red
 * lighting and a red LCD) */
enum Theme { STUDIO = 0, RADIO = 1 };
inline int theme = STUDIO;
inline void setTheme(int t)
{
    theme = t;
    const bool r = t == RADIO;
    col::amber = r ? juce::Colour(0xffff3a28) : juce::Colour(0xffffa733);
    col::amberPrint = r ? juce::Colour(0xffe0402e) : juce::Colour(0xffe39a3b);
    col::legend = r ? juce::Colour(0xffd4d7dc) : juce::Colour(0xffe9e2d2);
    col::accent = r ? juce::Colour(0xffa9adb4) : juce::Colour(0xffd49a3c);
    col::frameTitle = r ? juce::Colour(0xffff4632) : juce::Colour(0xffe9e2d2);
    col::oledBg = r ? juce::Colour(0xff160403) : juce::Colour(0xff0b0603);
    col::oled = r ? juce::Colour(0xffff3b26) : juce::Colour(0xffffb648);
    col::oledDim = r ? juce::Colour(0xff6e1a12) : juce::Colour(0xff8c5a20);
}

enum class Face { label, title, logo, mono };

struct UiResources
{
    UiResources() = default;
    ~UiResources();
};
juce::Font font(Face f, float height);
float textWidth(const juce::Font &, const juce::String &);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override;
    juce::Font getPopupMenuFont() override { return font(Face::label, 15.0f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* a knob in r: its body (drawn once and kept: its seed makes it this knob and no other), then its line.
 * scale: the printed ticks round it; soft: a display encoder (larger knurl, no ticks) */
void drawKnobBody(juce::Graphics &, juce::Rectangle<float> r, int seed, bool soft);
void drawKnobScale(juce::Graphics &, juce::Rectangle<float> r, bool bipolar);
void drawKnobPointer(juce::Graphics &, juce::Rectangle<float> r, float pos, bool endless);
/* where a knob's top shows (it stands up from the panel, seen a little from in front) */
juce::Point<float> knobTopCentre(juce::Rectangle<float> r, bool soft);
float knobTopRadius(juce::Rectangle<float> r, bool soft);
/* a fader's cap at cap (its foot on the panel), height: how far it stands up */
void drawFaderCapRendered(juce::Graphics &, juce::Rectangle<float> cap, int seed, float height);
/* a rubber-capped button: light grey, glowing red-orange when lit (dark: the black DISPLAY PROGRAM cap) */
/* the desktop look (as REEVES and TREEGONE): over a rendered dark cap, lit red, pressed, under the mouse */
void drawButtonLight(juce::Graphics &, juce::Rectangle<float> r, bool on, bool down, bool over);
/* an end cheek of dark anodised, brushed aluminium (right: the right one) */
void drawMetalCheek(juce::Graphics &, juce::Rectangle<float> r, bool right, int seed);
/* a section's rounded amber frame, its name in the top edge */
void drawSectionFrame(juce::Graphics &, juce::Rectangle<float> r, const juce::String &title);
/* a small red LED */
void drawLedRed(juce::Graphics &, juce::Point<float> c, float s, float level);
void drawButton(juce::Graphics &, juce::Rectangle<float> r, bool on, bool down, bool over, int seed, bool dark = false);
/* a small red LED */
void drawLed(juce::Graphics &, juce::Point<float> c, float size, float level);
/* a section frame: the red outline, its name on a red tab at the left (read upward), an arrow out at the right */
void drawFrame(juce::Graphics &, juce::Rectangle<float> r, const juce::String &title, bool arrowOut);
void drawLegend(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size = 12.0f,
                juce::Justification j = juce::Justification::centred, juce::Colour c = col::legend);
void drawVerticalTitle(juce::Graphics &, const juce::String &, juce::Point<float> centre, float size, juce::Colour c);
/* the panel: charcoal steel under a fine powder coat (sc: the pixels a panel unit) */
void drawPanelFace(juce::Graphics &, juce::Rectangle<float> r, float sc);
void drawPanelEdge(juce::Graphics &, juce::Rectangle<float> r);
/* the lamp: its reflection, broken by the coat's texture (only where the coat catches it) */
void drawLampReflection(juce::Graphics &, juce::Rectangle<float> r, float px);
/* a few years of use: rubbed rings round the knobs played most, faint finger grease where hands rest (on the coat,
 * never over a control), scratches, chips at the edges, dust in the corners */
void drawWear(juce::Graphics &, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played,
              const std::vector<juce::Rectangle<float>> &keepOut);
void drawWood(juce::Graphics &, juce::Rectangle<float> r, int seed, bool left);
/* an end cheek: black anodised aluminium, a chamfer catching the lamp, two countersunk screws */
void drawEndCap(juce::Graphics &, juce::Rectangle<float> r, int seed, bool left);
/* a section's name: engraved in amber between two hairlines across its top */
void drawSectionHeader(juce::Graphics &, juce::Rectangle<float> r, const juce::String &title);
void drawTag(juce::Graphics &, juce::Rectangle<float> r);
/* the display's glass and bezel */
void drawDisplayBezel(juce::Graphics &, juce::Rectangle<float> bezel, juce::Rectangle<float> glass);
void drawGlass(juce::Graphics &, juce::Rectangle<float> glass);
} // namespace p12ui
