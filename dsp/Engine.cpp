/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "Engine.h"
#include "EnvReach.h"
#include <algorithm>

#ifndef RES_TOP_CUT
#define RES_TOP_CUT 0.4f
#endif
namespace pt
{
/* ------------------------------------------------------------------ tables --- */
const float *blepTables()
{
    /* PROPHET 67's: a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once (the
     * band-limited step) and its residual once more (the ramp's), 1024 points a sample. Made once, shared */
    static const std::vector<float> t = [] {
        const int H = BL_H, OS = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) {
                term *= (x / (2 * k)) * (x / (2 * k));
                s += term;
            }
            return s;
        };
        std::vector<double> h(N), B(N), R(N);
        for (int i = 0; i < N; i++) {
            double x = -H + (double)i / OS, r = x / H;
            double w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            double sc = x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x);
            h[i] = fc * sc * w;
        }
        double acc = 0;
        B[0] = 0;
        for (int i = 1; i < N; i++)
            B[i] = (acc += 0.5 * (h[i - 1] + h[i]) / OS);
        double total = B[2 * H * OS];
        for (int i = 0; i < N; i++)
            B[i] /= total;
        acc = 0;
        R[0] = 0;
        for (int i = 1; i < N; i++) {
            double x0 = -H + (double)(i - 1) / OS, x1 = -H + (double)i / OS;
            double e0 = B[i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0)
                e0 = B[i - 1];
            R[i] = (acc += 0.5 * (e0 + e1) / OS);
        }
        double drift = R[2 * H * OS];
        std::vector<float> out(2 * N);
        for (int i = 0; i < N; i++) {
            out[i] = (float)B[i];
            out[N + i] = (float)(R[i] - drift * std::min(1.0, (double)i / (2 * H * OS)));
        }
        out[N - 1] = 1.0f;
        out[2 * N - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
/* each unison voice's place in the detune */
const float U_DET[MAXV] = {0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, -0.88f, 0.88f, -0.38f};
/* PAN SPREAD: each voice's side and how far (every other voice the other way) */
const float PAN_SLOT[MAXV] = {-1.0f, 1.0f, -0.6f, 0.6f, -0.85f, 0.85f, -0.4f, 0.4f, -0.95f, 0.95f, -0.7f, 0.7f};
const float DIV_SPB[NDIVIDE] = {0.5f, 1, 2, 2, 2, 3, 4, 4, 4, 6, 8};             /* steps a beat */
const float DIV_SWING[NDIVIDE] = {0, 0, 0, 0.1667f, 0.3333f, 0, 0, 0.1667f, 0.3333f, 0, 0};

enum { K_ARP = 1000, K_UNI = 2000 };
constexpr float VOICE_GAIN = 0.72f;

inline float envSec(float v) { return v <= 0.0f ? 0.0005f : 0.0005f * std::exp2(v * (15.9f / 127.0f)); }   /* 0.5 ms .. 30 s */
inline float delaySec(float v) { return v <= 0.5f ? 0.0f : 0.001f * std::exp2(v * (13.3f / 127.0f)); }   /* .. 10 s */
inline float glideSec(float v) { return 0.0005f * std::exp2(v * (14.3f / 127.0f)); }                    /* .. 10 s */
inline float freqSemis(float a)                     /* a destination's amount (-127..127 a unit) in semitones */
{
    float x = clampf(a, -254.0f, 254.0f) * (1.0f / 127.0f);
    return 48.0f * x * std::fabs(x);
}
inline bool isFast(int d)
{
    return (d >= MD_O1_FREQ && d <= MD_O4_SHAPE) || d == MD_LPF_CUT || d == MD_HPF_CUT || d == MD_VCA;
}
inline float lfoShape(int sh, float ph, float held)
{
    switch (sh) {
    case LS_TRI: return ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
    case LS_REVSAW: return 1.0f - ph;
    case LS_SAW: return ph;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : 0.0f;
    case LS_PULSE1: return ph < 0.375f ? 1.0f : 0.0f;
    case LS_PULSE2: return ph < 0.25f ? 1.0f : 0.0f;
    case LS_PULSE3: return ph < 0.125f ? 1.0f : 0.0f;
    default: return held;
    }
}
inline float fracf(float x) { return x - std::floor(x); }

/* a synced SAW, PULSE or TRIANGLE as straight pieces: the same shapes as the tables' frames (SHAPE MOD s -1..1) */
void makePieces(Pieces &w, int kind, float s)
{
    auto between = [](const float *v, float pos) {
        int i = (int)pos;
        if (i > 7)
            i = 7;
        return v[i] + (pos - (float)i) * (v[i + 1] - v[i]);
    };
    if (kind == 1 && s >= 0.0f) {                 /* the saw, its rise taking more of the cycle */
        float p = between(SAWSYM_P, s * 8.0f);
        if (p >= 0.999f)
            w.start(-1.0f, 2.0f);
        else {
            w.start(-1.0f, 2.0f / p);
            w.add(p, 1.0f, -2.0f / (1.0f - p));
        }
    } else if (kind == 1) {                       /* the saw with a second fall */
        float d = -s * 0.5f, g = 1.0f / (1.0f - d);
        w.start(-1.0f, 2.0f * g);
        if (d > 0.0005f)
            w.add(1.0f - d, -d * g, 2.0f * g);
    } else if (kind == 2) {                       /* the pulse */
        float pw = 0.5f + s * 0.49f;
        w.start(-pw, 0.0f);
        w.add(1.0f - pw, 1.0f - pw, 0.0f);
    } else {                                      /* the triangle, squeezed (mirrored for s < 0) */
        float wd = between(TRIW_W, std::fabs(s) * 8.0f), sc = triwScale(wd), m = 1.0f - wd;   /* (no DC: as the table) */
        if (s >= 0.0f) {
            w.start((-1.0f + m) * sc, 4.0f / wd * sc);
            w.add(wd * 0.5f, (1.0f + m) * sc, -4.0f / wd * sc);
            if (wd < 0.999f)
                w.add(wd, (-1.0f + m) * sc, 0.0f);
        } else {
            if (wd < 0.999f) {
                w.start((-1.0f + m) * sc, 0.0f);
                w.add(1.0f - wd, (-1.0f + m) * sc, 4.0f / wd * sc);
            } else
                w.start((-1.0f + m) * sc, 4.0f / wd * sc);
            w.add(1.0f - wd * 0.5f, (1.0f + m) * sc, -4.0f / wd * sc);
        }
    }
    w.finish();
}

/* the ramped values (Voice::sm) */
enum {
    S_INC = 0, S_LVL = 4, S_SHM = 8, S_FM = 12, S_AM = 16, S_SUB = 20, S_GIRTH, S_AIR, S_HACK, S_DEC, S_DRIVE, S_CUT,
    S_ENV, S_RES, S_HPF, S_HRES, S_VBASE, S_VAMT, S_PGM, S_PAN, S_FBAMT, S_FBLEN, NS
};
static_assert(NS <= 64, "the ramp");
} // namespace

/* ------------------------------------------------------------------- setup --- */
Engine::Engine()
{
    {
        Program p;
        programInit(p);
        prog = p;
    }
    tab = blepTables();
    bank = &WaveBank::get();
    for (int l = 0; l < 2; l++)
        L_[l].P = prog.layer[l];
    for (int i = 0; i < MAXV; i++) {
        V[i].seed = 0x1234567u + 7919u * (uint32_t)i;
        V[i].panSlot = PAN_SLOT[i];
        for (auto &r : V[i].ring)
            r.clear();
        V[i].subRing.clear();
    }
}

void Engine::prepare(double sampleRate)
{
    sr = (float)sampleRate;
    csr = sr * (float)os;
    dcK = 1.0f - 2.0f * PI * 8.0f / sr;
    aout.prepare(sr);
    dlyN = 1;
    while (dlyN < (int)(sr * 1.02f) + 8)
        dlyN <<= 1;
    fbMem.assign((size_t)MAXV * FBN, 0.0f);
    dlyMem.assign((size_t)MAXV * 4 * (size_t)dlyN, 0.0f);
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        v.fb = fbMem.data() + (size_t)i * FBN;
        v.fbW = 0;
        for (int k = 0; k < 4; k++) {
            v.d[k].buf = dlyMem.data() + ((size_t)i * 4 + (size_t)k) * (size_t)dlyN;
            v.d[k].w = 0;
            v.d[k].time = -1.0f;
            v.d[k].lp = v.d[k].hpx = v.d[k].hpy = 0.0f;
        }
    }
    gpos = CH;
    panic();
}

void Engine::setQuality(int q)
{
    int n = q ? 2 : 1;
    if (n == os)
        return;
    os = n;
    csr = sr * (float)os;
    for (auto &v : V) {
        for (auto &r : v.ring)
            r.clear();
        v.subRing.clear();
        v.down = HalfBand();
        for (float &f : v.f)
            f = 0.0f;
        v.ffb = v.h1 = v.h2 = 0.0f;
        v.smOk = false;
    }
    if (!fbMem.empty())
        std::fill(fbMem.begin(), fbMem.end(), 0.0f);
}

void Engine::setProgram(const Program &p)
{
    prog = p;
    for (int l = 0; l < 2; l++)
        L_[l].P = prog.layer[l];
    bright = 0.0f;
}
void Engine::setParam(int l, int p, float v)
{
    if (l >= 0 && l < 2 && p >= 0 && p < NLAYER)
        prog.setLayer(l, p, v);
}
void Engine::setProgramParam(int p, float v)
{
    if (p < 0 || p >= NPROGRAM)
        return;
    const float old = prog.prog[p];
    prog.setProg(p, v);
    if (p == G_LAYER_MODE && old != v)
        allOff();
}

void Engine::setVoices(int n)
{
    n = n <= 6 ? 6 : MAXV;
    if (n == nVoices)
        return;
    nVoices = n;
    allOff();
}

int Engine::cap(int l) const
{
    if (prog.prog[G_LAYER_MODE] == LM_SINGLE)
        return l == 0 ? nVoices : 0;
    return nVoices / 2;
}
int Engine::base(int l) const { return prog.prog[G_LAYER_MODE] == LM_SINGLE ? 0 : l * (nVoices / 2); }

/* ------------------------------------------------------------------- notes --- */
void Engine::noteOn(int note, float vel)
{
    if (note >= 0 && note < 128 && vel > 0.0f && keyCount[note] > 0)
        keyAgain[note] = keyClock;
    if (note >= 0 && note < 128 && vel > 0.0f && keyCount[note] < 255)
        keyCount[note]++;
    int m = prog.prog[G_LAYER_MODE];
    if (m == LM_SPLIT)
        layerKey(note < prog.prog[G_SPLIT_POINT] ? 0 : 1, note, vel, true);
    else {
        layerKey(0, note, vel, true);
        if (m == LM_STACK)
            layerKey(1, note, vel, true);
    }
}
void Engine::noteOff(int note)
{
    /* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off):
       the key counted twice, the old note-off does not cut the new note */
    if (note >= 0 && note < 128) {
        if (keyCount[note] > 1 && keyClock - keyAgain[note] < 1024) {
            keyCount[note]--;
            return;
        }
        keyCount[note] = 0;
    }
    for (int l = 0; l < 2; l++)
        layerKey(l, note, 0.0f, false);
}

void Engine::layerKey(int l, int note, float vel, bool down)
{
    Layer &ly = L_[l];
    const float *P = ly.P;
    int at = -1;
    for (int i = 0; i < ly.nKeys; i++)
        if (ly.keys[i] == note)
            at = i;
    if (down) {
        if (at >= 0)
            return;
        bool wasHeld = ly.nKeys > 0;
        if (ly.nKeys < NKEYS) {
            ly.keys[ly.nKeys] = (int8_t)note;
            ly.keyVel[ly.nKeys++] = vel;
        }
        if (P[L_ARP_ON]) {
            if (P[L_ARP_LATCH] && holdOn && !wasHeld)
                ly.arpLatched = false;          /* AUTO LATCH: a new chord replaces the held one */
            if (ly.arpLatched && !wasHeld && !holdOn)
                ly.arpLatched = false;
            arpRebuild(l);
            if (ly.arpI < 0 && !(hostSync && hostPlaying)) {   /* the first note: at once, the clock from here */
                ly.pos = 0.0;
                ly.stepIdx = 0;
                ly.stepHigh = true;
                arpStep(l);
            }
            return;
        }
        ly.anyHeld = wasHeld;
        if (P[L_UNISON])
            unisonUpdate(l, !wasHeld);
        else
            playNote(l, note, note, vel);
    } else {
        if (at < 0)
            return;
        for (int i = at; i < ly.nKeys - 1; i++) {
            ly.keys[i] = ly.keys[i + 1];
            ly.keyVel[i] = ly.keyVel[i + 1];
        }
        ly.nKeys--;
        if (P[L_ARP_ON]) {
            stopNote(l, note);                  /* (a voice the key started before the program switched the arp on) */
            if (ly.nKeys == 0)
                stopNote(l, K_UNI);             /* (and the unison voices from before: with the arp on, its own notes play unison) */
            if (holdOn || susOn) {
                ly.arpLatched = true;
                return;
            }
            arpRebuild(l);
            return;
        }
        if (P[L_UNISON]) {
            unisonUpdate(l, false, true);
            stopNote(l, note);                  /* (a voice the key started before the program switched unison on) */
        } else {
            stopNote(l, note);
            if (ly.nKeys == 0) {                /* the last key up: the unison's and the arp's voices of the program before */
                stopNote(l, K_UNI);
                stopNote(l, K_ARP);
            }
        }
    }
}

void Engine::playNote(int l, int key, int note, float vel)
{
    const float *P = L_[l].P;
    int n = 1;
    if (P[L_UNISON] && key >= K_ARP) {
        n = P[L_UNI_MODE] ? cap(l) : 1;
        L_[l].uniN = n;
    }
    float det = (float)P[L_UNI_DETUNE] * 0.55f;
    for (int j = 0; j < n; j++) {
        int i = findVoice(l);
        if (i < 0)
            return;
        startVoice(V[i], l, key, note, vel, n > 1 ? U_DET[j] * det : 0.0f, true);
    }
}

void Engine::stopNote(int l, int key)
{
    for (auto &v : V) {
        if (v.layer != l)
            continue;
        if (v.pend && v.pkey == key) {
            v.pend = false;
            continue;
        }
        if (v.key == key && v.gate) {
            if (susOn || holdOn)
                v.sus = true;
            else
                releaseVoice(v);
            v.gate = false;
        }
    }
}

int Engine::findVoice(int l)
{
    /* within the layer's share: one quite silent (no delay tail either), else one only its delays still sound in,
     * else the oldest let go, else the oldest */
    int c = cap(l), b = base(l);
    int best = -1;
    uint32_t bestAge = 0xFFFFFFFFu;
    for (int pass = 0; pass < 2 && best < 0; pass++)
        for (int i = b; i < b + c; i++) {
            Voice &v = V[i];
            bool free = v.e[E_VCA].st == ES_IDLE && !v.pend && !v.gate && !v.sus;
            if (free && (pass == 1 || v.layer < 0) && v.age < bestAge) {
                best = i;
                bestAge = v.age;
            }
        }
    if (best >= 0)
        return best;
    for (int pass = 0; pass < 2 && best < 0; pass++) {
        bestAge = 0xFFFFFFFFu;
        for (int i = b; i < b + c; i++) {
            Voice &v = V[i];
            if (pass == 0 && (v.gate || v.sus))
                continue;
            if (v.age < bestAge) {
                best = i;
                bestAge = v.age;
            }
        }
    }
    return best;
}

void Engine::envGate(Env &e, const float *P, int ei)
{
    static const int DEL[4] = {L_FDEL, L_ADEL, L_ENV3 + E_DEL, L_ENV3 + AUX_N + E_DEL};
    float d = delaySec((float)P[DEL[ei]]);
    e.dly = d;
    e.st = d > 0.0f ? ES_DELAY : ES_ATT;
}

void Engine::startVoice(Voice &v, int l, int key, int note, float vel, float det, bool retrig)
{
    const float *P = L_[l].P;
    Layer &ly = L_[l];
    bool busy = v.e[E_VCA].st != ES_IDLE && v.layer >= 0;
    {   /* MPE: a note on its own channel starts with that channel's bend, pressure and slide */
        const bool own = mpe && noteCh >= 2;
        v.ch = noteCh;
        v.mbend = own ? chBend[noteCh] : 0.0f;
        v.mpress = own ? chPress[noteCh] : 0.0f;
        v.mslide = own ? chSlide[noteCh] : 0.0f;
    }
    if (busy && (v.layer != l || v.key != key) && retrig && v.lastAmp > 0.001f) {
        /* taken while it sounds: out in 4.5 ms, then this note */
        v.pend = true;
        v.pnote = note;
        v.pkey = key;
        v.pvel = vel;
        v.pdet = det;
        if (v.fade >= 1.0f)
            v.fade = 0.9999f;
        v.layer = l;
        v.gate = false;
        v.age = ++ageN;
        return;
    }
    bool fresh = v.e[E_VCA].st == ES_IDLE;
    if (v.layer != l)
        v.smOk = false;
    v.layer = l;
    v.key = key;
    v.note = note;
    v.vel = vel;
    v.uniDet = det;
    v.gate = true;
    v.sus = false;
    v.age = ++ageN;
    v.fade = 1.0f;
    v.pend = false;
    v.rnd = 0.5f + 0.5f * rndF(v.seed);
    /* glide: from the note this voice played before (the Prophet 12's), FixRate / FixTime, the A modes legato only */
    bool legato = ly.anyHeld || (P[L_UNISON] && !fresh);
    bool glideOn = P[L_GLIDE] && (P[L_GLIDE_MODE] == GM_RATE || P[L_GLIDE_MODE] == GM_TIME || legato);
    bool timeMode = P[L_GLIDE_MODE] >= GM_TIME;
    float from = P[L_UNISON] ? ly.lastPitch : v.t[0];
    for (int o = 0; o < 4; o++) {
        int g = P[oscP(o, O_GLIDE)];
        v.t[o] = (float)note;
        if (glideOn && g > 0) {
            float T = glideSec((float)g), dist = std::fabs((float)note - from);
            v.p[o] = from;
            v.gr[o] = timeMode ? maxf(dist, 0.01f) / T : 12.0f / T;
        } else {
            v.p[o] = (float)note;
            v.gr[o] = 0.0f;
        }
    }
    ly.lastPitch = (float)note;
    if (retrig || fresh)
        v.starts++;                              /* (a strike: for the tests) */
    if (retrig || fresh) {
        for (int o = 0; o < 4; o++)
            if (P[oscP(o, O_RESET)]) {
                v.ph[o] = 0.0f;
                if (o == 0)
                    v.subPh = 0.0f;
            }
        for (int i = 0; i < 4; i++)
            envGate(v.e[i], P, i);
        for (int k = 0; k < 4; k++)
            if (P[lfoP(k, LF_RESET)]) {
                v.lph[k] = (float)P[lfoP(k, LF_PHASE)] / 128.0f;
                v.lsh[k] = 0.5f + 0.5f * rndF(ly.lfoSeed);
            }
    }
    if (fresh) {
        for (float &d : v.dst)
            d = 0.0f;
        v.nFast = 0;
        for (auto &e : v.e)
            e.v = 0.0f;
        for (int k = 0; k < 4; k++)
            v.lslew[k] = v.lout[k] = 0.0f;
    }
}

void Engine::releaseVoice(Voice &v)
{
    for (auto &e : v.e)
        if (e.st != ES_IDLE)
            e.st = ES_REL;
    v.sus = false;
}

void Engine::unisonUpdate(int l, bool newKey, bool keyUp)
{
    Layer &ly = L_[l];
    const float *P = ly.P;
    if (ly.nKeys == 0) {
        stopNote(l, K_UNI);
        ly.anyHeld = false;
        uniNote[l] = -1;
        return;
    }
    int ka = P[L_KEY_ASSIGN], pick = ly.nKeys - 1;
    for (int i = 0; i < ly.nKeys; i++) {
        if ((ka == KA_LOW || ka == KA_LOW_R) && ly.keys[i] < ly.keys[pick])
            pick = i;
        if ((ka == KA_HIGH || ka == KA_HIGH_R) && ly.keys[i] > ly.keys[pick])
            pick = i;
    }
    int note = ly.keys[pick];
    float vel = ly.keyVel[pick];
    /* a key let go: if the stack still plays the right note, nothing happens; if it falls back to a held key, it
       moves there legato (it used to strike again on every key let go: fast playing left extra notes behind) */
    if (keyUp && note == uniNote[l])
        return;
    bool retrig = !keyUp && (newKey || ka == KA_LOW_R || ka == KA_HIGH_R || ka == KA_LAST_R);
    uniNote[l] = note;
    int c = cap(l), b = base(l);
    int n = P[L_UNI_MODE] ? c : 1;
    float det = (float)P[L_UNI_DETUNE] * 0.55f;
    int k = 0;
    for (int i = b; i < b + c && k < n; i++) {
        Voice &v = V[i];
        if (v.layer == l && v.key == K_UNI && (v.gate || v.sus) && !retrig) {
            /* legato: the voices move to the new note (gliding if GLIDE is on) */
            for (int o = 0; o < 4; o++) {
                int g = P[oscP(o, O_GLIDE)];
                v.t[o] = (float)note;
                if (P[L_GLIDE] && g > 0) {
                    bool tm = P[L_GLIDE_MODE] >= GM_TIME;
                    float T = glideSec((float)g);
                    v.gr[o] = tm ? maxf(std::fabs((float)note - v.p[o]), 0.01f) / T : 12.0f / T;
                } else {
                    v.p[o] = (float)note;
                    v.gr[o] = 0.0f;
                }
            }
            v.note = note;
            v.gate = true;
            v.sus = false;
            k++;
        }
    }
    ly.uniN = n;
    if (k == 0) {
        for (int i = b; i < b + c; i++)
            if (V[i].layer == l && V[i].key == K_UNI && i - b >= n) {
                V[i].key = -1;
                if (V[i].gate || V[i].sus)
                    releaseVoice(V[i]);
                V[i].gate = V[i].sus = false;
            }
        for (int j = 0; j < n && b + j < MAXV; j++)
            startVoice(V[b + j], l, K_UNI, note, vel, n > 1 ? U_DET[j] * det : 0.0f, true);
    }
    ly.lastPitch = (float)note;
}

void Engine::sustain(bool on)
{
    susOn = on;
    if (!on && !holdOn) {
        for (auto &v : V)
            if (v.sus) {
                releaseVoice(v);
                v.sus = false;
            }
        for (int l = 0; l < 2; l++)
            if (L_[l].arpLatched) {
                L_[l].arpLatched = false;
                arpRebuild(l);
            }
    }
}
void Engine::hold(bool on)
{
    holdOn = on;
    if (!on)
        sustain(susOn);
}
void Engine::bend(float v) { bendV = clampf(v, -1.0f, 1.0f); }
void Engine::mpeBend(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) { bend(x); return; }
    chBend[ch] = clampf(x, -1.0f, 1.0f);
    for (auto &v : V)
        if (v.ch == ch) v.mbend = chBend[ch];
}
void Engine::mpePressure(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) { pressure(x); return; }
    chPress[ch] = clampf(x, 0.0f, 1.0f);
    for (auto &v : V)
        if (v.ch == ch) v.mpress = chPress[ch];
}
void Engine::mpeSlide(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) return;
    chSlide[ch] = clampf(x, 0.0f, 1.0f) - 0.5f;
    for (auto &v : V)
        if (v.ch == ch) v.mslide = chSlide[ch];
}
void Engine::modWheel(float v) { mwV = clampf(v, 0.0f, 1.0f); }
void Engine::pressure(float v) { prV = clampf(v, 0.0f, 1.0f); }
void Engine::breath(float v) { brV = clampf(v, 0.0f, 1.0f); }
void Engine::foot(float v) { ftV = clampf(v, 0.0f, 1.0f); }
void Engine::expression(float v) { exV = clampf(v, 0.0f, 1.0f); }
void Engine::slider(int i, float pos, float pres)
{
    if (i < 0 || i > 1)
        return;
    if (pos >= 0.0f)
        sl[i] = clampf(pos, 0.0f, 1.0f);
    if (pres >= 0.0f)
        sl[2 + i] = clampf(pres, 0.0f, 1.0f);
}
void Engine::brightness(float v) { bright = clampf(v, -1.0f, 1.0f); }

void Engine::allOff()
{
    for (auto &k : keyCount)
        k = 0;
    for (int l = 0; l < 2; l++) {
        Layer &ly = L_[l];
        ly.nKeys = 0;
        ly.arpN = 0;
        ly.arpI = -1;
        ly.arpLatched = false;
        ly.anyHeld = false;
        ly.arpPlaying = -1;
    }
    for (auto &v : V) {
        v.gate = v.sus = false;
        v.pend = false;
        releaseVoice(v);
    }
}
void Engine::panic()
{
    aout.reset();
    allOff();
    for (auto &v : V) {
        for (auto &e : v.e) {
            e.v = 0.0f;
            e.st = ES_IDLE;
        }
        v.layer = -1;
        v.key = -1;
        v.fade = 1.0f;
        v.tail = 0.0f;
        v.lastAmp = 0.0f;
        for (float &f : v.f)
            f = 0.0f;
        v.ffb = v.h1 = v.h2 = 0.0f;
        v.fbHpX = v.fbHpY = 0.0f;
        v.down = HalfBand();
        v.smOk = false;
        for (auto &d : v.d) {
            d.lp = d.hpx = d.hpy = 0.0f;
            d.time = -1.0f;
        }
    }
    std::fill(fbMem.begin(), fbMem.end(), 0.0f);
    std::fill(dlyMem.begin(), dlyMem.end(), 0.0f);
    for (auto &ly : L_) {
        for (int c = 0; c < 2; c++) {
            ly.dUp[c] = HalfBand();
            ly.dDn[c] = HalfBand();
            ly.dTone[c] = 0.0f;
        }
        ly.dcL = ly.dcR = ly.dcxL = ly.dcxR = 0.0f;
        ly.lastOut = 0.0f;
    }
}

void Engine::host(bool playing, double ppq, double bpm, bool sync)
{
    hostSync = sync;
    if (bpm > 10.0)
        hostBpm = bpm;
    hostPlaying = playing;
    hostPpq = ppq;
    if (sync && playing)
        for (int l = 0; l < 2; l++)
            L_[l].pos = ppq;
}

/* ---------------------------------------------------------------- the clock and the arp --- */
bool Engine::clockBeat(int l) const
{
    double f = L_[l].pos - std::floor(L_[l].pos);
    return f < 0.5;
}

void Engine::clockChunk(int l)
{
    Layer &ly = L_[l];
    const float *P = ly.P;
    float dt = (float)CH / sr;
    ly.bpmNow = hostSync ? (float)hostBpm : (float)P[L_BPM];
    ly.pos += (double)(dt * ly.bpmNow / 60.0f);
    int dv = P[L_DIVIDE];
    float spb = DIV_SPB[dv], sw = DIV_SWING[dv];
    double x = ly.pos * spb;
    long s = (long)std::floor(x);
    double f = x - (double)s;
    long eff = s;
    if ((s & 1) && f < sw)
        eff = s - 1;
    double start = (double)eff + ((eff & 1) ? sw : 0.0), len = (eff & 1) ? 1.0 - sw : 1.0 + sw;
    if (eff < ly.stepIdx - 1 || eff > ly.stepIdx + 64)
        ly.stepIdx = eff - 1;
    bool arp = P[L_ARP_ON] && ly.arpN > 0;
    if (eff != ly.stepIdx) {
        ly.stepIdx = eff;
        ly.stepHigh = true;
        if (arp)
            arpStep(l);
    } else if (ly.stepHigh && x - start >= len * 0.5) {
        ly.stepHigh = false;
        if (ly.arpPlaying >= 0) {
            stopNote(l, K_ARP);
            ly.arpPlaying = -1;
        }
    }
}

void Engine::arpRebuild(int l)
{
    Layer &ly = L_[l];
    if (ly.arpLatched && ly.nKeys == 0)
        return;
    if (ly.arpLatched && ly.nKeys > 0 && !ly.P[L_ARP_LATCH]) {
        for (int i = 0; i < ly.nKeys; i++) {
            bool in = false;
            for (int j = 0; j < ly.arpN; j++)
                in |= ly.arpNotes[j] == ly.keys[i];
            if (!in && ly.arpN < NKEYS) {
                ly.arpNotes[ly.arpN] = ly.keys[i];
                ly.arpVel[ly.arpN++] = ly.keyVel[i];
            }
        }
        return;
    }
    ly.arpN = ly.nKeys;
    for (int i = 0; i < ly.nKeys; i++) {
        ly.arpNotes[i] = ly.keys[i];
        ly.arpVel[i] = ly.keyVel[i];
    }
    if (ly.arpN == 0) {
        ly.arpI = -1;
        if (ly.arpPlaying >= 0) {
            stopNote(l, K_ARP);
            ly.arpPlaying = -1;
        }
    }
}

void Engine::arpStep(int l)
{
    Layer &ly = L_[l];
    const float *P = ly.P;
    if (ly.arpN == 0)
        return;
    if (ly.arpPlaying >= 0) {
        stopNote(l, K_ARP);
        ly.arpPlaying = -1;
    }
    int8_t order[NKEYS];
    float ov[NKEYS];
    int n = ly.arpN;
    for (int i = 0; i < n; i++) {
        order[i] = ly.arpNotes[i];
        ov[i] = ly.arpVel[i];
    }
    int mode = P[L_ARP_MODE];
    if (mode != AM_ASSIGN)
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && order[j] < order[j - 1]; j--) {
                std::swap(order[j], order[j - 1]);
                std::swap(ov[j], ov[j - 1]);
            }
    int oct = P[L_ARP_RANGE] + 1, rep = P[L_ARP_REPEAT] + 1;
    int total = n * oct;
    if (ly.arpRep + 1 < rep && ly.arpI >= 0) {
        ly.arpRep++;
    } else {
        ly.arpRep = 0;
        switch (mode) {
        case AM_DOWN: ly.arpI = ly.arpI <= 0 ? total - 1 : ly.arpI - 1; break;
        case AM_UPDOWN:
            if (total == 1)
                ly.arpI = 0;
            else if (ly.arpI < 0) {
                ly.arpI = 0;
                ly.arpDir = 1;
            } else {
                ly.arpI += ly.arpDir;
                if (ly.arpI >= total) {
                    ly.arpI = total - 2;
                    ly.arpDir = -1;
                } else if (ly.arpI < 0) {
                    ly.arpI = 1;
                    ly.arpDir = 1;
                }
            }
            break;
        case AM_RANDOM: ly.arpI = (int)(rndU(noiseSeed) % (uint32_t)total); break;
        default: ly.arpI = ly.arpI + 1 >= total ? 0 : ly.arpI + 1;
        }
    }
    if (ly.arpI >= total || ly.arpI < 0)
        ly.arpI = 0;
    int o = ly.arpI / n, k = ly.arpI % n;
    int note = order[k] + 12 * o;
    while (note > 127)
        note -= 12;
    ly.arpPlaying = note;
    ly.anyHeld = false;
    playNote(l, K_ARP, note, ov[k]);
}

/* --------------------------------------------------------------- modulation --- */
float Engine::lfoHz(const Layer &ly, int k, float extra) const
{
    const float *P = ly.P;
    if (P[lfoP(k, LF_SYNC)])
        return ly.bpmNow / 60.0f / LFOSYNC_BEATS[lfoSyncIndex(P[lfoP(k, LF_FREQ)])];
    return lfoHzOf((float)P[lfoP(k, LF_FREQ)] + extra);
}

void Engine::modulate(Voice &v, const Layer &ly, const float *src)
{
    const float *P = ly.P;
    const float *old = v.dst;                    /* (the last chunk's: what modulates the modulation) */
    float d[NMODDST] = {};
    bool pan = false;
    v.nFast = 0;
    /* the LFOs */
    for (int k = 0; k < 4; k++) {
        float amt = clampf((float)P[lfoP(k, LF_AMT)] + old[MD_LFO1_AMT + k], 0.0f, 127.0f);
        int dd = P[lfoP(k, LF_DEST)];
        d[dd] += src[MS_LFO1 + k] * amt;
        pan |= dd == MD_PAN && amt > 0.0f;
    }
    /* ENVELOPES 3 and 4 (velocity adds to the amount) */
    for (int e = 0; e < 2; e++) {
        float a = (float)P[envP(e, E_AMT)] + old[MD_E3_AMT + e];
        a += (a >= 0.0f ? 1.0f : -1.0f) * v.vel * (float)P[envP(e, E_VEL)];
        a = clampf(a, -127.0f, 127.0f);
        int dd = P[envP(e, E_DEST)];
        d[dd] += src[MS_ENV3 + e] * a;
        pan |= dd == MD_PAN && a != 0.0f;
    }
    /* the sixteen slots: an oscillator into what hears every sample goes on the fast list */
    for (int s = 0; s < 16; s++) {
        int sc = P[modP(s, M_SRC)], dd = P[modP(s, M_DST)];
        if (sc == MS_OFF || dd == MD_OFF)
            continue;
        float amt = clampf((float)P[modP(s, M_AMT)] + old[MD_MOD1_AMT + s], -127.0f, 127.0f);
        pan |= dd == MD_PAN;
        if (sc >= MS_OSC1 && sc <= MS_OSC4 && isFast(dd) && v.nFast < 16) {
            v.fast[v.nFast++] = {(int8_t)(sc - MS_OSC1), (int8_t)dd, amt};
            continue;
        }
        d[dd] += src[sc] * amt;
    }
    d[MD_OFF] = 0.0f;
    for (int o = 0; o <= 4; o++)
        d[MD_O1_FREQ + o] = freqSemis(d[MD_O1_FREQ + o]);
    for (int i = 0; i < NMODDST; i++)
        v.dst[i] = d[i];
    v.panRouted = pan;
}

void Engine::envStep(Env &e, int ei, const Voice &v, const float *P, float &tgt, float &k, bool &lin, float rate)
{
    static const int BASE[4] = {L_FDEL, L_ADEL, L_ENV3 + E_DEL, L_ENV3 + AUX_N + E_DEL};
    static const int REP[4] = {L_FREP, L_AREP, L_ENV3 + E_REP, L_ENV3 + AUX_N + E_REP};
    const float *Q = P + BASE[ei];             /* delay, attack, decay, sustain, release */
    lin = false;
    /* VCM: all of this card's envelopes a shade quicker or slower - delay, attack, decay and release */
    float dt = (float)CH / sr / v.vcmEnv;
    rate *= v.vcmEnv;
    if (e.st == ES_DELAY) {
        e.dly -= dt;
        if (e.dly <= 0.0f)
            e.st = ES_ATT;
    }
    if (e.st == ES_ATT && e.v >= 0.9999f)
        e.st = ES_DEC;
    float sus = (float)Q[3] / 127.0f;
    if (P[REP[ei]] && e.st == ES_DEC && v.gate && std::fabs(e.v - sus) < 0.004f) {
        e.dly = delaySec((float)Q[0]);           /* REPEAT: delay, attack and decay again */
        e.st = e.dly > 0.0f ? ES_DELAY : ES_ATT;
    }
    switch (e.st) {
    case ES_ATT: {
        float T = envSec(clampf((float)Q[1] + v.dst[MD_ELPF_ATT + ei] + v.dst[MD_EALL_ATT], 0.0f, 127.0f));
        tgt = 1.0f;
        k = 1.0f / (T * rate);
        lin = true;
        break;
    }
    case ES_DEC: {
        float T = envSec(clampf((float)Q[2] + v.dst[MD_ELPF_DEC + ei] + v.dst[MD_EALL_DEC], 0.0f, 127.0f));
        tgt = sus;
        k = 1.0f - std::exp(-4.6f / (T * rate));
        break;
    }
    case ES_REL: {
        float T = envSec(clampf((float)Q[4] + v.dst[MD_ELPF_REL + ei] + v.dst[MD_EALL_REL], 0.0f, 127.0f));
        tgt = 0.0f;
        k = 1.0f - std::exp(-4.6f / (T * rate));
        break;
    }
    default:
        tgt = e.st == ES_DELAY ? e.v : 0.0f;
        k = e.st == ES_DELAY ? 0.0f : 1.0f;
    }
}

/* --------------------------------------------------------------- the voice --- */
void Engine::voiceChunk(Voice &v, float *Lo, float *Ro)
{
    Layer &ly = L_[v.layer];
    const float *P = ly.P;
    const float dt = (float)CH / sr;
    const int N = CH * os;
    /* VCM: this voice's card (made again only when the amount changes) */
    if (P[L_VCM] != ly.vcmAt) {
        ly.vcmAt = P[L_VCM];
        swtd_vcm_make(ly.vcm, MAXV, 4, swtd_vcm_seed("problem-12") + (uint32_t)v.layer, (float)P[L_VCM] / 127.0f);
    }
    {
        const swtd_vcm_card_t *cd = &ly.vcm[(int)(&v - V) * 4];
        for (int o = 0; o < 4; o++)
            v.vcmC[o] = cd[o].cents, v.vcmT[o] = cd[o].track;
        v.vcmCut = cd[0].cutoff * 12.0f; v.vcmRes = cd[0].reso; v.vcmEnv = cd[0].env; v.vcmLvl = cd[0].level;
    }
    const float ics = 1.0f / csr;

    /* the sources */
    float src[NMODSRC];
    src[MS_OFF] = 0.0f;
    for (int o = 0; o < 4; o++)
        src[MS_OSC1 + o] = v.prev[o];
    for (int k = 0; k < 4; k++) {
        float raw;
        if (P[lfoP(k, LF_RESET)]) {
            float hz = lfoHz(ly, k, v.dst[MD_LFO1_FREQ + k]);
            float ph = v.lph[k] + hz * dt;
            if (ph >= 1.0f) {
                ph -= std::floor(ph);
                v.lsh[k] = 0.5f + 0.5f * rndF(v.seed);
            }
            v.lph[k] = ph;
            raw = lfoShape(P[lfoP(k, LF_SHAPE)], ph, v.lsh[k]);
        } else {
            raw = lfoShape(P[lfoP(k, LF_SHAPE)], ly.lfoPh[k], ly.lfoSh[k]);
        }
        int slew = P[lfoP(k, LF_SLEW)];
        if (slew > 0) {
            float T = 0.0005f * std::exp2((float)slew * (11.0f / 127.0f));
            v.lslew[k] += (raw - v.lslew[k]) * (1.0f - std::exp(-dt / T));
            v.lout[k] = v.lslew[k];
        } else
            v.lout[k] = v.lslew[k] = raw;
        src[MS_LFO1 + k] = v.lout[k];
    }
    for (int i = 0; i < 4; i++)
        src[MS_ENV_LPF + i] = v.e[i].v;
    src[MS_PITCHBEND] = ctl[0];
    src[MS_MODWHEEL] = ctl[1];
    src[MS_SL1_POS] = ctl[6];
    src[MS_SL2_POS] = ctl[7];
    src[MS_SL1_PRES] = ctl[8];
    src[MS_SL2_PRES] = ctl[9];
    const bool mpeOwn = mpe && v.ch >= 2;
    src[MS_AFTERTOUCH] = mpeOwn ? v.mpress : ctl[2];
    src[MS_BREATH] = ctl[3];
    src[MS_FOOT] = ctl[4];
    src[MS_EXPRESSION] = ctl[5];
    src[MS_VELOCITY] = v.vel;
    src[MS_NOTE] = (float)v.note / 127.0f;
    src[MS_RANDOM] = v.rnd;
    src[MS_DC] = 1.0f;
    src[MS_AUDIO] = ly.lastOut;
    modulate(v, ly, src);
    const float *d = v.dst;

    /* SLOP: each oscillator's own slow wander - as on OBERBUERGERMEISTER: a new aim every 1.5 to 4 s, followed over
       about a second (never a jitter: oscillators jittering together wobble), a trace of it always there (0.4 cents);
       SLOP widens it */
    float slop = clampf((float)P[L_SLOP] + d[MD_SLOP], 0.0f, 127.0f) / 127.0f;
    {
        if (--v.drn <= 0) {
            for (int o = 0; o < 4; o++)
                v.dt[o] = rndF(v.seed);
            v.drn = (int)((1.5f + 2.5f * (float)(rndU(v.seed) & 1023u) / 1023.0f) / dt);
        }
        float kd = 1.0f - std::exp(-dt / 1.2f);
        for (int o = 0; o < 4; o++)
            v.dr[o] += (v.dt[o] - v.dr[o]) * kd;
    }
    const float wand = 0.4f + 16.0f * slop;
    /* glide */
    for (int o = 0; o < 4; o++) {
        if (v.gr[o] > 0.0f) {
            float st = v.gr[o] * dt;
            v.p[o] = v.p[o] < v.t[o] ? minf(v.p[o] + st, v.t[o]) : maxf(v.p[o] - st, v.t[o]);
            if (v.p[o] == v.t[o])
                v.gr[o] = 0.0f;
        } else
            v.p[o] = v.t[o];
    }
    float bendS = (ctl[0] >= 0.0f ? ctl[0] * (float)P[L_PB_UP] : ctl[0] * (float)P[L_PB_DOWN]) + (mpe && v.ch >= 2 ? v.mbend * 48.0f : 0.0f);

    /* the oscillators: what each is this chunk */
    const bool linFM = P[L_FM_MODE] != 0;
    const float top = 0.48f;   /* (nothing past the half: what folds back would mix down in the filter) */
    float tgt[NS];
    int kind[4], lev[4], wv[4], wl[4], wr[4];
    for (int o = 0; o < 4; o++) {
        int shp = P[oscP(o, O_SHAPE)];
        float n = (P[oscP(o, O_KEY)] ? v.p[o] + (float)(P[oscP(o, O_PITCH)] - 36) : (float)(P[oscP(o, O_PITCH)] + 24)) +
                  (float)P[oscP(o, O_FINE)] * 0.01f + (v.dr[o] * wand + v.uniDet + v.vcmC[o] + v.vcmT[o] * (v.p[o] - 60.0f) * (1.0f / 12.0f)) * 0.01f + bendS + d[MD_O1_FREQ + o] +
                  d[MD_OALL_FREQ];
        float inc = minf(hzOf(n) * ics, 0.45f);
        float fm = clampf((float)P[oscP(o, O_FM)] + d[MD_O1_FM + o] + d[MD_OALL_FM], 0.0f, 127.0f) / 127.0f;
        tgt[S_INC + o] = inc;
        tgt[S_LVL + o] = clampf((float)P[oscP(o, O_LEVEL)] + d[MD_O1_LEVEL + o], 0.0f, 127.0f) / 127.0f * 0.42f;
        tgt[S_SHM + o] = clampf((float)P[oscP(o, O_SHMOD)] + d[MD_O1_SHAPE + o] * 0.5f, -64.0f, 64.0f) / 64.0f;
        tgt[S_FM + o] = fm;
        tgt[S_AM + o] = clampf((float)P[oscP(o, O_AM)] + d[MD_O1_AM + o] + d[MD_OALL_AM], 0.0f, 127.0f) / 127.0f;
        kind[o] = shp == SH_OFF ? 0 : shp <= SH_SINE ? shp : shp <= SH_WAVE12 ? 5 : 6;
        float incMax = inc * (linFM ? 1.0f + 6.0f * fm * fm : fexp2(4.0f * fm));
        bool fastF = false;
        for (int f = 0; f < v.nFast; f++)
            fastF |= v.fast[f].dst == MD_O1_FREQ + o || v.fast[f].dst == MD_OALL_FREQ;
        if (fastF)
            incMax *= 2.0f;
        lev[o] = wtLevel(incMax, top);
        wv[o] = std::min(11, std::max(0, shp - SH_WAVE1));
        wl[o] = P[oscP(o, O_WAVEL)];
        wr[o] = P[oscP(o, O_WAVER)];
        if (kind[o] == 6)
            wv[o] = shp - SH_RED;
    }
    tgt[S_SUB] = clampf((float)P[L_SUB] + d[MD_SUB], 0.0f, 127.0f) / 127.0f * 0.5f;
    tgt[S_GIRTH] = clampf((float)P[L_GIRTH] + d[MD_GIRTH], 0.0f, 127.0f) / 127.0f;
    tgt[S_AIR] = clampf((float)P[L_AIR] + d[MD_AIR], 0.0f, 127.0f) / 127.0f;
    tgt[S_HACK] = clampf((float)P[L_HACK] + d[MD_HACK], 0.0f, 127.0f) / 127.0f;
    tgt[S_DEC] = clampf((float)P[L_DECIMATE] + d[MD_DECIMATE], 0.0f, 127.0f) / 127.0f;
    {   /* the knobs CUTOFF, RESONANCE and DRIVE eased (two stages of 12 ms): a host sends them a block at a time and the
           knob moves in steps; this way a sweep is one glide */
        const float raw[3] = {(float)P[L_CUTOFF], (float)P[L_RESO], (float)P[L_DRIVE]};
        float ka = v.smOk ? 1.0f - std::exp(-(float)CH / (0.012f * sr)) : 1.0f;
        for (int j = 0; j < 3; j++) {
            v.kn[j][0] += (raw[j] - v.kn[j][0]) * ka;
            v.kn[j][1] += (v.kn[j][0] - v.kn[j][1]) * ka;
        }
    }
    tgt[S_DRIVE] = clampf(v.kn[2][1] + d[MD_DRIVE], 0.0f, 127.0f) / 127.0f;
    /* the low-pass: in its own units (164 semitones up to about 20 kHz), the key (64: a semitone a key), the
     * envelope (127: twelve octaves; VELOCITY adds to it), CC 74 around the knob */
    float keyS = v.p[0] - 60.0f;
    float famt = (float)P[L_FENV_AMT] + d[MD_ELPF_AMT];
    famt += (famt >= 0.0f ? 1.0f : -1.0f) * v.vel * (float)P[L_FVEL];
    famt = clampf(famt, -127.0f, 127.0f);
    tgt[S_CUT] = v.kn[0][1] + d[MD_LPF_CUT] * (164.0f / 127.0f) + (float)P[L_KEYAMT] / 64.0f * keyS + (mpe && v.ch >= 2 ? v.mslide * 2.0f : ctl[10]) * 36.0f + v.vcmCut;
    tgt[S_ENV] = famt / 127.0f * 144.0f + swtd_reach_more(&ENV_REACH, (float)P[L_FENV_AMT]);
    tgt[S_RES] = clampf(v.kn[1][1] + d[MD_LPF_RES] + v.vcmRes * 127.0f, 0.0f, 127.0f) / 127.0f;
    tgt[S_HPF] = (float)P[L_HPF_CUT] + d[MD_HPF_CUT] + (float)P[L_HPF_KEY] / 64.0f * keyS * (127.0f / 120.0f);
    tgt[S_HRES] = clampf((float)P[L_HPF_RES] + d[MD_HPF_RES], 0.0f, 140.0f) / 127.0f;
    /* the VCA: its envelope's amount (VELOCITY adds to it), the matrix's VCA as a floor */
    float aamt = clampf(((float)P[L_AENV_AMT] + d[MD_EVCA_AMT] + v.vel * (float)P[L_AVEL]) / 127.0f, 0.0f, 1.0f);
    tgt[S_VBASE] = clampf(d[MD_VCA] / 127.0f, 0.0f, 1.0f);
    tgt[S_VAMT] = aamt;
    float pgm = (float)P[L_PGM_VOL] / 127.0f * VOICE_GAIN;
    if ((v.key == K_UNI || (v.key >= K_ARP && P[L_UNISON])) && ly.uniN > 1)
        pgm *= 1.0f / std::sqrt((float)ly.uniN);
    tgt[S_PGM] = pgm * v.vcmLvl;
    float pan;
    if (v.panRouted)
        pan = d[MD_PAN] / 127.0f;
    else
        pan = v.panSlot * clampf((float)P[L_PAN_SPREAD] + d[MD_PAN_SPREAD], 0.0f, 127.0f) / 127.0f;
    tgt[S_PAN] = clampf(pan, -1.0f, 1.0f);
    /* FEEDBACK: tuned to the key (TUNING C 3: the note played) */
    tgt[S_FBAMT] = clampf((float)P[L_FB_AMT] + d[MD_FB_AMT], -127.0f, 127.0f) / 127.0f;
    float fbn = (float)P[L_FB_TUNE] + 24.0f + keyS + d[MD_FB_TUNE] * (48.0f / 127.0f);
    tgt[S_FBLEN] = clampf(csr / hzOf(fbn), 2.0f, (float)FBN - 8.0f);

    if (!v.smOk) {
        for (int i = 0; i < NS; i++)
            v.sm[i] = tgt[i];
        v.smOk = true;
    }
    float cur[NS], stp[NS];
    int moving[NS], nMoving = 0;                 /* (only what moves this chunk is ramped sample by sample) */
    const float inv = 1.0f / (float)N;
    for (int i = 0; i < NS; i++) {
        cur[i] = v.sm[i];
        stp[i] = (tgt[i] - v.sm[i]) * inv;
        if (stp[i] != 0.0f)
            moving[nMoving++] = i;
        v.sm[i] = tgt[i];
    }
    /* the envelopes, at the oscillators' rate */
    float et[4], ek[4];
    bool el[4];
    for (int i = 0; i < 4; i++)
        envStep(v.e[i], i, v, P, et[i], ek[i], el[i], csr);

    /* the tables each oscillator reads this chunk (a band limit changed: the old one crossfaded out over the chunk) */
    const WaveBank &B = *bank;
    int levOld[4];
    for (int o = 0; o < 4; o++) {
        levOld[o] = v.lev[o] < 0 ? lev[o] : v.lev[o];
        v.lev[o] = lev[o];
    }
    const float *sine = B.table(WT_SINE, 0);
    /* the value of oscillator o at phase ph (its shape, its SHAPE MOD s -1..1) */
    auto value = [&](int o, float ph, float s, uint32_t &seed, int lv) -> float {
        switch (kind[o]) {
        case 1: {                                    /* SAW: its symmetry toward the triangle, or a second fall */
            if (s >= 0.0f) {
                float pos = s * 8.0f;
                int i = (int)pos;
                if (i > 7)
                    i = 7;
                float fr = pos - (float)i;
                float a = wtRead(B.table(WT_SAWSYM + i, lv), ph);
                if (fr <= 0.0f)
                    return a;
                return a + fr * (wtRead(B.table(WT_SAWSYM + i + 1, lv), ph) - a);
            }
            float dd = -s * 0.5f;
            float a = wtRead(B.table(WT_SAWSYM, lv), ph), b = wtRead(B.table(WT_SAWSYM, lv), fracf(ph + dd));
            return 0.5f * (a + b) / (1.0f - dd);
        }
        case 2: {                                    /* PULSE: two saws apart by the width */
            float pw = 0.5f + s * 0.49f;
            const float *t = B.table(WT_SAWSYM, lv);
            return 0.5f * (wtRead(t, ph) - wtRead(t, fracf(ph + pw)));
        }
        case 3: {                                    /* TRIANGLE: squeezed either way */
            float pos = std::fabs(s) * 8.0f;
            int i = (int)pos;
            if (i > 7)
                i = 7;
            float fr = pos - (float)i;
            float p2 = s < 0.0f ? 1.0f - ph : ph;
            if (p2 >= 1.0f)
                p2 -= 1.0f;
            float a = wtRead(B.table(WT_TRIW + i, lv), p2);
            if (fr <= 0.0f)
                return a;
            return a + fr * (wtRead(B.table(WT_TRIW + i + 1, lv), p2) - a);
        }
        case 4: {                                    /* SINE: an octave added (down), clipped (up) */
            float y = wtRead(sine, ph);
            if (s < 0.0f) {
                float a = -s;
                return (y + a * wtRead(sine, fracf(2.0f * ph))) / (1.0f + 0.55f * a);
            }
            if (s > 0.0f) {                          /* (the clipped frames, band-limited) */
                float pos = s * 8.0f;
                int i = (int)pos;
                if (i > 7)
                    i = 7;
                float fr = pos - (float)i;
                float a = wtRead(B.table(WT_SCLIP + i, lv), ph);
                return a + fr * (wtRead(B.table(WT_SCLIP + i + 1, lv), ph) - a);
            }
            return y;
        }
        case 5: {                                    /* a WAVETABLE toward WAVE LEFT / RIGHT, its cycle bent on the way */
            float a = std::fabs(s);
            float w = 0.15f * std::sin(PI * a);
            float p2 = ph;
            if (w > 0.0005f) {
                p2 = ph + w * wtRead(sine, ph) * 0.159f;
                p2 = fracf(p2);
            }
            float y0 = wtRead(B.table(WT_WAVE + wv[o], lv), p2);
            if (a <= 0.0f)
                return y0;
            float y1 = wtRead(B.table(WT_WAVE + (s < 0.0f ? wl[o] : wr[o]), lv), p2);
            return y0 + a * (y1 - y0);
        }
        case 6: {                                    /* NOISE: red, white, violet, each toward the other two */
            float w = rndF(seed);
            v.nRed[o] = v.nRed[o] * 0.985f + 0.12f * w;
            float vi = (w - v.nPrev[o]) * 0.6f;
            v.nPrev[o] = w;
            float c[3] = {v.nRed[o] * 1.45f, w, vi};
            static const int SECOND[3] = {1, 0, 0}, THIRD[3] = {2, 2, 1};
            int t = wv[o];
            float y = c[t];
            if (s < 0.0f)
                y += -s * (c[SECOND[t]] - y);
            else if (s > 0.0f)
                y += s * (c[THIRD[t]] - y);
            return y;
        }
        default: return 0.0f;
        }
    };

    const int lpfPole4 = (int) P[L_POLE4];
    const float wk = 2.0f * PI * ics;
    const float wmax = 0.42f * csr;
    const float steal = 1.0f / (0.0045f * csr);
    bool sync[4];
    for (int o = 0; o < 4; o++)
        sync[o] = P[oscP(o, O_SYNC)] != 0 && kind[(o + 1) & 3] != 0 && kind[(o + 1) & 3] != 6 && kind[o] != 0 && kind[o] != 6;
    /* the character section's fixed corners */
    const float gK = 1.0f - std::exp(-2.0f * PI * 150.0f * ics), aK = 1.0f - std::exp(-2.0f * PI * 3200.0f * ics);
    const float fbHpK = 1.0f - 2.0f * PI * 12.0f * ics;
    float vb[CH];
    float wrapNow[4] = {-1, -1, -1, -1};
    float peakAmp = 0.0f;
    bool gone = false;

    for (int s = 0; s < N; s++) {
        for (int j = 0; j < nMoving; j++)
            cur[moving[j]] += stp[moving[j]];
        for (int i = 0; i < 4; i++)
            v.e[i].v = el[i] ? minf(v.e[i].v + ek[i], 1.0f) : minf(v.e[i].v + (et[i] - v.e[i].v) * ek[i], 1.0f);
        float ae = v.e[E_VCA].v;
        if (v.fade < 1.0f) {                     /* taken: out on a smooth curve, then the note it was taken for */
            v.fade -= steal;
            if (v.fade <= 0.0f) {
                v.fade = 1.0f;
                for (auto &e : v.e) {
                    e.v = 0.0f;
                    e.st = ES_IDLE;
                }
                if (v.pend) {
                    v.pend = false;
                    startVoice(v, v.layer, v.pkey, v.pnote, v.pvel, v.pdet, true);
                    for (int i = 0; i < 4; i++)
                        envStep(v.e[i], i, v, P, et[i], ek[i], el[i], csr);
                } else {
                    v.key = -1;
                    gone = true;
                }
                ae = 0.0f;
            } else {
                float f = v.fade;
                ae *= f * f * (3.0f - 2.0f * f);
            }
        }
        /* the audio-rate routes (from the oscillators' last sample) */
        float fFreq[5] = {}, fLvl[4] = {}, fShp[4] = {}, fCut = 0.0f, fHpf = 0.0f, fVca = 0.0f;
        for (int f = 0; f < v.nFast; f++) {
            const Fast &q = v.fast[f];
            float m = v.prev[q.osc] * q.amt;
            if (q.dst <= MD_OALL_FREQ)
                fFreq[q.dst - MD_O1_FREQ] += m * (24.0f / 127.0f);
            else if (q.dst <= MD_O4_LEVEL)
                fLvl[q.dst - MD_O1_LEVEL] += m * (0.42f / 127.0f);
            else if (q.dst <= MD_O4_SHAPE)
                fShp[q.dst - MD_O1_SHAPE] += m * (1.0f / 127.0f);
            else if (q.dst == MD_LPF_CUT)
                fCut += m * (164.0f / 127.0f);
            else if (q.dst == MD_HPF_CUT)
                fHpf += m;
            else
                fVca += m * (1.0f / 127.0f);
        }
        /* the oscillators, 4 to 1 (each synced to the one after it: 4 to 1's last sample, the rest to this one's) */
        float out[4] = {}, x = 0.0f;
        float wrapPrev0 = wrapNow[0];
        for (int o = 3; o >= 0; o--) {
            wrapNow[o] = -1.0f;
            if (kind[o] == 0)
                continue;
            int mo = (o + 1) & 3;
            float m = v.prev[mo];
            float fm = cur[S_FM + o], inc = cur[S_INC + o];
            if (fFreq[o] != 0.0f || fFreq[4] != 0.0f)
                inc *= fexp2((fFreq[o] + fFreq[4]) * (1.0f / 12.0f));
            if (fm > 0.0f && !linFM)
                inc *= fexp2(4.0f * fm * m);
            inc = clampf(inc, 0.0f, 0.48f);
            float shm = clampf(cur[S_SHM + o] + fShp[o], -1.0f, 1.0f);
            float pm = (fm > 0.0f && linFM) ? 1.3f * fm * fm * m : 0.0f;   /* (DX-style: the phase, up to ~8 radians) */
            float naive;
            if (kind[o] == 6) {
                naive = value(o, 0.0f, shm, v.seed, 0);
                out[o] = v.ring[o].out(naive);
            } else {
                float old = v.ph[o], ph = old + inc;
                float mw = mo == 0 ? wrapPrev0 : wrapNow[mo];
                if (sync[o] && kind[o] <= 3 && pm == 0.0f) {
                    /* a synced SAW, PULSE, TRIANGLE: straight pieces, every corner and the sync band-limited */
                    Pieces pc;
                    makePieces(pc, kind[o], shm);
                    float wasPh = old;
                    naive = piecesTick(tab, pc, v.ring[o], v.ph[o], inc, mw);
                    if (mw >= 0.0f)
                        wrapNow[o] = mw;
                    else if (v.ph[o] < wasPh)
                        wrapNow[o] = minf(v.ph[o] / maxf(inc, 1e-9f), 0.999f);
                    if (o == 0) {
                        v.subPh += cur[S_INC] * 0.5f;
                        if (v.subPh >= 1.0f)
                            v.subPh -= 1.0f;
                    }
                    out[o] = v.ring[o].out(naive);
                } else {
                if (sync[o] && mw >= 0.0f) {
                    /* hard sync: back to the start where the master came round, the jump band-limited */
                    float before = fracf(old + inc * (1.0f - mw));
                    float after = inc * mw;
                    float J = value(o, fracf(after + pm), shm, v.seed, lev[o]) - value(o, fracf(before + pm), shm, v.seed, lev[o]);
                    v.ring[o].add(tab, J, minf(mw, 0.999f), 0);
                    ph = after;
                    wrapNow[o] = mw;
                } else if (ph >= 1.0f) {
                    ph -= 1.0f;
                    wrapNow[o] = minf(ph / maxf(inc, 1e-9f), 0.999f);
                }
                v.ph[o] = ph;
                float rph = pm != 0.0f ? fracf(ph + pm) : ph;
                naive = value(o, rph, shm, v.seed, lev[o]);
                if (levOld[o] != lev[o]) {
                    float t = (float)(s + 1) * inv;
                    naive += (1.0f - t) * (value(o, rph, shm, v.seed, levOld[o]) - naive);
                }
                if (o == 0) {
                    v.subPh += cur[S_INC] * 0.5f;
                    if (v.subPh >= 1.0f)
                        v.subPh -= 1.0f;
                }
                out[o] = v.ring[o].out(naive);
                }
            }
            float am = cur[S_AM + o];
            float lvl = maxf(cur[S_LVL + o] + fLvl[o], 0.0f);
            float y = out[o] * lvl;
            if (am > 0.0f)
                y *= (1.0f - am) + am * m;
            x += y;
            out[o] = naive;
        }
        for (int o = 0; o < 4; o++)
            v.prev[o] = out[o];
        if (cur[S_SUB] > 0.0001f || kind[0] != 0)
            x += cur[S_SUB] * v.subRing.out(wtRead(sine, v.subPh));
        /* FEEDBACK: the voice's last output, a key-tuned delay back */
        if (cur[S_FBAMT] != 0.0f) {
            float rp = (float)v.fbW - cur[S_FBLEN];
            if (rp < 0.0f)
                rp += (float)FBN;
            int i0 = (int)rp;
            float fr = rp - (float)i0;
            float a = v.fb[i0 & (FBN - 1)], b = v.fb[(i0 + 1) & (FBN - 1)];
            float r = a + fr * (b - a);
            float hp = r - v.fbHpX + fbHpK * v.fbHpY;   /* (no DC round the loop) */
            v.fbHpX = r;
            v.fbHpY = flushDn(hp);
            x += 1.15f * softT(cur[S_FBAMT] * 1.6f * hp);
        }
        /* CHARACTER */
        if (cur[S_GIRTH] > 0.0005f) {
            v.gLp += gK * (x - v.gLp);
            float g = cur[S_GIRTH];
            x += g * (1.5f * v.gLp + 0.7f * softT(2.4f * v.gLp));
        }
        if (cur[S_AIR] > 0.0005f) {
            v.aLp += aK * (x - v.aLp);
            float h = x - v.aLp, a = cur[S_AIR];
            x += a * (1.3f * h + 0.9f * (softT(3.0f * h) - h));
        }
        if (cur[S_HACK] > 0.0005f) {
            float bits = 16.0f - 14.0f * std::pow(cur[S_HACK], 0.6f);
            float q = fexp2(1.0f - bits) * 1.6f;
            x = std::floor(x / q + 0.5f) * q;
        }
        if (cur[S_DEC] > 0.0005f) {
            float f = 1.0f + 15.0f * cur[S_DEC] * std::sqrt(cur[S_DEC]);
            v.decAcc += 1.0f / (f * (float)os);
            if (v.decAcc >= 1.0f) {
                v.decAcc -= std::floor(v.decAcc);
                v.decHold = x;
            }
            x = v.decHold;
        }
        if (cur[S_DRIVE] > 0.0005f) {
            float dr = cur[S_DRIVE], g = 1.0f + 22.0f * dr * dr;
            x = (softTAD(g * x + 0.12f * dr, v.adu) - softT(0.12f * dr)) / (1.0f + 0.22f * std::sqrt(g - 1.0f)) * (1.0f + 1.2f * dr);   /* (louder as it drives, evenly: it no longer sags at the top) */
        }
        x += 2e-5f * rndF(v.seed);              /* (the circuit's own hiss: what starts a filter singing) */
        /* the LOW-PASS: the Curtis 4-pole (four OTA stages, the resonance from the last) or the 2-pole */
        float u = cur[S_CUT] + cur[S_ENV] * v.e[E_LPF].v + fCut;
        float hz = minf(440.0f * fexp2((clampf(u, -20.0f, 175.0f) - 98.0f) * (1.0f / 12.0f)), wmax);
        float res = cur[S_RES], y;
        {   /* the resonance gives out towards the very top, as an analogue filter's does: no piercing whistle with the
             * LPF and RESONANCE all the way up (from 10 kHz to 17.5 kHz; self-oscillation below as before) */
            float t = clampf((std::log2(maxf(hz, 1.0f)) - 13.29f) * (1.0f / 0.81f), 0.0f, 1.0f);
            res *= 1.0f - RES_TOP_CUT * t * (2.0f - t);
        }
        if (lpfPole4) {
            float g = 1.0f - fexp2(-wk * hz * 1.4427f * 1.06f), k = res * 1.22f;
            float fb = 0.5f * (v.f[3] + v.ffb);
            v.ffb = v.f[3];
            float in = sat(x - 4.0f * k * fb);
            v.f[0] += g * ota(in - v.f[0]);
            v.f[1] += g * ota(v.f[0] - v.f[1]);
            v.f[2] += g * ota(v.f[1] - v.f[2]);
            v.f[3] += g * ota(v.f[2] - v.f[3]);
            y = v.f[3] * (1.0f + 0.45f * k);
        } else {
            float g = tanW(minf(PI * hz * ics, 1.2f)), kd = 2.0f - 1.85f * res;
            float a1 = 1.0f / (1.0f + g * (g + kd)), a2 = g * a1;
            float v3 = sat(x) - v.f[1], v1 = a1 * v.f[0] + a2 * v3, v2 = v.f[1] + g * v1;
            v.f[0] = softT(2.0f * v1 - v.f[0]);
            v.f[1] = 2.0f * v2 - v.f[1];
            y = v2 / (1.0f + 0.5f * res);
        }
        /* the HIGH-PASS: a 2-pole state variable (its RESONANCE pushed past the panel's top, it sings) */
        float hu = cur[S_HPF] + fHpf;
        if (hu > 0.2f || cur[S_HRES] > 0.01f) {
            float hh = minf(20.0f * fexp2(clampf(hu, 0.0f, 140.0f) * (10.0f / 127.0f)), 0.45f * csr);
            float g = tanW(minf(PI * hh * ics, 1.2f)), kd = 2.0f - 1.9f * minf(cur[S_HRES], 1.06f);
            float a1 = 1.0f / (1.0f + g * (g + kd)), a2 = g * a1;
            float v3 = y - v.h2, v1 = a1 * v.h1 + a2 * v3, v2 = v.h2 + g * v1;
            v.h1 = softT(2.0f * v1 - v.h1);
            v.h2 = 2.0f * v2 - v.h2;
            y = y - kd * v1 - v2;
        }
        /* the VCA */
        float amp = clampf(cur[S_VBASE] + cur[S_VAMT] * ae + fVca, 0.0f, 1.0f);
        if (cur[S_VBASE] > 0.0f && v.fade < 1.0f)
            amp *= v.fade;
        peakAmp = maxf(peakAmp, amp);
        float o2 = y * amp;
        v.fb[v.fbW] = o2;
        v.fbW = (v.fbW + 1) & (FBN - 1);
        if (os == 2) {
            if (s & 1)
                vb[s >> 1] = v.down.down(v.pendS, o2);
            else
                v.pendS = o2;
        } else
            vb[s] = o2;
    }
    v.lastAmp = peakAmp;

    /* the voice's level and place, then its four DELAYS */
    float gain = v.sm[S_PGM];
    float p0 = v.sm[S_PAN];
    float gl = minf(1.0f, 1.0f - p0), gr = minf(1.0f, 1.0f + p0);
    float tailNow = 0.0f;
    bool anyDelay = false;
    for (int k = 0; k < 4; k++)
        anyDelay |= P[dlyP(k, D_AMT)] > 0 || d[MD_D1_AMT + k] > 0.5f;
    if (anyDelay || v.tail > 1e-5f) {
        float ksm = 1.0f - std::exp(-1.0f / (0.06f * sr));   /* (a time changed: the tape glides, 60 ms) */
        for (int k = 0; k < 4; k++) {
            Delay &D = v.d[k];
            float amt = clampf((float)P[dlyP(k, D_AMT)] + d[MD_D1_AMT + k], 0.0f, 127.0f) / 127.0f;
            float fbk = clampf((float)P[dlyP(k, D_FB)] + d[MD_D1_FB + k], 0.0f, 127.0f) / 127.0f * 0.97f;
            float ms;
            if (P[dlyP(k, D_SYNC)]) {
                ms = DLYSYNC_BEATS[dlySyncIndex(P[dlyP(k, D_TIME)])] * 60000.0f / maxf(ly.bpmNow, 20.0f);
                while (ms > 1000.0f)
                    ms *= 0.5f;
            } else
                ms = delayMs((float)P[dlyP(k, D_TIME)] + d[MD_D1_TIME + k] * 2.0f);
            float want = clampf(ms * 0.001f * sr, 1.0f, (float)dlyN - 4.0f);
            if (D.time < 0.0f)
                D.time = want;
            const float fv = P[dlyP(k, D_FILT)];
            bool hpMode = P[dlyP(k, D_MODE)] != 0;
            float fc = hpMode ? 20.0f * std::exp2((float)fv * (9.0f / 127.0f)) : 20.0f * std::exp2((float)fv * (10.0f / 127.0f));
            float fk = 1.0f - std::exp(-2.0f * PI * minf(fc, 0.45f * sr) / sr);
            bool filt = hpMode ? fv > 0 : fv < 127;
            float dp = clampf(((float)P[dlyP(k, D_PAN)] + d[MD_D1_PAN + k] * 0.5f - 64.0f) / 64.0f, -1.0f, 1.0f);
            float tl = minf(1.0f, 1.0f - dp) * gain, tr = minf(1.0f, 1.0f + dp) * gain;
            const float kga = 1.0f - std::exp(-1.0f / (0.010f * sr));
            const int M = dlyN - 1;
            for (int i = 0; i < CH; i++) {
                D.time += (want - D.time) * ksm;
                float rp = (float)D.w - D.time;
                if (rp < 0.0f)
                    rp += (float)dlyN;
                int i0 = (int)rp;
                float fr = rp - (float)i0;
                float a = D.buf[i0 & M], b = D.buf[(i0 + 1) & M];
                float r = a + fr * (b - a);
                float q = r;
                if (filt) {
                    D.lp += fk * (q - D.lp);
                    q = hpMode ? q - D.lp : D.lp;
                }
                float wv2 = vb[i] + fbk * q;
                wv2 = wv2 > 1.5f || wv2 < -1.5f ? 1.5f * softT(wv2 / 1.5f) : wv2;
                D.buf[D.w] = wv2;
                D.w = (D.w + 1) & M;
                D.ga += (amt - D.ga) * kga;
                Lo[i] += r * tl * D.ga;
                Ro[i] += r * tr * D.ga;
                tailNow = maxf(tailNow, std::fabs(wv2));
            }
            D.lp = flushDn(D.lp);
        }
    }
    v.tail = tailNow;
    for (int i = 0; i < CH; i++) {
        float o2 = vb[i] * gain;
        Lo[i] += o2 * gl;
        Ro[i] += o2 * gr;
    }
    /* finished: its amp envelope at its end (and its delays quiet), its key let go */
    if (v.e[E_VCA].st == ES_REL && v.e[E_VCA].v < 3.2e-4f && !v.pend) {
        for (auto &e : v.e) {
            e.v = 0.0f;
            e.st = ES_IDLE;
        }
    }
    if ((gone || v.e[E_VCA].st == ES_IDLE) && !v.pend && !v.gate && v.tail < 2e-5f) {
        v.layer = -1;
        v.key = -1;
    }
    for (float &f : v.f)
        f = flushDn(f);
    v.ffb = flushDn(v.ffb);
    v.h1 = flushDn(v.h1);
    v.h2 = flushDn(v.h2);
    v.nRed[0] = flushDn(v.nRed[0]);
    v.gLp = flushDn(v.gLp);
    v.aLp = flushDn(v.aLp);
    v.down.flush();
}

/* ------------------------------------------------------------------ the layer's DISTORTION --- */
void Engine::distortion(Layer &ly, float *L, float *R)
{
    float want = (float)ly.P[L_DIST] / 127.0f;
    float step = (want - ly.dAmt) / (float)CH;
    if (ly.dAmt < 1e-4f && want < 1e-4f) {
        ly.dAmt = 0.0f;
        return;
    }
    const float tk = 1.0f - std::exp(-2.0f * PI * 7500.0f / sr);
    float *ch[2] = {L, R};
    for (int i = 0; i < CH; i++) {
        ly.dAmt += step;
        float a = maxf(ly.dAmt, 0.0f), g = 1.0f + 48.0f * a * a, bias = 0.08f * a;   /* (the ramp can land a hair under 0) */
        float comp = 1.0f / (1.0f + 2.2f * std::sqrt(a));
        for (int c = 0; c < 2; c++) {
            float x = ch[c][i], u0, u1;
            ly.dUp[c].up(x, u0, u1);
            auto shape = [&](float s) {
                float t = g * s + bias;
                float pos = softT(t), neg = softT(t * 1.25f) * 0.8f;   /* (an asymmetric diode pair) */
                return (t >= 0.0f ? pos : neg) - softT(bias);
            };
            u0 = shape(u0);
            u1 = shape(u1);
            float y = ly.dDn[c].down(u0, u1);
            ly.dTone[c] += tk * (y - ly.dTone[c]);
            float wet = (ly.dTone[c] * 0.65f + y * 0.35f) * comp;
            ch[c][i] = x + minf(1.0f, a * 6.0f) * (wet - x);
        }
    }
    ly.dAmt = want;
    for (int c = 0; c < 2; c++) {
        ly.dUp[c].flush();
        ly.dDn[c].flush();
        ly.dTone[c] = flushDn(ly.dTone[c]);
    }
}

/* ------------------------------------------------------------------ render --- */
void Engine::chunk()
{
    const float dt = (float)CH / sr;
    {
        /* the wheels, the pressure, the pedals, the sliders and CC 74 glide (5 ms) */
        const float in[11] = {bendV, mwV, prV, brV, ftV, exV, sl[0], sl[1], sl[2], sl[3], bright};
        const float kc = 1.0f - std::exp(-dt / 0.005f);
        for (int i = 0; i < 11; i++)
            ctl[i] = flushDn(ctl[i] + (in[i] - ctl[i]) * kc);
    }
    for (int l = 0; l < 2; l++) {
        Layer &ly = L_[l];
        std::memset(bufL[l], 0, sizeof bufL[l]);
        std::memset(bufR[l], 0, sizeof bufR[l]);
        clockChunk(l);
        /* the layer's free-running LFOs (WAVE RESET off: every voice in step with these) */
        for (int k = 0; k < 4; k++) {
            const float *P = ly.P;
            if (P[lfoP(k, LF_SYNC)]) {
                double cyc = LFOSYNC_BEATS[lfoSyncIndex(P[lfoP(k, LF_FREQ)])];
                double ph = ly.pos / cyc;
                float nph = (float)(ph - std::floor(ph));
                if (nph < ly.lfoPh[k])
                    ly.lfoSh[k] = 0.5f + 0.5f * rndF(ly.lfoSeed);
                ly.lfoPh[k] = nph;
            } else {
                ly.lfoPh[k] += lfoHz(ly, k, 0.0f) * dt;
                if (ly.lfoPh[k] >= 1.0f) {
                    ly.lfoPh[k] -= std::floor(ly.lfoPh[k]);
                    ly.lfoSh[k] = 0.5f + 0.5f * rndF(ly.lfoSeed);
                }
            }
            ly.lfoShow[k] = lfoShape(P[lfoP(k, LF_SHAPE)], ly.lfoPh[k], ly.lfoSh[k]);
        }
    }
    for (auto &v : V) {
        if (v.layer < 0)
            continue;
        voiceChunk(v, bufL[v.layer >= 0 ? v.layer : 0], bufR[v.layer >= 0 ? v.layer : 0]);
    }
    for (int l = 0; l < 2; l++) {
        Layer &ly = L_[l];
        distortion(ly, bufL[l], bufR[l]);
        float vol = (float)ly.P[L_LAYER_VOL] / 127.0f, vs = (vol - ly.vol) / (float)CH;
        for (int i = 0; i < CH; i++) {
            ly.vol += vs;
            float xl = bufL[l][i] * ly.vol, xr = bufR[l][i] * ly.vol;
            ly.dcL = xl - ly.dcxL + dcK * ly.dcL;
            ly.dcR = xr - ly.dcxR + dcK * ly.dcR;
            ly.dcxL = xl;
            ly.dcxR = xr;
            bufL[l][i] = ly.dcL;
            bufR[l][i] = ly.dcR;
        }
        ly.dcL = flushDn(ly.dcL);
        ly.dcR = flushDn(ly.dcR);
        ly.lastOut = 0.5f * (bufL[l][CH - 1] + bufR[l][CH - 1]);
    }
    /* the output stage (AnalogOut.h, as OBERBUERGERMEISTER's): a little low weight, highs guarded, a limiter that rides
       the gain - a big chord comes out quieter, never distorted */
    for (int s = 0; s < CH; s++) {
        outL[s] = bufL[0][s] + bufL[1][s];
        outR[s] = bufR[0][s] + bufR[1][s];
    }
    aout.process(outL, outR, CH);
}

void Engine::render(float *L, float *R, int n)
{
    keyClock += (unsigned)n;
    while (n > 0) {
        if (gpos >= CH) {
            chunk();
            gpos = 0;
        }
        int k = std::min(CH - gpos, n);
        std::memcpy(L, outL + gpos, sizeof(float) * (size_t)k);
        std::memcpy(R, outR + gpos, sizeof(float) * (size_t)k);
        gpos += k;
        L += k;
        R += k;
        n -= k;
    }
}

int Engine::voicesSounding() const
{
    int n = 0;
    for (const auto &v : V)
        n += v.layer >= 0 && v.e[E_VCA].st != ES_IDLE;
    return n;
}
float Engine::voiceLevel(int i) const
{
    if (i < 0 || i >= MAXV || V[i].layer < 0)
        return 0.0f;
    return maxf(V[i].e[E_VCA].v, minf(1.0f, V[i].tail * 2.0f));
}
} // namespace pt
