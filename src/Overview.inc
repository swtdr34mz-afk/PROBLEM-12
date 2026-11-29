/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* FADERS & KNOBS: the second view (a part of PluginEditor.cpp, included there).
 *
 * The Prophet 12 keyboard's panel, made for a DAW: every parameter that shapes a sound on a knob or a fader of its
 * own. All four oscillators and all four delays at once, as rows; the three envelopes' stages on faders; the LFO,
 * ENVELOPE 3/4 and the mod slot chosen with a button (or the SLOT knob), as on the hardware. The same panel, the same
 * lamp and the same years of use as the desktop module. */

namespace
{
/* ----------------------------------------------------------------------------- a fader --- */
/* a black plastic cap on a slot: a line across its middle, ribs either side of it, each one a little different (its
 * seed): a shade lighter or darker, worn shiny at its front edge, a speck of dust in a rib */
void drawFaderCap(juce::Graphics &g, juce::Rectangle<float> cap, int seed, bool down)
{
    using namespace juce;
    Random rnd(seed * 977 + 31);
    const float tint = 0.92f + 0.16f * rnd.nextFloat();
    const float rad = 2.6f;
    /* its shadow, away from the lamp (above, to the right) */
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(cap.translated(-1.8f, 3.2f).expanded(1.0f, 0.5f), rad + 1.0f);
    g.setColour(Colours::black.withAlpha(0.25f));
    g.fillRoundedRectangle(cap.translated(-3.0f, 5.0f).expanded(1.5f, 1.0f), rad + 2.0f);
    auto c = cap.translated(0.0f, down ? 0.6f : 0.0f);
    /* the body: its sides darker, its top catching the lamp */
    g.setGradientFill(ColourGradient(Colour(0xff34353a).withMultipliedBrightness(tint), c.getX(), c.getY(),
                                     Colour(0xff0d0d0f), c.getX(), c.getBottom(), false));
    g.fillRoundedRectangle(c, rad);
    auto top = c.reduced(2.0f, 2.4f);
    g.setGradientFill(ColourGradient(Colour(0xff2c2d31).withMultipliedBrightness(tint), top.getRight(), top.getY(),
                                     Colour(0xff151518).withMultipliedBrightness(tint), top.getX(), top.getBottom(), false));
    g.fillRoundedRectangle(top, rad - 1.0f);
    /* the ribs: a dark groove and a lit edge, either side of the line */
    const float lineY = top.getCentreY() + (rnd.nextFloat() - 0.5f) * 0.5f;
    for (int side = -1; side <= 1; side += 2)
        for (int i = 1; i <= 3; i++) {
            float y = lineY + (float)side * (2.4f + 2.3f * (float)i);
            if (y < top.getY() + 1.0f || y > top.getBottom() - 1.0f)
                continue;
            g.setColour(Colours::black.withAlpha(0.55f));
            g.fillRect(top.getX() + 1.5f, y, top.getWidth() - 3.0f, 0.9f);
            g.setColour(Colours::white.withAlpha(0.07f));
            g.fillRect(top.getX() + 1.5f, y + 0.9f, top.getWidth() - 3.0f, 0.6f);
        }
    /* the white line, a little worn */
    g.setColour(col::legend.withAlpha(0.88f - 0.12f * rnd.nextFloat()));
    g.fillRect(top.getX() + 1.0f, lineY - 0.8f, top.getWidth() - 2.0f, 1.6f);
    /* the front edge rubbed shiny by fingers; the lamp's highlight along the top right */
    g.setColour(Colours::white.withAlpha(0.05f + 0.06f * rnd.nextFloat()));
    g.fillRoundedRectangle(c.getX() + 2.0f, c.getBottom() - 2.6f, c.getWidth() - 4.0f, 1.4f, 0.7f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.28f), c.getRight() - 2.0f, c.getY(), Colours::transparentWhite,
                                     c.getCentreX() - 4.0f, c.getY() + 2.0f, false));
    g.fillRect(c.getX() + 2.0f, c.getY() + 0.6f, c.getWidth() - 4.0f, 1.0f);
    g.setColour(Colours::white.withAlpha(0.06f));
    g.drawRoundedRectangle(c.reduced(0.4f), rad, 0.8f);
    /* a speck of dust caught in a rib */
    if (rnd.nextFloat() < 0.7f) {
        g.setColour(Colour(0xffcfc8bb).withAlpha(0.35f + 0.3f * rnd.nextFloat()));
        float dx = top.getX() + 2.0f + rnd.nextFloat() * (top.getWidth() - 4.0f);
        float dy = lineY + (rnd.nextBool() ? 1.0f : -1.0f) * (4.0f + rnd.nextFloat() * 4.0f);
        g.fillEllipse(dx, dy, 0.9f + rnd.nextFloat() * 0.7f, 0.8f);
    }
}

class Fader : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Fader(Target t, int seed) : target(std::move(t)), seed(seed) {}
    std::function<void()> onTouch;
    static constexpr float CAP_W = 28.0f, CAP_H = 18.0f;

    juce::Rectangle<float> capAt(float pos) const
    {
        auto r = getLocalBounds().toFloat();
        float travel = r.getHeight() - CAP_H - 4.0f;
        float cy = r.getY() + 2.0f + CAP_H * 0.5f + (1.0f - pos) * travel;
        return juce::Rectangle<float>(CAP_W, CAP_H).withCentre({r.getCentreX(), cy});
    }
    void paint(juce::Graphics &g) override { drawFaderCap(g, capAt(juce::jmax(0.0f, shownPos)), seed, dragging); }
    void poll() override
    {
        auto *p = target();
        float pos = p ? p->getValue() : 0.0f;
        if (pos != shownPos) {
            shownPos = pos;
            repaint();
        }
    }
    void mouseEnter(const juce::MouseEvent &) override
    {
        if (onTouch)
            onTouch();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        menuClick = e.mods.isPopupMenu();
        if (menuClick) {
            hostMenu(*this, e, target());
            return;
        }
        if (onTouch)
            onTouch();
        auto *p = target();
        if (p == nullptr)
            return;
        /* a click on the slot beside the cap: the cap jumps there; on the cap: it is taken where it is */
        float pos = p->getValue();
        if (!capAt(pos).expanded(2.0f, 4.0f).contains(e.position))
            pos = posAt(e.position.y);
        startPos = pos;
        startY = e.position.y;
        dragging = true;
        p->beginChangeGesture();
        set(p, pos);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (menuClick || !dragging)
            return;
        if (auto *p = target()) {
            float travel = (float)getHeight() - CAP_H - 4.0f;
            float d = (startY - e.position.y) / juce::jmax(10.0f, travel) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
            set(p, startPos + d);
        }
        if (onTouch)
            onTouch();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (menuClick) {
            menuClick = false;
            return;
        }
        if (dragging)
            if (auto *p = target())
                p->endChangeGesture();
        dragging = false;
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        auto *p = target();
        if (d == 0 || p == nullptr)
            return;
        if (onTouch)
            onTouch();
        p->beginChangeGesture();
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
            p->setValueNotifyingHost(p->convertTo0to1((float)juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d)));
        else
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + 0.01f * (float)d));
        p->endChangeGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (auto *p = target()) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }

private:
    float posAt(float y) const
    {
        float travel = (float)getHeight() - CAP_H - 4.0f;
        return juce::jlimit(0.0f, 1.0f, 1.0f - (y - 2.0f - CAP_H * 0.5f) / juce::jmax(10.0f, travel));
    }
    void set(juce::RangedAudioParameter *p, float pos)
    {
        pos = juce::jlimit(0.0f, 1.0f, pos);
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd();
            int v = juce::jlimit(lo, hi, (int)std::lround((float)lo + pos * (float)(hi - lo)));
            p->setValueNotifyingHost(p->convertTo0to1((float)v));
        } else {
            p->setValueNotifyingHost(pos);
        }
    }
    Target target;
    int seed;
    bool menuClick = false, dragging = false;
    float shownPos = -1.0f, startPos = 0.0f, startY = 0.0f;
};

const juce::Rectangle<float> OV_BEZEL{766.0f, 96.0f, 326.0f, 130.0f};
const juce::Rectangle<float> OV_GLASS{780.0f, 107.0f, 298.0f, 108.0f};
} // namespace

/* ------------------------------------------------------------------ FADERS & KNOBS: its display --- */
/* the program, the layer, and what the hand touched last (its name and its value, as the desktop display shows it) */
class OverDisplay : public juce::Component, public Panel::Live
{
public:
    explicit OverDisplay(Panel &p) : panel(p) { setInterceptsMouseClicks(true, false); }
    void poll() override
    {
        juce::String s = signature();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        /* a click on the program's name: the programs (as on the desktop's display) */
        if (e.position.y < 30.0f)
            panel.programMenu(localAreaToGlobal(getLocalBounds()));
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(col::oledBg);
        g.fillRect(r);
        /* the header: the layer, the program, the layer mode */
        auto badge = Rectangle<float>(8.0f, 7.0f, 18.0f, 16.0f);
        g.setColour(col::oled);
        g.fillRoundedRectangle(badge, 2.0f);
        g.setColour(col::oledBg);
        g.setFont(font(Face::title, 13.5f));
        g.drawText(panel.layer() ? "B" : "A", badge, Justification::centred, false);
        int pg = panel.proc.getCurrentProgram();
        String num = pg < NFACTORY ? "F" + String(pg + 1).paddedLeft('0', 2) : "U" + String(pg - NFACTORY + 1).paddedLeft('0', 2);
        g.setColour(col::oled);
        g.setFont(font(Face::label, 13.5f));
        g.drawText(num + "  " + panel.proc.programName() + (panel.proc.compare ? "  (compare)" : ""), Rectangle<float>(32.0f, 5.0f, r.getWidth() - 110.0f, 20.0f),
                   Justification::centredLeft, true);
        static const char *const LM[3] = {"SINGLE", "STACK A+B", "SPLIT A|B"};
        g.setColour(col::oledDim.brighter(0.3f));
        g.setFont(font(Face::title, 11.5f));
        g.drawText(LM[jlimit(0, 2, panel.proc.progValue(G_LAYER_MODE))], Rectangle<float>(r.getWidth() - 86.0f, 5.0f, 78.0f, 20.0f),
                   Justification::centredRight, false);
        g.setColour(col::oledDim.withAlpha(0.6f));
        g.fillRect(8.0f, 27.0f, r.getWidth() - 16.0f, 1.0f);

        auto body = Rectangle<float>(8.0f, 31.0f, r.getWidth() - 16.0f, r.getHeight() - 52.0f);
        if (recent()) {
            g.setColour(col::oledDim.brighter(0.5f));
            g.setFont(font(Face::label, 13.0f));
            g.drawText(panel.touchName, body.withHeight(18.0f), Justification::centred, true);
            g.setColour(col::oled);
            String v = panel.touchValue ? panel.touchValue() : String();
            float size = v.length() > 16 ? 19.0f : 27.0f;
            g.setFont(font(Face::logo, size));
            g.drawFittedText(v, body.withTrimmedTop(18.0f).toNearestInt(), Justification::centred, 1, 0.7f);
        } else {
            g.setColour(col::oled);
            g.setFont(font(Face::logo, 25.0f));
            g.drawFittedText(panel.proc.programName(), body.toNearestInt(), Justification::centred, 1, 0.7f);
        }
        /* the foot: the voices, the quality */
        bool twelve = panel.proc.apvts.getRawParameterValue("voices")->load() > 0.5f;
        bool high = panel.proc.apvts.getRawParameterValue("quality")->load() > 0.5f;
        g.setColour(col::oledDim.withAlpha(0.6f));
        g.fillRect(8.0f, r.getHeight() - 21.0f, r.getWidth() - 16.0f, 1.0f);
        g.setColour(col::oledDim.brighter(0.3f));
        g.setFont(font(Face::title, 11.0f));
        g.drawText(String(twelve ? "12 VOICES" : "6 VOICES") + "   " + (high ? "HIGH (2x)" : "ECO"), Rectangle<float>(8.0f, r.getHeight() - 19.0f, r.getWidth() - 16.0f, 16.0f),
                   Justification::centredLeft, false);
        g.drawText("FADERS & KNOBS", Rectangle<float>(8.0f, r.getHeight() - 19.0f, r.getWidth() - 16.0f, 16.0f), Justification::centredRight, false);
        drawGlass(g, r);
    }

private:
    bool recent() const { return panel.touchName.isNotEmpty() && juce::Time::getMillisecondCounter() - panel.touchMs < 3500; }
    juce::String signature() const
    {
        juce::String s;
        s << panel.layer() << ":" << panel.proc.getCurrentProgram() << ":" << panel.proc.programName() << ":" << (int)panel.proc.compare << ":"
          << panel.proc.progValue(G_LAYER_MODE) << ":" << panel.proc.apvts.getRawParameterValue("voices")->load() << ":"
          << panel.proc.apvts.getRawParameterValue("quality")->load();
        if (recent())
            s << ":" << panel.touchName << ":" << (panel.touchValue ? panel.touchValue() : juce::String());
        return s;
    }
    Panel &panel;
    juce::String last;
};

/* ------------------------------------------------------------------ FADERS & KNOBS: the controls --- */
void Panel::buildOverview()
{
    using juce::Rectangle;
    using juce::String;
    ovPrint.clear();
    int seed = 501;
    auto print = [this](Print::Kind k, Rectangle<float> r, const String &t = {}, float size = 11.0f) { ovPrint.push_back({k, r, t, size}); };
    auto legend = [&](float cx, float y, const String &t, float size = 11.0f) { print(Print::LEGEND, {cx - 42.0f, y, 84.0f, 14.0f}, t, size); };
    auto bar = [&](float x0, float x1, float y, const String &t) { print(Print::BAR, {x0, y, x1 - x0, 16.0f}, t, 11.5f); };
    auto header = [&](float cx, float y, const String &t) { print(Print::HEADER, {cx - 30.0f, y, 60.0f, 14.0f}, t, 10.5f); };
    auto bipolar = [](int p) { return LAYER[p].kind == K_SIGNED || LAYER[p].kind == K_SHMOD; };
    auto isList = [](int p) { return LAYER[p].kind == K_CHOICE; };
    auto touchLayer = [this](int p) {
        touch(String(LAYER[p].name), [this, p] { return layerText(p, proc.value(layer(), p)); });
    };

    /* a knob on a layer's parameter (pf: which one, now: the LFO, envelope or slot chosen may change it) */
    auto lknob = [&](float cx, float cy, float d, std::function<int()> pf, const String &label) {
        auto *k = add<Knob>([this, pf] { return proc.lp(layer(), pf()); }, seed++ * 7 + 3);
        k->setBounds(Rectangle<float>(d, d).withCentre({cx, cy}).toNearestInt());
        int p0 = pf();
        k->clickList = isList(p0);
        k->onTouch = [touchLayer, pf] { touchLayer(pf()); };
        print(bipolar(p0) ? Print::SCALE_BI : Print::SCALE, Rectangle<float>(d + 12.0f, d + 12.0f).withCentre({cx, cy}));
        if (label.isNotEmpty())
            legend(cx, cy + d * 0.5f + 7.0f, label);
        return k;
    };
    auto pk = [](int p) { return std::function<int()>([p] { return p; }); };
    /* a knob on one of the plug-in's own (VOLUME, TRANSPOSE) */
    auto gknob = [&](float cx, float cy, float d, const char *id, const String &label, bool bip) {
        String sid(id);
        auto *k = add<Knob>([this, sid] { return proc.apvts.getParameter(sid); }, seed++ * 7 + 3);
        k->setBounds(Rectangle<float>(d, d).withCentre({cx, cy}).toNearestInt());
        k->onTouch = [this, sid] {
            auto *q = proc.apvts.getParameter(sid);
            touch(q->getName(40), [q] { return q->getCurrentValueAsText(); });
        };
        print(bip ? Print::SCALE_BI : Print::SCALE, Rectangle<float>(d + 12.0f, d + 12.0f).withCentre({cx, cy}));
        legend(cx, cy + d * 0.5f + 7.0f, label);
    };
    /* a fader on a layer's parameter: its slot printed, the cap a part */
    auto fader = [&](float cx, float top, float len, std::function<int()> pf, const String &label) {
        auto *f = add<Fader>([this, pf] { return proc.lp(layer(), pf()); }, seed++ * 5 + 1);
        f->setBounds(Rectangle<float>(Fader::CAP_W + 8.0f, len).withCentre({cx, top + len * 0.5f}).toNearestInt());
        f->onTouch = [touchLayer, pf] { touchLayer(pf()); };
        print(Print::SLOT, {cx - 2.5f, top + 2.0f + Fader::CAP_H * 0.5f, 5.0f, len - Fader::CAP_H - 4.0f});
        legend(cx, top + len + 4.0f, label);
    };
    /* a button: a cap of its own size (mini: the small ones in the rows) */
    auto btn = [&](float cx, float cy, std::function<void()> press, std::function<bool()> on, const String &label, bool mini = false,
                   bool dark = false, std::function<juce::RangedAudioParameter *()> param = {}) {
        auto *b = add<Btn>(std::move(press), std::move(on), seed++, dark);
        b->faceW = mini ? 30.0f : 44.0f;
        b->faceH = mini ? 15.0f : 22.0f;
        b->setBounds(Rectangle<float>(b->faceW * 2.2f, b->faceH * 3.0f).withCentre({cx, cy}).toNearestInt());
        b->param = std::move(param);
        if (label.isNotEmpty())
            legend(cx, cy + b->faceH * 0.5f + 5.0f, label);
        return b;
    };
    /* a button that switches a layer's ON/OFF parameter */
    auto ltoggle = [&](float cx, float cy, std::function<int()> pf, const String &label, bool mini = false) {
        return btn(cx, cy, [this, pf, touchLayer] {
            int p = pf();
            proc.setValue(layer(), p, proc.value(layer(), p) ? 0 : 1);
            touchLayer(p);
        }, [this, pf] { return proc.value(layer(), pf()) != 0; }, label, mini, false, [this, pf] { return proc.lp(layer(), pf()); });
    };
    /* a button that switches one of the plug-in's own two-way choices (VOICES, QUALITY) */
    auto gtoggle = [&](float cx, float cy, const char *id, const String &label) {
        String sid(id);
        btn(cx, cy, [this, sid] {
            auto *q = proc.apvts.getParameter(sid);
            q->beginChangeGesture();
            q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f);
            q->endChangeGesture();
            touch(q->getName(40), [q] { return q->getCurrentValueAsText(); });
        }, [this, sid] { return proc.apvts.getParameter(sid)->getValue() > 0.5f; }, label, false, false,
            [this, sid] { return proc.apvts.getParameter(sid); });
    };

    const float TOPBAR = 46.0f, LOWBAR = 342.0f;

    /* ===== the upper row ===== */
    /* MASTER */
    bar(62, 252, TOPBAR, "MASTER");
    gknob(98, 110, 42, "volume", "Volume", false);
    lknob(157, 110, 42, pk(L_DIST), "Distortion");
    lknob(216, 110, 42, pk(L_LAYER_VOL), "Layer Vol");
    gknob(98, 196, 42, "transpose", "Transpose", true);
    lknob(157, 196, 42, pk(L_UNI_DETUNE), "Uni Detune");
    lknob(216, 196, 42, pk(L_PB_UP), "Bend Range");
    ltoggle(98, 284, pk(L_UNISON), "Unison");
    ltoggle(157, 284, pk(L_GLIDE), "Glide");
    btn(216, 284, [this] { proc.command(Problem12Processor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); }, "Hold");

    /* ARPEGGIATOR */
    bar(266, 416, TOPBAR, "ARPEGGIATOR");
    lknob(304, 110, 42, pk(L_ARP_MODE), "Mode");
    lknob(378, 110, 42, pk(L_ARP_RANGE), "Range");
    lknob(304, 196, 42, pk(L_DIVIDE), "Divide");
    lknob(378, 196, 42, pk(L_BPM), "BPM");
    ltoggle(304, 284, pk(L_ARP_ON), "Arpeggiator");
    ltoggle(378, 284, pk(L_ARP_LATCH), "Latch");

    /* LOW FREQUENCY OSCILLATORS: 1-4 chosen with their buttons, their LEDs moving */
    bar(430, 740, TOPBAR, "LOW FREQUENCY OSCILLATORS");
    for (int k = 0; k < 4; k++) {
        float y = 100.0f + 52.0f * (float)k;
        btn(470, y, [this, k] { ovLfo = k; touch("LFO " + String(k + 1), [this, k] { return layerText(lfoP(k, LF_SHAPE), proc.value(layer(), lfoP(k, LF_SHAPE))); }); },
            [this, k] { return ovLfo == k; }, {});
        print(Print::LEGEND, {436.0f, y - 7.0f, 12.0f, 14.0f}, String(k + 1), 12.0f);
    }
    {
        std::vector<juce::Point<float>> at;
        for (int k = 0; k < 4; k++)
            at.push_back({504.0f, 100.0f + 52.0f * (float)k});
        auto *l = add<Leds>(at, [this](int k) {
            float v = proc.lfoNow[layer()][k].load();
            return proc.value(layer(), lfoP(k, LF_AMT)) > 0 ? juce::jmax(0.0f, v) : 0.0f;
        });
        l->setBounds(492, 84, 24, 190);
    }
    auto lfo = [this](int which) { return std::function<int()>([this, which] { return lfoP(ovLfo, which); }); };
    lknob(542, 110, 42, lfo(LF_FREQ), "Frequency");
    lknob(598, 110, 42, lfo(LF_AMT), "Amount");
    lknob(654, 110, 42, lfo(LF_SHAPE), "Shape");
    lknob(710, 110, 42, lfo(LF_DEST), "Destination");
    lknob(542, 196, 42, lfo(LF_PHASE), "Phase");
    lknob(598, 196, 42, lfo(LF_SLEW), "Slew");
    ltoggle(654, 196, lfo(LF_SYNC), "Sync");
    ltoggle(710, 196, lfo(LF_RESET), "Key Sync");

    /* the display, the program, the layers, the way back */
    {
        auto *d = add<OverDisplay>(*this);
        d->setBounds(OV_GLASS.toNearestInt());
    }
    btn(796, 254, [this] { stepProgram(-1); }, [] { return false; }, "Program -");
    btn(852, 254, [this] { stepProgram(1); }, [] { return false; }, "Program +");
    btn(930, 254, [this] { proc.editLayer = proc.editLayer.load() ? 0 : 1; }, [this] { return proc.editLayer.load() == 1; }, "Edit Layer B");
    auto *sp = btn(986, 254, [this] { proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_SPLIT ? LM_SINGLE : LM_SPLIT); },
                   [this] { return proc.progValue(G_LAYER_MODE) == LM_SPLIT; }, "Split A|B");
    sp->param = [this] { return proc.pp(G_LAYER_MODE); };
    auto *st = btn(1042, 254, [this] { proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_STACK ? LM_SINGLE : LM_STACK); },
                   [this] { return proc.progValue(G_LAYER_MODE) == LM_STACK; }, "Stack A+B");
    st->param = [this] { return proc.pp(G_LAYER_MODE); };
    gtoggle(796, 306, "voices", "12 Voices");
    gtoggle(852, 306, "quality", "High Quality");
    btn(930, 306, [this] { writeDialog(); }, [] { return false; }, "Write");
    btn(986, 306, [this] { proc.setCompare(!proc.compare); }, [this] { return proc.compare; }, "Compare");
    btn(1042, 306, [this] { setView(0); }, [] { return false; }, "Desktop View", false, true);

    /* MODULATION: sixteen slots, one shown (its LED lit; the others glow when they do something) */
    bar(1118, 1338, TOPBAR, "MODULATION");
    {
        std::vector<juce::Point<float>> at;
        for (int i = 0; i < 16; i++)
            at.push_back({1144.0f + 24.0f * (float)(i % 8), i < 8 ? 82.0f : 102.0f});
        auto *l = add<Leds>(at, [this](int i) {
            if (i == modSlot)
                return 1.0f;
            bool used = proc.value(layer(), modP(i, M_SRC)) != 0 && proc.value(layer(), modP(i, M_DST)) != 0 && proc.value(layer(), modP(i, M_AMT)) != 0;
            return used ? 0.3f : 0.0f;
        });
        l->setBounds(1132, 72, 192, 42);
        print(Print::LEGEND, {1120.0f, 75.0f, 14.0f, 14.0f}, "1", 10.0f);
        print(Print::LEGEND, {1120.0f, 95.0f, 14.0f, 14.0f}, "9", 10.0f);
    }
    {
        auto *k = add<Knob>([this](int d) {
            modSlot = juce::jlimit(0, 15, modSlot + d);
            touch("Mod Slot", [this] {
                int s = modSlot;
                return "Slot " + String(s + 1) + ": " + layerText(modP(s, M_SRC), proc.value(layer(), modP(s, M_SRC))) + " > "
                       + layerText(modP(s, M_DST), proc.value(layer(), modP(s, M_DST)));
            });
        }, [] { return (juce::RangedAudioParameter *)nullptr; }, seed++ * 7 + 3);
        k->setBounds(Rectangle<float>(42.0f, 42.0f).withCentre({1158.0f, 150.0f}).toNearestInt());
        legend(1158, 178, "Slot");
    }
    auto mod = [this](int which) { return std::function<int()>([this, which] { return modP(modSlot, which); }); };
    lknob(1228, 150, 42, mod(M_SRC), "Source");
    lknob(1298, 150, 42, mod(M_DST), "Destination");
    lknob(1228, 244, 50, mod(M_AMT), "Amount");

    /* AUXILIARY ENVELOPES: 3 and 4 */
    bar(1352, 1638, TOPBAR, "AUXILIARY ENVELOPES");
    for (int e = 0; e < 2; e++)
        btn(1388, 98.0f + 52.0f * (float)e, [this, e] { ovEnv = e; touch("Envelope " + String(e + 3), [this, e] { return layerText(envP(e, E_DEST), proc.value(layer(), envP(e, E_DEST))); }); },
            [this, e] { return ovEnv == e; }, "Envelope " + String(e + 3));
    auto env = [this](int which) { return std::function<int()>([this, which] { return envP(ovEnv, which); }); };
    ltoggle(1388, 250, env(E_REP), "Repeat");
    lknob(1462, 100, 40, env(E_DEST), "Destination");
    lknob(1530, 100, 40, env(E_AMT), "Amount");
    lknob(1598, 100, 40, env(E_VEL), "Velocity");
    {
        const int st[5] = {E_DEL, E_ATT, E_DEC, E_SUS, E_REL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(1452.0f + 42.0f * (float)i, 148.0f, 154.0f, env(st[i]), nm[i]);
    }

    /* ===== the lower row ===== */
    /* OSCILLATORS: all four, a row each */
    bar(62, 572, LOWBAR, "OSCILLATORS");
    {
        const float X[10] = {112, 160, 208, 256, 304, 352, 400, 448, 500, 546};
        const char *H[10] = {"Shape", "Pitch", "Fine", "Shape Mod", "Level", "FM", "AM", "Glide", "Sync", "Key"};
        const int PRM[8] = {O_SHAPE, O_PITCH, O_FINE, O_SHMOD, O_LEVEL, O_FM, O_AM, O_GLIDE};
        for (int c = 0; c < 10; c++)
            header(X[c], 364.0f, H[c]);
        for (int o = 0; o < 4; o++) {
            float y = 404.0f + 58.0f * (float)o;
            print(Print::LEGEND, {66.0f, y - 8.0f, 16.0f, 16.0f}, String(o + 1), 13.0f);
            for (int c = 0; c < 8; c++)
                lknob(X[c], y, 36, pk(oscP(o, PRM[c])), {});
            ltoggle(X[8], y, pk(oscP(o, O_SYNC)), {}, true);
            ltoggle(X[9], y, pk(oscP(o, O_KEY)), {}, true);
        }
        print(Print::BAR, {66.0f, 616.0f, 500.0f, 1.0f}, {}, 0.0f);   /* (a hairline under the rows) */
        lknob(112, 652, 36, pk(L_SUB), "Sub Octave");
        lknob(170, 652, 36, pk(L_SLOP), "Slop");
        lknob(228, 652, 36, pk(L_FM_MODE), "FM Mode");
        lknob(286, 652, 36, pk(L_GLIDE_MODE), "Glide Mode");
        lknob(344, 652, 36, pk(L_KEY_ASSIGN), "Key Assign");
        lknob(402, 652, 36, pk(L_UNI_MODE), "Unison Mode");
    }

    /* CHARACTER */
    bar(584, 694, LOWBAR, "CHARACTER");
    lknob(614, 404, 40, pk(L_GIRTH), "Girth");
    lknob(664, 404, 40, pk(L_AIR), "Air");
    lknob(614, 484, 40, pk(L_HACK), "Hack");
    lknob(664, 484, 40, pk(L_DECIMATE), "Decimation");
    lknob(639, 564, 40, pk(L_DRIVE), "Drive");

    /* LOW-PASS FILTER */
    bar(706, 986, LOWBAR, "LOW-PASS FILTER");
    lknob(744, 402, 54, pk(L_CUTOFF), "Frequency");
    lknob(812, 402, 44, pk(L_RESO), "Resonance");
    lknob(872, 402, 40, pk(L_KEYAMT), "Key Amount");
    ltoggle(944, 402, pk(L_POLE4), "4 Pole");
    lknob(744, 478, 42, pk(L_FENV_AMT), "Env Amount");
    lknob(812, 478, 42, pk(L_FVEL), "Velocity");
    ltoggle(944, 478, pk(L_FREP), "Repeat");
    {
        const int st[5] = {L_FDEL, L_FATT, L_FDEC, L_FSUS, L_FREL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(750.0f + 48.0f * (float)i, 520.0f, 186.0f, pk(st[i]), nm[i]);
    }

    /* HIGH-PASS FILTER */
    bar(998, 1078, LOWBAR, "HIGH-PASS");
    lknob(1038, 404, 44, pk(L_HPF_CUT), "Frequency");
    lknob(1038, 488, 44, pk(L_HPF_RES), "Resonance");
    lknob(1038, 572, 40, pk(L_HPF_KEY), "Key Amount");

    /* VOLTAGE CONTROLLED AMPLIFIER */
    bar(1090, 1330, LOWBAR, "AMPLIFIER");
    lknob(1122, 402, 40, pk(L_AENV_AMT), "Env Amount");
    lknob(1180, 402, 40, pk(L_AVEL), "Velocity");
    lknob(1238, 402, 40, pk(L_PAN_SPREAD), "Pan Spread");
    lknob(1296, 402, 40, pk(L_PGM_VOL), "Volume");
    ltoggle(1122, 478, pk(L_AREP), "Repeat");
    {
        const int st[5] = {L_ADEL, L_AATT, L_ADEC, L_ASUS, L_AREL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(1126.0f + 46.0f * (float)i, 520.0f, 186.0f, pk(st[i]), nm[i]);
    }

    /* FEEDBACK */
    bar(1342, 1422, LOWBAR, "FEEDBACK");
    lknob(1382, 404, 44, pk(L_FB_AMT), "Amount");
    lknob(1382, 488, 44, pk(L_FB_TUNE), "Tuning");

    /* DELAY: all four, a row each */
    bar(1434, 1638, LOWBAR, "DELAY");
    {
        const float X[4] = {1482, 1530, 1578, 1618};
        const char *H[4] = {"Time", "Amount", "Feedback", "Sync"};
        for (int c = 0; c < 4; c++)
            header(X[c], 364.0f, H[c]);
        for (int d = 0; d < 4; d++) {
            float y = 404.0f + 58.0f * (float)d;
            print(Print::LEGEND, {1440.0f, y - 8.0f, 16.0f, 16.0f}, String(d + 1), 13.0f);
            lknob(X[0], y, 36, pk(dlyP(d, D_TIME)), {});
            lknob(X[1], y, 36, pk(dlyP(d, D_AMT)), {});
            lknob(X[2], y, 36, pk(dlyP(d, D_FB)), {});
            ltoggle(X[3], y, pk(dlyP(d, D_SYNC)), {}, true);
        }
    }
}

/* ------------------------------------------------------------------ FADERS & KNOBS: the picture --- */
void Panel::paintOverview(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float px = 1.0f / jmax(0.25f, sc);
    auto all = Rectangle<float>(0.0f, 0.0f, (float)W, (float)H);
    g.fillAll(Colour(0xff111111));
    auto metal = all.withTrimmedLeft(46.0f).withTrimmedRight(46.0f);
    drawPanelFace(g, metal, sc);
    drawLampReflection(g, metal, px);
    /* the wear: the knobs played most (the cutoff, the volume, the amount of the mod slot, the faders' attack) */
    std::vector<Point<float>> played{{744, 402}, {98, 110}, {1228, 244}, {542, 110}, {812, 402}, {1382, 404}, {304, 110}};
    std::vector<Rectangle<float>> keep{OV_BEZEL, {770, 46, 320, 48}};
    drawWear(g, metal, px, played, keep);
    drawWood(g, {0.0f, 0.0f, 46.0f, (float)H}, 11, true);
    drawWood(g, {(float)W - 46.0f, 0.0f, 46.0f, (float)H}, 23, false);
    drawPanelEdge(g, metal);

    /* the name, small, over the display: PROBLEM and the red-lit 12 */
    {
        auto lf = font(Face::logo, 21.0f).withExtraKerningFactor(0.16f);
        g.setFont(lf);
        const float wName = textWidth(lf, "PROBLEM"), x0 = OV_BEZEL.getCentreX() - (wName + 12.0f + 50.0f) * 0.5f;
        const float x12 = x0 + wName + 12.0f;
        auto pr = Rectangle<float>(x0, 56.0f, wName + 10.0f, 26.0f);
        g.setColour(Colours::black.withAlpha(0.35f));
        g.drawText("PROBLEM", pr.translated(-1.0f, 2.0f), Justification::centredLeft, false);
        g.setColour(Colour(0xfff2f1ed));
        g.drawText("PROBLEM", pr, Justification::centredLeft, false);
        GlyphArrangement ga;
        ga.addLineOfText(font(Face::logo, 52.0f).withExtraKerningFactor(-0.02f), "12", 0.0f, 0.0f);
        Path tp;
        ga.createPath(tp);
        auto tb = tp.getBounds();
        tp.applyTransform(AffineTransform::translation(x12 - tb.getX(), 50.0f - tb.getY()).followedBy(AffineTransform::scale(1.0f, 0.78f, x12, 50.0f)));
        auto tr = tp.getBounds();
        for (int i = 6; i >= 1; i--) {
            g.setColour(Colour(0xffff2418).withAlpha(0.05f));
            g.strokePath(tp, PathStrokeType((float)i * 2.2f));
        }
        g.setGradientFill(ColourGradient(Colour(0xffff8a64), tr.getX(), tr.getY(), Colour(0xffcc1208), tr.getRight(), tr.getBottom(), false));
        g.fillPath(tp);
        g.setColour(Colour(0xfffbe4da).withAlpha(0.85f));
        g.strokePath(tp, PathStrokeType(1.1f));
    }
    drawDisplayBezel(g, OV_BEZEL, OV_GLASS);

    for (auto &p : ovPrint) {
        switch (p.kind) {
        case Print::LEGEND:
            drawLegend(g, p.text, p.r, p.size, Justification::centred);
            break;
        case Print::HEADER:
            drawLegend(g, p.text, p.r, p.size, Justification::centred, col::legend.withAlpha(0.8f));
            break;
        case Print::SCALE:
        case Print::SCALE_BI:
            drawKnobScale(g, p.r, p.kind == Print::SCALE_BI);
            break;
        case Print::BAR:
            if (p.r.getHeight() < 2.0f) {                 /* (a printed hairline) */
                g.setColour(col::legend.withAlpha(0.22f));
                g.fillRect(p.r);
                break;
            }
            /* a section's name: printed in red across its top, as on the keyboard's panel, worn a little */
            g.setColour(col::redPrint.withAlpha(0.93f));
            g.fillRect(p.r);
            g.setColour(Colours::black.withAlpha(0.12f));
            g.fillRect(p.r.withTrimmedTop(p.r.getHeight() - 2.0f));
            g.setColour(Colour(0xff26272a));
            g.setFont(font(Face::title, p.size).withExtraKerningFactor(0.08f));
            g.drawText(p.text, p.r, Justification::centred, false);
            break;
        case Print::SLOT: {
            /* a fader's slot: cut through the panel, dark, its far edge catching the lamp; the scale at its left */
            auto s = p.r;
            g.setColour(Colours::black.withAlpha(0.5f));
            g.fillRoundedRectangle(s.expanded(1.5f), 2.5f);
            g.setColour(Colour(0xff050506));
            g.fillRoundedRectangle(s, 2.0f);
            g.setColour(Colours::white.withAlpha(0.10f));
            g.fillRect(s.getRight() - 0.8f, s.getY() + 2.0f, 0.8f, s.getHeight() - 4.0f);
            for (int i = 0; i <= 10; i++) {
                float y = s.getY() + s.getHeight() * (float)i / 10.0f;
                bool big = i % 5 == 0;
                g.setColour(col::legend.withAlpha(big ? 0.75f : 0.45f));
                g.fillRect(s.getX() - (big ? 12.0f : 9.0f), y - 0.5f, big ? 7.0f : 4.0f, 1.0f);
            }
            break;
        }
        }
    }
    drawTag(g, {1452.0f, 664.0f, 170.0f, 52.0f});
}
