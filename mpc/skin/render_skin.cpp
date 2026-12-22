/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* The MPC skin's pictures, drawn with the VST3's own art (src/ui/Look.cpp, Render.cpp: the black grained sheet, the
 * names in cyan outlines, the knobs and rubber buttons, one lamp up on the left and its shadows, the maker's tag), on the MPC's six pages (its function keys; a second
 * press: the same page for layer B). A section with four of a kind (the
 * oscillators, the envelopes, the LFOs, the delays) has select buttons: the knobs show the one selected.
 *
 *   OSC      the four OSCILLATORS (select 1-4), SUB, SLOP, FM MODE
 *   FILTER   CHARACTER, FEEDBACK, HIGH-PASS, LOW-PASS
 *   ENV      the four envelopes (select LPF, VCA, 3, 4)
 *   LFO/DLY  the four LFOs (select), the four DELAYS (select)
 *   MOD      the sixteen mod slots on a display; the knobs edit the slot tapped
 *   PLAY     ARPEGGIATOR, UNISON / GLIDE, PROGRAM (layers, voices, quality, hold), DISTORTION, the wheel
 *
 * Each page is drawn at the MPC's 1280 x 628 and cut up: its background, and every control at every value it can
 * take (a knob's film strip, a button's look for each value, the select buttons lit and unlit, the display's cells).
 * manifest.json says what each is, for make_skin.py.
 *
 *   p12_skin_render <out folder> */
#include "Params.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include <juce_gui_basics/juce_gui_basics.h>

using namespace juce;
using namespace p12ui;
using namespace pt;

namespace {
constexpr int TW = 1280, TH = 628;
constexpr float BW = 92.0f, BH = 50.0f;      /* (the buttons: for a finger on the MPC's screen) */

/* a control: which parameter (the VST's id without its layer, or a program one), where; shown only while its
 * section's select is on its 'slot' (-1: always) */
struct Ctl {
    enum Kind { knob, button } kind;
    String id;
    float x, y;
    String legend;
    float ks = 70.0f;
    bool cycle = false;
    String sel;                          /* the select's handle ("Local/4/osc"), or none */
    int slot = -1;
    float vw = 130.0f;
};
struct Sec {
    Rectangle<float> r;
    String title;
};
/* a section's select buttons: a Local handle, a button for each of its values */
struct Select {
    String handle;
    std::vector<Rectangle<float>> r;
    StringArray names;
    Rectangle<int> show;                 /* where "OSC n" stands (empty: nowhere) */
    String showPrefix;
};
struct Page {
    String name;
    std::vector<Sec> secs;
    std::vector<Ctl> ctls;
    std::vector<Select> sels;
    /* MOD: the display, a table of the sixteen slots (each cell its parameter's value), a row tapped selects it */
    Rectangle<int> oled;
    struct Cell {
        String id;
        Rectangle<int> r;
    };
    std::vector<Cell> cells;
};

int layerIndex(const String &id)
{
    for (int i = 0; i < NLAYER; i++)
        if (id == LAYER[i].id)
            return i;
    return -1;
}
struct Range {
    int lo, hi;
    StringArray names;
};
Range rangeOf(const String &id)
{
    int p = layerIndex(id);
    if (p >= 0) {
        const ParamDef &d = LAYER[p];
        Range r{d.lo, d.hi, {}};
        if (d.kind == K_CHOICE || d.kind == K_ONOFF)
            for (int k = d.lo; k <= d.hi; k++)
                r.names.add(d.choice[k]);
        return r;
    }
    if (id == "layer_mode")
        return {0, 2, {"Single", "Stack A+B", "Split A|B"}};
    if (id == "split_point")
        return {0, 127, {}};
    if (id == "voices")
        return {0, 1, {"6 Voices", "12 Voices"}};
    if (id == "quality")
        return {0, 1, {"ECO", "HIGH"}};
    if (id == "hold")
        return {0, 1, {"Off", "On"}};
    std::fprintf(stderr, "unknown %s\n", id.toRawUTF8());
    std::exit(1);
}
bool bipolarOf(const String &id)
{
    int p = layerIndex(id);
    return p >= 0 && LAYER[p].lo < 0;
}

/* ------------------------------------------------------------------------------- the pages --- */
struct It {
    char kind;                           /* 'k' knob, 'b' button, ' ' a gap */
    String id, legend;
};
/* a row of items spread evenly between x0 and x1 */
void row(Page &pg, float x0, float x1, float cy, std::vector<It> items, float ks, const String &sel = {}, int slot = -1)
{
    float w = (x1 - x0) / (float)items.size();
    for (size_t i = 0; i < items.size(); i++) {
        const It &it = items[i];
        float cx = x0 + w * ((float)i + 0.5f);
        if (it.kind == 'k')
            pg.ctls.push_back({Ctl::knob, it.id, cx, cy, it.legend, ks, false, sel, slot, std::min(w - 6.0f, 160.0f)});
        else if (it.kind == 'b')
            pg.ctls.push_back({Ctl::button, it.id, cx, cy + ks * 0.2f, it.legend, ks, it.id.endsWith("_mode") || it.id == "fm_mode", sel, slot});
    }
}
String P(const char *fmt, int n)
{
    char t[32];
    std::snprintf(t, sizeof t, fmt, n);
    return t;
}

/* a select button's picture: its cap and room for its light round it */
Rectangle<float> selAt(float cx, float cy, float mx = 24.0f, float my = 24.0f) { return Rectangle<float>(BW + 2.0f * mx, BH + 2.0f * my).withCentre({cx, cy}); }

std::vector<Page> pages()
{
    /* (a section: its name's bar across its top, r.y the bar's middle; the controls fill the page) */
    std::vector<Page> ps;
    const float L = 14, R = 1266, T0 = 26;
    {
        Page pg;
        pg.name = "OSC";
        pg.secs.push_back({{L, T0, 236, 200}, "OSCILLATORS"});
        Select s{"Local/4/osc", {}, {"1", "2", "3", "4"}, Rectangle<int>(640, 15, 250, 22), "OSCILLATOR "};
        for (int o = 0; o < 4; o++)
            s.r.push_back(selAt(o % 2 ? 192.0f : 72.0f, o < 2 ? 84.0f : 176.0f, 13.0f, 18.0f));
        pg.sels.push_back(s);
        pg.secs.push_back({{L, 256, 236, 320}, "ALL FOUR"});
        row(pg, L, L + 236, 332, {{'k', "sub", "SUB OCT"}, {'k', "slop", "SLOP"}}, 88);
        pg.ctls.push_back({Ctl::button, "fm_mode", 132, 498, "FM: EXP / LIN", 70, true});
        pg.secs.push_back({{264, T0, R - 264, 550}, ""});
        for (int o = 0; o < 4; o++) {
            String n(o + 1);
            row(pg, 268, R - 4, 160, {{'k', "o" + n + "_shape", "SHAPE"}, {'k', "o" + n + "_shmod", "SHAPE MOD"}, {'k', "o" + n + "_wavel", "WAVE LEFT"},
                                       {'k', "o" + n + "_waver", "WAVE RIGHT"}, {'k', "o" + n + "_pitch", "PITCH"}, {'k', "o" + n + "_fine", "FINE"}},
                118, "Local/4/osc", o);
            row(pg, 268, R - 4, 424, {{'k', "o" + n + "_level", "LEVEL"}, {'k', "o" + n + "_fm", "FM"}, {'k', "o" + n + "_am", "AM"},
                                       {'k', "o" + n + "_glide", "GLIDE"}, {'b', "o" + n + "_sync", "SYNC"}, {'b', "o" + n + "_key", "KEY FOLLOW"},
                                       {'b', "o" + n + "_reset", "WAVE RESET"}},
                112, "Local/4/osc", o);
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "FILTER";
        pg.secs.push_back({{L, T0, 612, 220}, "CHARACTER"});
        row(pg, L, L + 612, 118, {{'k', "girth", "GIRTH"}, {'k', "air", "AIR"}, {'k', "hack", "HACK"}, {'k', "decimate", "DECIMATION"},
                                       {'k', "drive", "DRIVE"}}, 96);
        pg.secs.push_back({{L + 626, T0, 246, 220}, "FEEDBACK"});
        row(pg, L + 626, L + 872, 118, {{'k', "fb_amt", "AMOUNT"}, {'k', "fb_tune", "TUNING"}}, 96);
        pg.secs.push_back({{L + 886, T0, R - L - 886, 220}, "HIGH-PASS"});
        row(pg, L + 886, R, 118, {{'k', "hpf_cut", "FREQUENCY"}, {'k', "hpf_res", "RESONANCE"}, {'k', "hpf_key", "KEY AMOUNT"}}, 96);
        pg.secs.push_back({{L, 262, R - L, 314}, "LOW-PASS FILTER"});
        row(pg, L, R, 400, {{'k', "cutoff", "FREQUENCY"}, {'k', "reso", "RESONANCE"}, {'k', "fenv_amt", "ENV AMOUNT"}, {'k', "fvel", "VELOCITY"},
                                 {'k', "keyamt", "KEY AMOUNT"}, {'b', "pole4", "4-POLE"}}, 136);
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "ENV";
        pg.secs.push_back({{L, T0, 236, 550}, "ENVELOPES"});
        Select s{"Local/4/env", {}, {"LPF", "VCA", "ENV 3", "ENV 4"}, Rectangle<int>(640, 15, 250, 22), ""};
        for (int e = 0; e < 4; e++)
            s.r.push_back(selAt(170.0f, 116.0f + 124.0f * (float)e));
        pg.sels.push_back(s);
        pg.secs.push_back({{264, T0, R - 264, 550}, ""});
        struct E { const char *d, *a, *dc, *s, *r, *rep; };
        const E env[4] = {{"fdel", "fatt", "fdec", "fsus", "frel", "frep"}, {"adel", "aatt", "adec", "asus", "arel", "arep"},
                          {"e3_del", "e3_att", "e3_dec", "e3_sus", "e3_rel", "e3_rep"}, {"e4_del", "e4_att", "e4_dec", "e4_sus", "e4_rel", "e4_rep"}};
        for (int e = 0; e < 4; e++) {
            row(pg, 268, R - 4, 160, {{'k', env[e].d, "DELAY"}, {'k', env[e].a, "ATTACK"}, {'k', env[e].dc, "DECAY"}, {'k', env[e].s, "SUSTAIN"},
                                       {'k', env[e].r, "RELEASE"}, {'b', env[e].rep, "REPEAT"}},
                118, "Local/4/env", e);
            if (e == 0)
                row(pg, 268, R - 4, 424, {{'k', "fenv_amt", "ENV AMOUNT"}, {'k', "fvel", "VELOCITY"}, {' ', "", ""}, {' ', "", ""}, {' ', "", ""}, {' ', "", ""}}, 118, "Local/4/env", e);
            else if (e == 1)
                row(pg, 268, R - 4, 424, {{'k', "aenv_amt", "ENV AMOUNT"}, {'k', "avel", "VELOCITY"}, {'k', "pan_spread", "PAN SPREAD"},
                                           {'k', "pgm_vol", "PROGRAM VOL"}, {' ', "", ""}, {' ', "", ""}}, 118, "Local/4/env", e);
            else {
                String n(e + 1);
                row(pg, 268, R - 4, 424, {{'k', "e" + n + "_dest", "DESTINATION"}, {'k', "e" + n + "_amt", "AMOUNT"}, {'k', "e" + n + "_vel", "VELOCITY"}, {' ', "", ""}, {' ', "", ""}, {' ', "", ""}},
                    118, "Local/4/env", e);
            }
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "LFO/DLY";
        const float M = 647.0f;                       /* (where DELAY begins) */
        pg.secs.push_back({{L, T0, 619, 550}, "LFO"});
        pg.secs.push_back({{M, T0, R - M, 550}, "DELAY"});
        Select s{"Local/4/lfo", {}, {"1", "2", "3", "4"}, {}, ""};
        Select d{"Local/4/dly", {}, {"1", "2", "3", "4"}, {}, ""};
        const float w = 619.0f / 4.0f;
        for (int k = 0; k < 4; k++) {
            s.r.push_back(selAt(L + w * ((float)k + 0.5f), 82.0f, 24.0f, 22.0f));
            d.r.push_back(selAt(M + w * ((float)k + 0.5f), 82.0f, 24.0f, 22.0f));
        }
        pg.sels.push_back(s);
        pg.sels.push_back(d);
        for (int k = 0; k < 4; k++) {
            String n(k + 1);
            row(pg, L, M - 14, 226, {{'k', "lfo" + n + "_freq", "FREQUENCY"}, {'k', "lfo" + n + "_shape", "SHAPE"}, {'k', "lfo" + n + "_amt", "AMOUNT"},
                                           {'k', "lfo" + n + "_dest", "DESTINATION"}}, 112, "Local/4/lfo", k);
            row(pg, L, M - 14, 452, {{'b', "lfo" + n + "_sync", "SYNC"}, {'k', "lfo" + n + "_phase", "PHASE"}, {'k', "lfo" + n + "_slew", "SLEW"},
                                           {'b', "lfo" + n + "_reset", "WAVE RESET"}}, 112, "Local/4/lfo", k);
            row(pg, M, R, 226, {{'k', "d" + n + "_time", "TIME"}, {'k', "d" + n + "_amt", "AMOUNT"}, {'k', "d" + n + "_fb", "FEEDBACK"},
                                      {'k', "d" + n + "_pan", "PAN"}}, 112, "Local/4/dly", k);
            row(pg, M, R, 452, {{'b', "d" + n + "_sync", "SYNC"}, {'k', "d" + n + "_filt", "LP/HP FREQ"}, {'b', "d" + n + "_mode", "LP / HP"}, {' ', "", ""}},
                112, "Local/4/dly", k);
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "MOD";
        pg.oled = Rectangle<int>(28, 26, 832, 540);
        Select s{"Local/16/modslot", {}, {}, Rectangle<int>(984, 48, 180, 40), "MOD "};
        for (int k = 0; k < 16; k++) {
            int y = 26 + 50 + k * 30;
            s.r.push_back(Rectangle<int>(34, y, 70, 30).toFloat());
            s.names.add(String(k + 1));
            String n(k + 1);
            pg.cells.push_back({"mod" + n + "_src", Rectangle<int>(28 + 110, y + 2, 270, 26)});
            pg.cells.push_back({"mod" + n + "_amt", Rectangle<int>(28 + 390, y + 2, 90, 26)});
            pg.cells.push_back({"mod" + n + "_dst", Rectangle<int>(28 + 500, y + 2, 326, 26)});
        }
        pg.sels.push_back(s);
        pg.secs.push_back({{884, T0, R - 884, 550}, "MODULATION"});
        for (int k = 0; k < 16; k++) {
            String n(k + 1);
            pg.ctls.push_back({Ctl::knob, "mod" + n + "_src", 1075, 182, "SOURCE", 130, false, "Local/16/modslot", k, 200});
            pg.ctls.push_back({Ctl::knob, "mod" + n + "_amt", 984, 440, "AMOUNT", 124, false, "Local/16/modslot", k, 130});
            pg.ctls.push_back({Ctl::knob, "mod" + n + "_dst", 1166, 440, "DESTINATION", 124, false, "Local/16/modslot", k, 180});
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "PLAY";
        pg.secs.push_back({{L, T0, R - L, 180}, "ARPEGGIATOR"});
        row(pg, L, R, 101, {{'b', "arp_on", "ON / OFF"}, {'k', "arp_mode", "MODE"}, {'k', "arp_range", "OCTAVES"}, {'k', "arp_repeat", "REPEATS"},
                                       {'k', "divide", "DIVIDE"}, {'k', "bpm", "BPM"}, {'b', "arp_latch", "AUTO LATCH"}}, 84);
        pg.secs.push_back({{L, T0 + 188, R - L, 180}, "UNISON / GLIDE"});
        row(pg, L, R, 289, {{'b', "unison", "UNISON"}, {'k', "uni_mode", "UNI MODE"}, {'k', "uni_detune", "DETUNE"}, {'k', "key_assign", "KEY ASSIGN"},
                            {'b', "glide", "GLIDE"}, {'k', "glide_mode", "GLIDE MODE"}, {'k', "pb_up", "BEND UP"}, {'k', "pb_down", "BEND DOWN"}}, 84);
        pg.secs.push_back({{L, T0 + 376, R - L, 180}, "PROGRAM"});
        row(pg, L, R, 477, {{'k', "layer_mode", "SPLIT / STACK"}, {'k', "split_point", "SPLIT POINT"}, {'k', "layer_vol", "LAYER VOL"},
                                 {'k', "dist", "DISTORTION"}, {'k', "voices", "VOICES"}, {'k', "quality", "QUALITY"}, {'b', "hold", "HOLD"}}, 84);
        ps.push_back(pg);
    }
    return ps;
}
/* a control whose place looks the same whichever of its section's four is shown (another at the same place with the same
 * legend for each): its scale, legend and shadow are the page's own; one that is not has them on its slot's plate */
int countOf(const Page &pg, const Ctl &c)
{
    for (auto &s : pg.sels)
        if (s.handle == c.sel)
            return (int)s.r.size();
    return 1;
}
bool shared(const Page &pg, const Ctl &c)
{
    if (c.slot < 0)
        return true;
    int same = 0;
    for (auto &o : pg.ctls)
        same += o.sel == c.sel && o.kind == c.kind && std::abs(o.x - c.x) < 0.5f && std::abs(o.y - c.y) < 0.5f && o.legend == c.legend;
    return same >= countOf(pg, c);
}

/* ----------------------------------------------------------------------------- drawing --- */
int seedOf(const Ctl &c) { return (int)(c.x * 3.0f + c.y * 7.0f) + 11; }
Rectangle<float> bezelOf(const Page &pg) { return pg.oled.toFloat().expanded(12.0f, 10.0f); }
void drawOled(Graphics &g, const Page &pg)
{
    auto r = pg.oled.toFloat();
    drawDisplayBezel(g, bezelOf(pg), r);
    g.setColour(col::oledBg);
    g.fillRect(r);
    g.setColour(col::oledDim.brighter(0.3f));
    g.setFont(font(Face::mono, 18.0f));
    const char *head[4] = {"MOD", "SOURCE", "AMOUNT", "DESTINATION"};
    float hx[4] = {r.getX() + 12.0f, r.getX() + 110.0f, r.getX() + 390.0f, r.getX() + 500.0f};
    for (int i = 0; i < 4; i++)
        g.drawText(head[i], Rectangle<float>(hx[i], r.getY() + 12.0f, 260.0f, 24.0f), Justification::centredLeft, false);
    g.drawHorizontalLine((int)r.getY() + 44, r.getX() + 12.0f, r.getRight() - 12.0f);
    for (int k = 1; k < 16; k++) {
        float y = r.getY() + 50.0f + 30.0f * (float)k;
        g.setColour(col::oledDim.withAlpha(0.25f));
        g.drawHorizontalLine((int)y, r.getX() + 12.0f, r.getRight() - 12.0f);
    }
}

/* a page: its sheet, print and shadows. plate: which slot's own controls it shows (-1: none, only the shared ones);
 * lamp: with the lamp's falling off over it (without: for a control's picture, which gets it over the control too) */
void drawPage(Graphics &g, const Page &pg, int layer, int plate, bool lamp)
{
    auto r = Rectangle<float>(0.0f, 0.0f, (float)TW, (float)TH);
    drawSheet(g, r);
    std::vector<const Ctl *> here;
    for (auto &c : pg.ctls)
        if (shared(pg, c) ? c.slot <= 0 : c.slot == plate)
            here.push_back(&c);
    std::vector<Point<float>> played;
    std::vector<Rectangle<float>> keep;
    for (auto *c : here) {
        if (c->kind == Ctl::knob && played.size() < 4 && c->slot <= 0)
            played.push_back({c->x, c->y});
    }
    for (auto &c : pg.ctls)
        keep.push_back(Rectangle<float>(c.ks + 20.0f, c.ks + 90.0f).withCentre({c.x, c.y + 26.0f}));
    for (auto &s : pg.sels)
        for (auto &b : s.r)
            keep.push_back(b);
    rvart::wear(g, r, 1.0f, played, keep);
    for (auto &s : pg.secs) {
        Graphics::ScopedSaveState ss(g);             /* (the VST's name bar, larger: for the MPC's screen) */
        const float k = 1.36f;
        g.addTransform(AffineTransform::scale(k, k, s.r.getX(), s.r.getY()));
        drawSectionFrame(g, s.r.withSize(s.r.getWidth() / k, s.r.getHeight() / k).expanded(1.0f, 0.0f), s.title);
    }
    for (auto *c : here) {
        if (c->kind == Ctl::knob)
            drawKnobScale(g, Rectangle<float>(c->ks + 22.0f, c->ks + 22.0f).withCentre({c->x, c->y}), bipolarOf(c->id));
        drawLegend(g, c->legend, Rectangle<float>(c->x - 80.0f, c->kind == Ctl::knob ? c->y + c->ks * 0.5f + 12.0f : c->y + BH * 0.5f + 12.0f, 160.0f, 20.0f), 17.0f);
    }
    /* the select buttons' legends */
    for (auto &s : pg.sels)
        if (s.handle != "Local/16/modslot")
            for (size_t i = 0; i < s.r.size(); i++) {
                auto b = Rectangle<float>(BW, BH).withCentre(s.r[i].getCentre());
                if (s.r[0].getX() == s.r[1].getX())   /* (a column: the names at its left) */
                    drawLegend(g, s.names[(int)i], Rectangle<float>(b.getX() - 90.0f, b.getCentreY() - 11.0f, 76.0f, 22.0f), 19.0f,
                               Justification::centredRight);
                else
                    drawLegend(g, s.names[(int)i], Rectangle<float>(b.getCentreX() - 40.0f, b.getBottom() + 5.0f, 80.0f, 20.0f), 18.0f);
            }
    /* the bottom strip: the name, the page, the layer; the maker's tag */
    drawName(g, {18.0f, 588.0f, 190.0f, 30.0f}, Justification::centredLeft);
    g.setColour(col::legend);
    g.setFont(font(Face::title, 17.0f));
    if (layer >= 0)
        g.drawText(pg.name + "   LAYER " + (layer ? "B" : "A"), Rectangle<float>(250.0f, 588.0f, 310.0f, 30.0f), Justification::centredLeft, false);
    drawTag(g, Rectangle<float>(1280.0f - 18.0f - 200.0f, 590.0f, 200.0f, 27.0f));

    /* every part's shadow, one lamp up on the left (as the VST's panel) */
    std::vector<rvart::Caster> parts;
    for (auto *c : here)
        if (c->kind == Ctl::knob)
            parts.push_back(rvart::knobCaster(Rectangle<float>(c->ks, c->ks).withCentre({c->x, c->y}), seedOf(*c), rvart::BLACK));
        else
            parts.push_back({{c->x, c->y}, BW * 0.5f, BH * 0.5f, 3.0f, 7.0f, false});
    for (auto &s : pg.sels)
        if (s.handle != "Local/16/modslot")
            for (auto &b : s.r)
                parts.push_back({b.getCentre(), BW * 0.5f, BH * 0.5f, 3.0f, 7.0f, false});
    if (!pg.oled.isEmpty()) {
        auto b = bezelOf(pg);
        parts.push_back({b.getCentre(), b.getWidth() * 0.5f, b.getHeight() * 0.5f, 9.0f, 7.0f, false});
    }
    rvart::castShadows(g, r, parts, 1.0f);
    if (!pg.oled.isEmpty()) {
        drawOled(g, pg);
        drawGlass(g, pg.oled.toFloat());
    }
    if (lamp)
        rvart::lampOverAll(g, r);
}

String valueText(const String &id, int v)
{
    int p = layerIndex(id);
    if (p >= 0) {
        char t[32];
        paramText(p, v, t, sizeof t);
        return t;
    }
    auto r = rangeOf(id);
    if (!r.names.isEmpty())
        return r.names[v - r.lo];
    if (id == "split_point") {
        static const char *N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        return String(N[v % 12]) + String(v / 12 - 2);
    }
    return String(v);
}
Rectangle<int> valueRect(const Ctl &c) { return Rectangle<float>(c.x - c.vw * 0.5f, c.y + c.ks * 0.5f + 32.0f, c.vw, 20.0f).toNearestInt(); }

Image snapBackground(const Page &pg, int layer, int plate = -1, bool lamp = true)
{
    Image img(Image::RGB, TW, TH, true);
    Graphics g(img);
    drawPage(g, pg, layer, plate, lamp);
    return img;
}
const Rectangle<int> LABEL{250, 588, 310, 30};

bool writePng(const Image &img, const File &f)
{
    f.deleteFile();
    FileOutputStream out(f);
    PNGImageFormat png;
    return out.openedOk() && png.writeImageToStream(img, out);
}
var rectVar(Rectangle<int> r) { return Array<var>{r.getX(), r.getY(), r.getWidth(), r.getHeight()}; }

/* a button on (r: its picture's place): its cap, its light; the light faded out before the picture's edge */
void drawCap(Image &img, const Image &raw, const Image &full, Rectangle<int> r, Point<float> at, int seed, bool lit, const String &text)
{
    auto cap = Rectangle<float>(BW, BH).withCentre(at);
    auto make = [&](bool on) {
        Image im(Image::RGB, r.getWidth(), r.getHeight(), true, SoftwareImageType());
        Graphics g(im);
        g.drawImageAt(raw.getClippedImage(r), 0, 0);
        g.addTransform(AffineTransform::translation((float)-r.getX(), (float)-r.getY()));
        rvart::buttonBody(g, cap, 1, false, seed, false);
        rvart::lampOverAll(g, {0.0f, 0.0f, (float)TW, (float)TH});
        g.addTransform(rvart::buttonSkew(seed, cap.getCentre()));
        drawButtonLight(g, cap, on, false, false);
        if (text.isNotEmpty()) {         /* (a cycling button: its value on the cap) */
            g.setColour(col::legend);
            g.setFont(font(Face::title, 17.0f));
            g.drawFittedText(text, cap.reduced(4.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.75f);
        }
        return im;
    };
    img = make(lit);
    if (!lit)
        return;
    Image off = make(false);
    Image::BitmapData a(img, Image::BitmapData::readWrite), b(off, Image::BitmapData::readOnly);
    for (int y = 0; y < a.height; y++)
        for (int x = 0; x < a.width; x++) {
            float e = (float)jmin(jmin(x, y), jmin(a.width - 1 - x, a.height - 1 - y)) / 12.0f;
            if (e < 1.0f)
                a.setPixelColour(x, y, b.getPixelColour(x, y).interpolatedWith(a.getPixelColour(x, y), e * e * (3.0f - 2.0f * e)));
        }
    ignoreUnused(full);
}
Image drawCtl(const Image &raw, const Image &full, const Ctl &c, Rectangle<int> r, int index, int steps)
{
    Image img(Image::RGB, r.getWidth(), r.getHeight(), true, SoftwareImageType());
    if (c.kind == Ctl::button) {
        drawCap(img, raw, full, r, {c.x, c.y}, seedOf(c), !c.cycle && index > 0,
                c.cycle ? valueText(c.id, rangeOf(c.id).lo + index).toUpperCase().substring(0, 11) : String());
        return img;
    }
    Graphics g(img);
    g.drawImageAt(raw.getClippedImage(r), 0, 0);
    g.addTransform(AffineTransform::translation((float)-r.getX(), (float)-r.getY()));
    float pos = steps > 1 ? (float)index / (float)(steps - 1) : 0.0f;
    auto kr = Rectangle<float>(c.ks, c.ks).withCentre({c.x, c.y});
    rvart::knobBody(g, kr, seedOf(c), rvart::BLACK, false);   /* the panel's own pot (src/ui/Render.cpp) */
    rvart::lampOverAll(g, {0.0f, 0.0f, (float)TW, (float)TH});
    rvart::knobPointer(g, kr, pos, 2.45f / MathConstants<float>::pi, rvart::BLACK, seedOf(c));
    return img;
}
Rectangle<int> buttonRect(const Ctl &c) { return Rectangle<float>(BW + 48.0f, BH + 44.0f).withCentre({c.x, c.y}).toNearestInt(); }
} // namespace

int main(int argc, char **argv)
{
    ScopedJuceInitialiser_GUI gui;
    SharedResourcePointer<UiResources> res;
    if (argc < 2) {
        std::fprintf(stderr, "usage: p12_skin_render <out folder>\n");
        return 2;
    }
    File dir = File::getCurrentWorkingDirectory().getChildFile(argv[1]);
    dir.deleteRecursively();
    dir.createDirectory();
    Array<var> pageList;
    for (auto &pg : pages()) {
        String tag = pg.name.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789");
        Image bgA = snapBackground(pg, -1), rawA = snapBackground(pg, -1, -1, false);
        Image preview = snapBackground(pg, 0, 0);       /* (the page as it opens, for the catalog and to look at) */
        Graphics pgr(preview);
        /* the slots' own plates: what only one of a section's four has on the page */
        std::vector<Image> plateFull, plateRaw;
        Array<var> plates;
        {
            Rectangle<int> area;
            const Ctl *first = nullptr;
            for (auto &c : pg.ctls)
                if (!shared(pg, c)) {
                    first = &c;
                    auto a = Rectangle<float>(c.ks + 100.0f, c.ks + 100.0f).withCentre({c.x, c.y + 20.0f}).toNearestInt();
                    area = area.isEmpty() ? a : area.getUnion(a);
                }
            if (first != nullptr)
                for (int k = 0; k < countOf(pg, *first); k++) {
                    plateFull.push_back(snapBackground(pg, -1, k));
                    plateRaw.push_back(snapBackground(pg, -1, k, false));
                    String f = tag + "_plate" + String(k) + ".png";
                    writePng(plateFull.back().getClippedImage(area), dir.getChildFile(f));
                    auto *o = new DynamicObject();
                    o->setProperty("sel", first->sel);
                    o->setProperty("slot", k);
                    o->setProperty("rect", rectVar(area));
                    o->setProperty("image", f);
                    plates.add(var(o));
                }
        }
        writePng(bgA, dir.getChildFile(tag + "_panel.png"));
        writePng(snapBackground(pg, 0).getClippedImage(LABEL), dir.getChildFile(tag + "_label_a.png"));
        writePng(snapBackground(pg, 1).getClippedImage(LABEL), dir.getChildFile(tag + "_label_b.png"));
        Array<var> list;
        int n = 0;
        for (auto &c : pg.ctls) {
            auto rg = rangeOf(c.id);
            int steps = rg.hi - rg.lo + 1;
            const bool own = !shared(pg, c);
            const Image &full = own ? plateFull[(size_t)c.slot] : bgA, &raw = own ? plateRaw[(size_t)c.slot] : rawA;
            const int pi = layerIndex(c.id);
            const int defv = pi >= 0 ? LAYER[pi].def : c.id == "split_point" ? 60 : c.id == "voices" || c.id == "quality" ? 1 : 0;
            auto *o = new DynamicObject();
            o->setProperty("id", c.id);
            o->setProperty("steps", steps);
            Array<var> names;
            for (auto &t : rg.names)
                names.add(t);
            o->setProperty("names", names);
            o->setProperty("sel", c.sel);
            o->setProperty("slot", c.slot);
            String base = tag + "_" + String(n++).paddedLeft('0', 3) + "_" + c.id.retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789_");
            if (c.kind == Ctl::knob) {
                auto r = Rectangle<float>(c.ks + 8.0f, c.ks + 8.0f).withCentre({c.x, c.y}).toNearestInt();
                int frames = jmax(2, jmin(steps, 128, 9800 / r.getHeight()));
                Image strip(Image::RGB, r.getWidth(), r.getHeight() * frames, true);
                {
                    Graphics sg(strip);
                    for (int f = 0; f < frames; f++) {
                        int idx = frames == steps ? f : (int)std::lround((double)f * (steps - 1) / (frames - 1));
                        sg.drawImageAt(drawCtl(raw, full, c, r, idx, steps), 0, f * r.getHeight());
                    }
                }
                writePng(strip, dir.getChildFile(base + "_knob.png"));
                if (c.slot <= 0)
                    pgr.drawImageAt(drawCtl(raw, full, c, r, defv - rg.lo, steps), r.getX(), r.getY());
                auto vr = valueRect(c);
                {
                    Image vs(Image::RGB, vr.getWidth(), vr.getHeight() * steps, true);
                    Graphics vg(vs);
                    for (int f = 0; f < steps; f++) {
                        vg.drawImageAt(full.getClippedImage(vr), 0, f * vr.getHeight());
                        vg.setColour(col::dim);
                        vg.setFont(font(Face::mono, 15.0f));
                        vg.drawText(valueText(c.id, rg.lo + f), Rectangle<int>(0, f * vr.getHeight(), vr.getWidth(), vr.getHeight()),
                                    Justification::centred, false);
                    }
                    writePng(vs, dir.getChildFile(base + "_value.png"));
                    if (c.slot <= 0)
                        pgr.drawImageAt(vs.getClippedImage({0, (defv - rg.lo) * vr.getHeight(), vr.getWidth(), vr.getHeight()}), vr.getX(), vr.getY());
                }
                o->setProperty("value", base + "_value.png");
                o->setProperty("valueRect", rectVar(vr));
                auto fr = r.getUnion(Rectangle<float>(c.x - c.vw * 0.5f, c.y + c.ks * 0.5f, c.vw, 54.0f).toNearestInt());
                o->setProperty("kind", "knob");
                o->setProperty("bipolar", bipolarOf(c.id));
                o->setProperty("rect", rectVar(r));
                o->setProperty("frame", rectVar(fr));
                o->setProperty("frames", frames);
                o->setProperty("strip", base + "_knob.png");
            } else {
                auto r = buttonRect(c);
                if (c.slot <= 0)
                    pgr.drawImageAt(drawCtl(raw, full, c, r, defv - rg.lo, steps), r.getX(), r.getY());
                o->setProperty("kind", "button");
                o->setProperty("rect", rectVar(r));
                Array<var> rs;
                for (int i = 0; i < steps; i++) {
                    auto *ro = new DynamicObject();
                    ro->setProperty("a", i);
                    ro->setProperty("b", i);
                    ro->setProperty("next", c.cycle ? (i + 1) % steps : (i ? 0 : 1));
                    String f = base + "_button_" + String(i) + ".png";
                    writePng(drawCtl(raw, full, c, r, i, steps), dir.getChildFile(f));
                    ro->setProperty("image", f);
                    rs.add(var(ro));
                }
                o->setProperty("ranges", rs);
            }
            list.add(var(o));
        }
        auto *po = new DynamicObject();
        /* the select buttons: lit and unlit; where the selected one's number stands */
        Array<var> sels;
        int si = 0;
        for (auto &s : pg.sels) {
            bool mod = s.handle == "Local/16/modslot";
            Array<var> btns;
            for (size_t k = 0; k < s.r.size(); k++) {
                auto r = s.r[k].toNearestInt();
                auto *bo = new DynamicObject();
                bo->setProperty("rect", rectVar(r));
                for (int on = 0; on < 2; on++) {
                    Image im(Image::RGB, r.getWidth(), r.getHeight(), true);
                    Graphics ig(im);
                    ig.drawImageAt(bgA.getClippedImage(r), 0, 0);
                    if (mod) {
                        auto box = Rectangle<float>(4.0f, 3.0f, (float)r.getWidth() - 8.0f, (float)r.getHeight() - 6.0f);
                        if (on) {
                            ig.setColour(col::oled);
                            ig.fillRoundedRectangle(box, 3.0f);
                        } else {
                            ig.setColour(col::oledDim);
                            ig.drawRoundedRectangle(box, 3.0f, 1.0f);
                        }
                        ig.setColour(on ? col::oledBg : col::oled);
                        ig.setFont(font(Face::mono, 19.0f));
                        ig.drawText(String((int)k + 1), box, Justification::centred, false);
                    } else {
                        drawCap(im, rawA, bgA, r, s.r[k].getCentre(), 700 + si * 10 + (int)k, on != 0, {});
                    }
                    String f = tag + "_sel" + String(si) + "_" + String((int)k) + (on ? "_on.png" : "_off.png");
                    writePng(im, dir.getChildFile(f));
                    if (on == (k == 0 ? 1 : 0))
                        pgr.drawImageAt(im, r.getX(), r.getY());
                    bo->setProperty(on ? "on" : "off", f);
                }
                btns.add(var(bo));
            }
            auto *so = new DynamicObject();
            so->setProperty("handle", s.handle);
            so->setProperty("buttons", btns);
            if (!s.show.isEmpty()) {
                auto r = s.show;
                int cnt = (int)s.r.size();
                Image st(Image::RGB, r.getWidth(), r.getHeight() * cnt, true);
                Graphics sg(st);
                for (int k = 0; k < cnt; k++) {
                    sg.drawImageAt(bgA.getClippedImage(r), 0, k * r.getHeight());
                    auto box = Rectangle<float>(2.0f, (float)(k * r.getHeight()) + 2.0f, (float)r.getWidth() - 4.0f, (float)r.getHeight() - 4.0f);
                    if (mod) {
                        sg.setColour(col::oled);
                        sg.setFont(font(Face::title, 26.0f));
                    } else {
                        sg.setColour(col::glow);
                        sg.setFont(font(Face::title, 16.3f).withExtraKerningFactor(0.12f));
                    }
                    sg.drawText(s.showPrefix + s.names[k], box, Justification::centred, false);
                }
                String f = tag + "_show" + String(si) + ".png";
                writePng(st, dir.getChildFile(f));
                pgr.drawImageAt(st.getClippedImage({0, 0, r.getWidth(), r.getHeight()}), r.getX(), r.getY());
                so->setProperty("show", rectVar(r));
                so->setProperty("showStrip", f);
            }
            sels.add(var(so));
            si++;
        }
        po->setProperty("selects", sels);
        if (!pg.oled.isEmpty()) {
            Array<var> cells;
            int ci = 0;
            for (auto &cell : pg.cells) {
                auto rg = rangeOf(cell.id);
                int steps = rg.hi - rg.lo + 1;
                Image st(Image::RGB, cell.r.getWidth(), cell.r.getHeight() * steps, true);
                Graphics sg(st);
                for (int f = 0; f < steps; f++) {
                    sg.drawImageAt(bgA.getClippedImage(cell.r), 0, f * cell.r.getHeight());
                    String t = valueText(cell.id, rg.lo + f);
                    sg.setColour(t == "Off" || t == "0" ? col::oledDim : col::oled);
                    sg.setFont(font(Face::mono, 19.0f));
                    sg.drawText(t, Rectangle<int>(0, f * cell.r.getHeight(), cell.r.getWidth(), cell.r.getHeight()),
                                cell.id.endsWith("_amt") ? Justification::centredRight : Justification::centredLeft, false);
                }
                String f = tag + "_cell" + String(ci++).paddedLeft('0', 2) + ".png";
                writePng(st, dir.getChildFile(f));
                pgr.drawImageAt(st.getClippedImage({0, (LAYER[layerIndex(cell.id)].def - rg.lo) * cell.r.getHeight(), cell.r.getWidth(), cell.r.getHeight()}), cell.r.getX(), cell.r.getY());
                auto *co = new DynamicObject();
                co->setProperty("id", cell.id);
                co->setProperty("rect", rectVar(cell.r));
                co->setProperty("strip", f);
                co->setProperty("steps", steps);
                cells.add(var(co));
            }
            po->setProperty("cells", cells);
        }
        writePng(preview, dir.getChildFile("preview_" + tag + ".png"));
        po->setProperty("plates", plates);
        po->setProperty("name", pg.name);
        po->setProperty("background", tag + "_panel.png");
        po->setProperty("labelA", tag + "_label_a.png");
        po->setProperty("labelB", tag + "_label_b.png");
        po->setProperty("labelRect", rectVar(LABEL));
        po->setProperty("controls", list);
        pageList.add(var(po));
        std::printf("%-8s %d controls\n", pg.name.toRawUTF8(), (int)pg.ctls.size());
    }
    auto *m = new DynamicObject();
    m->setProperty("pages", pageList);
    dir.getChildFile("manifest.json").replaceWithText(JSON::toString(var(m)));
    std::printf("manifest.json in %s\n", dir.getFullPathName().toRawUTF8());
    return 0;
}
