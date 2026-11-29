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

void drawKnobBody(juce::Graphics &g, juce::Rectangle<float> r, int seed, bool soft)
{
    using namespace juce;
    Random rnd(seed * 7919 + 13);
    const float d = jmin(r.getWidth(), r.getHeight());
    const Point<float> c = r.getCentre();
    const float rb = d * 0.5f * (soft ? 0.92f : 0.9f);         /* the skirt's radius */
    const float tone = 0.94f + 0.1f * rnd.nextFloat();       /* (no two knobs quite the same black) */
    const float turn = rnd.nextFloat() * 6.283f;             /* (nor their knurl in the same place) */

    /* its shadow, away from the lamp, soft */
    {
        auto sc = c.translated(-LX * rb * 0.22f, -LY * rb * 0.22f + rb * 0.06f);
        ColourGradient sg(Colours::black.withAlpha(0.72f), sc.x, sc.y, Colours::transparentBlack, sc.x + rb * 1.42f, sc.y, true);
        sg.addColour(0.62, Colours::black.withAlpha(0.32f));
        g.setGradientFill(sg);
        g.fillEllipse(Rectangle<float>(rb * 2.9f, rb * 2.9f).withCentre(sc));
    }
    /* the skirt: black, knurled; each ridge lit as it faces the lamp */
    auto body = Rectangle<float>(rb * 2.0f, rb * 2.0f).withCentre(c);
    g.setColour(Colour::fromFloatRGBA(0.035f * tone, 0.035f * tone, 0.04f * tone, 1.0f));
    g.fillEllipse(body);
    const int ribs = soft ? 72 : 54;
    for (int i = 0; i < ribs; i++) {
        float a = turn + MathConstants<float>::twoPi * (float)i / (float)ribs;
        float face = std::cos(a) * LX + std::sin(a) * LY;      /* (toward the lamp: +1) */
        float lit = jmax(0.0f, face);
        g.setColour(Colours::white.withAlpha((0.035f + 0.16f * lit * lit) * tone));
        g.drawLine(Line<float>(c.getPointOnCircumference(rb * 0.83f, a), c.getPointOnCircumference(rb * 0.995f, a)),
                   jmax(0.7f, d * (soft ? 0.011f : 0.014f)));
        g.setColour(Colours::black.withAlpha(0.35f));
        g.drawLine(Line<float>(c.getPointOnCircumference(rb * 0.85f, a + 0.02f), c.getPointOnCircumference(rb * 0.99f, a + 0.02f)),
                   jmax(0.5f, d * 0.006f));
    }
    /* the turned metal ring on top: brushed, bright where it faces the lamp and opposite it */
    const float ro = rb * 0.83f, ri = rb * 0.68f;
    const int slices = 72;
    const float lampA = std::atan2(LY, LX);
    for (int i = 0; i < slices; i++) {
        float a = MathConstants<float>::twoPi * (float)i / (float)slices, a2 = a + MathConstants<float>::twoPi / (float)slices + 0.01f;
        float k = 0.5f + 0.5f * std::cos(2.0f * (a - lampA));
        float hot = std::pow(jmax(0.0f, std::cos(a - lampA)), 12.0f);
        float v = (0.30f + 0.42f * std::pow(k, 1.8f) + 0.35f * hot) * tone;
        Path p;
        p.addCentredArc(c.x, c.y, ro, ro, 0.0f, a, a2, true);
        p.lineTo(c.getPointOnCircumference(ri, a2));
        p.addCentredArc(c.x, c.y, ri, ri, 0.0f, a2, a, false);
        p.closeSubPath();
        g.setColour(Colour::fromFloatRGBA(jmin(1.0f, v), jmin(1.0f, v), jmin(1.0f, v * 1.03f), 1.0f));
        g.fillPath(p);
    }
    for (int k = 0; k < 7; k++) {                             /* (the lathe's fine rings) */
        float rr = ri + (ro - ri) * ((float)k + 0.5f) / 7.0f;
        g.setColour((k & 1 ? Colours::black : Colours::white).withAlpha(0.06f));
        g.drawEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c), 0.5f);
    }
    g.setColour(Colours::black.withAlpha(0.55f));
    g.drawEllipse(Rectangle<float>(ro * 2.0f, ro * 2.0f).withCentre(c), 0.9f);
    /* the cap: black, a faint dish, the lamp's soft glint */
    auto cap = Rectangle<float>(ri * 2.0f, ri * 2.0f).withCentre(c);
    g.setGradientFill(ColourGradient(Colour(0xff26272a).withMultipliedBrightness(tone), c.x + LX * ri * 0.6f, c.y + LY * ri * 0.6f,
                                     Colour(0xff060607), c.x - LX * ri * 0.8f, c.y - LY * ri * 0.8f, false));
    g.fillEllipse(cap);
    {
        auto gp = c.translated(LX * ri * 0.42f, LY * ri * 0.42f);
        ColourGradient gl(Colours::white.withAlpha(0.10f), gp.x, gp.y, Colours::transparentWhite, gp.x + ri * 0.55f, gp.y, true);
        g.setGradientFill(gl);
        g.fillEllipse(Rectangle<float>(ri * 1.1f, ri * 0.7f).withCentre(gp));
    }
    g.setColour(Colours::black.withAlpha(0.75f));
    g.drawEllipse(cap, 0.8f);
    /* its own history: a nick in the ring, a little dust on the cap, a duller patch where the fingers turn it */
    {
        float a = rnd.nextFloat() * 6.283f;
        Path nick;
        nick.addCentredArc(c.x, c.y, (ro + ri) * 0.5f, (ro + ri) * 0.5f, 0.0f, a, a + 0.12f + 0.2f * rnd.nextFloat(), true);
        g.setColour(Colours::black.withAlpha(0.35f));
        g.strokePath(nick, PathStrokeType(jmax(0.6f, d * 0.01f)));
        int dust = 3 + rnd.nextInt(8);
        for (int i = 0; i < dust; i++) {
            float rr = ri * std::sqrt(rnd.nextFloat()) * 0.92f, aa = rnd.nextFloat() * 6.283f;
            auto p = c.getPointOnCircumference(rr, aa);
            float s = d * (0.006f + 0.012f * rnd.nextFloat());
            g.setColour(Colour(0xffcfcac0).withAlpha(0.18f + 0.3f * rnd.nextFloat()));
            g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.6f * rnd.nextFloat())).withCentre(p));
        }
        float fa = rnd.nextFloat() * 6.283f;
        auto fp = c.getPointOnCircumference(rb * 0.9f, fa);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), fp.x, fp.y, Colours::transparentWhite, fp.x + rb * 0.4f, fp.y, true));
        g.fillEllipse(Rectangle<float>(rb * 0.8f, rb * 0.8f).withCentre(fp));
    }
}

void drawKnobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, bool endless)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight());
    const float ri = d * 0.5f * 0.9f * 0.68f;
    const Point<float> c = r.getCentre();
    const float ang = endless ? pos * MathConstants<float>::twoPi : -2.45f + pos * 4.9f;
    auto p0 = c.getPointOnCircumference(ri * 0.22f, ang), p1 = c.getPointOnCircumference(ri * 0.94f, ang);
    g.setColour(Colours::black.withAlpha(0.5f));
    g.drawLine({p0.translated(-0.5f, 0.7f), p1.translated(-0.5f, 0.7f)}, jmax(1.6f, d * 0.05f));
    g.setColour(Colour(0xfff4f2ec));
    g.drawLine({p0, p1}, jmax(1.4f, d * 0.042f));
}

/* ---------------------------------------------------------------------------- the button --- */
void drawButton(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over, int seed, bool dark)
{
    using namespace juce;
    Random rnd(seed * 131 + 7);
    const float rad = jmin(r.getHeight() * 0.16f, 3.2f);
    if (on) {                                                 /* the light through the cap, onto the panel round it */
        ColourGradient glow(Colour(0xffff4a1e).withAlpha(0.42f), r.getCentreX(), r.getCentreY(), Colours::transparentBlack,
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
        ColourGradient lit(Colour(0xffffd0a2), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.1f, Colour(0xffd2261a),
                           face.getRight(), face.getBottom(), true);
        lit.addColour(0.45, Colour(0xffff6a32));
        g.setGradientFill(lit);
    } else if (dark) {
        g.setGradientFill(ColourGradient(Colour(0xff2c2d30), face.getX(), face.getY(), Colour(0xff111113), face.getX(), face.getBottom(), false));
    } else {
        float t = 0.97f + 0.05f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xffd4d5d7).withMultipliedBrightness(t), face.getX(), face.getY(),
                                         Colour(0xffa4a5a8).withMultipliedBrightness(t), face.getX(), face.getBottom(), false));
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
            g.setGradientFill(ColourGradient(Colour(0xff5a5550).withAlpha(0.22f), face.getX(), face.getBottom(), Colours::transparentBlack,
                                             face.getX(), face.getBottom() - face.getHeight() * 0.35f, false));
            g.fillRect(face);
            auto corner = rnd.nextBool() ? face.getBottomLeft() : face.getBottomRight();
            g.setGradientFill(ColourGradient(Colour(0xff4a4540).withAlpha(0.18f), corner.x, corner.y, Colours::transparentBlack,
                                             corner.x + face.getHeight() * 0.6f, corner.y, true));
            g.fillEllipse(Rectangle<float>(face.getHeight() * 1.2f, face.getHeight() * 1.2f).withCentre(corner));
        }
    }
    /* the lamp on its top edge (brighter at the right) */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(on ? 0.35f : dark ? 0.12f : 0.45f), face.getRight(), face.getY(),
                                     Colours::white.withAlpha(0.05f), face.getX(), face.getY(), false));
    g.drawLine(face.getX() + rad, face.getY() + 0.8f, face.getRight() - rad, face.getY() + 0.8f, 1.1f);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.drawRoundedRectangle(face, rad, 0.7f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(face, rad);
    }
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    auto body = Rectangle<float>(s * 1.25f, s).withCentre(c);
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(Colour(0xffff3a1a).withAlpha(0.55f * level), c.x, c.y, Colours::transparentBlack, c.x + s * 2.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 4.8f, s * 4.0f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.85f));
    g.fillRect(body.expanded(1.0f));
    g.setGradientFill(ColourGradient(Colour(0xff4a120e).interpolatedWith(Colour(0xffffc090), level), c.x + s * 0.15f, c.y - s * 0.1f,
                                     Colour(0xff2a0a08).interpolatedWith(Colour(0xffff2a10), level), body.getRight(), body.getBottom(), true));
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
    const float rad = 9.0f, tab = 25.0f, my = r.getCentreY();
    Path p;
    p.startNewSubPath(r.getX() + rad, r.getY());
    p.lineTo(r.getRight() - rad, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + rad);
    if (arrowOut) {
        p.lineTo(r.getRight(), my - 15.0f);
        p.lineTo(r.getRight() + 13.0f, my);
        p.lineTo(r.getRight(), my + 15.0f);
    }
    p.lineTo(r.getRight(), r.getBottom() - rad);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - rad, r.getBottom());
    p.lineTo(r.getX() + rad, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - rad);
    p.lineTo(r.getX(), r.getY() + rad);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + rad, r.getY());
    p.closeSubPath();
    g.setColour(col::redPrint);
    g.strokePath(p, PathStrokeType(2.4f));
    /* the tab: filled, the name in the panel's colour, read upward */
    Path t;
    auto tr = Rectangle<float>(r.getX(), r.getY(), tab, r.getHeight());
    t.addRoundedRectangle(tr.getX(), tr.getY(), tr.getWidth(), tr.getHeight(), rad, rad, true, false, true, false);
    g.setColour(col::redPrint);
    g.fillPath(t);
    drawVerticalTitle(g, title, tr.getCentre(), 15.5f, Colour(0xff2a2b2e));
}

/* ---------------------------------------------------------------------------------- the coat --- */
static juce::Image makeCoat(float sc)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    Random rnd(7719);
    const float spacing = jmax(1.6f, 1.05f * sc);
    const int n = (int)((float)T / spacing);
    const float cell = (float)T / (float)n;
    for (int gy = 0; gy < n; gy++)
        for (int gx = 0; gx < n; gx++) {
            float cx = ((float)gx + 0.2f + 0.6f * rnd.nextFloat()) * cell, cy = ((float)gy + 0.2f + 0.6f * rnd.nextFloat()) * cell;
            float rad = cell * (0.42f + 0.18f * rnd.nextFloat()), amp = 0.7f + 0.5f * rnd.nextFloat();
            int x0 = (int)std::floor(cx - rad * 1.8f), x1 = (int)std::ceil(cx + rad * 1.8f);
            int y0 = (int)std::floor(cy - rad * 1.8f), y1 = (int)std::ceil(cy + rad * 1.8f);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x - cx) / rad, dy = ((float)y - cy) / rad, e = dx * dx + dy * dy;
                    if (e < 3.2f)
                        h[(size_t)(((y % T + T) % T) * T + ((x % T + T) % T))] += amp * std::exp(-e);
                }
        }
    Image im(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float lz = 0.5f, ln = std::sqrt(LX * LX + LY * LY + lz * lz);
    const float lx = LX / ln, ly = LY / ln, lzz = lz / ln, k = 0.9f;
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
    /* over the OLED: the lamp's reflection, a soft diagonal band that does not reach across */
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(glass.toNearestInt());
    Path band;
    float x0 = glass.getX() + glass.getWidth() * 0.58f;
    band.startNewSubPath(x0, glass.getY());
    band.lineTo(x0 + glass.getWidth() * 0.22f, glass.getY());
    band.lineTo(x0 + glass.getWidth() * 0.05f, glass.getBottom());
    band.lineTo(x0 - glass.getWidth() * 0.12f, glass.getBottom());
    band.closeSubPath();
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.055f), glass.getRight(), glass.getY(), Colours::white.withAlpha(0.0f),
                                     x0 - glass.getWidth() * 0.1f, glass.getBottom(), false));
    g.fillPath(band);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.04f), glass.getX(), glass.getY(), Colours::transparentWhite, glass.getX(),
                                     glass.getY() + glass.getHeight() * 0.35f, false));
    g.fillRect(glass);
}
} // namespace p12ui
