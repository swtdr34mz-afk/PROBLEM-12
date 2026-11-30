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
constexpr uint8_t DSI = 0x01, P12 = 0x2A, PROG_DATA = 0x02, EDIT_DATA = 0x03;
constexpr int RAW = 1024, PACKED = 1171, LAYER_B = 512, NAME_AT = 480;

int clampTo(int p, int v) { return std::max(LAYER[p].lo, std::min(LAYER[p].hi, v)); }

/* the parameters that go across as they are, or with an offset (ours = theirs + add) */
struct Map {
    int nrpn, param, add;
};
std::vector<Map> directMap()
{
    std::vector<Map> m;
    for (int o = 0; o < 4; o++) {
        int b = 18 * o;
        m.push_back({b + 0, oscP(o, O_PITCH), 0});
        m.push_back({b + 1, oscP(o, O_FINE), -50});
        m.push_back({b + 2, oscP(o, O_LEVEL), 0});
        m.push_back({b + 3, oscP(o, O_SHAPE), 0});
        m.push_back({b + 4, oscP(o, O_SHMOD), -64});
        m.push_back({b + 5, oscP(o, O_WAVEL), 0});
        m.push_back({b + 6, oscP(o, O_WAVER), 0});
        m.push_back({b + 10, oscP(o, O_GLIDE), 0});
        m.push_back({b + 11, oscP(o, O_SYNC), 0});
        m.push_back({b + 12, oscP(o, O_KEY), 0});
        m.push_back({b + 13, oscP(o, O_RESET), 0});
    }
    const Map rest[] = {
        {72, L_SUB, 0}, {73, L_GLIDE_MODE, 0}, {74, L_GLIDE, 0}, {75, L_PB_UP, 0}, {76, L_PB_DOWN, 0},
        {80, L_AIR, 0}, {81, L_GIRTH, 0}, {82, L_HACK, 0}, {83, L_DECIMATE, 0}, {84, L_DRIVE, 0},
        {90, L_CUTOFF, 0}, {91, L_RESO, 0}, {92, L_KEYAMT, 0}, {93, L_POLE4, 0},
        {94, L_HPF_CUT, 0}, {95, L_HPF_RES, 0}, {96, L_HPF_KEY, 0},
        {97, L_FB_AMT, -127}, {98, L_FB_TUNE, 0}, {99, L_PGM_VOL, 0}, {100, L_PAN_SPREAD, 0}, {101, L_DIST, 0},
        {103, L_AENV_AMT, 0}, {104, L_AVEL, 0}, {105, L_ADEL, 0}, {106, L_AATT, 0}, {107, L_ADEC, 0}, {108, L_ASUS, 0},
        {109, L_AREL, 0}, {110, L_AREP, 0},
        {114, L_FENV_AMT, -127}, {115, L_FVEL, 0}, {116, L_FDEL, 0}, {117, L_FATT, 0}, {118, L_FDEC, 0}, {119, L_FSUS, 0},
        {120, L_FREL, 0}, {121, L_FREP, 0},
        {283, L_UNISON, 0}, {284, L_UNI_DETUNE, 0}, {285, L_UNI_MODE, 0}, {286, L_KEY_ASSIGN, 0},
        {289, L_ARP_ON, 0}, {290, L_ARP_MODE, 0}, {291, L_ARP_RANGE, 0}, {292, L_DIVIDE, 0}, {293, L_ARP_REPEAT, 0},
        {294, L_ARP_LATCH, 0}, {296, L_BPM, 0},
    };
    for (auto &r : rest)
        m.push_back(r);
    for (int e = 0; e < 2; e++) {
        int b = 125 + 11 * e;
        m.push_back({b + 0, envP(e, E_AMT), -127});
        m.push_back({b + 1, envP(e, E_VEL), 0});
        m.push_back({b + 2, envP(e, E_DEL), 0});
        m.push_back({b + 3, envP(e, E_ATT), 0});
        m.push_back({b + 4, envP(e, E_DEC), 0});
        m.push_back({b + 5, envP(e, E_SUS), 0});
        m.push_back({b + 6, envP(e, E_REL), 0});
        m.push_back({b + 7, envP(e, E_REP), 0});
        m.push_back({b + 8, envP(e, E_DEST), 0});
    }
    for (int k = 0; k < 4; k++) {
        int b = 147 + 10 * k;
        m.push_back({b + 3, lfoP(k, LF_SHAPE), 0});
        m.push_back({b + 4, lfoP(k, LF_AMT), 0});
        m.push_back({b + 5, lfoP(k, LF_SLEW), 0});
        m.push_back({b + 6, lfoP(k, LF_PHASE), 0});
        m.push_back({b + 7, lfoP(k, LF_RESET), 0});
        m.push_back({b + 8, lfoP(k, LF_DEST), 0});
    }
    for (int d = 0; d < 4; d++) {
        int b = 187 + 8 * d;
        m.push_back({b + 3, dlyP(d, D_AMT), 0});
        m.push_back({b + 4, dlyP(d, D_FB), 0});
        m.push_back({427 + d, dlyP(d, D_PAN), 0});
    }
    for (int s = 0; s < 16; s++) {
        int b = 219 + 4 * s;
        m.push_back({b + 0, modP(s, M_SRC), 0});
        m.push_back({b + 1, modP(s, M_AMT), -127});
        m.push_back({b + 2, modP(s, M_DST), 0});
    }
    return m;
}
const std::vector<Map> &MAP()
{
    static const std::vector<Map> m = directMap();
    return m;
}

void rawToLayer(const uint8_t *r, int16_t *L)
{
    layerInit(L);
    for (auto &m : MAP())
        L[m.param] = (int16_t)clampTo(m.param, (int)r[m.nrpn] + m.add);
    for (int o = 0; o < 4; o++) {                              /* FM and AM: 0..255 there, 0..127 here */
        L[oscP(o, O_FM)] = (int16_t)clampTo(oscP(o, O_FM), r[18 * o + 7] >> 1);
        L[oscP(o, O_AM)] = (int16_t)clampTo(oscP(o, O_AM), r[18 * o + 8] >> 1);
    }
    /* slop: one for each oscillator there, one for all here (the most of the four) */
    L[L_SLOP] = (int16_t)clampTo(L_SLOP, std::max(std::max(r[9], r[27]), std::max(r[45], r[63])));
    for (int k = 0; k < 4; k++) {                              /* LFO: a rate 0..255, or a note value when synced */
        int b = 147 + 10 * k;
        bool sync = r[b + 2] != 0;
        L[lfoP(k, LF_SYNC)] = sync ? 1 : 0;
        L[lfoP(k, LF_FREQ)] = (int16_t)clampTo(lfoP(k, LF_FREQ), sync ? std::min((int)r[b + 1], NLFOSYNC - 1) * 8 + 4 : r[b] >> 1);
    }
    for (int d = 0; d < 4; d++) {                              /* delay: a time 0..255, or a note value when synced */
        int b = 187 + 8 * d;
        bool sync = r[b + 2] != 0;
        L[dlyP(d, D_SYNC)] = sync ? 1 : 0;
        L[dlyP(d, D_TIME)] = (int16_t)clampTo(dlyP(d, D_TIME), sync ? std::min((int)r[b + 1], NDLYSYNC - 1) * 256 / NDLYSYNC + 10 : r[b]);
        /* its filter: a low-pass and a high-pass there, the one its mode chooses here */
        int mode = r[b + 7] ? 1 : 0;
        L[dlyP(d, D_MODE)] = (int16_t)mode;
        L[dlyP(d, D_FILT)] = (int16_t)clampTo(dlyP(d, D_FILT), mode ? r[b + 6] : r[b + 5]);
    }
}

void layerToRaw(const int16_t *L, uint8_t *r)
{
    auto put = [r](int at, int v) { r[at] = (uint8_t)std::max(0, std::min(255, v)); };
    for (auto &m : MAP())
        put(m.nrpn, L[m.param] - m.add);
    for (int o = 0; o < 4; o++) {
        put(18 * o + 7, L[oscP(o, O_FM)] * 2);
        put(18 * o + 8, L[oscP(o, O_AM)] * 2);
        put(18 * o + 9, L[L_SLOP]);
    }
    for (int k = 0; k < 4; k++) {
        int b = 147 + 10 * k;
        bool sync = L[lfoP(k, LF_SYNC)] != 0;
        put(b, L[lfoP(k, LF_FREQ)] * 2);
        put(b + 1, lfoSyncIndex(L[lfoP(k, LF_FREQ)]));
        put(b + 2, sync ? 1 : 0);
    }
    for (int d = 0; d < 4; d++) {
        int b = 187 + 8 * d;
        bool sync = L[dlyP(d, D_SYNC)] != 0;
        put(b, L[dlyP(d, D_TIME)]);
        put(b + 1, dlySyncIndex(L[dlyP(d, D_TIME)]));
        put(b + 2, sync ? 1 : 0);
        bool hp = L[dlyP(d, D_MODE)] != 0;
        put(b + 5, hp ? 127 : L[dlyP(d, D_FILT)]);
        put(b + 6, hp ? L[dlyP(d, D_FILT)] : 0);
        put(b + 7, hp ? 1 : 0);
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
    p.prog[G_SPLIT_POINT] = (int16_t)std::min(127, (int)raw[287]);
    int mode = raw[288];                                       /* 0 normal, 1 split, 2 stack */
    p.prog[G_LAYER_MODE] = (int16_t)(mode == 1 ? LM_SPLIT : mode == 2 ? LM_STACK : LM_SINGLE);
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
    raw[287] = (uint8_t)std::max(0, std::min(127, (int)p.prog[G_SPLIT_POINT]));
    int lm = p.prog[G_LAYER_MODE];
    raw[288] = (uint8_t)(lm == LM_SPLIT ? 1 : lm == LM_STACK ? 2 : 0);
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
        if (end - i > 4 && d[i + 1] == DSI && d[i + 2] == P12 && (d[i + 3] == PROG_DATA || d[i + 3] == EDIT_DATA)) {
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
