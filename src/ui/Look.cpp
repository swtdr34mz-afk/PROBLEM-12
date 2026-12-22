/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "Look.h"
#include "BinaryData.h"
#include <map>

namespace p12ui
{
/* the fonts and the tag: plain pointers, made when first drawn and freed when the last editor closes. Never function
 * statics: those are freed while the host unloads the DLL, under Windows' loader lock (PROPHET 67's lesson) */
struct Store
{
    juce::Typeface::Ptr t[4];
    juce::Image tag;
    std::map<int, juce::Image> coat;
    std::map<int64_t, juce::Image> knobs;          /* (the rendered knob bodies, by size and variant) */
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr) {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
        store->tag = juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
    }
    return *store;
}
UiResources::~UiResources()
{
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}

juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(height)); }

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panel);
    setColour(PopupMenu::backgroundColourId, Colour(0xff1e1f22));
    setColour(PopupMenu::textColourId, col::legend);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xffb3241e));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::dim);
    setColour(AlertWindow::backgroundColourId, Colour(0xff1e1f22));
    setColour(AlertWindow::textColourId, col::legend);
    setColour(TextEditor::backgroundColourId, Colour(0xff0b0b0c));
    setColour(TextEditor::textColourId, col::legend);
    setColour(TextButton::buttonColourId, Colour(0xff2f3034));
}

juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return get().t[0]; }

void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::red.withAlpha(0.7f));
    g.drawRect(0, 0, w, h, 1);
}

/* the lamp: up and to the right; light from there (unit vector in the panel's plane, y down) */
static const float LX = 0.62f, LY = -0.78f;

/* ------------------------------------------------------------------------------- the knob --- */
void drawKnobScale(juce::Graphics &g, juce::Rectangle<float> r, bool bipolar)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f;
    const Point<float> c = r.getCentre();
    const float a0 = -2.45f, a1 = 2.45f;
    for (int i = 0; i <= 10; i++) {
        float a = a0 + (a1 - a0) * (float)i / 10.0f;
        bool big = i == 0 || i == 10 || (bipolar && i == 5);
        g.setColour(col::legend.withAlpha(0.92f));
        g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.84f, a), c.getPointOnCircumference(R * (big ? 1.0f : 0.95f), a)),
                   jmax(1.0f, d * (big ? 0.034f : 0.026f)));
    }
}

/* ---------------------------------------------------------- knobs and fader caps, rendered --- */
/* Rendered pixel by pixel as the solid things they are: a height field (the knob's ribbed cone, its rounded top edge,
 * its faintly dished top; the cap's rounded box, its dish and ribs), looked at from a little in front of the desk
 * (so the front of a knob's side shows and its top sits a little higher), lit by the lamp (above, to the right, a
 * warm spot) and the room's dim fill, black plastic: a dark diffuse body, a soft sheen, a sharp highlight only where
 * the surface is smooth (the rounded edge, the rib crests). Four samples a pixel. */
namespace
{
const float VIEW_TAN = 0.36f;                                 /* (the view: 20 degrees from straight down, from in front) */
struct V3 {
    float x, y, z;
};
inline V3 nrm(V3 v)
{
    float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return {v.x / l, v.y / l, v.z / l};
}
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float hash2(int x, int y, int s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}
const V3 LAMP = nrm({0.62f * 0.62f, -0.78f * 0.62f, 0.78f});   /* (y down: the lamp up and right, high) */
const V3 FILL = nrm({-0.55f, 0.35f, 0.75f});                   /* (the room: dim, from the left and in front) */
const V3 EYE = nrm({0.0f, VIEW_TAN, 1.0f});

/* a surface's light: n its normal, albedo (linear), ks/shin its gloss; returns linear grey */
float shade(V3 n, float albedo, float ks, float shin, float fresnelEnv)
{
    float diff = std::max(0.0f, dot3(n, LAMP)) * 1.05f + std::max(0.0f, dot3(n, FILL)) * 0.22f;
    float amb = 0.12f + 0.10f * n.z;
    V3 h = nrm({LAMP.x + EYE.x, LAMP.y + EYE.y, LAMP.z + EYE.z});
    float sp = std::pow(std::max(0.0f, dot3(n, h)), shin) * ks * (shin + 8.0f) / 40.0f;
    V3 h2 = nrm({FILL.x + EYE.x, FILL.y + EYE.y, FILL.z + EYE.z});
    sp += std::pow(std::max(0.0f, dot3(n, h2)), shin * 0.6f) * ks * 0.10f;
    float nv = std::max(0.0f, dot3(n, EYE));
    float fr = 0.04f + 0.96f * std::pow(1.0f - nv, 5.0f);
    return albedo * (amb + diff) + sp + fr * fresnelEnv;
}
inline uint8_t toSrgb(float v)
{
    v = juce::jlimit(0.0f, 1.0f, v);
    v = v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
    return (uint8_t)juce::jlimit(0, 255, (int)std::lround(v * 255.0f));
}

/* the knob as a height field (pixels, centred on its axis) */
struct KnobShape {
    float R, H, ribs, ribDepth, turn, dish;
    float rTop, rShoulder;                                    /* (as parts of R) */
    float height(float x, float y, float *rib = nullptr) const
    {
        float r2 = x * x + y * y;
        if (r2 >= R * R)
            return 0.0f;
        float r = std::sqrt(r2);
        float th = std::atan2(y, x);
        float s = 0.5f + 0.5f * std::cos(ribs * (th - turn));
        s = s * s * (3.0f - 2.0f * s);                         /* (rounded crests, narrow valleys) */
        if (rib)
            *rib = s;
        float Rw = R * (1.0f - ribDepth * (1.0f - s));         /* the side's foot */
        float Rs = Rw * rShoulder;                             /* where the side meets the rounded edge */
        float Rt = R * rTop;                                   /* the flat top's edge */
        const float side = 0.86f;
        if (r >= Rw)
            return 0.0f;
        if (r >= Rs)
            return H * side * (Rw - r) / (Rw - Rs);
        if (r >= Rt) {
            float t = (r - Rt) / juce::jmax(0.001f, Rs - Rt);
            return H * (side + (1.0f - side) * std::sqrt(juce::jmax(0.0f, 1.0f - t * t)));
        }
        float q = r / Rt;
        return H - dish * H * (1.0f - q * q);
    }
};
} // namespace

juce::Point<float> knobTopCentre(juce::Rectangle<float> r, bool soft)
{
    const float d = juce::jmin(r.getWidth(), r.getHeight());
    const float R = d * 0.5f * (soft ? 0.9f : 0.84f), H = R * (soft ? 0.52f : 0.6f);
    return r.getCentre().translated(0.0f, -H * VIEW_TAN);
}
float knobTopRadius(juce::Rectangle<float> r, bool soft)
{
    const float d = juce::jmin(r.getWidth(), r.getHeight());
    return d * 0.5f * (soft ? 0.9f : 0.84f) * (soft ? 0.70f : 0.74f);
}

void drawKnobBody(juce::Graphics &g, juce::Rectangle<float> r, int seed, bool soft)
{
    using namespace juce;
    Random rnd(seed * 7919 + 13);
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float d = jmin(r.getWidth(), r.getHeight());
    const Point<float> c = r.getCentre();
    const float tone = 0.85f + 0.3f * rnd.nextFloat();       /* (no two knobs quite the same black) */
    const float R = d * 0.5f * (soft ? 0.9f : 0.84f), H = R * (soft ? 0.52f : 0.6f);

    /* the shadows on the panel: the dark ring where it stands, the lamp's soft shadow down and to the left */
    {
        /* (all inside the knob's square: nothing to cut off at its edge) */
        const float off = jmin(H * 0.5f, d * 0.5f - R * 1.12f);
        auto sh = c.translated(-LAMP.x / std::hypot(LAMP.x, LAMP.y) * off, -LAMP.y / std::hypot(LAMP.x, LAMP.y) * off);
        const float reach = d * 0.5f - off;
        ColourGradient cs(Colours::black.withAlpha(0.5f), sh.x, sh.y, Colours::transparentBlack, sh.x + reach, sh.y, true);
        cs.addColour(R / reach, Colours::black.withAlpha(0.42f));
        g.setGradientFill(cs);
        g.fillEllipse(Rectangle<float>(reach * 2.0f, reach * 2.0f).withCentre(sh));
        ColourGradient ao(Colours::black.withAlpha(0.7f), c.x, c.y, Colours::transparentBlack, c.x + R * 1.12f, c.y, true);
        ao.addColour(0.88, Colours::black.withAlpha(0.6f));
        g.setGradientFill(ao);
        g.fillEllipse(Rectangle<float>(R * 2.24f, R * 2.24f).withCentre(c));
    }

    /* the body, rendered: one of six for its size (each its own black, ribs turned its own way, its own worn side),
     * kept: the knobs of a size share them */
    const float Rp = R * sc, Hp = H * sc;
    const int variant = (int)((unsigned)seed % 6u);
    Random vr(variant * 7717 + (soft ? 5 : 1));
    KnobShape k{Rp, Hp, soft ? 64.0f : 48.0f, soft ? 0.035f : 0.028f, vr.nextFloat() * 6.283f, soft ? 0.0f : 0.02f,
                soft ? 0.70f : 0.74f, soft ? 0.86f : 0.88f};
    const float polishA = vr.nextFloat() * 6.283f;           /* (where the fingers turn it most: the ribs' crests shinier) */
    const float albedo = 0.02f * (0.82f + 0.36f * vr.nextFloat());
    const float metal = 0.24f + 0.07f * vr.nextFloat();      /* (its aluminium a shade lighter or darker) */
    juce::ignoreUnused(tone);
    const int W = (int)std::ceil(d * sc), Hh = (int)std::ceil(d * sc);
    auto &made = get().knobs;                                /* (never a function static: see Store) */
    const int64_t key = ((int64_t)W << 8) | (variant << 1) | (soft ? 1 : 0);
    if (auto it = made.find(key); it != made.end()) {
        g.drawImage(it->second, Rectangle<float>(d, d).withCentre(c), RectanglePlacement::stretchToFit);
    } else {
    Image img(Image::ARGB, jmax(1, W), jmax(1, Hh), true);
    {
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float cx = (float)W * 0.5f, cy = (float)Hh * 0.5f;
    const int steps = jmax(10, (int)(Hp * VIEW_TAN * 1.5f));
    for (int py = 0; py < Hh; py++)
        for (int px = 0; px < W; px++) {
            float acc = 0.0f, cov = 0.0f;
            for (int sub = 0; sub < 4; sub++) {
                float sx = (float)px + 0.25f + 0.5f * (float)(sub & 1) - cx;
                float sy = (float)py + 0.25f + 0.5f * (float)(sub >> 1) - cy;
                /* quick out: beyond the knob's reach */
                if (sx * sx + (sy + Hp * VIEW_TAN * 0.5f) * (sy + Hp * VIEW_TAN * 0.5f) > (Rp + Hp * VIEW_TAN) * (Rp + Hp * VIEW_TAN) + 4.0f)
                    continue;
                /* down the view's ray, from the knob's height to the panel */
                float zPrev = Hp, z = Hp;
                bool hit = false;
                for (int i = 1; i <= steps; i++) {
                    z = Hp * (1.0f - (float)i / (float)steps);
                    if (k.height(sx, sy + z * VIEW_TAN) >= z) {
                        hit = true;
                        break;
                    }
                    zPrev = z;
                }
                if (!hit || z <= 0.0f)
                    continue;
                float lo = z, hi = zPrev;                      /* (between: the surface) */
                for (int it = 0; it < 7; it++) {
                    float m = 0.5f * (lo + hi);
                    if (k.height(sx, sy + m * VIEW_TAN) >= m)
                        lo = m;
                    else
                        hi = m;
                }
                float hz = lo, hy = sy + hz * VIEW_TAN;
                if (hz < 0.02f * Hp)
                    continue;
                const float e = 0.3f;
                float rib = 0.0f;
                k.height(sx, hy, &rib);
                float dx = (k.height(sx + e, hy) - k.height(sx - e, hy)) / (2.0f * e);
                float dy = (k.height(sx, hy + e) - k.height(sx, hy - e)) / (2.0f * e);
                V3 n = nrm({-dx, -dy, 1.0f});
                float rr = std::sqrt(sx * sx + hy * hy) / Rp, zz = hz / Hp;
                float ks, shin, env, alb = albedo;
                if (zz > 0.995f - k.dish && rr < k.rTop * 0.97f) { /* the top: a turned aluminium cap, its lathe rings */
                    float rp = rr * Rp;
                    float ring = std::sin(rp * 2.3f / sc + hash2((int)(rp * 0.7f), 7, seed) * 2.0f) * 0.06f
                                 + (hash2((int)(rp * 3.0f), 3, seed) - 0.5f) * 0.05f;
                    float ux = sx / jmax(0.5f, rp), uy = hy / jmax(0.5f, rp);
                    n = nrm({n.x + ux * ring, n.y + uy * ring, n.z});
                    alb = metal;
                    ks = 0.55f;
                    shin = 46.0f;
                    env = 0.22f;
                } else if (zz > 0.995f - k.dish && rr < k.rTop) {   /* (the cap's chamfered rim: bright) */
                    alb = 0.32f;
                    ks = 0.9f;
                    shin = 90.0f;
                    env = 0.3f;
                } else if (zz > 0.85f) {                           /* the rounded edge: smooth, the highlight */
                    ks = 0.55f;
                    shin = 70.0f;
                    env = 0.10f;
                } else {                                           /* the ribbed side: satin, the crests worn smoother */
                    float a = std::atan2(hy, sx);
                    float pol = std::pow(0.5f + 0.5f * std::cos(a - polishA), 6.0f);
                    ks = 0.20f + 0.25f * rib + 0.25f * pol * rib;
                    shin = 26.0f + 30.0f * rib;
                    env = 0.07f;
                }
                acc += shade(n, alb, ks, shin, env);
                cov += 1.0f;
            }
            if (cov <= 0.0f)
                continue;
            float v = acc / cov, a = cov / 4.0f;
            uint8_t gv = toSrgb(v), bv = toSrgb(v * 1.04f);
            bd.setPixelColour(px, py, Colour::fromRGBA(gv, gv, bv, (uint8_t)std::lround(a * 255.0f)));
        }
    }
    made[key] = img;
    g.drawImage(img, Rectangle<float>(d, d).withCentre(c), RectanglePlacement::stretchToFit);
    }

    /* its own history: a little dust on the top, more of it in the valleys of the ribs at the back */
    {
        auto tc = c.translated(0.0f, -H * VIEW_TAN);
        float rt = R * k.rTop;
        int dust = 2 + rnd.nextInt(6);
        for (int i = 0; i < dust; i++) {
            float rr = rt * std::sqrt(rnd.nextFloat()) * 0.92f, aa = rnd.nextFloat() * 6.283f;
            auto p = tc.getPointOnCircumference(rr, aa);
            float s = d * (0.006f + 0.010f * rnd.nextFloat());
            g.setColour(Colour(0xffcfcac0).withAlpha(0.14f + 0.26f * rnd.nextFloat()));
            g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.6f * rnd.nextFloat())).withCentre(p));
        }
        for (int i = 0; i < 3 + rnd.nextInt(5); i++) {
            float aa = -2.6f + rnd.nextFloat() * 2.0f;
            auto p = c.getPointOnCircumference(R * (0.9f + 0.06f * rnd.nextFloat()), aa + 1.5708f);
            float s = d * (0.006f + 0.008f * rnd.nextFloat());
            g.setColour(Colour(0xffcfcac0).withAlpha(0.12f + 0.2f * rnd.nextFloat()));
            g.fillEllipse(Rectangle<float>(s, s).withCentre(p));
        }
    }
}

void drawKnobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, bool endless)
{
    using namespace juce;
    /* the line, cut into the aluminium top and filled black: a dark groove, its lower edge catching the lamp */
    const float d = jmin(r.getWidth(), r.getHeight());
    const float rt = knobTopRadius(r, endless);
    const Point<float> c = knobTopCentre(r, endless);
    const float ang = endless ? pos * MathConstants<float>::twoPi : -2.45f + pos * 4.9f;
    auto p0 = c.getPointOnCircumference(endless ? rt * 0.55f : rt * 0.12f, ang), p1 = c.getPointOnCircumference(rt * 0.94f, ang);
    const float w = jmax(1.3f, d * (endless ? 0.036f : 0.044f));
    g.setColour(Colours::white.withAlpha(0.22f));
    g.drawLine({p0.translated(0.3f, 0.45f), p1.translated(0.3f, 0.45f)}, w * 1.1f);
    g.setColour(Colour(0xff121212));
    g.drawLine({p0, p1}, w);
    g.setColour(Colours::black.withAlpha(0.5f));
    g.drawLine({p0.translated(-0.25f, -0.3f), p1.translated(-0.25f, -0.3f)}, w * 0.4f);
}

/* a fader's cap, rendered as the knobs are: a black rounded box, dished across its top, three fine ribs either side
 * of a white line moulded in; seed: this cap's own black and its own wear */
void drawFaderCapRendered(juce::Graphics &g, juce::Rectangle<float> cap, int seed, float height)
{
    using namespace juce;
    Random rnd(seed * 977 + 31);
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float tone = 0.85f + 0.3f * rnd.nextFloat();
    const float hw = cap.getWidth() * 0.5f * sc, hh = cap.getHeight() * 0.5f * sc, Hp = height * sc;
    const float fil = jmin(hw, hh) * 0.32f;
    const float lineY = (rnd.nextFloat() - 0.5f) * 0.4f * sc;
    const float lineW = 0.75f * sc;
    auto hf = [&](float x, float y, int *mat) -> float {
        float ax = std::abs(x), ay = std::abs(y);
        /* its sides lean in a little toward the top */
        float ex = hw - ax, ey = hh - ay;
        if (ex <= 0.0f || ey <= 0.0f)
            return 0.0f;
        /* the rounded corners: distance in from the rounded rectangle */
        float rx = fil - ex, ry = fil - ey, din;
        if (rx > 0.0f && ry > 0.0f)
            din = fil - std::sqrt(rx * rx + ry * ry);
        else
            din = jmin(ex, ey);
        if (din <= 0.0f)
            return 0.0f;
        const float wall = Hp * 0.18f;                        /* (the walls' lean: a steep slope this wide) */
        float z;
        if (din < wall)
            z = Hp * 0.80f * din / wall;
        else if (din < wall + fil * 0.8f) {
            float t = 1.0f - (din - wall) / (fil * 0.8f);
            z = Hp * (0.80f + 0.20f * std::sqrt(jmax(0.0f, 1.0f - t * t)));
        } else
            z = Hp;
        /* the dish across the top (the finger's place) */
        float q = y / hh;
        z -= Hp * 0.10f * (1.0f - q * q) * jmin(1.0f, (din - wall) / (fil + 0.01f));
        /* the ribs and the line */
        if (mat)
            *mat = 0;
        if (din > wall + fil * 0.5f) {
            float yy = y - lineY;
            if (std::abs(yy) < lineW) {
                if (mat)
                    *mat = 1;
            } else {
                /* three crisp grooves either side: flat lands, narrow V-cut valleys */
                float a = std::abs(yy) - 2.0f * sc;
                if (a > 0.0f && a < 6.6f * sc) {
                    float ph = std::fmod(a, 2.2f * sc) / (2.2f * sc);
                    float v = juce::jmax(0.0f, 1.0f - std::abs(ph - 0.5f) / 0.22f);
                    z -= Hp * 0.09f * v;
                }
            }
        }
        return z;
    };
    const float pad = 3.0f * sc;
    const int W = (int)std::ceil(hw * 2.0f + pad * 2.0f), Hh = (int)std::ceil(hh * 2.0f + pad * 2.0f + Hp * VIEW_TAN);
    Image img(Image::ARGB, jmax(1, W), jmax(1, Hh), true);
    {
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        const float cx = (float)W * 0.5f, cy = pad + hh + Hp * VIEW_TAN;
        const int steps = jmax(10, (int)(Hp * VIEW_TAN * 1.5f));
        const float albedo = 0.024f * tone;
        for (int py = 0; py < Hh; py++)
            for (int px = 0; px < W; px++) {
                float acc = 0.0f, cov = 0.0f, accR = 0.0f, accB = 0.0f;
                for (int sub = 0; sub < 4; sub++) {
                    float sx = (float)px + 0.25f + 0.5f * (float)(sub & 1) - cx;
                    float sy = (float)py + 0.25f + 0.5f * (float)(sub >> 1) - cy;
                    float zPrev = Hp, z = Hp;
                    bool hit = false;
                    for (int i = 1; i <= steps; i++) {
                        z = Hp * (1.0f - (float)i / (float)steps);
                        if (hf(sx, sy + z * VIEW_TAN, nullptr) >= z) {
                            hit = true;
                            break;
                        }
                        zPrev = z;
                    }
                    if (!hit || z <= 0.0f)
                        continue;
                    float lo = z, hi = zPrev;
                    for (int it = 0; it < 7; it++) {
                        float m = 0.5f * (lo + hi);
                        if (hf(sx, sy + m * VIEW_TAN, nullptr) >= m)
                            lo = m;
                        else
                            hi = m;
                    }
                    float hz = lo, hy = sy + hz * VIEW_TAN;
                    if (hz < 0.02f * Hp)
                        continue;
                    const float e = 0.3f;
                    int mat = 0;
                    hf(sx, hy, &mat);
                    float dx = (hf(sx + e, hy, nullptr) - hf(sx - e, hy, nullptr)) / (2.0f * e);
                    float dy = (hf(sx, hy + e, nullptr) - hf(sx, hy - e, nullptr)) / (2.0f * e);
                    V3 n = nrm({-dx, -dy, 1.0f});
                    if (mat == 1) {                                 /* (the amber line: paint, flat) */
                        V3 nf = nrm({n.x * 0.3f, n.y * 0.3f, 1.0f});
                        accR += shade(nf, 0.86f, 0.15f, 30.0f, 0.03f);
                        acc += shade(nf, 0.42f, 0.15f, 30.0f, 0.03f);
                        accB += shade(nf, 0.07f, 0.15f, 30.0f, 0.03f);
                    } else {
                        float gx = hash2((int)(sx * 1.5f), (int)(hy * 1.5f), seed) - 0.5f;
                        n = nrm({n.x + gx * 0.06f, n.y, n.z});
                        bool front = hy > hh - fil * 0.9f;            /* (the front edge: rubbed smoother) */
                        float v = shade(n, albedo, front ? 0.55f : 0.30f, front ? 60.0f : 34.0f, 0.08f);
                        acc += v;
                        accR += v;
                        accB += v * 1.04f;
                    }
                    cov += 1.0f;
                }
                if (cov <= 0.0f)
                    continue;
                bd.setPixelColour(px, py, Colour::fromRGBA(toSrgb(accR / cov), toSrgb(acc / cov), toSrgb(accB / cov),
                                                           (uint8_t)std::lround(cov / 4.0f * 255.0f)));
            }
    }
    /* its shadows on the panel: where it stands, and the lamp's, down and to the left */
    auto base = cap;
    g.setColour(Colours::black.withAlpha(0.28f));
    g.fillRoundedRectangle(base.translated(-height * 0.5f, height * 0.55f).expanded(2.5f, 2.0f), 4.0f);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(base.translated(-height * 0.3f, height * 0.35f).expanded(1.0f, 0.8f), 3.0f);
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(base.expanded(0.6f), 2.5f);
    auto at = Rectangle<float>((float)W / sc, (float)Hh / sc).withCentre({cap.getCentreX(), cap.getCentreY() - height * VIEW_TAN * 0.5f});
    g.setOpacity(1.0f);   /* (an image takes the last colour's alpha: the part must not be see-through) */
    g.drawImage(img, at, RectanglePlacement::stretchToFit);
    /* a speck of dust in a rib */
    if (rnd.nextFloat() < 0.7f) {
        g.setColour(Colour(0xffcfc8bb).withAlpha(0.3f + 0.3f * rnd.nextFloat()));
        float dx = cap.getX() + 3.0f + rnd.nextFloat() * (cap.getWidth() - 6.0f);
        float dy = cap.getCentreY() - height * VIEW_TAN + (rnd.nextBool() ? 1.0f : -1.0f) * (3.0f + rnd.nextFloat() * 3.0f);
        g.fillEllipse(dx, dy, 0.9f + rnd.nextFloat() * 0.6f, 0.8f);
    }
}

/* ---------------------------------------------------------------------------- the button --- */
void drawButton(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over, int seed, bool dark)
{
    using namespace juce;
    Random rnd(seed * 131 + 7);
    const float rad = jmin(r.getHeight() * 0.16f, 3.2f);
    if (on) {                                                 /* the light through the cap, onto the panel round it */
        ColourGradient glow(Colour(0xffff9a1e).withAlpha(0.36f), r.getCentreX(), r.getCentreY(), Colours::transparentBlack,
                            r.getRight() + r.getWidth() * 0.55f, r.getCentreY(), true);
        g.setGradientFill(glow);
        g.fillEllipse(r.expanded(r.getWidth() * 0.55f, r.getHeight() * 1.0f));
    }
    /* the well it sits in, its shadow away from the lamp */
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(r.translated(-1.2f, 2.0f).expanded(1.2f), rad + 1.0f);
    g.setColour(Colour(0xff0c0c0d));
    g.fillRoundedRectangle(r.expanded(1.0f), rad + 1.0f);
    auto face = r.translated(0.0f, down ? 1.0f : 0.0f);
    if (on) {
        ColourGradient lit(Colour(0xffffe6b0), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.1f, Colour(0xffc46a0c),
                           face.getRight(), face.getBottom(), true);
        lit.addColour(0.45, Colour(0xffffa52c));
        g.setGradientFill(lit);
    } else if (dark) {
        g.setGradientFill(ColourGradient(Colour(0xff26272a), face.getX(), face.getY(), Colour(0xff0e0e10), face.getX(), face.getBottom(), false));
    } else {
        float t = 0.94f + 0.12f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xff55565a).withMultipliedBrightness(t), face.getX(), face.getY(),
                                         Colour(0xff2e2f32).withMultipliedBrightness(t), face.getX(), face.getBottom(), false));
    }
    g.fillRoundedRectangle(face, rad);
    /* the rubber's matte grain */
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(face.toNearestInt());
        int n = (int)(face.getWidth() * face.getHeight() * 0.25f);
        for (int i = 0; i < n; i++) {
            float x = face.getX() + rnd.nextFloat() * face.getWidth(), y = face.getY() + rnd.nextFloat() * face.getHeight();
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(on ? 0.035f : 0.05f));
            g.fillRect(x, y, 0.8f, 0.8f);
        }
        /* grime settled at the bottom edge and in a corner (not on a lit cap: the light washes it out) */
        if (!on && !dark) {
            g.setGradientFill(ColourGradient(Colour(0xff8a847a).withAlpha(0.16f), face.getX(), face.getBottom(), Colours::transparentBlack,
                                             face.getX(), face.getBottom() - face.getHeight() * 0.35f, false));
            g.fillRect(face);
            auto corner = rnd.nextBool() ? face.getBottomLeft() : face.getBottomRight();
            g.setGradientFill(ColourGradient(Colour(0xff8a847a).withAlpha(0.12f), corner.x, corner.y, Colours::transparentBlack,
                                             corner.x + face.getHeight() * 0.6f, corner.y, true));
            g.fillEllipse(Rectangle<float>(face.getHeight() * 1.2f, face.getHeight() * 1.2f).withCentre(corner));
        }
    }
    /* the lamp on its top edge (brighter at the right) */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(on ? 0.35f : dark ? 0.12f : 0.28f), face.getRight(), face.getY(),
                                     Colours::white.withAlpha(0.05f), face.getX(), face.getY(), false));
    g.drawLine(face.getX() + rad, face.getY() + 0.8f, face.getRight() - rad, face.getY() + 0.8f, 1.1f);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.drawRoundedRectangle(face, rad, 0.7f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(face, rad);
    }
}

static void drawCheekScrew(juce::Graphics &g, juce::Point<float> c, float rr)
{
    using namespace juce;
    Random rnd((int64)(c.x * 13.0f + c.y * 7.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c.translated(0.4f, 0.7f)));
    ColourGradient hg(Colour(0xffd6d3cb), c.x - rr * 0.5f, c.y - rr * 0.6f, Colour(0xff3c3b38), c.x + rr, c.y + rr, true);
    hg.addColour(0.35, Colour(0xff95928a));
    g.setGradientFill(hg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    float a = 0.4f + rnd.nextFloat();
    Path p;
    p.addRoundedRectangle(-rr * 0.75f, -rr * 0.13f, rr * 1.5f, rr * 0.26f, rr * 0.05f);
    g.setColour(Colour(0xff121212));
    g.fillPath(p, AffineTransform::rotation(a).translated(c));
    g.setColour(Colours::white.withAlpha(0.22f));
    g.strokePath(p, PathStrokeType(rr * 0.05f), AffineTransform::rotation(a).translated(c.translated(rr * 0.04f, rr * 0.06f)));
}

/* over a rendered dark cap: lit, red glowing through its fine grid (brightest in the middle), the glow
 * spilling on the panel round it; pressed a hair darker; under the mouse a faint sheen */
void drawButtonLight(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over)
{
    using namespace juce;
    auto face = r.reduced(1.6f).translated(0.0f, down ? 0.5f : 0.0f);
    if (on) {
        g.setGradientFill(ColourGradient(Colour(0xffff2a10).withAlpha(0.32f), r.getCentreX(), r.getCentreY(), Colours::transparentBlack,
                                         r.getRight() + r.getWidth() * 0.4f, r.getCentreY(), true));
        g.fillEllipse(r.expanded(r.getWidth() * 0.45f, r.getHeight() * 0.9f));
        ColourGradient lit(Colour(0xffffa070), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.1f, Colour(0xffc81808),
                           face.getRight(), face.getBottom(), true);
        lit.addColour(0.45, Colour(0xffff4a1c));
        g.setGradientFill(lit);
        g.fillRoundedRectangle(face, 1.8f);
        g.setColour(Colour(0x40a00a00));
        for (float x = face.getX() + 2.0f; x < face.getRight() - 1.0f; x += 2.6f)
            g.drawVerticalLine((int)x, face.getY() + 1.5f, face.getBottom() - 1.5f);
        for (float y = face.getY() + 2.0f; y < face.getBottom() - 1.0f; y += 2.6f)
            g.drawHorizontalLine((int)y, face.getX() + 1.5f, face.getRight() - 1.5f);
        g.setColour(Colours::white.withAlpha(0.28f));
        g.drawLine(face.getX() + 2.0f, face.getY() + 0.7f, face.getRight() - 2.0f, face.getY() + 0.7f, 1.0f);
    }
    if (!on) {                           /* (unlit: the cap's moulded grid, its ridges catching the light) */
        auto gr = face.reduced(1.4f);
        for (float x = gr.getX() + 1.0f; x < gr.getRight() - 0.5f; x += 2.2f) {
            g.setColour(Colour(0x40000000));
            g.fillRect(x, gr.getY(), 0.9f, gr.getHeight());
            g.setColour(Colour(0x12ffffff));
            g.fillRect(x - 0.7f, gr.getY(), 0.6f, gr.getHeight());
        }
        for (float y = gr.getY() + 1.0f; y < gr.getBottom() - 0.5f; y += 2.2f) {
            g.setColour(Colour(0x40000000));
            g.fillRect(gr.getX(), y, gr.getWidth(), 0.9f);
            g.setColour(Colour(0x10ffffff));
            g.fillRect(gr.getX(), y - 0.7f, gr.getWidth(), 0.6f);
        }
    }
    if (down) {
        g.setColour(Colours::black.withAlpha(0.22f));
        g.fillRoundedRectangle(face, 1.8f);
    } else if (over) {
        g.setColour(Colours::white.withAlpha(0.04f));
        g.fillRoundedRectangle(face, 1.8f);
    }
}

/* An end cheek of bead-blasted, dark anodised aluminium (PROBLEM 12's own): a fine vertical brushing, the lamp's
 * soft sheen down it, a polished chamfer on the edge towards the panel and on the outer edge, two countersunk screws, a
 * few hairline marks. right: which side (the chamfers mirrored) */
void drawMetalCheek(juce::Graphics &g, juce::Rectangle<float> r, bool right, int seed)
{
    using namespace juce;
    Random rnd(seed * 811 + 5);
    ColourGradient base(Colour(0xff4a4b4f), r.getX(), r.getY(), Colour(0xff26272a), r.getX(), r.getBottom(), false);
    base.addColour(0.35, Colour(0xff3d3e42));
    g.setGradientFill(base);
    g.fillRect(r);
    /* the brushing: fine vertical streaks, lighter and darker */
    for (int i = 0; i < (int)(r.getWidth() * 3.0f); i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth();
        float y0 = r.getY() + rnd.nextFloat() * r.getHeight() * 0.6f, len = r.getHeight() * (0.2f + 0.8f * rnd.nextFloat());
        bool lite = rnd.nextBool();
        g.setColour((lite ? Colours::white : Colours::black).withAlpha(lite ? 0.025f + 0.04f * rnd.nextFloat() : 0.06f + 0.08f * rnd.nextFloat()));
        g.fillRect(x, y0, 0.6f + 0.6f * rnd.nextFloat(), len);
    }
    /* the lamp's sheen: a broad soft band across the upper part, brighter on the left cheek (the lamp is up-left) */
    ColourGradient sheen(Colours::white.withAlpha(0.0f), r.getX(), r.getY() + r.getHeight() * 0.05f, Colours::white.withAlpha(0.0f), r.getX(),
                         r.getY() + r.getHeight() * 0.55f, false);
    sheen.addColour(0.35, Colours::white.withAlpha(right ? 0.05f : 0.11f));
    g.setGradientFill(sheen);
    g.fillRect(r);
    /* the chamfers: a bright polished edge where it meets the panel and on the outside, a dark seam beyond */
    float inner = right ? r.getX() : r.getRight(), outer = right ? r.getRight() : r.getX(), dir = right ? 1.0f : -1.0f;
    for (int i = 0; i < 3; i++) {
        float a = 0.38f - 0.11f * (float)i;
        g.setColour(Colour(0xffe8e6e0).withAlpha(a * (right ? 0.7f : 1.0f)));
        g.fillRect(Rectangle<float>(inner + dir * (1.0f + (float)i) - (right ? 0.0f : 1.0f), r.getY(), 1.0f, r.getHeight()));
        g.setColour(Colour(0xffe8e6e0).withAlpha(a * 0.5f));
        g.fillRect(Rectangle<float>(outer - dir * (2.0f + (float)i) - (right ? 1.0f : 0.0f), r.getY(), 1.0f, r.getHeight()));
    }
    g.setColour(Colours::black.withAlpha(0.7f));
    g.fillRect(Rectangle<float>(right ? r.getX() : r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight()));
    g.fillRect(Rectangle<float>(right ? r.getRight() - 1.0f : r.getX(), r.getY(), 1.0f, r.getHeight()));
    /* the top and bottom ends a hair darker (the edges rounded off) */
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0, r.getY(), Colours::transparentBlack, 0, r.getY() + 10.0f, false));
    g.fillRect(r.withHeight(10.0f));
    g.setGradientFill(ColourGradient(Colours::transparentBlack, 0, r.getBottom() - 12.0f, Colours::black.withAlpha(0.45f), 0, r.getBottom(), false));
    g.fillRect(r.withTop(r.getBottom() - 12.0f));
    /* a few hairline marks of use */
    for (int i = 0; i < 4; i++) {
        float x = r.getX() + 6.0f + rnd.nextFloat() * (r.getWidth() - 12.0f), y = r.getY() + 30.0f + rnd.nextFloat() * (r.getHeight() - 60.0f);
        float ang = -0.4f + rnd.nextFloat() * 0.8f, len = 4.0f + rnd.nextFloat() * 12.0f;
        g.setColour(Colours::white.withAlpha(0.10f + 0.08f * rnd.nextFloat()));
        g.drawLine(x, y, x + std::sin(ang) * len, y + std::cos(ang) * len, 0.6f);
    }
    /* two countersunk screws */
    for (float fy : {0.12f, 0.88f})
        drawCheekScrew(g, {r.getCentreX(), r.getY() + r.getHeight() * fy}, 5.0f);
}

/* a section's frame (the desktop look, as REEVES and TREEGONE): a rounded amber line, the name set in its top edge in
 * the legends' cream */
void drawSectionFrame(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title)
{
    /* a section's name on a printed cyan bar across its width (no frame round it): silk-screened ink on the powder
     * coat, its edges a hair soft, the name knocked out in the panel's black, the grain of the coat showing through
     * a little; worn a touch where hands rest on the panel's lower bars */
    using namespace juce;
    auto bar = Rectangle<float>(r.getX() + 2.0f, r.getY() - 8.0f, r.getWidth() - 4.0f, 16.0f);
    const Colour ink(0xff38bccb);
    g.setColour(ink.withAlpha(0.22f));
    g.fillRoundedRectangle(bar.expanded(0.6f), 1.6f);                 /* (the soft edge of the print) */
    g.setGradientFill(ColourGradient(ink.brighter(0.08f), bar.getX(), bar.getY(), ink.darker(0.18f), bar.getX(), bar.getBottom(), false));
    g.fillRoundedRectangle(bar, 1.2f);
    Random rnd((int)(r.getX() * 3.0f + r.getY()));
    for (int i = 0; i < (int)(bar.getWidth() * 0.9f); i++) {          /* (the coat's grain through the ink) */
        float x = bar.getX() + rnd.nextFloat() * bar.getWidth(), y = bar.getY() + rnd.nextFloat() * bar.getHeight();
        g.setColour((rnd.nextBool() ? Colours::black : Colours::white).withAlpha(0.06f + 0.06f * rnd.nextFloat()));
        g.fillRect(x, y, 1.0f, 1.0f);
    }
    for (int i = 0; i < 3; i++) {                                     /* (a few worn specks) */
        float x = bar.getX() + rnd.nextFloat() * bar.getWidth(), y = bar.getY() + rnd.nextFloat() * bar.getHeight();
        g.setColour(Colour(0xff141416).withAlpha(0.5f));
        g.fillEllipse(x, y, 1.2f + rnd.nextFloat(), 1.0f);
    }
    g.setColour(Colour(0xff0d0e10));
    g.setFont(font(Face::title, 11.5f).withExtraKerningFactor(0.10f));
    g.drawText(title, bar.translated(0.0f, 0.5f), Justification::centred, false);
}

/* a small red LED (the desktop look) */
void drawLedRed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    auto body = Rectangle<float>(s * 1.25f, s).withCentre(c);
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(Colour(0xffff2a10).withAlpha(0.5f * level), c.x, c.y, Colours::transparentBlack, c.x + s * 2.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 4.8f, s * 4.0f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.85f));
    g.fillRect(body.expanded(1.0f));
    g.setGradientFill(ColourGradient(Colour(0xff3a0c08).interpolatedWith(Colour(0xffffb090), level), c.x + s * 0.15f, c.y - s * 0.1f,
                                     Colour(0xff1e0604).interpolatedWith(Colour(0xffe8200c), level), body.getRight(), body.getBottom(), true));
    g.fillRect(body);
    g.setColour(Colours::white.withAlpha(0.18f + 0.2f * level));
    g.fillRect(body.getX() + body.getWidth() * 0.55f, body.getY() + 0.5f, body.getWidth() * 0.3f, 0.8f);
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    auto body = Rectangle<float>(s * 1.25f, s).withCentre(c);
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(Colour(0xffff9a1a).withAlpha(0.5f * level), c.x, c.y, Colours::transparentBlack, c.x + s * 2.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 4.8f, s * 4.0f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.85f));
    g.fillRect(body.expanded(1.0f));
    g.setGradientFill(ColourGradient(Colour(0xff40280c).interpolatedWith(Colour(0xffffe2a8), level), c.x + s * 0.15f, c.y - s * 0.1f,
                                     Colour(0xff241606).interpolatedWith(Colour(0xffff9010), level), body.getRight(), body.getBottom(), true));
    g.fillRect(body);
    g.setColour(Colours::white.withAlpha(0.18f + 0.2f * level));
    g.fillRect(body.getX() + body.getWidth() * 0.55f, body.getY() + 0.5f, body.getWidth() * 0.3f, 0.8f);
}

/* ------------------------------------------------------------------- frames and legends --- */
void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, juce::Colour c)
{
    g.setColour(c);
    g.setFont(font(Face::label, size).withExtraKerningFactor(0.01f));
    g.drawFittedText(t, r.toNearestInt(), j, 3, 0.8f);
}

void drawVerticalTitle(juce::Graphics &g, const juce::String &t, juce::Point<float> c, float size, juce::Colour colour)
{
    using namespace juce;
    Graphics::ScopedSaveState ss(g);
    g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi, c.x, c.y));
    g.setColour(colour);
    g.setFont(font(Face::logo, size).withExtraKerningFactor(0.04f));
    g.drawText(t, Rectangle<float>(400.0f, size * 1.4f).withCentre(c), Justification::centred, false);
}

void drawFrame(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title, bool arrowOut)
{
    using namespace juce;
    juce::ignoreUnused(arrowOut);
    const float rad = 4.0f, tab = 25.0f;
    g.setColour(Colours::black.withAlpha(0.35f));
    g.drawRoundedRectangle(r.translated(0.0f, 1.0f), rad, 1.6f);
    g.setColour(col::amberPrint.withAlpha(0.75f));
    g.drawRoundedRectangle(r, rad, 1.2f);
    g.setColour(col::amberPrint.withAlpha(0.45f));
    g.fillRect(r.getX() + tab, r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
    drawVerticalTitle(g, title, Rectangle<float>(r.getX(), r.getY(), tab, r.getHeight()).getCentre(), 14.0f, col::amber);
}

void drawSectionHeader(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title)
{
    using namespace juce;
    /* engraved: the letters' upper edges in shadow, their lower edges catching the lamp; a hairline either side */
    auto f = font(Face::title, 12.5f).withExtraKerningFactor(0.14f);
    float tw = textWidth(f, title) + 18.0f;
    float y = r.getCentreY();
    auto line = [&](float x0, float x1) {
        if (x1 - x0 < 2.0f)
            return;
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillRect(x0, y - 0.5f, x1 - x0, 1.0f);
        g.setColour(col::amberPrint.withAlpha(0.55f));
        g.fillRect(x0, y + 0.5f, x1 - x0, 1.0f);
    };
    float cx = r.getCentreX();
    line(r.getX(), cx - tw * 0.5f);
    line(cx + tw * 0.5f, r.getRight());
    g.setFont(f);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.drawText(title, r.translated(0.0f, -0.8f), Justification::centred, false);
    g.setColour(col::amber);
    g.drawText(title, r, Justification::centred, false);
}

void drawEndCap(juce::Graphics &g, juce::Rectangle<float> r, int seed, bool left)
{
    using namespace juce;
    Random rnd(seed);
    Graphics::ScopedSaveState ss(g);
    Path shape;
    shape.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 6.0f, 6.0f, left, !left, left, !left);
    g.reduceClipRegion(shape);
    /* black anodised aluminium: a satin sheen running down it, its outer edge rounded off */
    ColourGradient base(Colour(0xff151618), r.getX(), 0.0f, Colour(0xff0b0b0c), r.getRight(), 0.0f, false);
    base.addColour(left ? 0.35 : 0.65, Colour(0xff26282b));
    g.setGradientFill(base);
    g.fillRect(r);
    for (int i = 0; i < 160; i++) {                          /* (the satin: fine vertical streaks) */
        float x = r.getX() + rnd.nextFloat() * r.getWidth();
        g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.015f + 0.025f * rnd.nextFloat()));
        g.fillRect(x, r.getY(), 0.6f, r.getHeight());
    }
    float edge = left ? r.getX() + 3.0f : r.getRight() - 3.0f;
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(left ? 0.06f : 0.16f), edge, r.getY(), Colours::transparentWhite,
                                     edge, r.getY() + r.getHeight() * 0.6f, false));
    g.fillRect(left ? r.getX() + 1.5f : r.getRight() - 3.5f, r.getY(), 2.0f, r.getHeight());
    /* the inner chamfer against the panel */
    float in = left ? r.getRight() - 1.5f : r.getX() + 0.5f;
    g.setColour(Colours::white.withAlpha(0.10f));
    g.fillRect(in, r.getY(), 1.0f, r.getHeight());
    /* two countersunk screws, their slots turned their own way */
    for (float fy : {0.1f, 0.9f}) {
        auto c = Point<float>(r.getCentreX(), r.getY() + r.getHeight() * fy);
        float rs = 5.2f;
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(rs * 2.3f, rs * 2.3f).withCentre(c));
        g.setGradientFill(ColourGradient(Colour(0xffb8b6b0), c.x + rs * 0.6f, c.y - rs * 0.6f, Colour(0xff3c3c3c), c.x - rs, c.y + rs, false));
        g.fillEllipse(Rectangle<float>(rs * 2.0f, rs * 2.0f).withCentre(c));
        float a = rnd.nextFloat() * 3.14f;
        g.setColour(Colour(0xff1a1a1a));
        g.drawLine(Line<float>(c.getPointOnCircumference(rs * 0.85f, a), c.getPointOnCircumference(rs * 0.85f, a + 3.14159f)), 1.6f);
        g.setColour(Colours::white.withAlpha(0.25f));
        g.drawEllipse(Rectangle<float>(rs * 2.0f, rs * 2.0f).withCentre(c).reduced(0.4f), 0.6f);
    }
}

/* ---------------------------------------------------------------------------------- the coat --- */
static juce::Image makeCoat(float sc)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    Random rnd(7719);
    /* bead-blasted aluminium: a fine even grain (noise, softened over about half a panel unit) ... */
    {
        std::vector<float> n((size_t)(T * T));
        for (auto &v : n)
            v = rnd.nextFloat() - 0.5f;
        const int rad = jmax(1, (int)std::lround(sc * 0.45f));
        std::vector<float> t((size_t)(T * T));
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                float acc = 0.0f;
                for (int k = -rad; k <= rad; k++)
                    acc += n[(size_t)(y * T + ((x + k) % T + T) % T)];
                t[(size_t)(y * T + x)] = acc;
            }
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                float acc = 0.0f;
                for (int k = -rad; k <= rad; k++)
                    acc += t[(size_t)(((y + k) % T + T) % T * T + x)];
                h[(size_t)(y * T + x)] = acc / (float)((2 * rad + 1));
            }
    }
    /* ... and across it a faint brushing from before the anodising: long streaks, each row its own */
    for (int y = 0; y < T; y++) {
        float amp = (rnd.nextFloat() - 0.5f) * 0.8f, ph = rnd.nextFloat() * 6.283f, f = 6.283f * (float)(1 + rnd.nextInt(3)) / (float)T;
        for (int x = 0; x < T; x++)
            h[(size_t)(y * T + x)] += amp * (0.55f + 0.45f * std::sin((float)x * f + ph));
    }
    Image im(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float lz = 0.5f, ln = std::sqrt(LX * LX + LY * LY + lz * lz);
    const float lx = LX / ln, ly = LY / ln, lzz = lz / ln, k = 0.55f;
    const float soft = jlimit(0.55f, 1.0f, sc * 0.5f);
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float dx = h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)];
            float dy = h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)];
            float nx = -dx * k, ny = -dy * k, nl = std::sqrt(nx * nx + ny * ny + 1.0f);
            float v = (nx * lx + ny * ly + lzz) / nl - lzz + (rnd.nextFloat() - 0.5f) * 0.05f;
            Colour c = v > 0.0f ? Colour(0xffeceae4).withAlpha(soft * jmin(0.10f, v * 0.26f)) : Colours::black.withAlpha(soft * jmin(0.42f, -v * 0.75f));
            bd.setPixelColour(x, y, c);
        }
    return im;
}

void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, float sc)
{
    using namespace juce;
    g.setColour(col::panel);
    g.fillRect(r);
    Random rnd(1923);
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 26000.0f); i++) {   /* (the coat thicker, thinner) */
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        float s = 50.0f + rnd.nextFloat() * 200.0f;
        Colour c = rnd.nextFloat() < 0.5f ? Colour(0xff3a3b3f) : Colour(0xff1d1e20);
        g.setGradientFill(ColourGradient(c.withAlpha(0.10f), x, y, c.withAlpha(0.0f), x + s, y, true));
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
    }
    {
        auto &cache = get().coat;
        int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
        auto it = cache.find(key);
        if (it == cache.end())
            it = cache.emplace(key, makeCoat((float)key / 4.0f)).first;
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(r.toNearestInt());
        float k = 4.0f / (float)key;
        g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
        g.fillRect(r);
    }
    /* the lamp's fall-off across the sheet: brighter up and right, the lower left in its own shade */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), r.getRight(), r.getY(), Colours::black.withAlpha(0.22f), r.getX(),
                                     r.getBottom(), false));
    g.fillRect(r);
}

void drawPanelEdge(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    for (int i = 0; i < 4; i++) {
        float a = 0.2f - 0.045f * (float)i;
        auto e = r.reduced((float)i + 0.5f);
        g.setColour(Colour(0xffe2e0da).withAlpha(a));
        g.drawLine(e.getX(), e.getY(), e.getRight(), e.getY(), 1.0f);
        g.setColour(Colours::black.withAlpha(a * 2.4f));
        g.drawLine(e.getX(), e.getBottom(), e.getRight(), e.getBottom(), 1.0f);
    }
}

void drawLampReflection(juce::Graphics &g, juce::Rectangle<float> r, float px)
{
    using namespace juce;
    /* a long soft streak across the upper right, where the lamp would show in a smooth panel: only the coat's
     * crowns catch it, so it shows in broken patches, brighter at its heart */
    Random rnd(5150);
    auto c = Point<float>(r.getX() + r.getWidth() * 0.80f, r.getY() + r.getHeight() * 0.24f);
    const float len = r.getWidth() * 0.30f, wid = r.getHeight() * 0.13f, ang = -0.34f;
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
    ColourGradient base(Colours::white.withAlpha(0.035f), c.x, c.y, Colours::transparentWhite, c.x + len, c.y, true);
    g.setGradientFill(base);
    g.fillEllipse(c.x - len, c.y - wid, len * 2.0f, wid * 2.0f);
    const int n = (int)(1600.0f / jmax(0.3f, px));
    for (int i = 0; i < n; i++) {
        float u = rnd.nextFloat() * 2.0f - 1.0f, v = rnd.nextFloat() * 2.0f - 1.0f;
        float e = u * u + v * v;
        if (e > 1.0f)
            continue;
        float a = (1.0f - e) * (1.0f - e) * (0.02f + 0.07f * rnd.nextFloat() * rnd.nextFloat());
        float s = px * (1.0f + 2.5f * rnd.nextFloat());
        g.setColour(Colours::white.withAlpha(a));
        g.fillEllipse(c.x + u * len, c.y + v * wid, s * 2.2f, s);
    }
}

void drawWear(juce::Graphics &g, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played,
              const std::vector<juce::Rectangle<float>> &keepOut)
{
    using namespace juce;
    Random rnd(4242);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    auto clear = [&](Point<float> p, float rr) {
        for (auto &k : keepOut)
            if (k.expanded(rr).contains(p))
                return false;
        return true;
    };
    /* round the knobs played most: the coat a hair polished close round the knob, a few faint circular scratches
     * from the fingers (only just there: seen when the light catches them) */
    for (auto c : played) {
        float rr = 30.0f + rnd.nextFloat() * 6.0f;
        ColourGradient cg(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr * 1.25f, c.y, true);
        cg.addColour(0.72, Colours::white.withAlpha(0.008f + 0.008f * rnd.nextFloat()));
        g.setGradientFill(cg);
        g.fillEllipse(Rectangle<float>(rr * 2.5f, rr * 2.5f).withCentre(c));
        for (int k = 0; k < 8; k++) {
            float a0 = rnd.nextFloat() * 6.283f, len = 0.2f + rnd.nextFloat() * 0.5f, rad = rr * (0.85f + rnd.nextFloat() * 0.3f);
            Path p;
            p.addCentredArc(c.x, c.y, rad, rad, 0.0f, a0, a0 + len, true);
            g.setColour(Colour(0xffd4d0c8).withAlpha(0.015f + 0.025f * rnd.nextFloat()));
            g.strokePath(p, PathStrokeType(px));
        }
    }
    /* finger grease where the hands rest and reach: the coat a touch glossier, its texture softened (a patch of
     * slightly lighter, smoother coat with a fingerprint's faint arcs), on the coat only */
    for (int i = 0; i < 7; i++) {
        Point<float> c;
        int tries = 0;
        do {
            c = P(0.08f + 0.84f * rnd.nextFloat(), 0.12f + 0.80f * rnd.nextFloat());
        } while (!clear(c, 18.0f) && ++tries < 40);
        if (tries >= 40)
            continue;
        float w = 18.0f + rnd.nextFloat() * 22.0f, h = w * (0.65f + 0.3f * rnd.nextFloat());
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(rnd.nextFloat() * 3.14f, c.x, c.y));
        g.setGradientFill(ColourGradient(Colour(0xff8c8a86).withAlpha(0.045f), c.x, c.y, Colour(0xff8c8a86).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 9; k++) {
            float rr = h * (0.12f + 0.045f * (float)k);
            Path arc;
            arc.addCentredArc(c.x, c.y + h * 0.15f, rr * 1.25f, rr, 0.0f, -1.3f, 1.3f, true);
            g.setColour(Colour(0xffa09d96).withAlpha(0.025f));
            g.strokePath(arc, PathStrokeType(px * 0.9f));
        }
    }
    /* fine scratches: a groove's shadow and its lit lip (most along the hand's way across the panel) */
    for (int i = 0; i < 230; i++) {
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 26.0f : 30.0f + rnd.nextFloat() * 110.0f;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        float w = px * (1.0f + rnd.nextFloat() * 0.6f);
        PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.22f));
        g.strokePath(p, st, AffineTransform::translation(-w * 0.6f, w * 0.7f));
        g.setColour(Colour(0xffcac7be).withAlpha(len > 50.0f ? 0.03f + 0.035f * rnd.nextFloat() : 0.045f + 0.09f * rnd.nextFloat()));
        g.strokePath(p, st);
    }
    /* one deeper scratch near the lower right corner, a gig's souvenir */
    {
        auto a = P(0.86f, 0.90f), b = a + Point<float>(64.0f, -9.0f);
        Path p;
        p.startNewSubPath(a);
        p.cubicTo(a + Point<float>(20, -5), b + Point<float>(-22, 3), b);
        g.setColour(Colours::black.withAlpha(0.4f));
        g.strokePath(p, PathStrokeType(px * 1.8f), AffineTransform::translation(-0.6f, 0.9f));
        g.setColour(Colour(0xff8d8c88).withAlpha(0.35f));
        g.strokePath(p, PathStrokeType(px * 1.1f));
    }
    /* chips at the edges, bare steel with a dark lip */
    for (int i = 0; i < 22; i++) {
        float t = rnd.nextFloat();
        int side = rnd.nextInt(2);
        Point<float> c = side == 0 ? P(t, 0.0f) : P(t, 1.0f);
        c.y += (side == 0 ? 1.0f : -1.0f) * rnd.nextFloat() * 3.0f;
        Path chip;
        int n = 7 + rnd.nextInt(4);
        float s = 0.8f + rnd.nextFloat() * rnd.nextFloat() * 3.2f;
        for (int k = 0; k < n; k++) {
            float a = (float)k / (float)n * 6.283f;
            auto q = c + Point<float>(std::cos(a), std::sin(a)) * s * (0.45f + rnd.nextFloat() * 0.7f);
            if (k)
                chip.lineTo(q);
            else
                chip.startNewSubPath(q);
        }
        chip.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.5f));
        g.strokePath(chip, PathStrokeType(px * 1.4f));
        g.setGradientFill(ColourGradient(Colour(0xffc8c9c4), c.x - s, c.y - s, Colour(0xff626360), c.x + s, c.y + s, false));
        g.fillPath(chip);
    }
    /* dust: specks everywhere, gathered along the cheeks and the bottom edge */
    const int n = (int)(r.getWidth() * r.getHeight() * 0.0011f);
    for (int i = 0; i < n; i++) {
        float u = rnd.nextFloat(), v = rnd.nextFloat();
        if (rnd.nextFloat() < 0.45f) {                      /* (near an edge) */
            int e = rnd.nextInt(3);
            if (e == 0)
                u = rnd.nextFloat() * rnd.nextFloat() * 0.06f;
            else if (e == 1)
                u = 1.0f - rnd.nextFloat() * rnd.nextFloat() * 0.06f;
            else
                v = 1.0f - rnd.nextFloat() * rnd.nextFloat() * 0.08f;
        }
        auto c = P(u, v);
        float s = px * (0.7f + 1.8f * rnd.nextFloat() * rnd.nextFloat());
        g.setColour(Colour(0xffd8d4cc).withAlpha(0.10f + 0.28f * rnd.nextFloat()));
        g.fillEllipse(c.x, c.y, s, s * (0.6f + 0.7f * rnd.nextFloat()));
    }
    /* a fibre or two */
    for (int i = 0; i < 3; i++) {
        auto a = P(0.1f + 0.8f * rnd.nextFloat(), 0.15f + 0.8f * rnd.nextFloat());
        Path p;
        p.startNewSubPath(a);
        p.cubicTo(a + Point<float>(4, -3), a + Point<float>(8, 4), a + Point<float>(13 + 6 * rnd.nextFloat(), 1));
        g.setColour(Colour(0xffd0ccc2).withAlpha(0.16f));
        g.strokePath(p, PathStrokeType(px * 0.8f));
    }
}

void drawWood(juce::Graphics &g, juce::Rectangle<float> r, int seed, bool left)
{
    using namespace juce;
    Graphics::ScopedSaveState ss(g);
    Path shape;
    shape.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 7.0f, 7.0f, left, !left, left, !left);
    g.reduceClipRegion(shape);
    ColourGradient base(Colour(0xff3e1f10), r.getX(), 0.0f, Colour(0xff2e170b), r.getRight(), 0.0f, false);
    base.addColour(0.4, Colour(0xff6b371b));
    base.addColour(0.75, Colour(0xff5a2e16));
    g.setGradientFill(base);
    g.fillRect(r);
    Random rnd(seed);
    for (int i = 0; i < 40; i++) {
        float x0 = r.getX() + rnd.nextFloat() * r.getWidth(), amp = 0.8f + rnd.nextFloat() * 3.0f,
              f = 0.004f + rnd.nextFloat() * 0.012f, ph = rnd.nextFloat() * 6.28f;
        Path p;
        p.startNewSubPath(x0, r.getY());
        for (float y = r.getY(); y <= r.getBottom(); y += 10.0f)
            p.lineTo(x0 + amp * std::sin(y * f + ph) + 1.1f * std::sin(y * f * 3.7f + ph * 2.0f), y);
        bool dark = rnd.nextFloat() < 0.7f;
        g.setColour(dark ? Colour(0xff1a0b04).withAlpha(0.18f + 0.22f * rnd.nextFloat()) : Colour(0xffa86a40).withAlpha(0.08f + 0.12f * rnd.nextFloat()));
        g.strokePath(p, PathStrokeType(0.5f + rnd.nextFloat() * 1.5f));
    }
    /* oiled walnut: the lamp along its rounded edge (the right cheek catches more) */
    float hx = left ? r.getRight() - r.getWidth() * 0.3f : r.getX() + r.getWidth() * 0.35f;
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(left ? 0.06f : 0.14f), hx, r.getY(), Colours::transparentWhite,
                                     hx + (left ? -1.0f : 1.0f) * r.getWidth() * 0.5f, r.getY(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.08f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getY() + 120.0f, false));
    g.fillRect(r);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.drawLine(left ? r.getRight() - 0.5f : r.getX() + 0.5f, r.getY(), left ? r.getRight() - 0.5f : r.getX() + 0.5f, r.getBottom(), 1.0f);
}

void drawTag(juce::Graphics &g, juce::Rectangle<float> r)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(col::legend);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}

void drawDisplayBezel(juce::Graphics &g, juce::Rectangle<float> bezel, juce::Rectangle<float> glass)
{
    using namespace juce;
    /* a black plastic window set into the panel, a hair glossy, the lamp along its top right */
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(bezel.translated(-1.5f, 2.5f).expanded(2.0f), 12.0f);
    g.setGradientFill(ColourGradient(Colour(0xff1b1c1f), bezel.getRight(), bezel.getY(), Colour(0xff0c0c0e), bezel.getX(), bezel.getBottom(), false));
    g.fillRoundedRectangle(bezel, 10.0f);
    g.setColour(Colours::white.withAlpha(0.08f));
    g.drawRoundedRectangle(bezel.reduced(0.5f), 10.0f, 1.0f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), bezel.getRight() - 60.0f, bezel.getY(), Colours::transparentWhite,
                                     bezel.getRight() - 200.0f, bezel.getY() + 30.0f, false));
    g.drawLine(bezel.getX() + 12.0f, bezel.getY() + 1.0f, bezel.getRight() - 12.0f, bezel.getY() + 1.0f, 1.2f);
    /* the glass's recess */
    g.setColour(Colours::black);
    g.fillRoundedRectangle(glass.expanded(5.0f), 4.0f);
    g.setColour(Colours::white.withAlpha(0.05f));
    g.drawRoundedRectangle(glass.expanded(5.5f), 4.0f, 1.0f);
}

void drawGlass(juce::Graphics &g, juce::Rectangle<float> glass)
{
    using namespace juce;
    /* over the display: the room in the glass. The studio lamp's band slanting across, soft at its edges and fading
     * along its length (a reflection, not a stripe), a fainter one beside it, the top edge a little brighter and the
     * lamp itself a faint glow near the corner; the text stays readable through all of it */
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(glass.toNearestInt());
    const float w = glass.getWidth(), h = glass.getHeight();
    /* a band: drawn as many thin slices across its width, each as bright as a bell curve says (soft edges), each
     * fading from the top to the bottom */
    auto band = [&](float cx, float width, float a) {
        const int N = 28;
        const float slant = h * 0.55f;
        for (int i = 0; i < N; i++) {
            float t = ((float)i + 0.5f) / (float)N * 2.0f - 1.0f;   /* -1 .. 1 across */
            float bell = std::exp(-t * t * 2.6f);
            float x = cx + t * width * 0.5f, sw = width / (float)N + 0.6f;
            Path sl;
            sl.startNewSubPath(x, glass.getY());
            sl.lineTo(x + sw, glass.getY());
            sl.lineTo(x + sw - slant, glass.getBottom());
            sl.lineTo(x - slant, glass.getBottom());
            sl.closeSubPath();
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(a * bell), x, glass.getY(), Colours::white.withAlpha(a * bell * 0.15f), x - slant, glass.getBottom(), false));
            g.fillPath(sl);
        }
    };
    band(glass.getX() + w * 0.70f, w * 0.26f, 0.075f);
    band(glass.getX() + w * 0.92f, w * 0.08f, 0.045f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), glass.getX(), glass.getY(), Colours::transparentWhite, glass.getX(),
                                     glass.getY() + h * 0.30f, false));
    g.fillRect(glass);
    auto hot = Point<float>(glass.getRight() - w * 0.12f, glass.getY() + h * 0.06f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), hot.x, hot.y, Colours::transparentWhite, hot.x + w * 0.22f, hot.y, true));
    g.fillEllipse(Rectangle<float>(w * 0.44f, h * 0.36f).withCentre(hot));
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.08f), glass.getX() + w * 0.5f, glass.getY(), Colours::transparentWhite, glass.getX(), glass.getY(), true));
    g.fillRect(glass.getX(), glass.getY(), w, 1.0f);   /* (the glass's edge catching the light, brightest in the middle) */

    /* dust on the glass: a few motes, each a crisp grain lit on the lamp's side with a faint glow round it and the
     * smallest shadow under it; more settled along the bottom edge; now and then a fibre. Sizes in physical pixels */
    const float px = 1.0f / jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    Random rnd((int)(glass.getX() * 7.0f + glass.getY() * 13.0f));
    const int n = (int)(w * h * 0.0016f);
    for (int i = 0; i < n; i++) {
        float u = rnd.nextFloat(), v = rnd.nextFloat();
        if (rnd.nextFloat() < 0.45f) v = 1.0f - rnd.nextFloat() * rnd.nextFloat() * 0.12f;
        auto c = Point<float>(glass.getX() + u * w, glass.getY() + v * h);
        float sz = px * (1.0f + 2.4f * std::pow(rnd.nextFloat(), 3.0f));        /* (most tiny, a few bigger) */
        float br = 0.25f + 0.55f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xfff2ead8).withAlpha(0.10f * br), c.x, c.y, Colours::transparentWhite, c.x + sz * 2.6f, c.y, true));
        g.fillEllipse(Rectangle<float>(sz * 5.2f, sz * 5.2f).withCentre(c));    /* (its glow in the glass) */
        g.setColour(Colours::black.withAlpha(0.35f * br));
        g.fillEllipse(Rectangle<float>(sz, sz * 0.8f).withCentre(c.translated(px * 0.6f, px * 0.8f)));   /* (its shadow) */
        Path grain;                                                   /* (the grain: a few points, not round) */
        int k = 5 + rnd.nextInt(3);
        for (int j = 0; j < k; j++) {
            float a = 6.283f * (float)j / (float)k, rr = sz * 0.5f * (0.65f + 0.5f * rnd.nextFloat());
            auto q = c + Point<float>(std::cos(a) * rr, std::sin(a) * rr * 0.85f);
            if (j == 0) grain.startNewSubPath(q); else grain.lineTo(q);
        }
        grain.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xfffff6e4).withAlpha(0.85f * br), c.x - sz * 0.3f, c.y - sz * 0.3f, Colour(0xff9a907e).withAlpha(0.6f * br), c.x + sz * 0.4f, c.y + sz * 0.4f, false));
        g.fillPath(grain);
    }
    for (int i = 0; i < (w * h > 20000.0f ? 2 : 1); i++) {         /* (a fibre: thin, curled, lit along one side) */
        auto c = Point<float>(glass.getX() + w * (0.1f + 0.8f * rnd.nextFloat()), glass.getY() + h * (0.2f + 0.75f * rnd.nextFloat()));
        Path f;
        f.startNewSubPath(c);
        float a = rnd.nextFloat() * 6.283f;
        for (int k = 0; k < 6; k++) {
            a += (rnd.nextFloat() - 0.5f) * 1.1f;
            c += Point<float>(std::cos(a), std::sin(a)) * (1.6f + 1.4f * rnd.nextFloat());
            f.lineTo(c);
        }
        g.setColour(Colours::black.withAlpha(0.3f));
        g.strokePath(f, PathStrokeType(px * 1.2f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(px * 0.6f, px * 0.8f));
        g.setColour(Colour(0xffefe6d4).withAlpha(0.45f));
        g.strokePath(f, PathStrokeType(px * 0.8f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    for (int f = 0; f < 2; f++) {                                     /* (a finger's smudge: a soft haze, its ridges barely) */
        auto c = Point<float>(glass.getX() + w * (0.15f + 0.7f * rnd.nextFloat()), glass.getY() + h * (0.25f + 0.6f * rnd.nextFloat()));
        float rx = jmin(w, h) * (0.10f + 0.05f * rnd.nextFloat()), ry = rx * 1.3f;
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.03f), c.x, c.y, Colours::transparentWhite, c.x + rx, c.y, true));
        g.fillEllipse(Rectangle<float>(rx * 2.0f, ry * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.018f));
        for (int k = 1; k < 6; k++)
            g.drawEllipse(Rectangle<float>(rx * 0.32f * k, ry * 0.32f * k).withCentre(c), 0.5f);
    }
}
} // namespace p12ui
