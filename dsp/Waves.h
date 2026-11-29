/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12's oscillator tables. Every pitched shape is a single cycle of 2048 points, kept at ten band limits (512
 * harmonics, 256, ... 1): an oscillator reads the table with as many harmonics as its pitch allows, so nothing folds
 * back below the audible top, from C 0 to C 10, under FM too. Read with a 4-point Hermite curve.
 *
 *   SAW SYMMETRY   nine frames from the sawtooth (SHAPE MOD 0) to the triangle (+63): the ramp's fall widening
 *   TRI WIDTH      nine frames of the triangle squeezed into less of the cycle (SHAPE MOD away from 0: thinner)
 *   SINE           one, and nine frames of it clipped harder and harder (SHAPE MOD up)
 *   WAVETABLES     twelve of PROBLEM 12's own, each made from a spectrum (harmonic by harmonic): Tines, Mellow,
 *                  Church, Muted, Nasal, Boing, Gothic, Ahhh, Shrill, Ohhhh, Buzzzz, Meh. The vowels and choirs keep
 *                  their formants where a voice's are (at E 3), so they move with the key as a voice's do
 *
 * Made once (about 30 ms), shared by every voice and every instance. */
#pragma once
#include <cmath>
#include <vector>

namespace pt
{
constexpr int WT_N = 2048, WT_LEV = 10, WT_STRIDE = WT_N + 4;
constexpr int WT_SAWSYM = 0, WT_NSAWSYM = 9;
constexpr int WT_TRIW = WT_SAWSYM + WT_NSAWSYM, WT_NTRIW = 9;
constexpr int WT_SINE = WT_TRIW + WT_NTRIW;
constexpr int WT_SCLIP = WT_SINE + 1, WT_NSCLIP = 9;
constexpr int WT_WAVE = WT_SCLIP + WT_NSCLIP;
constexpr int WT_COUNT = WT_WAVE + 12;

/* the frames' shapes (a synced oscillator runs the same shapes as straight pieces) */
extern const float SAWSYM_P[WT_NSAWSYM];             /* the rise's share of the cycle */
extern const float TRIW_W[WT_NTRIW];                 /* the triangle's width */
extern const float SCLIP_G[WT_NSCLIP];               /* the sine's gain into the clip */
inline float triwScale(float w) { return std::pow(1.0f / w, 0.35f); }

struct WaveBank {
    std::vector<float> data;                     /* [table][level][WT_STRIDE] */
    inline const float *table(int t, int lev) const { return data.data() + ((size_t)t * WT_LEV + (size_t)lev) * WT_STRIDE; }
    static const WaveBank &get();
};

/* an oscillator's cycle as the display draws it (shape: Params.h's SH_*, s: SHAPE MOD -1..1, wl / wr: the waves
 * left and right; noise: a fixed stretch of it). Not for the audio thread's inner loop */
float previewValue(int shape, float s, int wl, int wr, float ph);

/* the band limit for a phase step (cycles a sample): the most harmonics below 'top' (a fraction of the rate) */
inline int wtLevel(float inc, float top)
{
    float x = 512.0f * inc / top;
    if (x <= 1.0f)
        return 0;
    int l = (int)std::ceil(std::log2(x));
    return l < 0 ? 0 : l > WT_LEV - 1 ? WT_LEV - 1 : l;
}

/* a table at a phase (0..1) */
inline float wtRead(const float *t, float ph)
{
    float x = ph * (float)WT_N;
    int i = (int)x;
    float f = x - (float)i;
    i &= WT_N - 1;
    const float *q = t + i;              /* q[0] the sample before, q[1] this one, q[2], q[3] after */
    float y0 = q[0], y1 = q[1], y2 = q[2], y3 = q[3];
    float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}
} // namespace pt
