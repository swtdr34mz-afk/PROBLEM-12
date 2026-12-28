/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "Presets.h"
#include "EnvReach.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <utility>

namespace pt
{
namespace
{
struct B {
    Program p;
    explicit B(const char *name)
    {
        programInit(p);
        std::snprintf(p.name, NAME_LEN, "%s", name);
    }
    B &set(std::initializer_list<std::pair<int, int>> kv, int l = -1)
    {
        for (int k = 0; k < 2; k++)
            if (l < 0 || l == k)
                for (auto &e : kv)
                    p.layer[k][e.first] = (int16_t)e.second;
        return *this;
    }
    B &a(std::initializer_list<std::pair<int, int>> kv) { return set(kv, 0); }
    B &b(std::initializer_list<std::pair<int, int>> kv) { return set(kv, 1); }
    B &mode(int m, int split = 60)
    {
        p.prog[G_LAYER_MODE] = (int16_t)m;
        p.prog[G_SPLIT_POINT] = (int16_t)split;
        return *this;
    }
    /* an oscillator: shape, shape mod, pitch (36: the key), fine, level */
    B &osc(int o, int shape, int shm = 0, int pitch = 36, int fine = 0, int level = 110, int l = -1)
    {
        return set({{oscP(o, O_SHAPE), shape}, {oscP(o, O_SHMOD), shm}, {oscP(o, O_PITCH), pitch}, {oscP(o, O_FINE), fine},
                    {oscP(o, O_LEVEL), level}}, l);
    }
    B &wave(int o, int left, int right, int l = -1) { return set({{oscP(o, O_WAVEL), left}, {oscP(o, O_WAVER), right}}, l); }
    B &lpf(int cut, int res, int envAmt, int a, int d, int s, int r, int key = 32, int vel = 0, int l = -1)
    {
        return set({{L_CUTOFF, cut}, {L_RESO, res}, {L_FENV_AMT, envAmt}, {L_FATT, a}, {L_FDEC, d}, {L_FSUS, s}, {L_FREL, r},
                    {L_KEYAMT, key}, {L_FVEL, vel}}, l);
    }
    B &vca(int a, int d, int s, int r, int vel = 0, int l = -1)
    {
        return set({{L_AATT, a}, {L_ADEC, d}, {L_ASUS, s}, {L_AREL, r}, {L_AVEL, vel}, {L_AENV_AMT, 127 - vel / 2}}, l);
    }
    B &lfo(int k, int freq, int shape, int amt, int dest, int sync = 0, int reset = 0, int l = -1)
    {
        return set({{lfoP(k, LF_FREQ), freq}, {lfoP(k, LF_SHAPE), shape}, {lfoP(k, LF_AMT), amt}, {lfoP(k, LF_DEST), dest},
                    {lfoP(k, LF_SYNC), sync}, {lfoP(k, LF_RESET), reset}}, l);
    }
    B &env(int e, int dest, int amt, int a, int d, int s, int r, int dly = 0, int rep = 0, int l = -1)
    {
        return set({{envP(e, E_DEST), dest}, {envP(e, E_AMT), amt}, {envP(e, E_ATT), a}, {envP(e, E_DEC), d},
                    {envP(e, E_SUS), s}, {envP(e, E_REL), r}, {envP(e, E_DEL), dly}, {envP(e, E_REP), rep}}, l);
    }
    B &mod(int k, int src, int amt, int dst, int l = -1)
    {
        return set({{modP(k, M_SRC), src}, {modP(k, M_AMT), amt}, {modP(k, M_DST), dst}}, l);
    }
    B &delay(int k, int time, int amt, int fb, int pan = 64, int filt = 127, int hp = 0, int sync = 0, int l = -1)
    {
        return set({{dlyP(k, D_TIME), time}, {dlyP(k, D_AMT), amt}, {dlyP(k, D_FB), fb}, {dlyP(k, D_PAN), pan},
                    {dlyP(k, D_FILT), filt}, {dlyP(k, D_MODE), hp}, {dlyP(k, D_SYNC), sync}}, l);
    }
    B &chr(int girth, int air, int hack, int dec, int drive, int l = -1)
    {
        return set({{L_GIRTH, girth}, {L_AIR, air}, {L_HACK, hack}, {L_DECIMATE, dec}, {L_DRIVE, drive}}, l);
    }
};

/* Delay time units (appendix C): 31 = 5.7 ms, 53 = 20 ms, 70 = 54 ms, 85 = 125 ms, 100 = 202 ms, 150 = 459 ms,
 * 200 = 717 ms. Envelope times: 40 = 16 ms, 60 = 90 ms, 80 = 0.5 s, 90 = 1.3 s, 100 = 3 s, 110 = 7 s.
 * LFO rates: 20 = 0.12 Hz, 40 = 0.45 Hz, 60 = 1.7 Hz, 75 = 4.8 Hz. LPF: 80 = 156 Hz, 100 = 494 Hz, 120 = 1.8 kHz,
 * 140 = 5.6 kHz. Oscillator pitch 36: the key; 24 an octave down, 48 up. */
enum { SAW = SH_SAW, PUL = SH_PULSE, TRI = SH_TRI, SIN = SH_SINE, RED = SH_RED, WHT = SH_WHITE, VIO = SH_VIOLET };
enum { TINES = SH_WAVE1, MELLOW, CHURCH, MUTED, NASAL, BOING, GOTHIC, AHHH, SHRILL, OHHHH, BUZZ, MEH };
enum { W_TINES, W_MELLOW, W_CHURCH, W_MUTED, W_NASAL, W_BOING, W_GOTHIC, W_AHHH, W_SHRILL, W_OHHHH, W_BUZZ, W_MEH };

/* a small room: four short delays, darkened, spread wide */
B &room(B &b, int size = 0, int amt = 34, int fb = 66, int l = -1)
{
    return b.delay(0, 36 + size, amt, fb, 12, 92, 0, 0, l).delay(1, 47 + size, amt, fb + 4, 116, 88, 0, 0, l)
        .delay(2, 57 + size, amt - 4, fb + 2, 30, 84, 0, 0, l).delay(3, 66 + size, amt - 6, fb - 4, 98, 80, 0, 0, l);
}

Program make(int i)
{
    switch (i) {
    case 0: {   /* the opener: wide, alive, a choir in the saws */
        B b("It's a Problem");
        b.osc(0, SAW, 18, 36, -7, 92).osc(1, SAW, -22, 36, 6, 92).osc(2, AHHH, -10, 24, 0, 70).wave(2, W_OHHHH, W_MEH)
            .osc(3, CHURCH, 0, 48, 3, 38).wave(3, W_MELLOW, W_GOTHIC);
        b.set({{L_SLOP, 34}, {L_SUB, 18}, {L_PAN_SPREAD, 110}});
        b.chr(46, 38, 0, 0, 14);
        b.lpf(112, 22, 34, 96, 102, 70, 98, 40, 20).vca(84, 90, 118, 96, 30);
        b.lfo(0, 34, LS_TRI, 26, MD_O1_SHAPE).lfo(1, 27, LS_TRI, 22, MD_O2_SHAPE).lfo(2, 18, LS_TRI, 30, MD_O3_SHAPE)
            .lfo(3, 66, LS_TRI, 0, MD_OALL_FREQ);
        b.mod(0, MS_MODWHEEL, 9, MD_LFO4_AMT).mod(1, MS_AFTERTOUCH, 30, MD_LPF_CUT).mod(2, MS_LFO3, 14, MD_LPF_CUT);
        b.set({{lfoP(3, LF_AMT), 0}});
        b.mod(3, MS_DC, 6, MD_LFO4_AMT);
        room(b, 2, 38, 74);
        b.set({{L_FB_AMT, 18}, {L_FB_TUNE, 24}, {L_PGM_VOL, 96}});
        return b.p;
    }
    case 1: {   /* GLASS CATHEDRAL: struck glass over an organ's ghost */
        B b("Glass Cathedral");
        b.osc(0, TINES, 0, 36, 0, 110).osc(1, SIN, 0, 55, 0, 0).osc(2, CHURCH, 20, 48, 4, 52).wave(2, W_CHURCH, W_SHRILL)
            .osc(3, SIN, -30, 60, -4, 26);
        b.set({{oscP(0, O_FM), 22}, {L_FM_MODE, 1}, {oscP(1, O_KEY), 1}, {L_PAN_SPREAD, 90}});
        b.chr(10, 62, 0, 0, 0);
        b.lpf(126, 8, 30, 0, 92, 40, 100, 64, 60).vca(0, 104, 40, 104, 70);
        b.env(0, MD_O1_FM, 60, 0, 78, 0, 78);
        b.lfo(0, 44, LS_TRI, 20, MD_O3_SHAPE).lfo(1, 72, LS_TRI, 4, MD_OALL_FREQ);
        b.mod(0, MS_VELOCITY, 40, MD_E3_AMT).mod(1, MS_MODWHEEL, 40, MD_O3_LEVEL);
        b.delay(0, 120, 34, 58, 8, 96).delay(1, 150, 30, 60, 120, 90).delay(2, 51, 30, 76, 40, 82).delay(3, 63, 28, 74, 88, 78);
        b.set({{L_PGM_VOL, 104}});
        return b.p;
    }
    case 2: {   /* NEON RAIN: a plucked wavetable arpeggio in a synced ping-pong */
        B b("Neon Rain");
        b.osc(0, BOING, 0, 36, 0, 127).wave(0, W_TINES, W_SHRILL).osc(1, PUL, -26, 48, 5, 100).osc(2, SIN, 0, 24, 0, 84);
        b.set({{L_ARP_ON, 1}, {L_ARP_MODE, AM_UPDOWN}, {L_ARP_RANGE, 1}, {L_DIVIDE, DV_16}, {L_BPM, 118}, {L_PAN_SPREAD, 70}});
        b.chr(30, 40, 0, 0, 10);
        b.lpf(110, 42, 60, 0, 72, 30, 66, 48, 40).vca(0, 84, 56, 74, 50);
        b.lfo(0, 6, LS_TRI, 60, MD_O1_SHAPE, 1).lfo(1, 30, LS_TRI, 40, MD_LPF_CUT);
        b.set({{lfoP(0, LF_FREQ), 8}});
        b.mod(0, MS_MODWHEEL, 60, MD_LPF_CUT).mod(1, MS_VELOCITY, 30, MD_O1_SHAPE);
        b.delay(0, 100, 52, 52, 0, 90, 0, 1).delay(1, 100, 46, 50, 127, 88, 0, 1);
        b.set({{dlyP(0, D_TIME), 165}, {dlyP(1, D_TIME), 145}});
        b.delay(2, 56, 26, 66, 40, 80).delay(3, 64, 26, 60, 90, 80);
        b.set({{L_PGM_VOL, 110}});
        return b.p;
    }
    case 3: {   /* TECTONIC: a DX-style FM bass with the Prophet's filter under it */
        B b("Tectonic FM Bass");
        b.osc(0, SIN, 0, 24, 0, 120).osc(1, SIN, 0, 36, 0, 0).osc(2, SAW, 0, 24, -6, 34).osc(3, SH_OFF, 0, 36, 0, 0);
        b.set({{oscP(0, O_FM), 56}, {L_FM_MODE, 1}, {L_SUB, 70}, {L_UNISON, 1}, {L_UNI_MODE, 0}, {L_KEY_ASSIGN, KA_LAST},
               {L_GLIDE, 1}, {L_GLIDE_MODE, GM_TIME_A}, {oscP(0, O_GLIDE), 40}, {oscP(1, O_GLIDE), 40}, {oscP(2, O_GLIDE), 40}});
        b.chr(70, 20, 0, 0, 40);
        b.lpf(96, 30, 52, 0, 62, 30, 50, 32, 60).vca(0, 90, 100, 44, 40);
        b.env(0, MD_O1_FM, 76, 0, 58, 10, 50);
        b.mod(0, MS_VELOCITY, 50, MD_E3_AMT).mod(1, MS_MODWHEEL, 50, MD_O1_FM).mod(2, MS_AFTERTOUCH, 24, MD_DRIVE);
        b.set({{L_PGM_VOL, 112}, {L_DIST, 14}});
        return b.p;
    }
    case 4: {   /* SYNC RAZOR: a screaming synced lead, all twelve voices in unison */
        B b("Sync Razor Lead");
        b.osc(0, SAW, 10, 48, 0, 104).osc(1, SAW, -20, 36, 4, 70).osc(2, PUL, 20, 24, -4, 30);
        b.set({{oscP(0, O_SYNC), 1}, {L_UNISON, 1}, {L_UNI_MODE, 1}, {L_UNI_DETUNE, 26}, {L_KEY_ASSIGN, KA_LAST},
               {L_GLIDE, 1}, {L_GLIDE_MODE, GM_RATE_A}, {L_PAN_SPREAD, 100}});
        for (int o = 0; o < 4; o++)
            b.set({{oscP(o, O_GLIDE), 52}});
        b.chr(30, 34, 0, 0, 40);
        b.lpf(124, 18, 30, 0, 80, 70, 70, 40, 30).vca(4, 80, 120, 66, 20);
        b.env(0, MD_O1_FREQ, 66, 0, 84, 30, 70);
        b.lfo(0, 74, LS_TRI, 6, MD_OALL_FREQ).mod(0, MS_MODWHEEL, 12, MD_LFO1_AMT).mod(1, MS_AFTERTOUCH, 40, MD_O1_FREQ);
        b.delay(0, 140, 34, 40, 18, 84).delay(1, 160, 30, 40, 110, 84);
        b.set({{L_PGM_VOL, 92}, {L_DIST, 10}});
        return b.p;
    }
    case 5: {   /* VOX: a choir that breathes, ahh to ohh */
        B b("Vox Humana 12");
        b.osc(0, AHHH, -20, 36, -5, 100).wave(0, W_OHHHH, W_MEH).osc(1, AHHH, 24, 36, 6, 96).wave(1, W_GOTHIC, W_OHHHH)
            .osc(2, OHHHH, 0, 24, 0, 60).wave(2, W_GOTHIC, W_AHHH).osc(3, WHT, -50, 36, 0, 8);
        b.set({{L_SLOP, 40}, {L_PAN_SPREAD, 120}});
        b.chr(36, 46, 0, 0, 6);
        b.lpf(132, 6, 0, 0, 0, 127, 0, 20).vca(92, 100, 120, 98, 20);
        b.lfo(0, 20, LS_TRI, 50, MD_O1_SHAPE).lfo(1, 26, LS_TRI, 44, MD_O2_SHAPE).lfo(2, 70, LS_TRI, 0, MD_OALL_FREQ, 0, 1)
            .lfo(3, 14, LS_TRI, 38, MD_O3_SHAPE);
        b.env(0, MD_LFO3_AMT, 10, 100, 0, 127, 40, 70);
        b.mod(0, MS_MODWHEEL, 12, MD_LFO3_AMT).mod(1, MS_AFTERTOUCH, 30, MD_AIR);
        room(b, 6, 40, 76);
        b.set({{L_PGM_VOL, 92}});
        return b.p;
    }
    case 6: {   /* FEEDBACK STRINGS: an ensemble, the loop tuned to the key singing inside it */
        B b("Feedback Strings");
        b.osc(0, SAW, 30, 36, -8, 96).osc(1, SAW, 34, 36, 8, 96).osc(2, SAW, 26, 48, 0, 48).osc(3, PUL, -40, 24, 2, 30);
        b.set({{L_SLOP, 46}, {L_PAN_SPREAD, 124}, {L_FB_AMT, 34}, {L_FB_TUNE, 48}, {L_HPF_CUT, 22}});
        b.chr(24, 54, 0, 0, 0);
        b.lpf(118, 14, 20, 60, 90, 90, 90, 48).vca(86, 96, 120, 96, 30);
        b.lfo(0, 58, LS_TRI, 16, MD_O1_SHAPE).lfo(1, 52, LS_TRI, 16, MD_O2_SHAPE).lfo(2, 68, LS_TRI, 3, MD_OALL_FREQ);
        b.lfo(3, 23, LS_TRI, 20, MD_FB_AMT);
        b.mod(0, MS_MODWHEEL, 50, MD_FB_AMT).mod(1, MS_AFTERTOUCH, 20, MD_LPF_CUT);
        b.delay(0, 52, 36, 20, 10).delay(1, 58, 34, 18, 118).delay(2, 64, 30, 50, 40, 80).delay(3, 71, 28, 52, 88, 76);
        b.mod(2, MS_LFO2, 12, MD_D1_TIME).mod(3, MS_LFO1, 12, MD_D2_TIME);
        b.set({{L_PGM_VOL, 94}});
        return b.p;
    }
    case 7: {   /* DARK MATTER: a drone from noise and a ringing loop */
        B b("Dark Matter Drone");
        b.osc(0, GOTHIC, -40, 12, 0, 96).wave(0, W_BUZZ, W_OHHHH).osc(1, RED, 30, 36, 0, 50).osc(2, SIN, 0, 0, 7, 70)
            .osc(3, NASAL, 30, 31, -3, 40).wave(3, W_MUTED, W_SHRILL);
        b.set({{oscP(2, O_AM), 60}, {L_FB_AMT, 66}, {L_FB_TUNE, 24}, {L_PAN_SPREAD, 127}, {L_SLOP, 60}});
        b.chr(80, 30, 8, 10, 30);
        b.lpf(98, 76, 20, 100, 110, 80, 110, 20).vca(100, 100, 127, 108);
        b.lfo(0, 6, LS_TRI, 70, MD_O1_SHAPE).lfo(1, 11, LS_RANDOM, 30, MD_LPF_CUT).lfo(2, 3, LS_TRI, 50, MD_O4_SHAPE)
            .lfo(3, 9, LS_TRI, 30, MD_FB_TUNE);
        b.set({{lfoP(1, LF_SLEW), 100}});
        b.mod(0, MS_MODWHEEL, 60, MD_DECIMATE).mod(1, MS_LFO1, 20, MD_FB_AMT);
        b.delay(0, 170, 40, 70, 0, 70).delay(1, 190, 40, 70, 127, 70).delay(2, 60, 30, 80, 40, 80).delay(3, 74, 30, 80, 90, 76);
        b.set({{L_PGM_VOL, 92}});
        return b.p;
    }
    case 8: {   /* BRASS SECTION: punchy, bright, a little dirty */
        B b("Brass Section 12");
        b.osc(0, SAW, 0, 36, -5, 104).osc(1, SAW, 10, 36, 5, 104).osc(2, PUL, -16, 24, 0, 46);
        b.set({{L_SLOP, 50}, {L_PAN_SPREAD, 80}});
        b.chr(50, 40, 0, 0, 34);
        b.lpf(96, 12, 52, 66, 82, 60, 76, 40, 40).vca(54, 80, 112, 74, 40);
        b.env(0, MD_OALL_FREQ, 8, 0, 62, 0, 60);
        b.lfo(0, 70, LS_TRI, 0, MD_OALL_FREQ).mod(0, MS_MODWHEEL, 10, MD_LFO1_AMT).mod(1, MS_AFTERTOUCH, 40, MD_LPF_CUT);
        room(b, 0, 26, 60);
        b.set({{L_PGM_VOL, 92}});
        return b.p;
    }
    case 9: {   /* HACK THE PLANET: a bass that falls apart on purpose */
        B b("Hack the Planet");
        b.osc(0, SAW, 30, 24, 0, 110).osc(1, PUL, 0, 24, 7, 80).osc(2, BUZZ, 0, 36, 0, 46).wave(2, W_NASAL, W_SHRILL);
        b.set({{L_SUB, 80}, {L_UNISON, 1}, {L_UNI_MODE, 1}, {L_UNI_DETUNE, 12}, {L_KEY_ASSIGN, KA_LAST_R}});
        b.chr(60, 10, 70, 60, 50);
        b.lpf(90, 40, 70, 0, 66, 30, 54, 30, 40).vca(0, 80, 100, 50, 40);
        b.env(0, MD_HACK, -60, 0, 70, 0, 60).env(1, MD_DECIMATE, -70, 0, 64, 0, 60);
        b.lfo(0, 6, LS_SQUARE, 40, MD_O3_SHAPE, 1).mod(0, MS_MODWHEEL, 60, MD_DECIMATE).mod(1, MS_AFTERTOUCH, 40, MD_HACK);
        b.set({{lfoP(0, LF_FREQ), 70}});
        b.set({{L_PGM_VOL, 84}, {L_DIST, 26}});
        return b.p;
    }
    case 10: {  /* CRYSTAL KEYS: an electric piano from FM and tines, the velocity in its bark */
        B b("Crystal Keys");
        b.osc(0, SIN, 0, 36, 0, 112).osc(1, SIN, 0, 36, 1, 0).osc(2, TINES, 0, 36, -3, 60).wave(2, W_MELLOW, W_TINES)
            .osc(3, SIN, 0, 84, 0, 0);
        b.set({{oscP(0, O_FM), 30}, {oscP(2, O_FM), 0}, {L_FM_MODE, 1}, {L_PAN_SPREAD, 50}});
        b.chr(30, 30, 0, 0, 12);
        b.lpf(136, 0, 0, 0, 0, 127, 0, 64).vca(0, 100, 0, 80, 90);
        b.set({{L_AENV_AMT, 70}});
        b.env(0, MD_O1_FM, 40, 0, 74, 10, 70).env(1, MD_O3_LEVEL, 40, 0, 50, 0, 40);
        b.mod(0, MS_VELOCITY, 70, MD_E3_AMT).mod(1, MS_VELOCITY, 50, MD_O3_SHAPE);
        b.lfo(0, 64, LS_TRI, 0, MD_PAN).mod(2, MS_MODWHEEL, 100, MD_LFO1_AMT);
        b.delay(0, 54, 30, 0, 14).delay(1, 61, 30, 0, 114).delay(2, 140, 18, 40, 40, 80).delay(3, 150, 18, 40, 90, 80);
        b.set({{L_PGM_VOL, 108}});
        return b.p;
    }
    case 11: {  /* ANALOG HEAVEN: the warm one, 2-pole, drifting */
        B b("Analog Heaven");
        b.osc(0, SAW, 12, 36, -6, 100).osc(1, PUL, -12, 36, 6, 86).osc(2, TRI, 20, 24, 0, 60);
        b.set({{L_SLOP, 70}, {L_PAN_SPREAD, 110}, {L_POLE4, 0}});
        b.chr(56, 20, 0, 0, 16);
        b.lpf(104, 40, 34, 90, 100, 60, 96, 30).vca(80, 96, 120, 94, 20);
        b.lfo(0, 30, LS_TRI, 40, MD_O2_SHAPE).lfo(1, 22, LS_TRI, 18, MD_LPF_CUT).lfo(2, 40, LS_TRI, 26, MD_O1_SHAPE);
        b.mod(0, MS_MODWHEEL, 40, MD_LPF_CUT).mod(1, MS_AFTERTOUCH, 24, MD_LPF_RES);
        room(b, 4, 34, 70);
        b.set({{L_PGM_VOL, 100}});
        return b.p;
    }
    case 12: {  /* PRESSURE COOKER: a lead that answers the fingers: aftertouch growls, the wheel sings */
        B b("Pressure Cooker");
        b.osc(0, NASAL, 0, 36, 0, 127).wave(0, W_MUTED, W_SHRILL).osc(1, SAW, -30, 36, 7, 110).osc(2, SIN, 0, 48, 0, 0);
        b.set({{oscP(1, O_FM), 0}, {L_UNISON, 1}, {L_UNI_MODE, 0}, {L_KEY_ASSIGN, KA_LAST}, {L_GLIDE, 1},
               {L_GLIDE_MODE, GM_RATE_A}, {oscP(0, O_GLIDE), 40}, {oscP(1, O_GLIDE), 40}});
        b.chr(40, 30, 0, 0, 44);
        b.lpf(114, 30, 40, 10, 80, 70, 70, 50, 30).vca(10, 80, 120, 70, 30);
        b.lfo(0, 76, LS_TRI, 0, MD_OALL_FREQ, 0, 1).env(0, MD_LFO1_AMT, 12, 90, 0, 127, 0, 80);
        b.mod(0, MS_AFTERTOUCH, 70, MD_O1_SHAPE).mod(1, MS_AFTERTOUCH, 34, MD_DRIVE).mod(2, MS_AFTERTOUCH, 30, MD_LPF_CUT)
            .mod(3, MS_MODWHEEL, 60, MD_O2_FM).mod(4, MS_SL1_POS, 60, MD_FB_AMT);
        b.set({{oscP(1, O_FM), 0}});
        b.delay(0, 150, 30, 50, 20, 80).delay(1, 175, 28, 50, 108, 76);
        b.set({{L_PGM_VOL, 98}, {L_DIST, 8}});
        return b.p;
    }
    case 13: {  /* RITUAL BELLS: inharmonic metal, struck and left to ring */
        B b("Ritual Bells");
        b.osc(0, SIN, 0, 36, 0, 110).osc(1, SIN, 0, 55, 18, 0).osc(2, TRI, 0, 48, 0, 50).osc(3, SIN, 0, 67, -14, 0);
        b.set({{oscP(0, O_FM), 44}, {oscP(2, O_FM), 34}, {oscP(2, O_AM), 40}, {L_FM_MODE, 1}, {L_PAN_SPREAD, 100}});
        b.chr(0, 50, 0, 0, 0);
        b.lpf(140, 0, 0, 0, 0, 127, 0, 64).vca(0, 110, 0, 110, 70);
        b.env(0, MD_OALL_FM, 40, 0, 96, 0, 96);
        b.mod(0, MS_VELOCITY, 40, MD_E3_AMT);
        b.delay(0, 110, 36, 60, 0, 90).delay(1, 125, 34, 60, 127, 88).delay(2, 45, 30, 84, 30, 80).delay(3, 56, 30, 84, 96, 78);
        b.set({{L_PGM_VOL, 104}});
        return b.p;
    }
    case 14: {  /* STARFIELD: a split: an FM pluck bass below, a glowing pad above */
        B b("Starfield Split");
        b.mode(LM_SPLIT, 55);
        b.osc(0, SIN, 0, 24, 0, 116, 0).osc(1, SIN, 0, 36, 0, 0, 0).osc(2, SAW, 0, 24, 0, 40, 0);
        b.set({{oscP(0, O_FM), 50}, {L_FM_MODE, 1}, {L_SUB, 60}}, 0);
        b.lpf(96, 34, 60, 0, 60, 30, 50, 32, 50, 0).vca(0, 84, 90, 50, 40, 0);
        b.env(0, MD_O1_FM, 60, 0, 56, 0, 50, 0, 0, 0);
        b.chr(60, 10, 0, 0, 30, 0);
        b.set({{L_PGM_VOL, 110}}, 0);
        b.osc(0, AHHH, 10, 36, -6, 90, 1).wave(0, W_CHURCH, W_OHHHH, 1).osc(1, SAW, 30, 36, 7, 70, 1)
            .osc(2, TINES, 0, 48, 0, 40, 1).wave(2, W_MELLOW, W_SHRILL, 1);
        b.set({{L_SLOP, 40}, {L_PAN_SPREAD, 120}}, 1);
        b.chr(30, 50, 0, 0, 0, 1);
        b.lpf(122, 10, 20, 90, 100, 90, 96, 40, 0, 1).vca(88, 90, 120, 96, 20, 1);
        b.lfo(0, 24, LS_TRI, 40, MD_O1_SHAPE, 0, 0, 1).lfo(1, 30, LS_TRI, 20, MD_O2_SHAPE, 0, 0, 1);
        room(b, 4, 38, 74, 1);
        b.set({{L_PGM_VOL, 88}}, 1);
        return b.p;
    }
    case 15: {  /* WOBBLE MONSTER: a synced LFO through the filter and the shape, with dirt */
        B b("Wobble Monster");
        b.osc(0, SAW, 0, 24, -4, 106).osc(1, SAW, 40, 24, 4, 90).osc(2, BUZZ, 0, 12, 0, 60).wave(2, W_NASAL, W_SHRILL);
        b.set({{L_SUB, 76}, {L_UNISON, 1}, {L_UNI_MODE, 1}, {L_UNI_DETUNE, 14}, {L_KEY_ASSIGN, KA_LAST}});
        b.chr(70, 10, 0, 0, 56);
        b.lpf(84, 70, 20, 0, 70, 60, 60, 30).vca(0, 80, 120, 50);
        b.lfo(0, 0, LS_TRI, 90, MD_LPF_CUT, 1, 1).lfo(1, 0, LS_TRI, 60, MD_O3_SHAPE, 1, 1);
        b.set({{lfoP(0, LF_FREQ), 80}, {lfoP(1, LF_FREQ), 80}});
        b.mod(0, MS_MODWHEEL, -50, MD_LFO1_FREQ).mod(1, MS_MODWHEEL, -50, MD_LFO2_FREQ).mod(2, MS_AFTERTOUCH, 40, MD_DRIVE);
        b.set({{L_PGM_VOL, 80}, {L_DIST, 36}});
        return b.p;
    }
    case 16: {  /* CHIMERA: a stack: a pad in A, breath and shimmer in B */
        B b("Chimera Stack");
        b.mode(LM_STACK);
        b.osc(0, MELLOW, 20, 36, -5, 100, 0).wave(0, W_CHURCH, W_TINES, 0).osc(1, SAW, 30, 36, 6, 80, 0).osc(2, TRI, 0, 24, 0, 50, 0);
        b.set({{L_SLOP, 40}, {L_PAN_SPREAD, 100}}, 0);
        b.chr(44, 30, 0, 0, 10, 0);
        b.lpf(112, 20, 30, 90, 96, 80, 96, 40, 0, 0).vca(80, 90, 120, 96, 20, 0);
        b.lfo(0, 28, LS_TRI, 40, MD_O1_SHAPE, 0, 0, 0);
        room(b, 2, 34, 70, 0);
        b.set({{L_PGM_VOL, 92}}, 0);
        b.osc(0, WHT, 30, 36, 0, 60, 1).osc(1, SHRILL, 0, 60, 0, 50, 1).wave(1, W_TINES, W_AHHH, 1).osc(2, SIN, 0, 48, 0, 0, 1);
        b.set({{L_HPF_CUT, 50}, {L_HPF_RES, 40}, {L_PAN_SPREAD, 127}, {L_FB_AMT, 40}, {L_FB_TUNE, 48}}, 1);
        b.chr(0, 80, 0, 0, 0, 1);
        b.lpf(128, 50, 0, 0, 0, 127, 0, 64, 0, 1).vca(100, 100, 100, 104, 0, 1);
        b.lfo(0, 16, LS_TRI, 60, MD_O2_SHAPE, 0, 0, 1).lfo(1, 20, LS_TRI, 40, MD_HPF_CUT, 0, 0, 1);
        b.delay(0, 140, 50, 70, 0, 80, 0, 0, 1).delay(1, 160, 50, 70, 127, 76, 0, 0, 1);
        b.set({{L_PGM_VOL, 70}}, 1);
        return b.p;
    }
    case 17: {  /* RUBBER BASS: the squelch: four poles, resonance, a short envelope */
        B b("Rubber Bass");
        b.osc(0, SAW, 0, 24, 0, 110).osc(1, PUL, -20, 24, 3, 70);
        b.set({{L_SUB, 90}, {L_UNISON, 1}, {L_UNI_MODE, 0}, {L_KEY_ASSIGN, KA_LAST_R}, {L_GLIDE, 1},
               {L_GLIDE_MODE, GM_RATE_A}, {oscP(0, O_GLIDE), 34}, {oscP(1, O_GLIDE), 34}});
        b.chr(60, 0, 0, 0, 24);
        b.lpf(70, 92, 76, 0, 64, 12, 56, 40, 50).vca(0, 76, 100, 44, 30);
        b.mod(0, MS_MODWHEEL, 40, MD_LPF_RES).mod(1, MS_AFTERTOUCH, 30, MD_LPF_CUT);
        b.set({{L_PGM_VOL, 100}, {L_DIST, 10}});
        return b.p;
    }
    case 18: {  /* SHIMMER COMB: plucks through flanging delays and a high, ringing loop */
        B b("Shimmer Comb");
        b.osc(0, TRI, 30, 36, 0, 100).osc(1, TINES, 0, 48, 4, 70).wave(1, W_BOING, W_SHRILL).osc(2, VIO, 0, 36, 0, 10);
        b.set({{L_FB_AMT, -60}, {L_FB_TUNE, 43}, {L_PAN_SPREAD, 110}});
        b.chr(0, 70, 0, 0, 0);
        b.lpf(120, 30, 40, 0, 78, 0, 78, 64, 40).vca(0, 96, 0, 96, 60);
        b.delay(0, 20, 50, 90, 0, 20, 1).delay(1, 26, 50, 90, 127, 26, 1).delay(2, 130, 34, 64, 30, 80).delay(3, 160, 34, 64, 98, 80);
        b.lfo(0, 14, LS_TRI, 14, MD_D1_TIME).lfo(1, 17, LS_TRI, 14, MD_D2_TIME);
        b.mod(0, MS_MODWHEEL, 50, MD_FB_AMT).mod(1, MS_VELOCITY, 30, MD_LPF_CUT);
        b.set({{L_PGM_VOL, 104}});
        return b.p;
    }
    default: {  /* SUNRISE SWEEP: a repeating envelope sweeps the pulses open, slower and slower */
        B b("Sunrise Sweep");
        b.osc(0, PUL, -30, 36, -6, 96).osc(1, PUL, 30, 36, 6, 96).osc(2, SAW, 0, 48, 0, 40).osc(3, MELLOW, 0, 24, 0, 60)
            .wave(3, W_GOTHIC, W_CHURCH);
        b.set({{L_SLOP, 40}, {L_PAN_SPREAD, 120}});
        b.chr(40, 50, 0, 0, 10);
        b.lpf(96, 40, 40, 100, 104, 70, 100, 40).vca(90, 96, 120, 100, 20);
        b.env(1, MD_LPF_CUT, 40, 84, 90, 0, 90, 0, 1);
        b.lfo(0, 36, LS_TRI, 60, MD_O1_SHAPE).lfo(1, 40, LS_TRI, 60, MD_O2_SHAPE).lfo(2, 16, LS_TRI, 20, MD_E4_ATT);
        b.mod(0, MS_MODWHEEL, 40, MD_E4_AMT).mod(1, MS_AFTERTOUCH, 30, MD_LPF_RES);
        room(b, 4, 36, 72);
        b.delay(0, 100, 34, 50, 10, 80, 0, 1);
        b.set({{dlyP(0, D_TIME), 165}});
        b.set({{L_PGM_VOL, 92}});
        return b.p;
    }
    }
}
/* each program's level, evened out (dB): measured from a phrase of low note, chord and melody (tools/levels) */
const float TRIM_DB[NLEGACY] = {-1.8f, -2.2f, 5.0f, 1.0f, 2.4f, -0.7f, -0.9f, -1.2f, -4.3f, -3.6f, -2.4f, -5.4f, 6.0f, 0.4f, -0.5f, -3.0f, 0.6f, 2.3f, -2.5f, 2.2f};

Program trimmed(int i)
{
    Program p = make(i);
    float g = std::pow(10.0f, TRIM_DB[i] / 20.0f);
    for (int l = 0; l < 2; l++) {
        float v = (float)p.layer[l][L_PGM_VOL] * g;
        if (v > 127.0f) {
            p.layer[l][L_LAYER_VOL] = (int16_t)std::min(127.0f, std::round((float)p.layer[l][L_LAYER_VOL] * v / 127.0f));
            v = 127.0f;
        }
        p.layer[l][L_PGM_VOL] = (int16_t)std::round(v);
        p.layer[l][L_FENV_AMT] = (int16_t)swtd_reach_upgrade(&ENV_REACH, (float)p.layer[l][L_FENV_AMT]);   /* (made with the envelope's shorter reach: the same sound on the longer one) */
    }
    return p;
}
} // namespace

const Program LEGACY[NLEGACY] = {trimmed(0),  trimmed(1),  trimmed(2),  trimmed(3),  trimmed(4),  trimmed(5),  trimmed(6),
                                   trimmed(7),  trimmed(8),  trimmed(9),  trimmed(10), trimmed(11), trimmed(12), trimmed(13),
                                   trimmed(14), trimmed(15), trimmed(16), trimmed(17), trimmed(18), trimmed(19)};

namespace
{
Program initPatch()
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    return p;
}
} // namespace
/* the three to learn from (Analog Heaven (pad), Brass Section 12 (poly), Tectonic FM Bass (bass)): picked from the bank, which LEGACY still holds whole */
const Program FACTORY[NFACTORY] = {initPatch(), LEGACY[11], LEGACY[8], LEGACY[3]};
} // namespace pt
