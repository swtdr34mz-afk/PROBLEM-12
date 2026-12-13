/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace pt
{
const char *const WAVE_NAME[NWAVE] = {"Tines", "Mellow", "Church", "Muted",  "Nasal",  "Boing",
                                      "Gothic", "Ahhh",  "Shrill", "Ohhhh", "Buzzzz", "Meh"};
const char *const SHAPE_NAME[NSHAPE] = {"Off",    "Sawtooth", "Pulse",  "Triangle",  "Sine",   "Tines",     "Mellow",
                                        "Church", "Muted",    "Nasal",  "Boing",     "Gothic", "Ahhh",      "Shrill",
                                        "Ohhhh",  "Buzzzz",   "Meh",    "Red Noise", "White Noise", "Violet Noise"};
const char *const LFOSHAPE_NAME[NLFOSHAPE] = {"Triangle", "Rev Saw", "Sawtooth", "Square",
                                              "Pulse 1",  "Pulse 2", "Pulse 3",  "Random"};
static const char *const ONOFF[] = {"Off", "On"};
static const char *const FMMODE[] = {"Exponential", "Linear"};
static const char *const GLIDEMODE[] = {"FixRate", "FixRate A", "FixTime", "FixTime A"};
static const char *const KEYASSIGN[] = {"Low Note", "Low Retrig", "High Note", "High Retrig", "Last Note", "Last Retrig"};
static const char *const ARPMODE[] = {"Up", "Down", "Up+Down", "Assign", "Random"};
static const char *const UNIMODE[] = {"1 Voice", "All Voices"};
static const char *const DLYMODE[] = {"Lowpass", "Highpass"};
static const char *const LAYERMODE[] = {"Single", "Stack A+B", "Split A|B"};
static const char *const EDITB[] = {"Layer A", "Layer B"};
const char *const DIVIDE_NAME[NDIVIDE] = {"1/2",        "1/4",         "1/8",  "1/8 Half Sw", "1/8 Full Sw", "1/8 Trip",
                                          "1/16",       "1/16 Half Sw", "1/16 Full Sw", "1/16 Trip", "1/32"};
const char *const LFOSYNC_NAME[NLFOSYNC] = {"32 Qrtr", "16 Qrtr", "8 Qrtr", "6 Qrtr",   "4 Qrtr", "3 Qrtr",
                                            "1/2 Note", "Qrtr Dot", "1 Qrtr", "Qrtr Trip", "8th",   "8th Trip",
                                            "16th",    "16th Trip", "32nd",  "32nd Trip"};
const float LFOSYNC_BEATS[NLFOSYNC] = {32, 16, 8, 6, 4, 3, 2, 1.5f, 1, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f,
                                       0.25f, 1.0f / 6.0f, 0.125f, 1.0f / 12.0f};
const char *const DLYSYNC_NAME[NDLYSYNC] = {"64th",     "32nd", "1/32 Dot", "16th", "1/16 Dot", "8th",
                                            "8th Dot",  "Qrtr", "Qrtr Dot", "Half", "Half Dot", "Whole"};
const float DLYSYNC_BEATS[NDLYSYNC] = {0.0625f, 0.125f, 0.1875f, 0.25f, 0.375f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f};

const char *const MODSRC_NAME[NMODSRC] = {
    "Off",        "Osc 1",      "Osc 2",      "Osc 3",      "Osc 4",         "LFO 1",      "LFO 2",
    "LFO 3",      "LFO 4",      "Lowpass Env", "VCA Env",   "Env 3",         "Env 4",      "Pitchbend",
    "Mod Wheel",  "Slider 1 Pos", "Slider 2 Pos", "Slider 1 Pres", "Slider 2 Pres", "Aftertouch", "Breath",
    "Foot Pedal", "Expression", "Velocity",   "Note Number", "Random",       "DC",         "Audio Out"};

const char *const MODDST_NAME[NMODDST] = {
    "Off",
    "Osc 1 Freq", "Osc 2 Freq", "Osc 3 Freq", "Osc 4 Freq", "Osc All Freq",
    "Osc 1 Level", "Osc 2 Level", "Osc 3 Level", "Osc 4 Level",
    "Osc 1 Shape Mod", "Osc 2 Shape Mod", "Osc 3 Shape Mod", "Osc 4 Shape Mod",
    "Sub Osc Level",
    "Osc 1 FM", "Osc 2 FM", "Osc 3 FM", "Osc 4 FM", "Osc All FM",
    "Osc 1 AM", "Osc 2 AM", "Osc 3 AM", "Osc 4 AM", "Osc All AM",
    "Osc All Slop", "Air", "Girth", "Hack", "Decimate", "Drive",
    "LPF Cutoff", "LPF Resonance", "HPF Cutoff", "HPF Resonance", "VCA", "Pan", "Pan Spread", "Feedback Amount",
    "Feedback Tuning",
    "Delay 1 Amount", "Delay 2 Amount", "Delay 3 Amount", "Delay 4 Amount",
    "Delay 1 Time", "Delay 2 Time", "Delay 3 Time", "Delay 4 Time",
    "Delay 1 Feedback", "Delay 2 Feedback", "Delay 3 Feedback", "Delay 4 Feedback",
    "Delay 1 Pan", "Delay 2 Pan", "Delay 3 Pan", "Delay 4 Pan",
    "LFO 1 Freq", "LFO 2 Freq", "LFO 3 Freq", "LFO 4 Freq",
    "LFO 1 Amount", "LFO 2 Amount", "LFO 3 Amount", "LFO 4 Amount",
    "LPF Env Amount", "Amp Env Amount", "Env 3 Amount", "Env 4 Amount",
    "LPF Env Attack", "Amp Env Attack", "Env 3 Attack", "Env 4 Attack", "All Env Attack",
    "LPF Env Decay", "Amp Env Decay", "Env 3 Decay", "Env 4 Decay", "All Env Decay",
    "LPF Env Release", "Amp Env Release", "Env 3 Release", "Env 4 Release", "All Env Release",
    "Mod 1 Amount", "Mod 2 Amount", "Mod 3 Amount", "Mod 4 Amount", "Mod 5 Amount", "Mod 6 Amount",
    "Mod 7 Amount", "Mod 8 Amount", "Mod 9 Amount", "Mod 10 Amount", "Mod 11 Amount", "Mod 12 Amount",
    "Mod 13 Amount", "Mod 14 Amount", "Mod 15 Amount", "Mod 16 Amount"};

static const char *const WAVELIST[NWAVE] = {"Tines", "Mellow", "Church", "Muted",  "Nasal",  "Boing",
                                            "Gothic", "Ahhh",  "Shrill", "Ohhhh", "Buzzzz", "Meh"};

#define N(id, name, lo, hi, def) {id, name, lo, hi, def, K_NUM, nullptr}
#define S(id, name, lo, hi, def) {id, name, lo, hi, def, K_SIGNED, nullptr}
#define C(id, name, n, def, list) {id, name, 0, (n) - 1, def, K_CHOICE, list}
#define B(id, name, def) {id, name, 0, 1, def, K_ONOFF, ONOFF}
#define OSC(n, shape, level)                                                                                            \
    C("o" #n "_shape", "Osc " #n " Shape", NSHAPE, shape, SHAPE_NAME),                                                   \
        {"o" #n "_shmod", "Osc " #n " Shape Mod", -64, 63, 0, K_SHMOD, nullptr},                                        \
        C("o" #n "_wavel", "Osc " #n " Wave Left", NWAVE, 0, WAVELIST),                                                 \
        C("o" #n "_waver", "Osc " #n " Wave Right", NWAVE, 4, WAVELIST),                                                \
        {"o" #n "_pitch", "Osc " #n " Pitch", 0, 120, 36, K_PITCH, nullptr},                                            \
        S("o" #n "_fine", "Osc " #n " Fine", -50, 50, 0), B("o" #n "_key", "Osc " #n " Key Follow", 1),                \
        B("o" #n "_reset", "Osc " #n " Wave Reset", 0), B("o" #n "_sync", "Osc " #n " Sync", 0),                       \
        N("o" #n "_level", "Osc " #n " Level", 0, 127, level), N("o" #n "_fm", "Osc " #n " FM", 0, 127, 0),             \
        N("o" #n "_am", "Osc " #n " AM", 0, 127, 0), N("o" #n "_glide", "Osc " #n " Glide", 0, 127, 0)
#define DLY(n, time)                                                                                                    \
    {"d" #n "_time", "Delay " #n " Time", 0, 255, time, K_DTIME, nullptr},                                              \
        N("d" #n "_amt", "Delay " #n " Amount", 0, 127, 0), N("d" #n "_fb", "Delay " #n " Feedback", 0, 127, 0),        \
        B("d" #n "_sync", "Delay " #n " Sync", 0), N("d" #n "_filt", "Delay " #n " LP/HP Freq", 0, 127, 127),           \
        C("d" #n "_mode", "Delay " #n " Filter Mode", 2, 0, DLYMODE), N("d" #n "_pan", "Delay " #n " Pan", 0, 127, 64)
#define LFO(n, dest)                                                                                                    \
    {"lfo" #n "_freq", "LFO " #n " Frequency", 0, 127, 70, K_LFOFREQ, nullptr},                                         \
        C("lfo" #n "_shape", "LFO " #n " Shape", NLFOSHAPE, 0, LFOSHAPE_NAME),                                          \
        N("lfo" #n "_amt", "LFO " #n " Amount", 0, 127, 0),                                                             \
        C("lfo" #n "_dest", "LFO " #n " Destination", NMODDST, dest, MODDST_NAME),                                      \
        B("lfo" #n "_sync", "LFO " #n " Sync", 0), N("lfo" #n "_phase", "LFO " #n " Phase", 0, 127, 0),                 \
        N("lfo" #n "_slew", "LFO " #n " Slew", 0, 127, 0), B("lfo" #n "_reset", "LFO " #n " Wave Reset", 0)
#define AUX(n, dest)                                                                                                    \
    C("e" #n "_dest", "Env " #n " Destination", NMODDST, dest, MODDST_NAME),                                            \
        S("e" #n "_amt", "Env " #n " Amount", -127, 127, 0), N("e" #n "_vel", "Env " #n " Velocity", 0, 127, 0),        \
        N("e" #n "_del", "Env " #n " Delay", 0, 127, 0), N("e" #n "_att", "Env " #n " Attack", 0, 127, 0),              \
        N("e" #n "_dec", "Env " #n " Decay", 0, 127, 60), N("e" #n "_sus", "Env " #n " Sustain", 0, 127, 0),            \
        N("e" #n "_rel", "Env " #n " Release", 0, 127, 40), B("e" #n "_rep", "Env " #n " Repeat", 0)
#define MOD(n)                                                                                                          \
    C("mod" #n "_src", "Mod " #n " Source", NMODSRC, 0, MODSRC_NAME), S("mod" #n "_amt", "Mod " #n " Amount", -127, 127, 0), \
        C("mod" #n "_dst", "Mod " #n " Destination", NMODDST, 0, MODDST_NAME)

const ParamDef LAYER[NLAYER] = {
    OSC(1, SH_SAW, 110), OSC(2, SH_SAW, 110), OSC(3, SH_OFF, 110), OSC(4, SH_OFF, 110),
    N("slop", "Osc Slop", 0, 127, 0),
    N("sub", "Osc 1 Sub Octave", 0, 127, 0),
    C("fm_mode", "FM Mode", 2, 0, FMMODE),
    N("girth", "Girth", 0, 127, 0),
    N("air", "Air", 0, 127, 0),
    N("hack", "Hack", 0, 127, 0),
    N("decimate", "Decimation", 0, 127, 0),
    N("drive", "Drive", 0, 127, 0),
    N("cutoff", "LPF Frequency", 0, 164, 164),
    N("reso", "LPF Resonance", 0, 127, 0),
    N("keyamt", "LPF Key Amount", 0, 127, 0),
    N("fvel", "LPF Velocity", 0, 127, 0),
    S("fenv_amt", "LPF Env Amount", -127, 127, 0),
    B("pole4", "LPF 4-Pole", 1),
    N("fdel", "LPF Env Delay", 0, 127, 0),
    N("fatt", "LPF Env Attack", 0, 127, 0),
    N("fdec", "LPF Env Decay", 0, 127, 0),
    N("fsus", "LPF Env Sustain", 0, 127, 0),
    N("frel", "LPF Env Release", 0, 127, 0),
    B("frep", "LPF Env Repeat", 0),
    N("hpf_cut", "HPF Frequency", 0, 127, 0),
    N("hpf_res", "HPF Resonance", 0, 127, 0),
    N("hpf_key", "HPF Key Amount", 0, 127, 0),
    N("aenv_amt", "VCA Env Amount", 0, 127, 127),
    N("avel", "VCA Velocity", 0, 127, 0),
    N("pgm_vol", "Program Volume", 0, 127, 110),
    N("pan_spread", "Pan Spread", 0, 127, 0),
    N("adel", "VCA Env Delay", 0, 127, 0),
    N("aatt", "VCA Env Attack", 0, 127, 0),
    N("adec", "VCA Env Decay", 0, 127, 0),
    N("asus", "VCA Env Sustain", 0, 127, 127),
    N("arel", "VCA Env Release", 0, 127, 20),
    B("arep", "VCA Env Repeat", 0),
    S("fb_amt", "Feedback Amount", -127, 127, 0),
    {"fb_tune", "Feedback Tuning", 0, 48, 36, K_FBTUNE, nullptr},
    DLY(1, 60), DLY(2, 70), DLY(3, 80), DLY(4, 90),
    LFO(1, MD_OALL_FREQ), LFO(2, MD_LPF_CUT), LFO(3, MD_O1_SHAPE), LFO(4, MD_PAN),
    AUX(3, MD_OFF), AUX(4, MD_OFF),
    MOD(1), MOD(2), MOD(3), MOD(4), MOD(5), MOD(6), MOD(7), MOD(8),
    MOD(9), MOD(10), MOD(11), MOD(12), MOD(13), MOD(14), MOD(15), MOD(16),
    N("dist", "Distortion", 0, 127, 0),
    B("unison", "Unison", 0),
    C("uni_mode", "Unison Mode", 2, 1, UNIMODE),
    N("uni_detune", "Unison Detune", 0, 127, 20),
    C("key_assign", "Key Assign", NKEYASSIGN, KA_LAST, KEYASSIGN),
    B("glide", "Glide", 0),
    C("glide_mode", "Glide Mode", NGLIDEMODE, 0, GLIDEMODE),
    N("pb_up", "Bend Range Up", 0, 12, 2),
    N("pb_down", "Bend Range Down", 0, 24, 2),
    B("arp_on", "Arpeggiator", 0),
    C("arp_mode", "Arp Mode", NARPMODE, 0, ARPMODE),
    {"arp_range", "Arp Octave Range", 0, 2, 0, K_OCT, nullptr},
    N("arp_repeat", "Arp Repeats", 0, 3, 0),
    C("divide", "Clock Divide", NDIVIDE, DV_16, DIVIDE_NAME),
    N("bpm", "BPM", 30, 250, 120),
    B("arp_latch", "Arp Auto Latch", 0),
    N("layer_vol", "Layer Volume", 0, 127, 127),
    N("vcm", "VCM", 0, 127, 76),
};
static_assert(sizeof(LAYER) / sizeof(LAYER[0]) == NLAYER, "a definition for each of a layer's parameters");

const ParamDef PROGRAM[NPROGRAM] = {
    C("layer_mode", "Layer Mode", 3, 0, LAYERMODE),
    {"split_point", "Split Point", 0, 127, 60, K_NOTE, nullptr},
    C("edit_b", "Edit Layer", 2, 0, EDITB),
};

float delayMs(float v)
{
    if (v < 0.0f)
        v = 0.0f;
    if (v > 255.0f)
        v = 255.0f;
    if (v <= 85.0f)
        return 0.9556f * std::exp2(v / 12.0f);
    return 124.7166f + (v - 85.0f) * (1000.0f - 124.7166f) / 170.0f;
}

float lfoHzOf(float v)
{
    if (v < 0.0f)
        v = 0.0f;
    if (v > 160.0f)
        v = 160.0f;
    return 0.03f * std::exp2(v * (12.4f / 127.0f));
}

void paramText(int p, int v, char *out, int n, bool synced)
{
    static const char *const NOTE12[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (p < 0 || p >= NLAYER) {
        std::snprintf(out, (size_t)n, "%d", v);
        return;
    }
    const ParamDef &d = LAYER[p];
    switch (d.kind) {
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); break;
    case K_SIGNED: std::snprintf(out, (size_t)n, v > 0 ? "+%d" : "%d", v); break;
    case K_SHMOD: std::snprintf(out, (size_t)n, v > 0 ? "+%d" : "%d", v); break;
    case K_NOTE: std::snprintf(out, (size_t)n, "%s%d", NOTE12[v % 12], v / 12 - 2); break;
    case K_PITCH:
    case K_FBTUNE: std::snprintf(out, (size_t)n, "%s %d", NOTE12[v % 12], v / 12); break;
    case K_OCT: std::snprintf(out, (size_t)n, "%d Oct", v + 1); break;
    case K_LFOFREQ:
        if (synced)
            std::snprintf(out, (size_t)n, "%s", LFOSYNC_NAME[lfoSyncIndex(v)]);
        else {
            float hz = lfoHzOf((float)v);
            if (hz < 1.0f)
                std::snprintf(out, (size_t)n, "%.2f Hz", hz);
            else if (hz < 10.0f)
                std::snprintf(out, (size_t)n, "%.1f Hz", hz);
            else
                std::snprintf(out, (size_t)n, "%.0f Hz", hz);
        }
        break;
    case K_DTIME:
        if (synced)
            std::snprintf(out, (size_t)n, "%s", DLYSYNC_NAME[dlySyncIndex(v)]);
        else {
            float ms = delayMs((float)v);
            if (ms < 10.0f)
                std::snprintf(out, (size_t)n, "%.2f ms", ms);
            else if (ms < 100.0f)
                std::snprintf(out, (size_t)n, "%.1f ms", ms);
            else
                std::snprintf(out, (size_t)n, "%.0f ms", ms);
        }
        break;
    default: std::snprintf(out, (size_t)n, "%d", v);
    }
}

void layerInit(int16_t *L)
{
    for (int i = 0; i < NLAYER; i++)
        L[i] = (int16_t)LAYER[i].def;
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "%s", "Basic Patch");
    layerInit(p.layer[0]);
    layerInit(p.layer[1]);
    for (int i = 0; i < NPROGRAM; i++)
        p.prog[i] = (int16_t)PROGRAM[i].def;
}
} // namespace pt
