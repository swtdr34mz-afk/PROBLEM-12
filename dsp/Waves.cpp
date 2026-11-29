/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "Waves.h"
#include <algorithm>
#include <cstdint>

namespace pt
{
namespace
{
constexpr double PI2 = 6.283185307179586;
constexpr int NH = 512;                              /* the most harmonics a table keeps */

/* an in-place radix-2 complex FFT (sign -1 forward, +1 inverse; unscaled) */
void fft(std::vector<double> &re, std::vector<double> &im, int sign)
{
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double a = sign * PI2 / (double)len, wr = std::cos(a), wi = std::sin(a);
        for (size_t i = 0; i < n; i += len) {
            double cr = 1.0, ci = 0.0;
            for (size_t k = 0; k < len / 2; k++) {
                size_t p = i + k, q = p + len / 2;
                double tr = re[q] * cr - im[q] * ci, ti = re[q] * ci + im[q] * cr;
                re[q] = re[p] - tr;
                im[q] = im[p] - ti;
                re[p] += tr;
                im[p] += ti;
                double nr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = nr;
            }
        }
    }
}

/* a spectrum: wave(t) = sum over k of a[k] cos(2 pi k t) + b[k] sin(2 pi k t), k = 1..NH */
struct Spec {
    std::vector<double> a = std::vector<double>(NH + 1, 0.0), b = std::vector<double>(NH + 1, 0.0);
};

/* the spectrum of a naive (not band-limited) single cycle, sampled finely enough that what folds back is nothing */
template <class F> Spec fromCycle(F f)
{
    const int M = 16384;
    std::vector<double> re(M), im(M, 0.0);
    for (int i = 0; i < M; i++)
        re[(size_t)i] = f((double)i / M);
    fft(re, im, -1);
    Spec s;
    for (int k = 1; k <= NH; k++) {
        s.a[(size_t)k] = 2.0 * re[(size_t)k] / M;
        s.b[(size_t)k] = -2.0 * im[(size_t)k] / M;
    }
    return s;
}

/* a table's ten band limits from its spectrum; scale: its level (as made) */
void build(const Spec &s, double scale, float *out)
{
    for (int lev = 0; lev < WT_LEV; lev++) {
        int top = NH >> lev;
        std::vector<double> re(WT_N, 0.0), im(WT_N, 0.0);
        for (int k = 1; k <= top && k < WT_N / 2; k++) {
            re[(size_t)k] = 0.5 * s.a[(size_t)k];
            im[(size_t)k] = -0.5 * s.b[(size_t)k];
            re[(size_t)(WT_N - k)] = 0.5 * s.a[(size_t)k];
            im[(size_t)(WT_N - k)] = 0.5 * s.b[(size_t)k];
        }
        fft(re, im, +1);
        float *t = out + (size_t)lev * WT_STRIDE;
        for (int i = 0; i < WT_N; i++)
            t[i + 1] = (float)(re[(size_t)i] * scale);
        t[0] = t[WT_N];
        t[WT_N + 1] = t[1];
        t[WT_N + 2] = t[2];
        t[WT_N + 3] = t[3];
    }
}

/* the level of a spectrum's full table: its RMS and its peak */
void measure(const Spec &s, double &rms, double &peak)
{
    double e = 0.0;
    for (int k = 1; k <= NH; k++)
        e += 0.5 * (s.a[(size_t)k] * s.a[(size_t)k] + s.b[(size_t)k] * s.b[(size_t)k]);
    rms = std::sqrt(e);
    std::vector<double> re(WT_N, 0.0), im(WT_N, 0.0);
    for (int k = 1; k <= NH; k++) {
        re[(size_t)k] = 0.5 * s.a[(size_t)k];
        im[(size_t)k] = -0.5 * s.b[(size_t)k];
        re[(size_t)(WT_N - k)] = 0.5 * s.a[(size_t)k];
        im[(size_t)(WT_N - k)] = 0.5 * s.b[(size_t)k];
    }
    fft(re, im, +1);
    peak = 0.0;
    for (double v : re)
        peak = std::max(peak, std::fabs(v));
}

/* a formant: a resonance at F Hz, B Hz wide, for harmonic k of a voice at E 3 */
inline double form(int k, double F, double B)
{
    double x = (k * 164.81 - F) / B;
    return 1.0 / (1.0 + x * x);
}
/* fixed pseudo-random phases (each table its own seed): a voice's or a pipe's, not a click's */
struct Phases {
    uint32_t s;
    explicit Phases(uint32_t seed) : s(seed) {}
    double next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return PI2 * (double)(s & 0xFFFFFF) / 16777216.0;
    }
};
/* a spectrum from amplitudes: phases 0 (sines), random (seed), or Schroeder's (the flattest cycle for a bright
 * spectrum: as loud as it can be without one hard click) */
template <class A> Spec fromAmps(A amp, uint32_t seed, bool schroeder = false)
{
    Spec s;
    Phases ph(seed ? seed : 1u);
    for (int k = 1; k <= NH; k++) {
        double m = amp(k);
        if (schroeder) {
            double p = 3.141592653589793 * (double)k * (double)k / 96.0;
            s.a[(size_t)k] = m * std::sin(p);
            s.b[(size_t)k] = m * std::cos(p);
        } else if (seed) {
            double p = ph.next();
            s.a[(size_t)k] = m * std::sin(p);
            s.b[(size_t)k] = m * std::cos(p);
        } else
            s.b[(size_t)k] = m;
    }
    return s;
}

Spec wavetable(int w)
{
    switch (w) {
    case 0:   /* TINES: a fundamental, a clear twelfth, and the tine's bright cluster high up */
        return fromAmps([](int k) {
            static const double L[] = {0, 1.0, 0.10, 0.34, 0.05, 0.17, 0.02, 0.11, 0.0, 0.05, 0.0, 0.03, 0.06, 0.14, 0.24, 0.19, 0.09, 0.04};
            if (k < 18)
                return L[k];
            return 0.02 / ((k - 16) * (double)(k - 16));
        }, 0);
    case 1:   /* MELLOW: round and warm, a soft octave */
        return fromAmps([](int k) { return k == 2 ? 0.42 : 1.0 / std::pow((double)k, 2.3); }, 0);
    case 2:   /* CHURCH: drawbars of a pipe organ, octaves and fifths */
        return fromAmps([](int k) {
            switch (k) {
            case 1: return 1.0;
            case 2: return 0.78;
            case 3: return 0.62;
            case 4: return 0.55;
            case 5: return 0.18;
            case 6: return 0.42;
            case 8: return 0.46;
            case 10: return 0.12;
            case 12: return 0.26;
            case 16: return 0.31;
            case 20: return 0.05;
            case 24: return 0.07;
            default: return k < 40 ? 0.004 : 0.0;
            }
        }, 0x51A7u);
    case 3:   /* MUTED: a muted horn, its weight in the middle, a thin fundamental */
        return fromAmps([](int k) {
            return 0.22 / k + 1.1 * form(k, 1250.0, 260.0) + 0.55 * form(k, 2700.0, 380.0) + 0.15 * form(k, 520.0, 120.0);
        }, 0x2E11u);
    case 4:   /* NASAL: the odd harmonics up, a narrow nose formant */
        return fromAmps([](int k) {
            double tilt = 1.0 / std::pow((double)k, 0.75), odd = (k & 1) ? 1.0 : 0.32;
            return tilt * odd * (0.35 + 3.2 * form(k, 1550.0, 240.0) + 1.2 * form(k, 2900.0, 300.0));
        }, 0x7A5Eu);
    case 5:   /* BOING: harmonics in fours, a twangy spring */
        return fromAmps([](int k) {
            if (k % 4 == 1)
                return 1.0 / std::pow((double)k, 0.55);
            if (k == 2 || k == 7)
                return 0.22;
            return 0.03 / k;
        }, 0, true);
    case 6:   /* GOTHIC: a low, dark choir and organ, its formants low */
        return fromAmps([](int k) {
            return (1.0 / std::pow((double)k, 1.25)) * (0.6 + 2.2 * form(k, 480.0, 150.0) + 1.3 * form(k, 880.0, 210.0) +
                                                         0.25 * form(k, 2400.0, 300.0));
        }, 0x6071u);
    case 7:   /* AHHH: a sung 'ah' (formants 730, 1090, 2440 Hz) */
        return fromAmps([](int k) {
            return (1.0 / std::pow((double)k, 0.9)) * (0.08 + 1.0 * form(k, 730.0, 90.0) + 0.62 * form(k, 1090.0, 110.0) +
                                                        0.32 * form(k, 2440.0, 170.0) + 0.12 * form(k, 3400.0, 250.0));
        }, 0xA4A4u);
    case 8:   /* SHRILL: thin and piercing, its weight high up */
        return fromAmps([](int k) {
            if (k > 80)
                return 0.0;
            return 0.25 / std::pow((double)k, 0.35) + 1.6 * form(k, 3400.0, 650.0) + 0.6 * form(k, 6800.0, 900.0);
        }, 0x5411u);
    case 9:   /* OHHHH: a sung 'oh' (formants 400, 800, 2600 Hz) */
        return fromAmps([](int k) {
            return (1.0 / std::pow((double)k, 1.0)) * (0.1 + 1.0 * form(k, 420.0, 80.0) + 0.55 * form(k, 800.0, 95.0) +
                                                        0.10 * form(k, 2600.0, 160.0));
        }, 0x0B0Bu);
    case 10:  /* BUZZZZ: a hard pulse train, every harmonic nearly as loud */
        return fromAmps([](int k) { return 1.0 / std::pow((double)k, 0.22); }, 0, true);
    default:  /* MEH: a nasal 'eh' (530, 1840, 2480 Hz) over a little buzz */
        return fromAmps([](int k) {
            return (1.0 / std::pow((double)k, 0.7)) * (0.12 + 1.0 * form(k, 530.0, 85.0) + 0.7 * form(k, 1840.0, 120.0) +
                                                        0.45 * form(k, 2480.0, 150.0) - 0.08 * form(k, 1000.0, 120.0));
        }, 0x3E43u);
    }
}
} // namespace

const float SAWSYM_P[WT_NSAWSYM] = {1.0f, 0.965f, 0.925f, 0.87f, 0.80f, 0.72f, 0.64f, 0.565f, 0.5f};
const float TRIW_W[WT_NTRIW] = {1.0f, 0.86f, 0.73f, 0.61f, 0.5f, 0.41f, 0.33f, 0.26f, 0.19f};
const float SCLIP_G[WT_NSCLIP] = {1.0f, 1.4f, 1.9f, 2.5f, 3.2f, 4.0f, 5.0f, 6.3f, 8.0f};

const WaveBank &WaveBank::get()
{
    static const WaveBank bank = [] {
        WaveBank b;
        b.data.assign((size_t)WT_COUNT * WT_LEV * WT_STRIDE, 0.0f);
        auto at = [&](int t) { return b.data.data() + (size_t)t * WT_LEV * WT_STRIDE; };
        /* the saw's symmetry: the rise taking more of the cycle, from the saw to the triangle */
        for (int f = 0; f < WT_NSAWSYM; f++) {
            double p = SAWSYM_P[f];
            Spec s = fromCycle([p](double t) {
                if (p >= 0.9999)
                    return 2.0 * t - 1.0;
                return t < p ? -1.0 + 2.0 * t / p : 1.0 - 2.0 * (t - p) / (1.0 - p);
            });
            build(s, 1.0, at(WT_SAWSYM + f));
        }
        /* the triangle squeezed: its width, the rest of the cycle at the bottom */
        for (int f = 0; f < WT_NTRIW; f++) {
            double w = TRIW_W[f];
            Spec s = fromCycle([w](double t) {
                if (t >= w)
                    return -1.0;
                double u = t / w;
                return u < 0.5 ? -1.0 + 4.0 * u : 3.0 - 4.0 * u;
            });
            build(s, triwScale((float)w), at(WT_TRIW + f));
        }
        /* the sine clipped: harder and harder, a little quieter as it squares up */
        for (int f = 0; f < WT_NSCLIP; f++) {
            double g = SCLIP_G[f], k = 1.0 - 0.12 * f / 8.0;
            Spec s = fromCycle([g, k](double t) {
                double y = std::sin(PI2 * t) * g;
                return (y > 1.0 ? 1.0 : y < -1.0 ? -1.0 : y) * k;
            });
            build(s, 1.0, at(WT_SCLIP + f));
        }
        {
            Spec s;
            s.b[1] = 1.0;
            build(s, 1.0, at(WT_SINE));
        }
        /* the wavetables, each at the RMS of a sawtooth (its peak kept under 2) */
        for (int w = 0; w < 12; w++) {
            Spec s = wavetable(w);
            double rms, peak;
            measure(s, rms, peak);
            double k = rms > 0.0 ? 0.56 / rms : 1.0;
            if (peak * k > 2.0)
                k = 2.0 / peak;
            build(s, k, at(WT_WAVE + w));
        }
        return b;
    }();
    return bank;
}

float previewValue(int shape, float s, int wl, int wr, float ph)
{
    const WaveBank &B = WaveBank::get();
    const int lv = 2;
    auto fr = [](float x) { return x - std::floor(x); };
    auto frames = [&](int t0, float pos, float p) {
        int i = std::min(7, (int)pos);
        float f = pos - (float)i, a = wtRead(B.table(t0 + i, lv), p);
        return a + f * (wtRead(B.table(t0 + i + 1, lv), p) - a);
    };
    switch (shape) {
    case 0: return 0.0f;
    case 1:
        if (s >= 0.0f)
            return frames(WT_SAWSYM, s * 8.0f, ph);
        else {
            float d = -s * 0.5f;
            return 0.5f * (wtRead(B.table(WT_SAWSYM, lv), ph) + wtRead(B.table(WT_SAWSYM, lv), fr(ph + d))) / (1.0f - d);
        }
    case 2: {
        float pw = 0.5f + s * 0.49f;
        return 0.5f * (wtRead(B.table(WT_SAWSYM, lv), ph) - wtRead(B.table(WT_SAWSYM, lv), fr(ph + pw)));
    }
    case 3: return frames(WT_TRIW, std::fabs(s) * 8.0f, s < 0.0f ? fr(1.0f - ph) : ph);
    case 4: {
        float y = wtRead(B.table(WT_SINE, 0), ph);
        if (s < 0.0f)
            return (y - s * wtRead(B.table(WT_SINE, 0), fr(2.0f * ph))) / (1.0f - 0.55f * s);
        if (s > 0.0f)
            return frames(WT_SCLIP, s * 8.0f, ph);
        return y;
    }
    default:
        if (shape >= 5 && shape <= 16) {
            float a = std::fabs(s), w = 0.15f * std::sin(3.14159265f * a), p2 = ph;
            if (w > 0.0005f)
                p2 = fr(ph + w * wtRead(B.table(WT_SINE, 0), ph) * 0.159f);
            float y0 = wtRead(B.table(WT_WAVE + shape - 5, lv), p2);
            float y1 = wtRead(B.table(WT_WAVE + (s < 0.0f ? wl : wr), lv), p2);
            return y0 + a * (y1 - y0);
        }
        /* noise: a fixed stretch, its colour from the type (red smooth, violet spiky) */
        {
            uint32_t x = (uint32_t)(ph * 4096.0f) * 2654435761u + 12345u;
            x ^= x >> 13;
            x *= 0x5bd1e995u;
            x ^= x >> 15;
            float w = (float)(x & 0xFFFF) / 32768.0f - 1.0f;
            float red = std::sin(ph * 37.0f) * 0.5f + std::sin(ph * 91.0f + 1.0f) * 0.3f + w * 0.15f;
            float c[3] = {red, w, w * (((x >> 16) & 1) ? 1.0f : -1.0f)};
            int t = std::max(0, std::min(2, shape - 17));
            static const int SECOND[3] = {1, 0, 0}, THIRD[3] = {2, 2, 1};
            float y = c[t];
            if (s < 0.0f)
                y += -s * (c[SECOND[t]] - y);
            else if (s > 0.0f)
                y += s * (c[THIRD[t]] - y);
            return y;
        }
    }
}
} // namespace pt
