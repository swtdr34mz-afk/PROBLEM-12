/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* The panel's light and the things on it, rendered (SUPER GEMEIN's way, on the Rev2's black steel): the lamp's
 * fall-off and its broken reflection, a few years of gentle use, the knobs and buttons as solid black plastic, each
 * its own, with its traced shadow. GRAPHICS HQ / SQ and the LIGHT's scenes. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace rvart {

/* a picture kept by the window. On Windows in main memory: the window is drawn by JUCE's software renderer there (see
 * Problem12Editor::parentHierarchyChanged), and a picture on the graphics card would be read back at every draw */
inline juce::Image picture(juce::Image::PixelFormat format, int w, int h, bool clear = true)
{
#if JUCE_WINDOWS
    return juce::Image(format, w, h, clear, juce::SoftwareImageType());
#else
    return juce::Image(format, w, h, clear);
#endif
}

enum Tone { WHITE, CYAN, DARK, BLACK };

void releaseRendered();                   /* (the rendered parts: freed with the last instance, or when the light changes) */
/* kept by every instance of the plug-in: the rendered parts stay while one is open (a window opens at once the second
 * time), freed with the last one - before the host can unload the DLL */
struct Keeper {
    ~Keeper() { releaseRendered(); }
};
void lampFalloff(juce::Graphics &g, juce::Rectangle<float> r);
void lampReflection(juce::Graphics &g, juce::Rectangle<float> r, float px);
void panelEdge(juce::Graphics &g, juce::Rectangle<float> r);
/* px: a screen pixel in panel units; played: the knobs worn round most; keepOut: the controls (nothing on them) */
void wear(juce::Graphics &g, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played,
          const std::vector<juce::Rectangle<float>> &keepOut);

/* HQ: every knob and button its own, four samples a pixel, the lamp a soft box; SQ: a few of each shared, lighter */
void setHQ(bool hq);
bool isHQ();
/* the light: the lamp's place (u, v: -1..1 across the panel), its colour (warm > 0), hardness, the room's brightness,
 * the corners' shade. Scenes: STUDIO, DAYLIGHT, EVENING, STAGE, NIGHT. */
struct Light { float u = -0.48f, v = -0.48f, warm = 0.08f, hard = 0.55f, room = 1.0f, vignette = 0.0f; int scene = 0; bool custom = false; };
void setLight(const Light &l);
const Light &light();
bool sameLight(const Light &a, const Light &b);
/* a button cap a hair crooked in its hole (turned up to a degree or so, off by under a pixel; from its seed): the
 * same for its rendered body and its light drawn on top */
juce::AffineTransform buttonSkew(int seed, juce::Point<float> centre);
void lightVector(float &x, float &y, float &z);
Light scene(int i);
const char *sceneName(int i);
constexpr int NSCENES = 5;

/* a knob (ribbed skirt, rounded edge, dished top; seen a little from in front, lit by the lamp), its shadow traced on
 * the panel: r its square (the knob 84 % of it); the pointer: the printed line (pos 0..1 over +-sweep pi) */
void knobBody(juce::Graphics &g, juce::Rectangle<float> r, int seed, Tone tone, bool ownShadow = true);

/* What stands on the panel, for the ONE pass that lays every part's shadow on the sheet: a round or a box, its foot
 * and its height in panel units. The lamp's shadow (sharp at the foot, softer the higher the edge that throws it) and
 * the room's own darkening close round the foot; nothing is cut off at a part's own picture. */
struct Caster { juce::Point<float> c; float hw, hh, rad, height; bool round; };
Caster knobCaster(juce::Rectangle<float> r, int seed, Tone tone);
void castShadows(juce::Graphics &g, juce::Rectangle<float> area, const std::vector<Caster> &parts, float res = 1.5f);
/* the lamp over the finished picture, the parts with the sheet: brighter towards it, falling off across the panel */
void lampOverAll(juce::Graphics &g, juce::Rectangle<float> r);
void knobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, float sweep, Tone tone, int seed = 0);
/* a square button: its plastic cap (style 0 light, 1 dark, 2 the Rev2's frosted blue-grey), pressed or not, its use;
 * r the cap */
void buttonBody(juce::Graphics &g, juce::Rectangle<float> r, int style, bool down, int seed, bool ownShadow = true);

} // namespace rvart
