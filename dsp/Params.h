/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12's parameters, laid out as a Prophet 12 program: two layers (A and B) of the same parameters, and the
 * program's own (SPLIT / STACK, the split point). Every value is an integer in the Prophet 12's own range (LPF
 * FREQUENCY 0..164, SHAPE MOD -64..63, FEEDBACK -127..127, DELAY TIME 0..255, ...), so what the display shows is what
 * the original's display shows.
 *
 * The modulation sources and destinations follow the Prophet 12's (its manual, appendices A and B): 27 sources and
 * 98 destinations, the same order. */
#pragma once
#include <cstdint>

namespace pt
{
/* ------------------------------------------------------------------ choices --- */
enum OscShape {
    SH_OFF, SH_SAW, SH_PULSE, SH_TRI, SH_SINE,
    SH_WAVE1, /* .. the twelve wavetables (WAVE_NAME) .. */ SH_WAVE12 = SH_WAVE1 + 11,
    SH_RED, SH_WHITE, SH_VIOLET, NSHAPE
};
constexpr int NWAVE = 12;
enum LfoShape { LS_TRI, LS_REVSAW, LS_SAW, LS_SQUARE, LS_PULSE1, LS_PULSE2, LS_PULSE3, LS_RANDOM, NLFOSHAPE };
enum GlideMode { GM_RATE, GM_RATE_A, GM_TIME, GM_TIME_A, NGLIDEMODE };
enum KeyAssign { KA_LOW, KA_LOW_R, KA_HIGH, KA_HIGH_R, KA_LAST, KA_LAST_R, NKEYASSIGN };
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_ASSIGN, AM_RANDOM, NARPMODE };
enum LayerMode { LM_SINGLE, LM_STACK, LM_SPLIT };
enum Divide {
    DV_HALF, DV_QUARTER, DV_8, DV_8HALF, DV_8FULL, DV_8TRIP, DV_16, DV_16HALF, DV_16FULL, DV_16TRIP, DV_32, NDIVIDE
};
constexpr int NDLYSYNC = 12, NLFOSYNC = 16;

/* the modulation sources (appendix A) */
enum ModSrc {
    MS_OFF, MS_OSC1, MS_OSC2, MS_OSC3, MS_OSC4, MS_LFO1, MS_LFO2, MS_LFO3, MS_LFO4, MS_ENV_LPF, MS_ENV_VCA, MS_ENV3,
    MS_ENV4, MS_PITCHBEND, MS_MODWHEEL, MS_SL1_POS, MS_SL2_POS, MS_SL1_PRES, MS_SL2_PRES, MS_AFTERTOUCH, MS_BREATH,
    MS_FOOT, MS_EXPRESSION, MS_VELOCITY, MS_NOTE, MS_RANDOM, MS_DC, MS_AUDIO, NMODSRC
};
/* the destinations (appendix B) */
enum ModDst {
    MD_OFF,
    MD_O1_FREQ, MD_O2_FREQ, MD_O3_FREQ, MD_O4_FREQ, MD_OALL_FREQ,
    MD_O1_LEVEL, MD_O2_LEVEL, MD_O3_LEVEL, MD_O4_LEVEL,
    MD_O1_SHAPE, MD_O2_SHAPE, MD_O3_SHAPE, MD_O4_SHAPE,
    MD_SUB,
    MD_O1_FM, MD_O2_FM, MD_O3_FM, MD_O4_FM, MD_OALL_FM,
    MD_O1_AM, MD_O2_AM, MD_O3_AM, MD_O4_AM, MD_OALL_AM,
    MD_SLOP, MD_AIR, MD_GIRTH, MD_HACK, MD_DECIMATE, MD_DRIVE,
    MD_LPF_CUT, MD_LPF_RES, MD_HPF_CUT, MD_HPF_RES, MD_VCA, MD_PAN, MD_PAN_SPREAD, MD_FB_AMT, MD_FB_TUNE,
    MD_D1_AMT, MD_D2_AMT, MD_D3_AMT, MD_D4_AMT,
    MD_D1_TIME, MD_D2_TIME, MD_D3_TIME, MD_D4_TIME,
    MD_D1_FB, MD_D2_FB, MD_D3_FB, MD_D4_FB,
    MD_D1_PAN, MD_D2_PAN, MD_D3_PAN, MD_D4_PAN,
    MD_LFO1_FREQ, MD_LFO2_FREQ, MD_LFO3_FREQ, MD_LFO4_FREQ,
    MD_LFO1_AMT, MD_LFO2_AMT, MD_LFO3_AMT, MD_LFO4_AMT,
    MD_ELPF_AMT, MD_EVCA_AMT, MD_E3_AMT, MD_E4_AMT,
    MD_ELPF_ATT, MD_EVCA_ATT, MD_E3_ATT, MD_E4_ATT, MD_EALL_ATT,
    MD_ELPF_DEC, MD_EVCA_DEC, MD_E3_DEC, MD_E4_DEC, MD_EALL_DEC,
    MD_ELPF_REL, MD_EVCA_REL, MD_E3_REL, MD_E4_REL, MD_EALL_REL,
    MD_MOD1_AMT, MD_MOD16_AMT = MD_MOD1_AMT + 15,
    NMODDST
};

/* -------------------------------------------------------- a layer's parameters --- */
/* an oscillator's (four, OSC_N each) */
enum { O_SHAPE, O_SHMOD, O_WAVEL, O_WAVER, O_PITCH, O_FINE, O_KEY, O_RESET, O_SYNC, O_LEVEL, O_FM, O_AM, O_GLIDE, OSC_N };
/* a delay's (four) */
enum { D_TIME, D_AMT, D_FB, D_SYNC, D_FILT, D_MODE, D_PAN, DLY_N };
/* an LFO's (four) */
enum { LF_FREQ, LF_SHAPE, LF_AMT, LF_DEST, LF_SYNC, LF_PHASE, LF_SLEW, LF_RESET, LFO_N };
/* an auxiliary envelope's (ENVELOPE 3 and 4) */
enum { E_DEST, E_AMT, E_VEL, E_DEL, E_ATT, E_DEC, E_SUS, E_REL, E_REP, AUX_N };
/* a mod slot's (sixteen) */
enum { M_SRC, M_AMT, M_DST, MOD_N };

enum LayerParam {
    L_OSC1 = 0,
    L_OSC_END = L_OSC1 + 4 * OSC_N,
    L_SLOP = L_OSC_END, L_SUB, L_FM_MODE,
    /* CHARACTER */
    L_GIRTH, L_AIR, L_HACK, L_DECIMATE, L_DRIVE,
    /* LOW-PASS FILTER (and its envelope) */
    L_CUTOFF, L_RESO, L_KEYAMT, L_FVEL, L_FENV_AMT, L_POLE4, L_FDEL, L_FATT, L_FDEC, L_FSUS, L_FREL, L_FREP,
    /* HIGH-PASS FILTER */
    L_HPF_CUT, L_HPF_RES, L_HPF_KEY,
    /* AMPLIFIER (and its envelope) */
    L_AENV_AMT, L_AVEL, L_PGM_VOL, L_PAN_SPREAD, L_ADEL, L_AATT, L_ADEC, L_ASUS, L_AREL, L_AREP,
    /* FEEDBACK */
    L_FB_AMT, L_FB_TUNE,
    /* DELAY */
    L_DLY1,
    L_DLY_END = L_DLY1 + 4 * DLY_N,
    /* LFOs */
    L_LFO1 = L_DLY_END,
    L_LFO_END = L_LFO1 + 4 * LFO_N,
    /* AUX ENVELOPES 3, 4 */
    L_ENV3 = L_LFO_END,
    L_ENV_END = L_ENV3 + 2 * AUX_N,
    /* MODULATION: sixteen slots */
    L_MOD1 = L_ENV_END,
    L_MOD_END = L_MOD1 + 16 * MOD_N,
    /* DISTORTION, UNISON, GLIDE, the wheel, the ARPEGGIATOR, the layer's volume */
    L_DIST = L_MOD_END, L_UNISON, L_UNI_MODE, L_UNI_DETUNE, L_KEY_ASSIGN, L_GLIDE, L_GLIDE_MODE, L_PB_UP, L_PB_DOWN,
    L_ARP_ON, L_ARP_MODE, L_ARP_RANGE, L_ARP_REPEAT, L_DIVIDE, L_BPM, L_ARP_LATCH, L_LAYER_VOL,
    /* VCM: each voice card its own small character (swtd_vcm.h; 0: off) */
    L_VCM,
    NLAYER
};
inline int oscP(int o, int p) { return L_OSC1 + o * OSC_N + p; }
inline int dlyP(int d, int p) { return L_DLY1 + d * DLY_N + p; }
inline int lfoP(int k, int p) { return L_LFO1 + k * LFO_N + p; }
inline int envP(int e, int p) { return L_ENV3 + e * AUX_N + p; }   /* e: 0 ENVELOPE 3, 1 ENVELOPE 4 */
inline int modP(int s, int p) { return L_MOD1 + s * MOD_N + p; }

/* the program's own */
enum ProgramParam { G_LAYER_MODE, G_SPLIT_POINT, G_EDIT_B, NPROGRAM };

enum Kind : uint8_t {
    K_NUM,      /* a number as it is */
    K_SIGNED,   /* with its sign (+12, -3) */
    K_CHOICE,   /* a name from the list */
    K_ONOFF,
    K_NOTE,     /* a MIDI note's name (C3, F#4) */
    K_PITCH,    /* an oscillator's pitch, the Prophet 12's names (C 0 .. C 10) */
    K_FBTUNE,   /* the feedback's tuning (C 0 .. C 4) */
    K_LFOFREQ,  /* 0..127, a note value when synced */
    K_DTIME,    /* a delay's time: ms (appendix C), a note value when synced */
    K_SHMOD,    /* SHAPE MOD -64..63 */
    K_OCT       /* the arp's range: 1..3 octaves */
};

struct ParamDef {
    const char *id;           /* the host's id (stable: saved projects) */
    const char *name;         /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef LAYER[NLAYER];
extern const ParamDef PROGRAM[NPROGRAM];
extern const char *const MODSRC_NAME[NMODSRC];
extern const char *const MODDST_NAME[NMODDST];
extern const char *const SHAPE_NAME[NSHAPE];
extern const char *const WAVE_NAME[NWAVE];
extern const char *const LFOSHAPE_NAME[NLFOSHAPE];
extern const char *const DIVIDE_NAME[NDIVIDE];
extern const char *const LFOSYNC_NAME[NLFOSYNC];
extern const char *const DLYSYNC_NAME[NDLYSYNC];
extern const float LFOSYNC_BEATS[NLFOSYNC];
extern const float DLYSYNC_BEATS[NDLYSYNC];

/* the delay time 0..255 in ms (appendix C: 0.9556 ms, semitone steps to 124.7 ms at 85, then 5.149 ms a step to 1 s) */
float delayMs(float v);
/* a synced value's index (an LFO's 0..127 or a delay's 0..255 over the note values) */
inline int lfoSyncIndex(int v) { int i = v * NLFOSYNC / 128; return i < 0 ? 0 : i >= NLFOSYNC ? NLFOSYNC - 1 : i; }
inline int dlySyncIndex(int v) { int i = v * NDLYSYNC / 256; return i < 0 ? 0 : i >= NDLYSYNC ? NDLYSYNC - 1 : i; }
/* an LFO's rate (unsynced) in Hz: 0.03 Hz .. about 160 Hz */
float lfoHzOf(float v);

/* the value as the display shows it (a layer's parameter p, value v; synced: the LFO's or delay's SYNC is on) */
void paramText(int p, int v, char *out, int n, bool synced = false);

/* a whole program: both layers, the program's parameters */
constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t layer[2][NLAYER];
    int16_t prog[NPROGRAM];
};
void programInit(Program &p);                         /* the BASIC PATCH (the Prophet 12's) */
void layerInit(int16_t *L);

} // namespace pt
