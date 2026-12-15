/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* The MPC skin's pictures, drawn with the VST3's own art (src/ui/Look.cpp: the graphite panel, the amber frames, the
 * knurled knobs, the rubber buttons, the LEDs, the maker's tag), on the MPC's six pages (its function keys; a second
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
constexpr float BW = 54.0f, BH = 30.0f;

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
            pg.ctls.push_back({Ctl::button, it.id, cx, cy, it.legend, ks, it.id.endsWith("_mode") || it.id == "fm_mode", sel, slot});
    }
}
String P(const char *fmt, int n)
{
    char t[32];
    std::snprintf(t, sizeof t, fmt, n);
    return t;
}

std::vector<Page> pages()
{
    std::vector<Page> ps;
    const float L = 14, R = 1266, T0 = 18, B1 = 576;
    {
        Page pg;
        pg.name = "OSC";
        pg.secs.push_back({{L, T0, 236, B1 - T0}, "OSCILLATORS"});
        Select s{"Local/4/osc", {}, {"1", "2", "3", "4"}, Rectangle<int>(620, 26, 260, 40), "OSCILLATOR "};
        for (int o = 0; o < 4; o++)
            s.r.push_back(Rectangle<float>(BW + 14.0f, BH + 10.0f).withCentre({130.0f, 64.0f + 76.0f * (float)o}));
        pg.sels.push_back(s);
        row(pg, L + 30, L + 236, 452, {{'k', "sub", "SUB OCT"}, {'k', "slop", "SLOP"}}, 58);
        pg.ctls.push_back({Ctl::button, "fm_mode", 132, 556, "FM: EXP / LIN", 70, true});
        pg.secs.push_back({{262, T0, R - 262, B1 - T0}, ""});
        for (int o = 0; o < 4; o++) {
            String n(o + 1);
            row(pg, 300, R - 10, 180, {{'k', "o" + n + "_shape", "SHAPE"}, {'k', "o" + n + "_shmod", "SHAPE MOD"}, {'k', "o" + n + "_wavel", "WAVE LEFT"},
                                       {'k', "o" + n + "_waver", "WAVE RIGHT"}, {'k', "o" + n + "_pitch", "PITCH"}, {'k', "o" + n + "_fine", "FINE"}},
                86, "Local/4/osc", o);
            row(pg, 300, R - 10, 420, {{'k', "o" + n + "_level", "LEVEL"}, {'k', "o" + n + "_fm", "FM"}, {'k', "o" + n + "_am", "AM"},
                                       {'k', "o" + n + "_glide", "GLIDE"}, {'b', "o" + n + "_sync", "SYNC"}, {'b', "o" + n + "_key", "KEY FOLLOW"},
                                       {'b', "o" + n + "_reset", "WAVE RESET"}},
                86, "Local/4/osc", o);
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "FILTER";
        pg.secs.push_back({{L, T0, 620, 272}, "CHARACTER"});
        row(pg, L + 30, L + 620, 120, {{'k', "girth", "GIRTH"}, {'k', "air", "AIR"}, {'k', "hack", "HACK"}, {'k', "decimate", "DECIMATION"},
                                       {'k', "drive", "DRIVE"}}, 80);
        pg.secs.push_back({{L + 634, T0, 258, 272}, "FEEDBACK"});
        row(pg, L + 664, L + 892, 120, {{'k', "fb_amt", "AMOUNT"}, {'k', "fb_tune", "TUNING"}}, 80);
        pg.secs.push_back({{L + 906, T0, R - L - 906, 272}, "HIGH-PASS"});
        row(pg, L + 936, R, 120, {{'k', "hpf_cut", "FREQUENCY"}, {'k', "hpf_res", "RESONANCE"}, {'k', "hpf_key", "KEY AMT"}}, 80);
        pg.secs.push_back({{L, 304, R - L, B1 - 304}, "LOW-PASS FILTER"});
        row(pg, L + 30, R, 400, {{'k', "cutoff", "FREQUENCY"}, {'k', "reso", "RESONANCE"}, {'k', "fenv_amt", "ENV AMOUNT"}, {'k', "fvel", "VELOCITY"},
                                 {'k', "keyamt", "KEY AMOUNT"}, {'b', "pole4", "4-POLE"}}, 96);
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "ENV";
        pg.secs.push_back({{L, T0, 236, B1 - T0}, "ENVELOPES"});
        Select s{"Local/4/env", {}, {"LPF", "VCA", "ENV 3", "ENV 4"}, Rectangle<int>(620, 26, 260, 40), ""};
        for (int e = 0; e < 4; e++)
            s.r.push_back(Rectangle<float>(BW + 14.0f, BH + 10.0f).withCentre({130.0f, 90.0f + 116.0f * (float)e}));
        pg.sels.push_back(s);
        pg.secs.push_back({{262, T0, R - 262, B1 - T0}, ""});
        struct E { const char *d, *a, *dc, *s, *r, *rep; };
        const E env[4] = {{"fdel", "fatt", "fdec", "fsus", "frel", "frep"}, {"adel", "aatt", "adec", "asus", "arel", "arep"},
                          {"e3_del", "e3_att", "e3_dec", "e3_sus", "e3_rel", "e3_rep"}, {"e4_del", "e4_att", "e4_dec", "e4_sus", "e4_rel", "e4_rep"}};
        for (int e = 0; e < 4; e++) {
            row(pg, 300, R - 10, 180, {{'k', env[e].d, "DELAY"}, {'k', env[e].a, "ATTACK"}, {'k', env[e].dc, "DECAY"}, {'k', env[e].s, "SUSTAIN"},
                                       {'k', env[e].r, "RELEASE"}, {'b', env[e].rep, "REPEAT"}},
                86, "Local/4/env", e);
            if (e == 0)
                row(pg, 300, R - 10, 420, {{'k', "fenv_amt", "ENV AMOUNT"}, {'k', "fvel", "VELOCITY"}, {' ', "", ""}, {' ', "", ""}}, 86, "Local/4/env", e);
            else if (e == 1)
                row(pg, 300, R - 10, 420, {{'k', "aenv_amt", "ENV AMOUNT"}, {'k', "avel", "VELOCITY"}, {'k', "pan_spread", "PAN SPREAD"},
                                           {'k', "pgm_vol", "PROGRAM VOL"}}, 86, "Local/4/env", e);
            else {
                String n(e + 1);
                row(pg, 300, R - 10, 420, {{'k', "e" + n + "_dest", "DESTINATION"}, {'k', "e" + n + "_amt", "AMOUNT"}, {'k', "e" + n + "_vel", "VELOCITY"},
                                           {' ', "", ""}}, 86, "Local/4/env", e);
            }
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "LFO/DLY";
        pg.secs.push_back({{L, T0, 620, B1 - T0}, "LFO"});
        pg.secs.push_back({{L + 634, T0, R - L - 634, B1 - T0}, "DELAY"});
        Select s{"Local/4/lfo", {}, {"1", "2", "3", "4"}, {}, ""};
        Select d{"Local/4/dly", {}, {"1", "2", "3", "4"}, {}, ""};
        for (int k = 0; k < 4; k++) {
            s.r.push_back(Rectangle<float>(BW + 10.0f, BH + 8.0f).withCentre({L + 150.0f + 110.0f * (float)k, 62.0f}));
            d.r.push_back(Rectangle<float>(BW + 10.0f, BH + 8.0f).withCentre({L + 780.0f + 110.0f * (float)k, 62.0f}));
        }
        pg.sels.push_back(s);
        pg.sels.push_back(d);
        for (int k = 0; k < 4; k++) {
            String n(k + 1);
            row(pg, L + 30, L + 620, 210, {{'k', "lfo" + n + "_freq", "FREQUENCY"}, {'k', "lfo" + n + "_shape", "SHAPE"}, {'k', "lfo" + n + "_amt", "AMOUNT"},
                                           {'k', "lfo" + n + "_dest", "DESTINATION"}}, 80, "Local/4/lfo", k);
            row(pg, L + 30, L + 620, 430, {{'b', "lfo" + n + "_sync", "SYNC"}, {'k', "lfo" + n + "_phase", "PHASE"}, {'k', "lfo" + n + "_slew", "SLEW"},
                                           {'b', "lfo" + n + "_reset", "WAVE RESET"}}, 80, "Local/4/lfo", k);
            row(pg, L + 664, R, 210, {{'k', "d" + n + "_time", "TIME"}, {'k', "d" + n + "_amt", "AMOUNT"}, {'k', "d" + n + "_fb", "FEEDBACK"},
                                      {'b', "d" + n + "_sync", "SYNC"}}, 80, "Local/4/dly", k);
            row(pg, L + 664, R, 430, {{'k', "d" + n + "_filt", "LP/HP FREQ"}, {'b', "d" + n + "_mode", "LP / HP"}, {'k', "d" + n + "_pan", "PAN"},
                                      {' ', "", ""}}, 80, "Local/4/dly", k);
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "MOD";
        pg.oled = Rectangle<int>(24, 28, 840, 540);
        Select s{"Local/16/modslot", {}, {}, Rectangle<int>(1010, 42, 180, 46), "MOD "};
        for (int k = 0; k < 16; k++) {
            int y = 28 + 50 + k * 30;
            s.r.push_back(Rectangle<int>(30, y, 70, 30).toFloat());
            s.names.add(String(k + 1));
            String n(k + 1);
            pg.cells.push_back({"mod" + n + "_src", Rectangle<int>(24 + 110, y + 2, 270, 26)});
            pg.cells.push_back({"mod" + n + "_amt", Rectangle<int>(24 + 390, y + 2, 90, 26)});
            pg.cells.push_back({"mod" + n + "_dst", Rectangle<int>(24 + 500, y + 2, 330, 26)});
        }
        pg.sels.push_back(s);
        pg.secs.push_back({{882, T0, R - 882, B1 - T0}, "MODULATION"});
        for (int k = 0; k < 16; k++) {
            String n(k + 1);
            pg.ctls.push_back({Ctl::knob, "mod" + n + "_src", 1074, 190, "SOURCE", 100, false, "Local/16/modslot", k, 200});
            pg.ctls.push_back({Ctl::knob, "mod" + n + "_amt", 1004, 410, "AMOUNT", 92, false, "Local/16/modslot", k, 130});
            pg.ctls.push_back({Ctl::knob, "mod" + n + "_dst", 1160, 410, "DESTINATION", 92, false, "Local/16/modslot", k, 170});
        }
        ps.push_back(pg);
    }
    {
        Page pg;
        pg.name = "PLAY";
        pg.secs.push_back({{L, T0, 720, 272}, "ARPEGGIATOR"});
        row(pg, L + 30, L + 720, 120, {{'b', "arp_on", "ON / OFF"}, {'k', "arp_mode", "MODE"}, {'k', "arp_range", "OCTAVES"}, {'k', "arp_repeat", "REPEATS"},
                                       {'k', "divide", "DIVIDE"}, {'k', "bpm", "BPM"}, {'b', "arp_latch", "AUTO LATCH"}}, 66);
        pg.secs.push_back({{L + 734, T0, R - L - 734, 272}, "UNISON / GLIDE"});
        row(pg, L + 764, R, 82, {{'b', "unison", "UNISON"}, {'k', "uni_mode", "MODE"}, {'k', "uni_detune", "DETUNE"}, {'k', "key_assign", "KEY ASSIGN"}}, 58);
        row(pg, L + 764, R, 208, {{'b', "glide", "GLIDE"}, {'k', "glide_mode", "MODE"}, {'k', "pb_up", "BEND UP"}, {'k', "pb_down", "BEND DOWN"}}, 58);
        pg.secs.push_back({{L, 304, R - L, B1 - 304}, "PROGRAM"});
        row(pg, L + 30, R, 400, {{'k', "layer_mode", "SPLIT / STACK"}, {'k', "split_point", "SPLIT POINT"}, {'k', "layer_vol", "LAYER VOL"},
                                 {'k', "dist", "DISTORTION"}, {'k', "voices", "VOICES"}, {'k', "quality", "QUALITY"}, {'b', "hold", "HOLD"}}, 90);
        ps.push_back(pg);
    }
    return ps;
}

/* ----------------------------------------------------------------------------- drawing --- */
void drawOled(Graphics &g, const Page &pg)
{
    auto r = pg.oled.toFloat();
    g.setColour(Colour(0xff0b0c0e));
    g.fillRoundedRectangle(r.expanded(8.0f), 10.0f);
    g.setColour(Colour(0xff2a2c30));
    g.drawRoundedRectangle(r.expanded(8.0f), 10.0f, 1.5f);
    g.setColour(col::oledBg);
    g.fillRoundedRectangle(r, 5.0f);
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

void drawPage(Graphics &g, const Page &pg, int layer)
{
    auto r = Rectangle<float>(0.0f, 0.0f, (float)TW, (float)TH);
    drawPanelFace(g, r, 1.0f);
    std::vector<Point<float>> played;
    for (auto &c : pg.ctls)
        if (c.kind == Ctl::knob && played.size() < 4 && c.slot <= 0)
            played.push_back({c.x, c.y});
    drawWear(g, r, 1.0f, played, {});
    for (auto &s : pg.secs)
        if (s.title.isNotEmpty())
            drawFrame(g, s.r, s.title, false);
        else {
            g.setColour(col::redPrint);
            g.drawRoundedRectangle(s.r, 9.0f, 2.4f);
        }
    if (!pg.oled.isEmpty())
        drawOled(g, pg);
    for (auto &c : pg.ctls) {
        if (c.slot > 0)
            continue;                    /* (the selected one's legends: the same for each) */
        if (c.kind == Ctl::knob) {
            drawKnobScale(g, Rectangle<float>(c.ks + 22.0f, c.ks + 22.0f).withCentre({c.x, c.y}), bipolarOf(c.id));
            drawLegend(g, c.legend, Rectangle<float>(c.x - 80.0f, c.y + c.ks * 0.5f + 12.0f, 160.0f, 20.0f), 16.0f);
        } else
            drawLegend(g, c.legend, Rectangle<float>(c.x - 80.0f, c.y + BH * 0.5f + 8.0f, 160.0f, 20.0f), 15.5f);
    }
    /* the select buttons' legends */
    for (auto &s : pg.sels)
        if (s.handle != "Local/16/modslot")
            for (size_t i = 0; i < s.r.size(); i++) {
                auto b = s.r[i];
                if (s.r.size() == 4 && s.r[0].getX() == s.r[1].getX())   /* (a column: the names at its left) */
                    drawLegend(g, s.names[(int)i], Rectangle<float>(b.getX() - 70.0f, b.getCentreY() - 10.0f, 60.0f, 20.0f), 17.0f,
                               Justification::centredRight);
                else
                    drawLegend(g, s.names[(int)i], Rectangle<float>(b.getCentreX() - 40.0f, b.getBottom() + 2.0f, 80.0f, 18.0f), 15.0f);
            }
    /* the bottom strip: the name, the page, the layer; the maker's tag */
    g.setColour(col::legend);
    g.setFont(font(Face::logo, 21.0f));
    g.drawText("PROBLEM 12", Rectangle<float>(18.0f, 586.0f, 160.0f, 30.0f), Justification::centredLeft, false);
    g.setFont(font(Face::title, 16.0f));
    if (layer >= 0)
        g.drawText(pg.name + "   LAYER " + (layer ? "B" : "A"), Rectangle<float>(180.0f, 586.0f, 380.0f, 30.0f), Justification::centredLeft, false);
    drawTag(g, Rectangle<float>(1280.0f - 18.0f - 220.0f, 628.0f - 12.0f - 28.0f, 220.0f, 28.0f));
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

Image snapBackground(const Page &pg, int layer)
{
    Image img(Image::RGB, TW, TH, true);
    Graphics g(img);
    drawPage(g, pg, layer);
    return img;
}
const Rectangle<int> LABEL{180, 586, 380, 30};

bool writePng(const Image &img, const File &f)
{
    f.deleteFile();
    FileOutputStream out(f);
    PNGImageFormat png;
    return out.openedOk() && png.writeImageToStream(img, out);
}
var rectVar(Rectangle<int> r) { return Array<var>{r.getX(), r.getY(), r.getWidth(), r.getHeight()}; }

int seedOf(const Ctl &c) { return (int)(c.x * 3.0f + c.y * 7.0f) + 11; }

Image drawCtl(const Image &bg, const Ctl &c, Rectangle<int> r, int index, int steps)
{
    Image img(Image::RGB, r.getWidth(), r.getHeight(), true);
    Graphics g(img);
    g.drawImageAt(bg.getClippedImage(r), 0, 0);
    g.addTransform(AffineTransform::translation((float)-r.getX(), (float)-r.getY()));
    if (c.kind == Ctl::knob) {
        float pos = steps > 1 ? (float)index / (float)(steps - 1) : 0.0f;
        auto kr = Rectangle<float>(c.ks, c.ks).withCentre({c.x, c.y});
        rvart::knobBody(g, kr, seedOf(c), rvart::BLACK);   /* the panel's own pot (src/ui/Render.cpp) */
        rvart::knobPointer(g, kr, pos, 2.45f / MathConstants<float>::pi, rvart::BLACK, seedOf(c));
    } else {
        bool lit = !c.cycle && index > 0;
        auto cap = Rectangle<float>(BW, BH).withCentre({c.x, c.y});
        rvart::buttonBody(g, cap, 1, false, seedOf(c));   /* the panel's own cap, lit from inside */
        drawButtonLight(g, cap, lit, false, false);
        if (c.cycle) {                   /* (a cycling button: its value on the cap) */
            g.setColour(col::legend);
            g.setFont(font(Face::title, 12.5f));
            g.drawText(valueText(c.id, rangeOf(c.id).lo + index).toUpperCase().substring(0, 8),
                       Rectangle<float>(BW, BH).withCentre({c.x, c.y}), Justification::centred, false);
        }
    }
    return img;
}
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
        Image bgA = snapBackground(pg, -1);
        writePng(bgA, dir.getChildFile(tag + "_panel.png"));
        writePng(snapBackground(pg, 0).getClippedImage(LABEL), dir.getChildFile(tag + "_label_a.png"));
        writePng(snapBackground(pg, 1).getClippedImage(LABEL), dir.getChildFile(tag + "_label_b.png"));
        Array<var> list;
        int n = 0;
        for (auto &c : pg.ctls) {
            auto rg = rangeOf(c.id);
            int steps = rg.hi - rg.lo + 1;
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
                        sg.drawImageAt(drawCtl(bgA, c, r, idx, steps), 0, f * r.getHeight());
                    }
                }
                writePng(strip, dir.getChildFile(base + "_knob.png"));
                auto vr = valueRect(c);
                {
                    Image vs(Image::RGB, vr.getWidth(), vr.getHeight() * steps, true);
                    Graphics vg(vs);
                    for (int f = 0; f < steps; f++) {
                        vg.drawImageAt(bgA.getClippedImage(vr), 0, f * vr.getHeight());
                        vg.setColour(col::dim);
                        vg.setFont(font(Face::mono, 15.0f));
                        vg.drawText(valueText(c.id, rg.lo + f), Rectangle<int>(0, f * vr.getHeight(), vr.getWidth(), vr.getHeight()),
                                    Justification::centred, false);
                    }
                    writePng(vs, dir.getChildFile(base + "_value.png"));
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
                auto r = Rectangle<float>(BW + 8.0f, BH + 8.0f).withCentre({c.x, c.y}).toNearestInt();
                o->setProperty("kind", "button");
                o->setProperty("rect", rectVar(r));
                Array<var> rs;
                for (int i = 0; i < steps; i++) {
                    auto *ro = new DynamicObject();
                    ro->setProperty("a", i);
                    ro->setProperty("b", i);
                    ro->setProperty("next", c.cycle ? (i + 1) % steps : (i ? 0 : 1));
                    String f = base + "_button_" + String(i) + ".png";
                    writePng(drawCtl(bgA, c, r, i, steps), dir.getChildFile(f));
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
                        ig.addTransform(AffineTransform::translation((float)-r.getX(), (float)-r.getY()));
                        auto cap = Rectangle<float>(BW, BH).withCentre(s.r[k].getCentre());
                        rvart::buttonBody(ig, cap, 1, false, 700 + si * 10 + (int)k);
                        drawButtonLight(ig, cap, on != 0, false, false);
                    }
                    String f = tag + "_sel" + String(si) + "_" + String((int)k) + (on ? "_on.png" : "_off.png");
                    writePng(im, dir.getChildFile(f));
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
                        sg.setColour(col::oledBg);
                        sg.fillRoundedRectangle(box, 5.0f);
                        sg.setColour(col::oled);
                        sg.setFont(font(Face::mono, 26.0f));
                    } else {
                        sg.setColour(col::legend);
                        sg.setFont(font(Face::logo, 24.0f));
                    }
                    sg.drawText(s.showPrefix + s.names[k], box, Justification::centred, false);
                }
                String f = tag + "_show" + String(si) + ".png";
                writePng(st, dir.getChildFile(f));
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
                auto *co = new DynamicObject();
                co->setProperty("id", cell.id);
                co->setProperty("rect", rectVar(cell.r));
                co->setProperty("strip", f);
                co->setProperty("steps", steps);
                cells.add(var(co));
            }
            po->setProperty("cells", cells);
        }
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
