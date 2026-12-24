/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12's engine: a Prophet 12 in the manner of PROPHET 67 and REEVES (their ladder, half-bands and envelopes).
 *
 * A voice, as the Prophet 12's signal runs:
 *   oscillators  four, each SAW (SHAPE MOD: its symmetry), PULSE (width), TRIANGLE (width), SINE (an octave added, or
 *                clipped), twelve WAVETABLES (morphed toward WAVE LEFT / WAVE RIGHT), or RED / WHITE / VIOLET noise (morphed
 *                into each other). Band-limited tables (Waves.h) read with a Hermite curve. In a ring: oscillator 2
 *                modulates 1, 3 modulates 2, 4 modulates 3, 1 modulates 4: hard SYNC (its jump smoothed by a band-limited
 *                step), FM (exponential, or linear as a DX's), AM. A sine SUB OCTAVE under oscillator 1, SLOP, glide per
 *                oscillator, KEY FOLLOW and WAVE RESET each
 *   character    GIRTH (a low shelf that thickens), AIR (a high shelf that adds sheen), HACK (fewer bits), DECIMATION
 *                (a lower rate), DRIVE (tape saturation)
 *   feedback     the voice's output after the VCA, through a delay tuned to the key (TUNING C 0..C 4), back into the
 *                character section (AMOUNT -127..127): from body and movement to a ringing, singing tone
 *   filters      the Curtis-style low-pass (4-pole, self-oscillating, or 2-pole), then a 2-pole resonant high-pass
 *   amplifier    the VCA, PAN SPREAD
 *   delay        four delays per voice, each with its own time (or a note value), amount, feedback, a low- or high-pass
 *                in its feedback and a place in the stereo field: echoes, chorus, flanger, small rooms
 * The oscillators, the character section, the feedback loop and the filters run at twice the rate (HIGH) or at it
 * (ECO); the delays at it.
 *
 * Per layer: four envelopes (LPF, VCA, 3, 4: DADSR with REPEAT), four LFOs per voice (eight shapes, PHASE, SLEW, WAVE
 * RESET, SYNC), sixteen mod slots of 27 sources and 98 destinations (the oscillators as sources at audio rate on the
 * destinations that hear it: pitch, level, shape, the filters, the VCA), DISTORTION, UNISON, GLIDE, the ARPEGGIATOR.
 * Twelve voices: SINGLE all to A, STACK A+B and SPLIT A|B six each.
 *
 * The engine renders in chunks of 16 samples (the modulation's rate); notes land on the next chunk. All calls from
 * the audio thread. */
#pragma once
#include "Dsp.h"
#include "Params.h"
#include "Waves.h"
#include "swtd_vcm.h"
#include "AnalogOut.h"
#include <vector>

namespace pt
{
constexpr int MAXV = 12, CH = 16, NKEYS = 32;
constexpr int FBN = 32768;                       /* the feedback line (at the oscillators' rate) */

/* the program as it sounds: a knob on its way (swtd::Glide) is between two steps. (Program's own: whole numbers) */
struct Live : Program {
    float layer[2][NLAYER];
    float prog[NPROGRAM];
    Live &operator=(const Program &o)
    {
        static_cast<Program &>(*this) = o;
        for (int l = 0; l < 2; l++)
            for (int i = 0; i < NLAYER; i++)
                layer[l][i] = o.layer[l][i];
        for (int i = 0; i < NPROGRAM; i++)
            prog[i] = o.prog[i];
        return *this;
    }
    static int16_t whole(float v) { return (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f); }
    void setLayer(int l, int i, float v) { layer[l][i] = v; Program::layer[l][i] = whole(v); }
    void setProg(int i, float v) { prog[i] = v; Program::prog[i] = whole(v); }
};

class Engine
{
public:
    long voiceStarts(int i) const { return V[i].starts; }   /* (for the tests) */
    Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int layer, int p, float v);
    void setProgramParam(int p, float v);
    void setQuality(int q);                      /* 1 HIGH: the voices at 2x; 0 ECO: at the rate */
    void setVoices(int n);                       /* 12 (the Prophet 12's) or 6 (half the CPU) */
    int voiceCount() const { return nVoices; }
    int quality() const { return os == 2 ? 1 : 0; }

    void noteOn(int note, float vel);            /* vel 0..1 */
    /* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74:
       its cutoff) come on its channel; channel 1 stays for everything. noteChannel: the next note-on's channel */
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v);
    void mpePressure(int ch, float v);
    void mpeSlide(int ch, float v);
    void noteOff(int note);
    void sustain(bool on);
    void hold(bool on);
    bool holding() const { return holdOn; }
    void bend(float v);                          /* -1..1 */
    void modWheel(float v);                      /* 0..1 */
    void pressure(float v);
    void breath(float v);
    void foot(float v);
    void expression(float v);
    void slider(int i, float pos, float pres);   /* the touch sliders (from MIDI) */
    void brightness(float v);                    /* CC 74: -1..1 around the LPF knob, 0 none */
    void allOff();
    int keyDown(int note) const { return note >= 0 && note < 128 ? keyCount[note] : 0; }
    void panic();
    /* the host's transport: playing, its position (quarters), its tempo; sync: follow it (else the layers' BPM) */
    void host(bool playing, double ppq, double bpm, bool sync);

    void render(float *L, float *R, int n);

    /* for the editor */
    int voicesSounding() const;
    float voiceLevel(int v) const;
    int voiceLayer(int v) const { return v >= 0 && v < MAXV ? V[v].layer : -1; }
    bool clockBeat(int layer) const;
    float bpmNow(int layer) const { return L_[layer].bpmNow; }
    float lfoValue(int layer, int k) const { return L_[layer].lfoShow[k]; }

private:
    struct Env {
        float v = 0.0f, dly = 0.0f;
        uint8_t st = 0;
    };
    enum { ES_IDLE, ES_DELAY, ES_ATT, ES_DEC, ES_REL };
    enum { E_LPF, E_VCA, E_3, E_4 };

    /* an audio-rate route: an oscillator into a destination that hears every sample */
    struct Fast {
        int8_t osc;
        int8_t dst;
        float amt;
    };

    struct Delay {
        float *buf = nullptr;
        int w = 0;
        float time = -1.0f;                      /* in samples, gliding */
        float lp = 0.0f, hpx = 0.0f, hpy = 0.0f;
        float ga = 0.0f;                         /* its AMOUNT, gliding (10 ms): a jump is no click */
    };

    struct Voice {
        long starts = 0;                         /* (how often it was struck: for the tests) */
        int layer = -1, note = -1, key = -1;
        int ch = 0;                              /* MPE: its channel; its own bend, pressure, slide (around 0) */
        float mbend = 0.0f, mpress = 0.0f, mslide = 0.0f;
        bool gate = false, sus = false;
        float vel = 0.0f, uniDet = 0.0f, rnd = 0.0f;
        float p[4] = {60, 60, 60, 60}, t[4] = {60, 60, 60, 60}, gr[4] = {};   /* each oscillator's pitch, glide */
        float ph[4] = {}, prev[4] = {}, subPh = 0.0f;
        int lev[4] = {-1, -1, -1, -1};               /* each oscillator's band limit, the last chunk */
        BlRing ring[4], subRing;
        float nRed[4] = {}, nPrev[4] = {};
        float dr[4] = {}, dt[4] = {};
        float vcmC[4] = {}, vcmT[4] = {}, vcmCut = 0.0f, vcmRes = 0.0f, vcmEnv = 1.0f, vcmLvl = 1.0f;   /* its VCM card */
        int drn = 0;
        Env e[4];
        float lph[4] = {}, lsh[4] = {}, lslew[4] = {}, lout[4] = {};
        /* character */
        float gLp = 0.0f, aLp = 0.0f, decAcc = 1.0f, decHold = 0.0f;
        /* feedback */
        float *fb = nullptr;
        int fbW = 0;
        float fbHpX = 0.0f, fbHpY = 0.0f, fbLen = 100.0f;
        /* filters */
        float f[4] = {}, ffb = 0.0f, h1 = 0.0f, h2 = 0.0f;
        HalfBand down;
        float pendS = 0.0f;
        /* delays */
        Delay d[4];
        float tail = 0.0f;
        /* the ramped values */
        float sm[64] = {};
        bool smOk = false;
        float kn[3][2] = {};
        float adu = 0.0f;                        /* DRIVE: its last input (ADAA) */                     /* CUTOFF, RESONANCE, DRIVE eased in two stages (no stairs) */
        uint32_t seed = 1, age = 0;
        float dst[NMODDST] = {};
        Fast fast[16];
        int nFast = 0;
        bool panRouted = false;
        float fade = 1.0f;
        int pnote = -1, pkey = -1;
        float pvel = 0.0f, pdet = 0.0f;
        bool pend = false;
        float panSlot = 0.0f;
        float lastAmp = 0.0f;
    };

    struct Layer {
        const float *P = nullptr;
        swtd_vcm_card_t vcm[MAXV * 4] = {};    /* VCM: a card per voice and oscillator */
        int vcmAt = -1;
        float lfoPh[4] = {}, lfoSh[4] = {}, lfoShow[4] = {};
        uint32_t lfoSeed = 0x9E3779B9u;
        int8_t keys[NKEYS];
        float keyVel[NKEYS];
        int nKeys = 0;
        float lastPitch = 60.0f;
        bool anyHeld = false;
        double pos = 0.0;
        float bpmNow = 120.0f;
        long stepIdx = -1;
        bool stepHigh = false;
        int8_t arpNotes[NKEYS];
        float arpVel[NKEYS];
        int arpN = 0, arpI = -1, arpDir = 1, arpRep = 0, arpPlaying = -1;
        bool arpLatched = false;
        float lastOut = 0.0f;
        int uniN = 1;
        /* DISTORTION (2x) */
        HalfBand dUp[2], dDn[2];
        float dTone[2] = {}, dAmt = 0.0f;
        float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0;
        float vol = 1.0f;
    };

    Live prog;
    Layer L_[2];
    Voice V[MAXV];
    std::vector<float> fbMem, dlyMem;
    int dlyN = 1;
    int os = 2, nVoices = MAXV;
    float sr = 44100.0f, csr = 88200.0f;
    const float *tab = nullptr;
    const WaveBank *bank = nullptr;
    uint32_t ageN = 0, noiseSeed = 0x2545F491u;
    float bendV = 0, mwV = 0, prV = 0, brV = 0, ftV = 0, exV = 0, sl[4] = {}, bright = 0.0f;
    float ctl[11] = {};
    bool mpe = false;
    int noteCh = 0;
    float chBend[17] = {}, chPress[17] = {}, chSlide[17] = {};
    float dcK = 0.999f;
    swtdout::AnalogOut aout;                 /* the output stage (warmth, high guard, limiter) */
    bool susOn = false, holdOn = false;
    bool hostPlaying = false, hostSync = true;
    double hostPpq = 0.0, hostBpm = 120.0;
    float bufL[2][CH] = {}, bufR[2][CH] = {};
    float outL[CH] = {}, outR[CH] = {};
    int gpos = CH;

    int cap(int layer) const;
    int base(int layer) const;
    void layerKey(int l, int note, float vel, bool down);
    void playNote(int l, int key, int note, float vel);
    void stopNote(int l, int key);
    void startVoice(Voice &v, int l, int key, int note, float vel, float det, bool retrig);
    int findVoice(int l);
    void unisonUpdate(int l, bool newKey, bool keyUp = false);
    int uniNote[2] = {-1, -1};                   /* (the note each layer's unison stack plays) */
    void releaseVoice(Voice &v);
    void chunk();
    void clockChunk(int l);
    void arpStep(int l);
    void arpRebuild(int l);
    void voiceChunk(Voice &v, float *L, float *R);
    void modulate(Voice &v, const Layer &ly, const float *src);
    float lfoHz(const Layer &ly, int k, float extra) const;
    void envGate(Env &e, const float *P, int ei);
    void envStep(Env &e, int ei, const Voice &v, const float *P, float &tgt, float &k, bool &lin, float rate);
    void distortion(Layer &ly, float *L, float *R);
    unsigned char keyCount[128] = {};   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned keyAgain[128] = {};   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyClock = 0;
};
} // namespace pt
