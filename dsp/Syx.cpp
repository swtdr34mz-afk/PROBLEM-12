/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "Syx.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace pt
{
namespace
{
constexpr uint8_t DSI = 0x01, P12 = 0x2A, P12_MODULE = 0x2B, PROG_DATA = 0x02, EDIT_DATA = 0x03;
constexpr int RAW = 1024, PACKED = 1171, LAYER_B = 512, NAME_AT = 402;

int clampTo(int p, int v) { return std::max(LAYER[p].lo, std::min(LAYER[p].hi, v)); }

/* Where the Prophet 12 keeps a layer's parameters in its 512 bytes. NOT at their NRPN numbers: grouped by kind,
 * the four oscillators' (or delays', LFOs', envelopes', the 16 slots') values side by side. Read off the
 * factory banks (P12_Programs_v1.1c.syx, 396 programs) against the NRPN list's ranges and the programs' names. */
enum : int {
    O_PITCH_AT = 0, O_FINE_AT = 4, O_LEVEL_AT = 8, O_SHAPE_AT = 12, O_WAVEL_AT = 16, O_WAVER_AT = 20, O_SHMOD_AT = 28,
    O_FM_AT = 32, O_AM_AT = 36, SUB_AT = 40, O_SLOP_AT = 44, O_GLIDE_AT = 48, O_SYNC_AT = 52, O_KEY_AT = 56, O_RESET_AT = 60,
    GLIDE_MODE_AT = 72, GLIDE_AT = 73, PB_UP_AT = 74, PB_DOWN_AT = 75, AIR_AT = 76, GIRTH_AT = 77, HACK_AT = 78,
    DECIMATE_AT = 79, DRIVE_AT = 80, CUTOFF_AT = 85, RESO_AT = 86, KEYAMT_AT = 87, POLE4_AT = 88, HPF_CUT_AT = 89,
    HPF_RES_AT = 90, HPF_KEY_AT = 91, PAN_SPREAD_AT = 92, VOICE_VOL_AT = 93, FB_AMT_AT = 94, FB_TUNE_AT = 95,
    D_TIME_AT = 96, D_SYNCSET_AT = 100, D_AMT_AT = 104, D_FB_AT = 108, D_SYNC_AT = 112, D_LP_AT = 116, D_HP_AT = 120,
    D_MODE_AT = 124, LF_FREQ_AT = 128, LF_SYNCSET_AT = 132, LF_SHAPE_AT = 136, LF_AMT_AT = 140, LF_DEST_AT = 144,
    LF_SYNC_AT = 148, LF_RESET_AT = 152, LF_SLEW_AT = 156, LF_PHASE_AT = 160, D_PAN_AT = 164,
    /* the envelopes, four side by side: LPF, VCA, 3, 4 */
    E_AMT_AT = 168, E_VEL_AT = 172, E_DEL_AT = 176, E_ATT_AT = 180, E_DEC_AT = 184, E_SUS_AT = 188, E_REL_AT = 192,
    E_DEST_AT = 196 /* (3 and 4 only) */, E_REP_AT = 198,
    M_SRC_AT = 206, M_AMT_AT = 222, M_DST_AT = 238, DIST_AT = 254, BPM_AT = 256, UNISON_AT = 257, UNI_DETUNE_AT = 258,
    UNI_MODE_AT = 259, KEY_ASSIGN_AT = 260, ARP_MODE_AT = 294, ARP_RANGE_AT = 295, ARP_ON_AT = 296, ARP_LATCH_AT = 297,
    DIVIDE_AT = 298, ARP_REPEAT_AT = 299, NAME_AT_ = 402, SPLIT_AT = 424, AB_MODE_AT = 425
};

/* the parameters that go across as they are, or with an offset (ours = theirs + add) */
struct Map {
    int at, param, add;
};
std::vector<Map> directMap()
{
    std::vector<Map> m;
    for (int o = 0; o < 4; o++) {
        m.push_back({O_PITCH_AT + o, oscP(o, O_PITCH), 0});
        m.push_back({O_FINE_AT + o, oscP(o, O_FINE), -50});
        m.push_back({O_LEVEL_AT + o, oscP(o, O_LEVEL), 0});
        m.push_back({O_SHAPE_AT + o, oscP(o, O_SHAPE), 0});
        m.push_back({O_SHMOD_AT + o, oscP(o, O_SHMOD), -64});
        m.push_back({O_WAVEL_AT + o, oscP(o, O_WAVEL), 0});
        m.push_back({O_WAVER_AT + o, oscP(o, O_WAVER), 0});
        m.push_back({O_GLIDE_AT + o, oscP(o, O_GLIDE), 0});
        m.push_back({O_SYNC_AT + o, oscP(o, O_SYNC), 0});
        m.push_back({O_KEY_AT + o, oscP(o, O_KEY), 0});
        m.push_back({O_RESET_AT + o, oscP(o, O_RESET), 0});
    }
    const Map rest[] = {
        {SUB_AT, L_SUB, 0}, {GLIDE_MODE_AT, L_GLIDE_MODE, 0}, {GLIDE_AT, L_GLIDE, 0}, {PB_UP_AT, L_PB_UP, 0},
        {PB_DOWN_AT, L_PB_DOWN, 0}, {AIR_AT, L_AIR, 0}, {GIRTH_AT, L_GIRTH, 0}, {HACK_AT, L_HACK, 0},
        {DECIMATE_AT, L_DECIMATE, 0}, {DRIVE_AT, L_DRIVE, 0}, {CUTOFF_AT, L_CUTOFF, 0}, {RESO_AT, L_RESO, 0},
        {KEYAMT_AT, L_KEYAMT, 0}, {POLE4_AT, L_POLE4, 0}, {HPF_CUT_AT, L_HPF_CUT, 0}, {HPF_RES_AT, L_HPF_RES, 0},
        {HPF_KEY_AT, L_HPF_KEY, 0}, {PAN_SPREAD_AT, L_PAN_SPREAD, 0}, {VOICE_VOL_AT, L_PGM_VOL, 0},
        {FB_AMT_AT, L_FB_AMT, -127}, {FB_TUNE_AT, L_FB_TUNE, 0}, {DIST_AT, L_DIST, 0}, {BPM_AT, L_BPM, 0},
        {UNISON_AT, L_UNISON, 0}, {UNI_DETUNE_AT, L_UNI_DETUNE, 0}, {UNI_MODE_AT, L_UNI_MODE, 0},
        {KEY_ASSIGN_AT, L_KEY_ASSIGN, 0}, {ARP_ON_AT, L_ARP_ON, 0}, {ARP_MODE_AT, L_ARP_MODE, 0},
        {ARP_RANGE_AT, L_ARP_RANGE, 0}, {DIVIDE_AT, L_DIVIDE, 0}, {ARP_REPEAT_AT, L_ARP_REPEAT, 0},
        {ARP_LATCH_AT, L_ARP_LATCH, 0},
    };
    for (auto &r : rest)
        m.push_back(r);
    /* the envelopes: LPF, VCA, 3, 4 */
    const int AMT[4] = {L_FENV_AMT, L_AENV_AMT, envP(0, E_AMT), envP(1, E_AMT)};
    const int VEL[4] = {L_FVEL, L_AVEL, envP(0, E_VEL), envP(1, E_VEL)};
    const int DEL[4] = {L_FDEL, L_ADEL, envP(0, E_DEL), envP(1, E_DEL)};
    const int ATT[4] = {L_FATT, L_AATT, envP(0, E_ATT), envP(1, E_ATT)};
    const int DEC[4] = {L_FDEC, L_ADEC, envP(0, E_DEC), envP(1, E_DEC)};
    const int SUS[4] = {L_FSUS, L_ASUS, envP(0, E_SUS), envP(1, E_SUS)};
    const int REL[4] = {L_FREL, L_AREL, envP(0, E_REL), envP(1, E_REL)};
    const int REP[4] = {L_FREP, L_AREP, envP(0, E_REP), envP(1, E_REP)};
    for (int i = 0; i < 4; i++) {
        m.push_back({E_AMT_AT + i, AMT[i], i == 1 ? 0 : -127});   /* (the VCA's 0..127, the others' -127..127) */
        m.push_back({E_VEL_AT + i, VEL[i], 0});
        m.push_back({E_DEL_AT + i, DEL[i], 0});
        m.push_back({E_ATT_AT + i, ATT[i], 0});
        m.push_back({E_DEC_AT + i, DEC[i], 0});
        m.push_back({E_SUS_AT + i, SUS[i], 0});
        m.push_back({E_REL_AT + i, REL[i], 0});
        m.push_back({E_REP_AT + i, REP[i], 0});
    }
    m.push_back({E_DEST_AT + 0, envP(0, E_DEST), 0});
    m.push_back({E_DEST_AT + 1, envP(1, E_DEST), 0});
    for (int k = 0; k < 4; k++) {
        m.push_back({LF_SHAPE_AT + k, lfoP(k, LF_SHAPE), 0});
        m.push_back({LF_AMT_AT + k, lfoP(k, LF_AMT), 0});
        m.push_back({LF_SLEW_AT + k, lfoP(k, LF_SLEW), 0});
        m.push_back({LF_PHASE_AT + k, lfoP(k, LF_PHASE), 0});
        m.push_back({LF_RESET_AT + k, lfoP(k, LF_RESET), 0});
        m.push_back({LF_DEST_AT + k, lfoP(k, LF_DEST), 0});
    }
    for (int d = 0; d < 4; d++) {
        m.push_back({D_AMT_AT + d, dlyP(d, D_AMT), 0});
        m.push_back({D_FB_AT + d, dlyP(d, D_FB), 0});
    }
    for (int s = 0; s < 16; s++) {
        m.push_back({M_SRC_AT + s, modP(s, M_SRC), 0});
        m.push_back({M_AMT_AT + s, modP(s, M_AMT), -127});
        m.push_back({M_DST_AT + s, modP(s, M_DST), 0});
    }
    return m;
}
const std::vector<Map> &MAP()
{
    static const std::vector<Map> m = directMap();
    return m;
}

/* Destinations: the Prophet 12 numbers them as its manual lists them (Off, the oscillators, Air .. Drive, the filters ..
 * Mod 16 Amount: 0..97); OS 1.4's Slop came after those (98, the guess for its place). PROBLEM 12 keeps "Osc All Slop"
 * after "Osc All AM" (25), so from Air on every value is one higher here. */
int destIn(int v) { return v <= 24 ? v : v <= 97 ? v + 1 : v == 98 ? 25 : 0; }
int destOut(int d) { return d <= 24 ? d : d == 25 ? 98 : d - 1; }
template <class F> void eachDest(F f)
{
    f(E_DEST_AT + 0, envP(0, E_DEST));
    f(E_DEST_AT + 1, envP(1, E_DEST));
    for (int k = 0; k < 4; k++)
        f(LF_DEST_AT + k, lfoP(k, LF_DEST));
    for (int s = 0; s < 16; s++)
        f(M_DST_AT + s, modP(s, M_DST));
}

void rawToLayer(const uint8_t *r, int16_t *L)
{
    layerInit(L);
    for (auto &m : MAP())
        L[m.param] = (int16_t)clampTo(m.param, (int)r[m.at] + m.add);
    eachDest([&](int at, int prm) { L[prm] = (int16_t)clampTo(prm, destIn(r[at])); });
    int slop = 0;
    for (int o = 0; o < 4; o++) {                              /* FM and AM: 0..255 there, 0..127 here */
        L[oscP(o, O_FM)] = (int16_t)clampTo(oscP(o, O_FM), r[O_FM_AT + o] >> 1);
        L[oscP(o, O_AM)] = (int16_t)clampTo(oscP(o, O_AM), r[O_AM_AT + o] >> 1);
        slop = std::max(slop, (int)r[O_SLOP_AT + o]);          /* (slop: one for each oscillator there, one for all here) */
    }
    L[L_SLOP] = (int16_t)clampTo(L_SLOP, slop);
    for (int k = 0; k < 4; k++) {                              /* LFO: a rate 0..255, or a note value when synced */
        bool sync = r[LF_SYNC_AT + k] != 0;
        int note = NLFOSYNC - 1 - std::min((int)r[LF_SYNCSET_AT + k], NLFOSYNC - 1);   /* (their list runs fast to slow) */
        L[lfoP(k, LF_SYNC)] = sync ? 1 : 0;
        L[lfoP(k, LF_FREQ)] = (int16_t)clampTo(lfoP(k, LF_FREQ), sync ? note * 8 + 4 : r[LF_FREQ_AT + k] >> 1);
    }
    /* the delays' filters and places came with OS 1.3: older programs keep zeros in all of them (open, the middle) */
    bool old = true;
    for (int i = D_LP_AT; i < D_LP_AT + 12; i++)
        old &= r[i] == 0;
    for (int d = 0; d < 4; d++)
        old &= r[D_PAN_AT + d] == 0;
    for (int d = 0; d < 4; d++) {                              /* delay: a time 0..255, or a note value when synced */
        bool sync = r[D_SYNC_AT + d] != 0;
        L[dlyP(d, D_SYNC)] = sync ? 1 : 0;
        L[dlyP(d, D_TIME)] = (int16_t)clampTo(dlyP(d, D_TIME), sync ? std::min((int)r[D_SYNCSET_AT + d], NDLYSYNC - 1) * 256 / NDLYSYNC + 10
                                                                    : r[D_TIME_AT + d]);
        int lp = r[D_LP_AT + d], hp = r[D_HP_AT + d], mode = r[D_MODE_AT + d] ? 1 : 0;
        L[dlyP(d, D_MODE)] = (int16_t)mode;
        L[dlyP(d, D_FILT)] = (int16_t)clampTo(dlyP(d, D_FILT), old ? 127 : mode ? hp : lp);
        L[dlyP(d, D_PAN)] = (int16_t)clampTo(dlyP(d, D_PAN), old ? 64 : r[D_PAN_AT + d]);
    }
}

void layerToRaw(const int16_t *L, uint8_t *r)
{
    auto put = [r](int at, int v) { r[at] = (uint8_t)std::max(0, std::min(255, v)); };
    for (auto &m : MAP())
        put(m.at, L[m.param] - m.add);
    eachDest([&](int at, int prm) { put(at, destOut(L[prm])); });
    for (int o = 0; o < 4; o++) {
        put(O_FM_AT + o, L[oscP(o, O_FM)] * 2);
        put(O_AM_AT + o, L[oscP(o, O_AM)] * 2);
        put(O_SLOP_AT + o, L[L_SLOP]);
    }
    for (int k = 0; k < 4; k++) {
        bool sync = L[lfoP(k, LF_SYNC)] != 0;
        put(LF_FREQ_AT + k, L[lfoP(k, LF_FREQ)] * 2);
        put(LF_SYNCSET_AT + k, NLFOSYNC - 1 - lfoSyncIndex(L[lfoP(k, LF_FREQ)]));
        put(LF_SYNC_AT + k, sync ? 1 : 0);
    }
    for (int d = 0; d < 4; d++) {
        bool sync = L[dlyP(d, D_SYNC)] != 0;
        put(D_TIME_AT + d, L[dlyP(d, D_TIME)]);
        put(D_SYNCSET_AT + d, dlySyncIndex(L[dlyP(d, D_TIME)]));
        put(D_SYNC_AT + d, sync ? 1 : 0);
        bool hp = L[dlyP(d, D_MODE)] != 0;
        put(D_LP_AT + d, hp ? 127 : L[dlyP(d, D_FILT)]);
        put(D_HP_AT + d, hp ? L[dlyP(d, D_FILT)] : 0);
        put(D_MODE_AT + d, hp ? 1 : 0);
        put(D_PAN_AT + d, L[dlyP(d, D_PAN)]);
    }
}

/* 7-in-8 packing */
size_t unpack(const uint8_t *in, size_t n, uint8_t *out, size_t outMax)
{
    size_t o = 0;
    for (size_t i = 0; i < n && o < outMax; i += 8) {
        uint8_t top = in[i];
        for (int k = 0; k < 7 && i + 1 + (size_t)k < n && o < outMax; k++)
            out[o++] = (uint8_t)((in[i + 1 + (size_t)k] & 0x7f) | (((top >> k) & 1) << 7));
    }
    return o;
}
void pack(const uint8_t *in, size_t n, std::vector<uint8_t> &out)
{
    for (size_t i = 0; i < n; i += 7) {
        size_t k = std::min<size_t>(7, n - i);
        uint8_t top = 0;
        for (size_t j = 0; j < k; j++)
            top |= (uint8_t)(((in[i + j] >> 7) & 1) << j);
        out.push_back(top);
        for (size_t j = 0; j < k; j++)
            out.push_back((uint8_t)(in[i + j] & 0x7f));
    }
}
} // namespace

void rawToProgram(const uint8_t raw[1024], Program &p)
{
    programInit(p);
    rawToLayer(raw, p.layer[0]);
    rawToLayer(raw + LAYER_B, p.layer[1]);
    /* the name: printable characters, the spaces at its end gone */
    char name[NAME_LEN] = {};
    int n = 0;
    for (int i = 0; i < 20 && n < NAME_LEN - 1; i++) {
        uint8_t c = raw[NAME_AT + i];
        if (c == 0)
            break;
        name[n++] = (c >= 32 && c < 127) ? (char)c : ' ';
    }
    while (n > 0 && name[n - 1] == ' ')
        name[--n] = 0;
    std::snprintf(p.name, NAME_LEN, "%s", n > 0 ? name : "P12 Program");
    p.prog[G_SPLIT_POINT] = (int16_t)std::min(127, (int)raw[SPLIT_AT]);
    int mode = raw[AB_MODE_AT];                                /* 0 normal, 1 stack, 2 split (not the NRPN's order) */
    p.prog[G_LAYER_MODE] = (int16_t)(mode == 1 ? LM_STACK : mode == 2 ? LM_SPLIT : LM_SINGLE);
    p.prog[G_EDIT_B] = 0;
}

void programToRaw(const Program &p, uint8_t raw[1024])
{
    std::memset(raw, 0, RAW);
    layerToRaw(p.layer[0], raw);
    layerToRaw(p.layer[1], raw + LAYER_B);
    for (int half = 0; half < 2; half++)
        for (int i = 0; i < 20; i++) {
            char c = i < NAME_LEN && p.name[i] ? p.name[i] : ' ';
            if (std::strlen(p.name) <= (size_t)i)
                c = ' ';
            raw[half * LAYER_B + NAME_AT + i] = (uint8_t)((c >= 32 && c < 127) ? c : ' ');
        }
    for (int half = 0; half < 2; half++) {                     /* (kept in both layers' parts, as the hardware does) */
        raw[half * LAYER_B + SPLIT_AT] = (uint8_t)std::max(0, std::min(127, (int)p.prog[G_SPLIT_POINT]));
        int lm = p.prog[G_LAYER_MODE];
        raw[half * LAYER_B + AB_MODE_AT] = (uint8_t)(lm == LM_STACK ? 1 : lm == LM_SPLIT ? 2 : 0);
    }
}

int sysexToPrograms(const uint8_t *d, size_t size, std::vector<Program> &out, std::vector<int> *banks)
{
    int found = 0;
    for (size_t i = 0; i < size; i++) {
        if (d[i] != 0xF0)
            continue;
        size_t end = i + 1;
        while (end < size && d[end] != 0xF7 && d[end] != 0xF0)
            end++;
        if (end >= size || d[end] != 0xF7) {
            i = end - 1;
            continue;
        }
        /* F0 01 2A 02 bank prog <data> F7, or F0 01 2A 03 <data> F7 */
        if (end - i > 4 && d[i + 1] == DSI && (d[i + 2] == P12 || d[i + 2] == P12_MODULE) && (d[i + 3] == PROG_DATA || d[i + 3] == EDIT_DATA)) {
            size_t at = i + (d[i + 3] == PROG_DATA ? 6 : 4);
            if (end > at && end - at >= (size_t)PACKED - 8) {   /* (a few bytes short: still read what is there) */
                uint8_t raw[RAW] = {};
                unpack(d + at, std::min<size_t>(end - at, PACKED), raw, RAW);
                Program p;
                rawToProgram(raw, p);
                out.push_back(p);
                if (banks)
                    banks->push_back(d[i + 3] == PROG_DATA ? (d[i + 4] & 7) : -1);
                found++;
            }
        }
        i = end;
    }
    return found;
}

std::vector<uint8_t> programToSysex(const Program &p, bool editBuffer, int bank, int program)
{
    uint8_t raw[RAW];
    programToRaw(p, raw);
    std::vector<uint8_t> s{0xF0, DSI, P12, editBuffer ? EDIT_DATA : PROG_DATA};
    if (!editBuffer) {
        s.push_back((uint8_t)std::max(0, std::min(7, bank)));
        s.push_back((uint8_t)std::max(0, std::min(98, program)));
    }
    pack(raw, RAW, s);
    s.push_back(0xF7);
    return s;
}
} // namespace pt
