/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12's engine tests: the engine alone (no JUCE), as a host would drive it.
 *   every factory program at 44.1, 48 and 96 kHz, ECO and HIGH: it sounds, stays finite and under 0 dB (the output
 *   stage's ceiling), and every voice ends after its notes are let go (the delays' tails included)
 *   any block size gives the same sound
 *   the oscillators: every shape at every SHAPE MOD band-limited (nothing folds back below the audible top), hard
 *   sync band-limited, FM both ways
 *   a storm of random parameters and notes: finite and bounded
 *   STACK and SPLIT, 6 and 12 voices, unison, the arp, hold, CC 74 around the knob
 *   the feedback loop at its limits stays bounded
 *
 *   cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests
 *   (P12_QUICK=1: without the long sweep of every program at every rate) */
#include "Engine.h"
#include "Presets.h"
#include "Syx.h"
#include <cstring>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace pt;

namespace
{
int fails = 0, checks = 0;
void check(bool ok, const std::string &what)
{
    checks++;
    if (!ok)
        fails++;
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what.c_str());
}

struct Ev {
    int at, note;
    float vel;            /* 0: note off */
};

/* renders n samples in blocks (the sizes cycled), the events at their samples */
std::vector<float> render(Engine &e, int n, std::vector<Ev> ev, std::vector<int> blocks = {256})
{
    std::vector<float> L((size_t)n), R((size_t)n);
    int pos = 0, bi = 0;
    size_t k = 0;
    while (pos < n) {
        int len = std::min(blocks[(size_t)(bi++ % (int)blocks.size())], n - pos);
        int end = pos + len;
        while (pos < end) {
            int next = end;
            if (k < ev.size() && ev[k].at < next)
                next = std::max(pos, ev[k].at);
            if (next > pos) {
                e.render(&L[(size_t)pos], &R[(size_t)pos], next - pos);
                pos = next;
            }
            while (k < ev.size() && ev[k].at <= pos) {
                if (ev[k].vel > 0.0f)
                    e.noteOn(ev[k].note, ev[k].vel);
                else
                    e.noteOff(ev[k].note);
                k++;
            }
        }
    }
    std::vector<float> m((size_t)n);
    for (int i = 0; i < n; i++)
        m[(size_t)i] = 0.5f * (L[(size_t)i] + R[(size_t)i]) + 1e-3f * (L[(size_t)i] - R[(size_t)i]);
    return m;
}
bool finite(const std::vector<float> &x)
{
    for (float v : x)
        if (!std::isfinite(v))
            return false;
    return true;
}
float peak(const std::vector<float> &x, int a = 0, int b = -1)
{
    float p = 0.0f;
    for (int i = a; i < (b < 0 ? (int)x.size() : b); i++)
        p = std::max(p, std::fabs(x[(size_t)i]));
    return p;
}
double rms(const std::vector<float> &x, int a, int b)
{
    double s = 0.0;
    for (int i = a; i < b; i++)
        s += (double)x[(size_t)i] * x[(size_t)i];
    return std::sqrt(s / std::max(1, b - a));
}
std::vector<Ev> phrase(int sr)
{
    return {{0, 36, 0.8f},           {sr, 36, 0.0f},          {sr + sr / 4, 60, 0.7f}, {sr + sr / 4, 64, 0.7f},
            {sr + sr / 4, 67, 0.7f}, {sr * 3, 60, 0.0f},       {sr * 3, 64, 0.0f},     {sr * 3, 67, 0.0f},
            {sr * 3 + sr / 2, 72, 0.9f}, {sr * 4, 72, 0.0f}};
}

/* the energy of a single tone's spectrum off its harmonics (dB under the harmonics), below 18 kHz */
double inharmonic(const std::vector<float> &x, int sr, double f0)
{
    /* a plain DFT on the harmonic grid and halfway between: enough for a test, no FFT library */
    int n = std::min((int)x.size(), sr / 2);
    std::vector<double> w((size_t)n);
    for (int i = 0; i < n; i++)
        w[(size_t)i] = 0.42 - 0.5 * std::cos(2 * M_PI * i / (n - 1)) + 0.08 * std::cos(4 * M_PI * i / (n - 1));
    auto mag = [&](double f) {
        std::complex<double> s = 0;
        for (int i = 0; i < n; i++)
            s += (double)x[(size_t)i] * w[(size_t)i] * std::polar(1.0, -2 * M_PI * f * i / sr);
        return std::norm(s);
    };
    double eh = 0, en = 0;
    for (int k = 1; k * f0 < 18000.0; k++) {
        eh += mag(k * f0);
        en += mag((k + 0.5) * f0) + mag((k + 0.25) * f0) + mag((k + 0.75) * f0);
    }
    return 10.0 * std::log10(en / std::max(eh, 1e-30) + 1e-30);
}
} // namespace

#define CHECK(c, ...) do { char m_[200]; std::snprintf(m_, sizeof m_, __VA_ARGS__); check((c), m_); } while (0)
#include <complex>
/* level (dB) of the strongest component above lo Hz vs the fundamental f0's (both from one 16k window, Hann) */
static void whistle(const std::vector<float>&x,double sr,double f0,double lo,double &ratio,double &fpk){
 int N=16384; size_t st=x.size()-N; std::vector<std::complex<double>> a(N);
 for(int i=0;i<N;i++){double w=0.5-0.5*cos(2*M_PI*i/(N-1));a[i]=x[st+i]*w;}
 // radix-2 fft
 for(int i=1,j=0;i<N;i++){int b=N>>1;for(;j&b;b>>=1)j^=b;j|=b;if(i<j)std::swap(a[i],a[j]);}
 for(int len=2;len<=N;len<<=1){double ang=-2*M_PI/len;std::complex<double> wl(cos(ang),sin(ang));
  for(int i=0;i<N;i+=len){std::complex<double> w(1);for(int j=0;j<len/2;j++){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=wl;}}}
 auto mag=[&](int k){return std::abs(a[k]);};
 int k0=(int)std::lround(f0*N/sr); double m0=0; for(int k=k0-3;k<=k0+3;k++) m0=std::max(m0,mag(k));
 double mp=0;int kp=0; for(int k=(int)(lo*N/sr);k<N/2;k++) if(mag(k)>mp){mp=mag(k);kp=k;}
 ratio=20*log10((mp+1e-12)/(m0+1e-12)); fpk=kp*sr/N;}

/* the resonance whistle (a user's report): the 4-pole LPF and RESONANCE all the way up, DISTORTION off and full - the
 * strongest component above 9 kHz at least 20 dB under the note's */
static void testWhistle()
{
    const double sr = 48000.0;
    for (int dr : {0, 127}) {
        static Engine e;
        e.prepare(sr);
        e.setProgram(FACTORY[0]);
        e.setParam(0, L_CUTOFF, 164);
        e.setParam(0, L_RESO, 127);
        e.setParam(0, L_POLE4, 1);
        e.setParam(0, L_DIST, dr);
        e.noteOn(60, 0.8f);
        std::vector<float> L(256), R(256), out;
        for (int b = 0; b < (int)(1.5 * sr / 256); b++) {
            e.render(L.data(), R.data(), 256);
            for (int i = 0; i < 256; i++)
                out.push_back(L[(size_t)i] + R[(size_t)i]);
        }
        double r, f;
        whistle(out, sr, 261.63, 9000.0, r, f);
        CHECK(r < -20.0, "whistle: distortion %d: %.0f Hz at %+.1f dB", dr, f, r);
        e.allOff();
    }
}

int main()
{
    testWhistle();
    /* UNISON, played fast and overlapping: one strike per key pressed, none when a key is let go
       (it used to strike again on each key let go: fast lines got extra notes trailing behind) */
    {
        static Engine u;
        u.prepare(48000.0);
        u.panic();
        Program pu = FACTORY[0];
        pu.layer[0][L_UNISON] = 1;
        pu.layer[0][L_KEY_ASSIGN] = KA_LAST_R;
        u.setProgram(pu);
        u.setVoices(12);
        const long s0 = u.voiceStarts(0);
        static float bl[48], br[48];
        auto run_ = [&](int frames) { for (int f = 0; f < frames; f += 48) u.render(bl, br, 48); };
        const int line[6] = {48, 50, 52, 53, 55, 57};
        for (int i = 0; i < 6; i++) {
            u.noteOn(line[i], 0.8f);
            run_(2400);
            if (i > 0)
                u.noteOff(line[i - 1]);          /* (legato: the last key let go after the next one) */
            run_(2400);
        }
        u.noteOff(line[5]);
        run_(24000);
        const long strikes = u.voiceStarts(0) - s0;
        CHECK(strikes <= 6, "unison played fast: %ld strikes for 6 keys", strikes);
    }

    CHECK(NFACTORY == 4 && std::strcmp(FACTORY[0].name, "Init Patch") == 0, "factory: INIT + 3 SIGNATURE");
    std::printf("PROBLEM 12 engine tests\n");

    if (std::getenv("P12_QUICK") == nullptr) /* every program, three rates, both qualities */
    {
        bool sound = true, fin = true, under = true, ends = true;
        std::string bad;
        for (int sr : {44100, 48000, 96000})
            for (int q = 0; q < 2; q++)
                for (int p = 0; p < NLEGACY; p++) {
                    Engine e;
                    e.setQuality(q);
                    e.prepare(sr);
                    e.setProgram(LEGACY[p]);
                    bool arp = LEGACY[p].layer[0][L_ARP_ON] != 0;
                    auto x = render(e, sr * 18, phrase(sr), {32, 160, 512, 64});
                    bool s = rms(x, 0, sr * 5) > 1e-3, f = finite(x), u = peak(x) <= 1.0f;
                    bool en = arp || rms(x, sr * 17, sr * 18) < 1e-4;
                    if (!(s && f && u && en))
                        bad += " " + std::string(LEGACY[p].name) + "@" + std::to_string(sr) + (q ? "H" : "E") + (s ? "" : "(silent)") +
                               (f ? "" : "(NaN)") + (u ? "" : "(over)") + (en ? "" : "(rings)");
                    sound &= s;
                    fin &= f;
                    under &= u;
                    ends &= en;
                }
        check(sound && fin && under && ends, "every program at 44.1, 48 and 96 kHz, ECO and HIGH: sounds, finite, under 0 dB, ends" + bad);
    }

    /* any block size */
    {
        auto run = [](std::vector<int> b) {
            Engine e;
            e.prepare(48000);
            e.setProgram(LEGACY[0]);
            return render(e, 48000 * 3, phrase(48000), b);
        };
        auto a = run({512}), b = run({1, 7, 33, 100, 256});
        double d = 0, s = 0;
        for (size_t i = 0; i < a.size(); i++)
            d += (double)(a[i] - b[i]) * (a[i] - b[i]), s += (double)a[i] * a[i];
        check(d <= s * 1e-12, "the same at any block size");
    }

    /* the oscillators: band-limited at every shape */
    {
        double worst = -200.0;
        std::string at;
        for (int shape = SH_SAW; shape <= SH_WAVE12; shape++)
            for (int shm : {-64, -30, 0, 30, 63}) {
                Program p;
                programInit(p);
                int16_t *L = p.layer[0];
                L[oscP(0, O_SHAPE)] = (int16_t)shape;
                L[oscP(0, O_SHMOD)] = (int16_t)shm;
                L[oscP(0, O_LEVEL)] = 127;
                L[oscP(1, O_SHAPE)] = SH_OFF;
                L[L_VCM] = 0;                    /* (the pitch exact: VCM's voice cards off) */
                Engine e;
                e.prepare(48000);
                e.setProgram(p);
                auto x = render(e, 48000, {{0, 100, 1.0f}});
                std::vector<float> tail(x.begin() + 4800, x.end());
                double v = inharmonic(tail, 48000, 440.0 * std::pow(2.0, (100 - 69) / 12.0));
                if (v > worst) {
                    worst = v;
                    at = std::string(SHAPE_NAME[shape]) + " " + std::to_string(shm);
                }
            }
        char t[160];
        std::snprintf(t, sizeof t, "every shape at every SHAPE MOD band-limited at 2.6 kHz: worst %.1f dB off the harmonics (%s)", worst, at.c_str());
        check(worst < -55.0, t);
    }
    {
        Program p;
        programInit(p);
        int16_t *L = p.layer[0];
        L[oscP(0, O_SHAPE)] = SH_SAW;
        L[oscP(0, O_SYNC)] = 1;
        L[oscP(0, O_KEY)] = 0;
        L[oscP(0, O_PITCH)] = 100 - 24;
        L[oscP(0, O_LEVEL)] = 127;
        L[oscP(1, O_SHAPE)] = SH_SAW;
        L[oscP(1, O_LEVEL)] = 0;
        Engine e;
        e.prepare(48000);
        e.setProgram(p);
        auto x = render(e, 48000, {{0, 69, 1.0f}});
        std::vector<float> tail(x.begin() + 4800, x.end());
        double v = inharmonic(tail, 48000, 440.0);
        char t[120];
        std::snprintf(t, sizeof t, "hard sync band-limited (a saw at 2.6 kHz on 440 Hz): %.1f dB off the harmonics", v);
        check(v < -48.0, t);
    }
    {
        bool ok = true;
        for (int mode = 0; mode < 2; mode++) {
            Program p;
            programInit(p);
            int16_t *L = p.layer[0];
            L[oscP(0, O_SHAPE)] = SH_SINE;
            L[oscP(0, O_FM)] = 127;
            L[L_FM_MODE] = (int16_t)mode;
            L[oscP(1, O_SHAPE)] = SH_SINE;
            L[oscP(1, O_LEVEL)] = 0;
            L[oscP(1, O_PITCH)] = 48;
            Engine e;
            e.prepare(48000);
            e.setProgram(p);
            auto x = render(e, 48000, {{0, 60, 1.0f}});
            ok &= finite(x) && rms(x, 4800, 48000) > 1e-3;
        }
        check(ok, "FM, exponential and linear: sounds, finite");
    }

    /* a storm */
    {
        Engine e;
        e.prepare(44100);
        e.setProgram(LEGACY[19]);
        uint32_t r = 777;
        auto rnd = [&] {
            r ^= r << 13;
            r ^= r >> 17;
            r ^= r << 5;
            return r;
        };
        bool ok = true;
        float pk = 0.0f;
        std::vector<float> L(256), R(256);
        for (int b = 0; b < 44100 * 20 / 256; b++) {
            for (int k = 0; k < 4; k++) {
                int l = (int)(rnd() & 1), p = (int)(rnd() % NLAYER);
                e.setParam(l, p, LAYER[p].lo + (int)(rnd() % (uint32_t)(LAYER[p].hi - LAYER[p].lo + 1)));
            }
            if ((rnd() & 15) == 0)
                e.setProgramParam(G_LAYER_MODE, (int)(rnd() % 3));
            if ((rnd() & 3) == 0)
                e.noteOn(24 + (int)(rnd() % 90), (float)(rnd() % 127 + 1) / 127.0f);
            if ((rnd() & 3) == 0)
                e.noteOff(24 + (int)(rnd() % 90));
            if ((rnd() & 31) == 0)
                e.brightness((float)(rnd() % 129) / 64.0f - 1.0f);
            e.render(L.data(), R.data(), 256);
            for (int i = 0; i < 256; i++) {
                ok &= std::isfinite(L[(size_t)i]) && std::isfinite(R[(size_t)i]);
                pk = std::max(pk, std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
            }
        }
        check(ok && pk <= 1.0f, "a storm of random parameters, notes and layer modes: finite, never over 0 dB");
        e.allOff();
        e.setProgram(LEGACY[0]);
        auto t = render(e, 44100 * 14, {});
        check(rms(t, 44100 * 13, 44100 * 14) < 1e-4, "and everything ends after ALL NOTES OFF");
    }

    /* layers, voices, unison, the arp, hold */
    {
        bool ok = true;
        for (int m = 0; m < 3; m++)
            for (int v : {6, 12}) {
                Engine e;
                e.prepare(48000);
                Program p = LEGACY[0];
                p.prog[G_LAYER_MODE] = (int16_t)m;
                e.setProgram(p);
                e.setVoices(v);
                std::vector<Ev> ev;
                for (int k = 0; k < 8; k++)
                    ev.push_back({0, 40 + 5 * k, 0.8f});
                auto x = render(e, 48000 * 2, ev);
                ok &= finite(x) && rms(x, 4800, 48000) > 1e-3;
            }
        check(ok, "SINGLE, STACK and SPLIT with 6 and 12 voices: all play");
    }
    {
        Program p;
        programInit(p);
        p.layer[0][L_ARP_ON] = 1;
        p.layer[0][L_ARP_MODE] = AM_UP;
        p.layer[0][L_DIVIDE] = DV_16;
        p.layer[0][L_AREL] = 0;
        Engine e;
        e.prepare(48000);
        e.host(false, 0.0, 120.0, false);
        e.setProgram(p);
        auto x = render(e, 48000 * 6, {{0, 60, 0.8f}, {0, 64, 0.8f}, {0, 67, 0.8f}, {48000 * 2, 60, 0.0f}, {48000 * 2, 64, 0.0f},
                                       {48000 * 2, 67, 0.0f}});
        /* the notes come and go on the clock: the level rises and falls many times */
        int edges = 0;
        bool up = false;
        for (int i = 4800; i < 48000 * 2; i += 240) {
            bool now = rms(x, i, i + 240) > 0.02;
            edges += now && !up;
            up = now;
        }
        check(edges >= 8, "the arp steps through the chord (" + std::to_string(edges) + " notes in 2 s)");
    }
    {
        Engine e;
        e.prepare(48000);
        e.setProgram(LEGACY[11]);
        e.hold(true);
        auto x = render(e, 48000 * 3, {{0, 60, 0.8f}, {4800, 60, 0.0f}});
        e.hold(false);
        auto y = render(e, 48000 * 6, {});
        check(rms(x, 48000 * 2, 48000 * 3) > 1e-3 && rms(y, 48000 * 5, 48000 * 6) < 1e-4, "HOLD keeps a note let go, and lets it go");
    }
    {
        /* CC 74: around where the knob is (both ways), back to it at 64 */
        auto bright = [](float cc) {
            Program p;
            programInit(p);
            p.layer[0][L_CUTOFF] = 90;
            Engine e;
            e.prepare(48000);
            e.setProgram(p);
            e.brightness(cc);
            auto x = render(e, 48000, {{0, 48, 1.0f}});
            double d = 0;
            for (size_t i = 4801; i < x.size(); i++)
                d += std::fabs(x[i] - x[i - 1]);
            return d;
        };
        double lo = bright(-0.6f), mid = bright(0.0f), hi = bright(0.6f);
        check(lo < mid && mid < hi, "CC 74 moves the cutoff around the knob, both ways");
    }
    {
        /* the feedback loop at its limits, with the resonance up: bounded */
        bool ok = true;
        for (int amt : {-127, 127})
            for (int tune : {0, 36, 48}) {
                Program p;
                programInit(p);
                p.layer[0][L_FB_AMT] = (int16_t)amt;
                p.layer[0][L_FB_TUNE] = (int16_t)tune;
                p.layer[0][L_RESO] = 127;
                p.layer[0][L_DRIVE] = 127;
                Engine e;
                e.prepare(44100);
                e.setProgram(p);
                auto x = render(e, 44100 * 3, {{0, 36, 1.0f}, {0, 60, 1.0f}, {0, 84, 1.0f}, {44100 * 2, 36, 0.0f}, {44100 * 2, 60, 0.0f},
                                               {44100 * 2, 84, 0.0f}});
                ok &= finite(x) && peak(x) <= 1.0f;
            }
        check(ok, "FEEDBACK at its limits, resonance and drive up: finite, bounded");
    }

    /* Prophet 12 SysEx: every factory program out as an edit buffer and as a program dump, a bank of them back in,
     * the same program (all but what the Prophet 12 does not keep: layer volume, FM mode; synced rates as note values) */
    {
        std::vector<uint8_t> bank;
        bool sizes = true;
        for (int i = 0; i < NLEGACY; i++) {
            auto a = programToSysex(LEGACY[i], i % 2 == 0, 0, i);
            sizes &= a.size() == (i % 2 == 0 ? 4u : 6u) + 1171u + 1u && a.front() == 0xF0 && a.back() == 0xF7;
            for (size_t k = 1; k + 1 < a.size(); k++)
                sizes &= a[k] < 0x80;
            bank.insert(bank.end(), a.begin(), a.end());
        }
        check(sizes, "SysEx out: 1171 packed bytes, every data byte under 0x80, F0 .. F7");
        std::vector<Program> back;
        int n = sysexToPrograms(bank.data(), bank.size(), back);
        bool same = n == NLEGACY;
        std::string bad;
        for (int i = 0; same && i < NLEGACY; i++) {
            const Program &a = LEGACY[i], &b = back[(size_t)i];
            same &= std::strcmp(a.name, b.name) == 0 && a.prog[G_LAYER_MODE] == b.prog[G_LAYER_MODE] && a.prog[G_SPLIT_POINT] == b.prog[G_SPLIT_POINT];
            for (int l = 0; l < 2; l++)
                for (int q = 0; q < NLAYER; q++) {
                    if (q == L_LAYER_VOL || q == L_FM_MODE)
                        continue;
                    bool lossy = false;
                    for (int k = 0; k < 4; k++) {
                        lossy |= q == lfoP(k, LF_FREQ) && a.layer[l][lfoP(k, LF_SYNC)];
                        lossy |= q == dlyP(k, D_TIME) && a.layer[l][dlyP(k, D_SYNC)];
                    }
                    if (lossy)
                        continue;
                    if (a.layer[l][q] != b.layer[l][q]) {
                        same = false;
                        bad = std::string(" (") + a.name + ": " + LAYER[q].id + " " + std::to_string(a.layer[l][q]) + " > " + std::to_string(b.layer[l][q]) + ")";
                    }
                }
        }
        check(same, "SysEx: the 20 programs out and back in, the same" + bad);
        /* a hand-made dump: bytes over 127 (FM 254, feedback +127, a name) unpacked right */
        uint8_t raw[1024] = {};
        raw[32] = 254;                      /* Osc 1 FM */
        raw[94] = 254;                      /* Feedback +127 */
        raw[85] = 164;                      /* LPF 164 */
        const char *nm = "Tangram";
        std::memcpy(raw + 402, nm, 7);
        for (int k = 7; k < 20; k++)
            raw[402 + k] = ' ';
        raw[425] = 1;                       /* stack */
        Program in;
        programInit(in);
        rawToProgram(raw, in);
        auto msg = programToSysex(in);
        std::vector<Program> one;
        sysexToPrograms(msg.data(), msg.size(), one);
        check(one.size() == 1 && one[0].layer[0][oscP(0, O_FM)] == 127 && one[0].layer[0][L_FB_AMT] == 127 && one[0].layer[0][L_CUTOFF] == 164
                  && std::strcmp(one[0].name, "Tangram") == 0 && one[0].prog[G_LAYER_MODE] == LM_STACK,
              "SysEx: values over 127 and the name survive the packing");
        /* not a Prophet 12's (a Pro 2's, ID 2C): left alone */
        msg[2] = 0x2C;
        one.clear();
        check(sysexToPrograms(msg.data(), msg.size(), one) == 0, "SysEx: another synth's dump is not taken for a program");
    }

    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        Program p;
        programInit(p);
        p.layer[0][L_ASUS] = 127;
        p.layer[0][L_AREL] = 127;
        Engine e;
        e.prepare(44100);
        e.setProgram(p);
        auto x = render(e, 4410 + 22050 + 44100 + 4410, {{4410, 60, 0.8f}, {4410 + 22050, 60, 0.0f}});
        double s2 = 0;
        for (size_t k = x.size() - 4410; k < x.size(); k++) s2 += (double)x[k] * x[k];
        double rms = std::sqrt(s2 / 4410);
        char what[100];
        std::snprintf(what, sizeof what, "amp RELEASE at max: still %.4f rms a second after the key", rms);
        check(rms > 0.001, what);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        Engine e;
        e.prepare(48000.0);
        std::vector<float> bl(256), br(256);
        auto go = [&](int n) { for (int d = 0; d < n; d += 256) e.render(bl.data(), br.data(), std::min(256, n - d)); };
        const int N = NLEGACY;
        for (int k = 0; k < N; k++) {
            e.allOff(); go(256);
            e.setProgram(LEGACY[k]);
            e.noteOn(60, 0.8f); e.noteOn(64, 0.8f);
            go(4800);
            e.setProgram(LEGACY[(k + 1) % N]);
            go(2400);
            e.noteOff(60); e.noteOff(64);
            go(48000 * 15);     /* (12 s, and VCM's slower cards up to a fifth longer) */
            int a = e.voicesSounding();
            e.allOff(); go(256);
            e.setProgram(LEGACY[(k + 1) % N]);
            e.noteOn(60, 0.8f); e.noteOn(64, 0.8f);
            go(7200);
            e.noteOff(60); e.noteOff(64);
            go(48000 * 15);
            int b = e.voicesSounding();
            { char w[160]; std::snprintf(w, sizeof w, "patch %d -> %d while keys are held: %d voices still sound (%d without the change)", k, (k + 1) % N, a, b); check(a <= b, w); }
        }
    }
#define PSET(p_, k_, v_) (p_).layer[0][k_] = (int16_t)(v_)
#define ESET(e_, k_, v_) (e_).setParam(0, k_, v_)
#define NON(n_) e.noteOn(n_, 0.9f)
#define FACTI(i) LEGACY[i]

    /* crackle and NaN check (as pluginval does): every parameter at random, programs and automation; a NaN fails */
    {
        uint32_t seed = 0x1234567u;
        auto rnd = [&seed](int lo, int hi) { seed = seed * 1664525u + 1013904223u; return lo + (int)((seed >> 8) % (uint32_t)(hi - lo + 1)); };
        int nanAt = -1;
        std::vector<float> L(64), R(64);
        for (int it = 0; it < 120; it++) {
            Engine e;
            e.prepare(48000.0);
            Program p = FACTI(it % NLEGACY);
            if (it >= 30)
                for (int k = 0; k < NLAYER; k++) PSET(p, k, rnd(LAYER[k].lo, LAYER[k].hi));
            e.setProgram(p);
            NON(48); NON(55); NON(60); NON(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = rnd(0, NLAYER - 1); ESET(e, k, rnd(LAYER[k].lo, LAYER[k].hi)); }
                e.render(L.data(), R.data(), 64);
                for (int i = 0; i < 64; i++)
                    if ((!std::isfinite(L[i]) || !std::isfinite(R[i])) && nanAt < 0) nanAt = it;
            }
        }
        CHECK(nanAt < 0, "fuzz: NaN or infinity (run %d)", nanAt);
    }
    /* clicks: a switch while a chord sounds (a wave, the effect on/off, its type, a cutoff jump). Measured as the
       hiss of the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's
       usual (the brighter of before and after: a glide from one to the other is no click) - a click is a burst */
    {
        struct Ev { const char *what; int p, from, to; };
        const Ev evs[] = {
            {"DRIVE", L_DRIVE, 0, LAYER[L_DRIVE].hi}, {"DISTORTION", L_DIST, 0, LAYER[L_DIST].hi},
            {"WAVE", L_OSC1 + O_SHAPE, 0, LAYER[L_OSC1 + O_SHAPE].hi}, {"DELAY IN", L_DLY1 + D_AMT, 0, 100}, {"DELAY OUT", L_DLY1 + D_AMT, 100, 0},
                          {"FX TYPE", L_DLY1 + D_MODE, 0, 1}, {"CUTOFF jump", L_CUTOFF, 164, 80}};
        float worst = 0.0f;
        const char *worstWhat = "";
        for (const auto &ev : evs) {
            Engine e;
            e.prepare(48000.0);
            Program p = FACTI(0);
            if (ev.p == L_DLY1 + D_MODE) PSET(p, L_DLY1 + D_AMT, 1);
            if (ev.p == L_DLY1 + D_AMT || ev.p == L_DLY1 + D_MODE) { PSET(p, L_DLY1 + D_AMT, 100); PSET(p, L_DLY1 + D_MODE, 0); }
            if (ev.p == L_DLY1 + D_MODE) PSET(p, L_DLY1 + D_MODE, ev.from);
            PSET(p, ev.p, ev.from);
            e.setProgram(p);
            NON(48); NON(55); NON(60);
            std::vector<float> L(48000), R(48000);
            const int W = 64;
            auto hf = [&](int w) { double s = 0; for (int i = w * W + 2; i < (w + 1) * W; i++) { float a = L[i] - 2 * L[i - 1] + L[i - 2], b = R[i] - 2 * R[i - 1] + R[i - 2]; s += a * a + b * b; } return s; };
            e.render(L.data(), R.data(), 24000);
            e.render(L.data(), R.data(), 1777);    /* (off the half second: not where an echo of the first notes lands) */
            std::vector<double> before;
            for (int w = 0; w < 1777 / W; w++) before.push_back(hf(w));
            std::nth_element(before.begin(), before.begin() + before.size() / 2, before.end());
            ESET(e, ev.p, ev.to);
            e.render(L.data(), R.data(), 4800);
            double burst = 0;
            for (int w = 0; w < 720 / W + 1; w++) burst = std::max(burst, hf(w));
            std::vector<double> later;
            for (int w = 1440 / W; w < 3840 / W; w++) later.push_back(hf(w));
            std::nth_element(later.begin(), later.begin() + later.size() / 2, later.end());
            double usual = std::max(later[later.size() / 2], before[before.size() / 2]) + 1e-9;
            float ratio = (float)(burst / usual);
            std::printf("  click %-12s %.1f x\n", ev.what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = ev.what; }
        }
        std::printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        CHECK(worst < 20.0f, "a click: %s, %.1f x the sound's usual hiss", worstWhat, worst);
    }
#undef PSET
#undef ESET
#undef NON
#undef FACTI
    /* MPE: a note's own bend and slide (on its channel) move that note only; another channel leaves it alone; with
       MPE off a bend on any channel moves every note, as before */
    {
        auto render = [&](bool mpe, int bendCh, int slideCh) {
            Engine e;
            e.prepare(48000.0); e.setProgram(LEGACY[0]); e.host(false, 0.0, 120.0, false);
            e.setMpe(mpe);
            e.noteChannel(3);
            e.noteOn(60, 0.8f);
            e.noteChannel(0);
            if (bendCh) e.mpeBend(bendCh, 0.5f);
            if (slideCh) e.mpeSlide(slideCh, 1.0f);
            std::vector<float> L(24000), R(24000);
            for (int i = 0; i < 24000; i += 256) e.render(L.data() + i, R.data() + i, std::min(256, 24000 - i));
            return L;
        };
        auto diff = [](const std::vector<float> &a, const std::vector<float> &b) {
            double d = 0;
            for (size_t i = 0; i < a.size(); i++) d += std::fabs((double)a[i] - b[i]);
            return d;
        };
        auto plain = render(true, 0, 0);
        double other = diff(plain, render(true, 2, 0)) + diff(plain, render(true, 0, 2));
        double own = diff(plain, render(true, 3, 0)), slide = diff(plain, render(true, 0, 3));
        double off = diff(render(false, 0, 0), render(false, 2, 0));
        std::printf("  MPE: own bend %.2f, own slide %.2f, other channel %.6f, MPE off %.2f\n", own, slide, other, off);
        CHECK(other < 1e-6, "MPE: bend/slide on another channel moved the note (%.6f)", other);
        CHECK(own > 1.0, "MPE: the note's own bend did nothing (%.3f)", own);
        CHECK(slide > 0.1, "MPE: the note's own slide did nothing (%.3f)", slide);
        CHECK(off > 1.0, "MPE off: a bend should move every note (%.3f)", off);
    }
    /* VCM reaches the attack, the decay and the release, not only the delay: the same note on eight voices, one after the
     * other. Only the amp envelope moves (one sine, filters open), and the time between two points of its own curve is
     * taken, so the cards' level and cutoff do not count */
    for (int stage = 0; stage < 3; stage++) {
        static const char *NAME[3] = {"attack", "decay", "release"};
        double spread[2] = {};
        for (int vcm = 0; vcm < 2; vcm++) {
            Program p;
            programInit(p);
            int16_t *L = p.layer[0];
            for (int o = 0; o < 4; o++) L[oscP(o, O_SHAPE)] = o ? SH_OFF : SH_SINE;
            L[oscP(0, O_LEVEL)] = 127;
            L[L_CUTOFF] = 164; L[L_RESO] = 0; L[L_FENV_AMT] = 0; L[L_HPF_CUT] = 0;
            L[L_VCM] = (int16_t)(vcm ? 127 : 0);
            L[L_ADEL] = 0; L[L_AATT] = (int16_t)(stage == 0 ? 80 : 0); L[L_ADEC] = (int16_t)(stage == 1 ? 80 : 0);
            L[L_ASUS] = (int16_t)(stage == 1 ? 0 : 127); L[L_AREL] = (int16_t)(stage == 2 ? 80 : 0);
            Engine e;
            e.prepare(48000.0); e.setProgram(p);
            double lo = 1e9, hi = 0;
            for (int n = 0; n < 8; n++) {
                std::vector<float> x(48000 * 5), y(x.size());
                auto go = [&](size_t a, size_t b) { for (size_t i = a; i < b; i += 64) e.render(x.data() + i, y.data() + i, (int)std::min((size_t)64, b - i)); };
                e.noteOn(72, 0.8f);
                const size_t from = stage == 2 ? 24000 : 0;
                go(0, from);
                if (stage == 2) e.noteOff(72);
                go(from, x.size());
                std::vector<double> r;                  /* its level, every 2 ms over 10 ms */
                for (size_t i = from; i + 480 < x.size(); i += 96) { double q = 0; for (size_t k = 0; k < 480; k++) q += (double)x[i + k] * x[i + k] + (double)y[i + k] * y[i + k]; r.push_back(std::sqrt(q)); }
                const double top = *std::max_element(r.begin(), r.end());
                size_t a = 0, b = 0;
                if (stage == 0) { while (r[a] < 0.2 * top) a++; b = a; while (r[b] < 0.8 * top) b++; }
                else { a = (size_t)(std::max_element(r.begin(), r.end()) - r.begin()); while (a < r.size() && r[a] > 0.8 * top) a++; b = a; while (b < r.size() && r[b] > 0.1 * top) b++; }
                lo = std::min(lo, (double)(b - a)); hi = std::max(hi, (double)(b - a));
                if (stage != 2) e.noteOff(72);
                go(0, 48000);
            }
            spread[vcm] = hi / std::max(1.0, lo) - 1.0;
        }
        std::printf("  VCM, %s: the voices up to %.1f %% apart, with VCM at 0 %.1f %%\n", NAME[stage], 100 * spread[1], 100 * spread[0]);
        CHECK(spread[1] > 0.08 && spread[0] < 0.03, "VCM reaches the %s (%.3f, VCM off %.3f)", NAME[stage], spread[1], spread[0]);
    }
    std::printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
