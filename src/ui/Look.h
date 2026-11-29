/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* The look of a Prophet 12 desktop module, as it sits on a studio desk under one lamp: a dark charcoal steel panel
 * under a fine powder coat, red printed section frames that hand the signal on to the next (a tab with the name, an
 * arrow out), light grey rubber caps on the buttons that glow red-orange when lit, black knurled knobs with a turned
 * metal ring and a white line (each one a little different: worn, dusty, its knurl turned its own way), tiny red
 * voice LEDs, an OLED behind glass, walnut cheeks. Fonts embedded (Fira Sans, Anonymous Pro: SIL OFL, fonts/).
 *
 * The light: one lamp above and to the right. Its reflection shows on the panel only where the coat is smooth
 * enough to catch it (a broken streak, not a sheet), on the knobs' rings and the buttons' tops, on the glass. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace p12ui
{
namespace col
{
const juce::Colour panel{0xff2b2c2f}, red{0xffc4262c}, redPrint{0xffb8232a}, legend{0xffebeae6}, dim{0xffa3a3a0},
    redLed{0xffff2d1c}, oledBg{0xff020304}, oled{0xffeef4ff}, oledDim{0xff6c7686}, cap{0xffc3c4c6};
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
void drawTag(juce::Graphics &, juce::Rectangle<float> r);
/* the display's glass and bezel */
void drawDisplayBezel(juce::Graphics &, juce::Rectangle<float> bezel, juce::Rectangle<float> glass);
void drawGlass(juce::Graphics &, juce::Rectangle<float> glass);
} // namespace p12ui
