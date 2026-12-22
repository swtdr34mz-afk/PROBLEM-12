/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12's panel (a part of PluginEditor.cpp, included there): its knobs, faders, buttons and display, and its
 * picture. All four oscillators and all four delays at once, as rows; the three envelopes' stages on faders; the LFO,
 * ENVELOPE 3/4 and the mod slot chosen with a button (or the SLOT knob). */

namespace
{
/* ----------------------------------------------------------------------------- a fader --- */
class Fader : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Fader(Target t, int seed) : target(std::move(t)), seed(seed) {}
    std::function<void()> onTouch;
    static constexpr float CAP_W = 26.0f, CAP_H = 17.0f, CAP_Z = 8.0f, MARGIN = 6.0f, ROOM = 16.0f;   /* (ROOM: round the fader's own field, for the cap's shadow) */
    juce::Rectangle<float> field() const { return getLocalBounds().toFloat().reduced(ROOM); }
    bool hitTest(int x, int y) override { return field().contains((float)x, (float)y); }

    juce::Rectangle<float> capAt(float pos) const
    {
        auto r = field();
        float travel = r.getHeight() - CAP_H - 2.0f * MARGIN;
        float cy = r.getY() + MARGIN + CAP_H * 0.5f + (1.0f - pos) * travel;
        return juce::Rectangle<float>(CAP_W, CAP_H).withCentre({r.getCentreX(), cy});
    }
    void paint(juce::Graphics &g) override
    {
        /* the cap, rendered once (at this scale) and moved */
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        const float padX = 10.0f, padTop = 8.0f, padBottom = 10.0f;
        if (capImage.isNull() || sc != capScale || !rvart::sameLight(capLight, rvart::light())) {
            capScale = sc;
            capLight = rvart::light();
            const juce::Rectangle<float> sa(CAP_W + 2 * ROOM, CAP_H + 2 * ROOM);     /* (its shadow, as every part's) */
            shadeImage = juce::Image(juce::Image::ARGB, (int)std::ceil(sa.getWidth() * sc), (int)std::ceil(sa.getHeight() * sc), true);
            {
                juce::Graphics sg(shadeImage);
                sg.addTransform(juce::AffineTransform::scale(sc));
                rvart::castShadows(sg, sa, {{sa.getCentre(), CAP_W * 0.5f, CAP_H * 0.5f, 3.0f, CAP_Z, false}}, juce::jmax(1.0f, sc));
            }
            capImage = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((CAP_W + 2 * padX) * sc)), juce::jmax(1, (int)std::ceil((CAP_H + padTop + padBottom) * sc)), true);
            juce::Graphics cg(capImage);
            cg.addTransform(juce::AffineTransform::scale(sc));
            drawFaderCapRendered(cg, {padX, padTop, CAP_W, CAP_H}, seed, CAP_Z, false);
        }
        auto cap = capAt(juce::jmax(0.0f, shownPos)).translated(0.0f, dragging ? 0.4f : 0.0f);
        g.drawImage(shadeImage, cap.expanded(ROOM), juce::RectanglePlacement::stretchToFit);
        g.drawImage(capImage, juce::Rectangle<float>(cap.getX() - padX, cap.getY() - padTop, CAP_W + 2 * padX, CAP_H + padTop + padBottom), juce::RectanglePlacement::stretchToFit);
    }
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
            float travel = (float)getHeight() - CAP_H - 2.0f * MARGIN;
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
        float travel = field().getHeight() - CAP_H - 2.0f * MARGIN;
        return juce::jlimit(0.0f, 1.0f, 1.0f - (y - ROOM - MARGIN - CAP_H * 0.5f) / juce::jmax(10.0f, travel));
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
    float shownPos = -1.0f, startPos = 0.0f, startY = 0.0f, capScale = 0.0f;
    juce::Image capImage, shadeImage;
    rvart::Light capLight;
};

const juce::Rectangle<float> OV_BEZEL{984.0f, 96.0f, 326.0f, 130.0f};
const juce::Rectangle<float> OV_GLASS{998.0f, 107.0f, 298.0f, 108.0f};
} // namespace

/* --------------------------------------------------------------------------------- its display --- */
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
        g.drawText("PROBLEM 12", Rectangle<float>(8.0f, r.getHeight() - 19.0f, r.getWidth() - 16.0f, 16.0f), Justification::centredRight, false);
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

/* ---------------------------------------------------------------------- the four at a glance --- */
/* beside the OSCILLATORS' and the DELAY's buttons: all four on one small display, a line each (the one chosen lit),
 * its main settings and a bar for its level; a click on a line chooses it */
class Glance : public juce::Component, public Panel::Live
{
public:
    Glance(Panel &p, int &sel, bool delays) : panel(p), sel(sel), delays(delays) {}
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
        int k = juce::jlimit(0, 3, (int)(e.position.y / ((float)getHeight() / 4.0f)));
        sel = k;
        int p = delays ? dlyP(k, D_TIME) : oscP(k, O_SHAPE);
        panel.touch(juce::String(delays ? "Delay " : "Oscillator ") + juce::String(k + 1),
                    [this, p] { return panel.layerText(p, panel.proc.value(panel.layer(), p)); });
        repaint();
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(col::oledBg);
        g.fillRect(r);
        const float rowH = r.getHeight() / 4.0f;
        for (int k = 0; k < 4; k++) {
            auto row = Rectangle<float>(0.0f, rowH * (float)k, r.getWidth(), rowH).reduced(5.0f, 4.0f);
            bool on = sel == k;
            if (on) {
                g.setColour(col::oled.withAlpha(0.14f));
                g.fillRoundedRectangle(row.expanded(2.0f, 1.0f), 2.0f);
            }
            auto ink = on ? col::oled : col::oledDim.brighter(0.3f);
            auto line1 = row.withHeight(17.0f), line2 = row.withTrimmedTop(18.0f).withHeight(15.0f);
            g.setColour(ink);
            g.setFont(font(Face::label, 13.0f));
            g.drawFittedText(main(k), line1.toNearestInt(), Justification::centredLeft, 1, 0.8f);
            g.setFont(font(Face::title, 11.0f));
            g.setColour(ink.withAlpha(0.85f));
            g.drawFittedText(second(k), line2.withTrimmedRight(row.getWidth() * 0.42f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
            /* its level: a bar */
            auto barR = line2.withTrimmedLeft(row.getWidth() * 0.6f).withSizeKeepingCentre(row.getWidth() * 0.4f, 5.0f);
            g.setColour(col::oledDim.withAlpha(0.35f));
            g.fillRect(barR);
            g.setColour(ink);
            g.fillRect(barR.withWidth(barR.getWidth() * level(k)));
            if (k < 3) {
                g.setColour(col::oledDim.withAlpha(0.35f));
                g.fillRect(5.0f, rowH * (float)(k + 1), r.getWidth() - 10.0f, 1.0f);
            }
        }
        drawGlass(g, r);
    }

private:
    juce::String text(int p) const { return panel.layerText(p, panel.proc.value(panel.layer(), p)); }
    juce::String main(int k) const { return delays ? text(dlyP(k, D_TIME)) : text(oscP(k, O_SHAPE)); }
    juce::String second(int k) const { return delays ? "FB " + text(dlyP(k, D_FB)) : text(oscP(k, O_PITCH)); }
    float level(int k) const
    {
        auto *q = panel.proc.lp(panel.layer(), delays ? dlyP(k, D_AMT) : oscP(k, O_LEVEL));
        return q ? juce::jlimit(0.0f, 1.0f, q->getValue()) : 0.0f;
    }
    juce::String signature() const
    {
        juce::String s;
        s << sel << ":" << panel.layer();
        for (int k = 0; k < 4; k++)
            s << ":" << main(k) << ":" << second(k) << ":" << (int)(level(k) * 100.0f);
        return s;
    }
    Panel &panel;
    int &sel;
    bool delays;
    juce::String last;
};

/* -------------------------------------------------------------------------------- the controls --- */
void Panel::buildOverview()
{
    using juce::Rectangle;
    using juce::String;
    ovPrint.clear();
    int seed = 501;
    auto print = [this](Print::Kind k, Rectangle<float> r, const String &t = {}, float size = 11.0f) { ovPrint.push_back({k, r, t, size}); };
    auto legend = [&](float cx, float y, const String &t, float size = 11.0f) { print(Print::LEGEND, {cx - 42.0f, y, 84.0f, 14.0f}, t, size); };
    /* a section's name bar (its frame drawn from it down to bottom: the row's end by default) */
    auto bar = [&](float x0, float x1, float y, const String &t, float bottom = 0.0f) {
        print(Print::BAR, {x0, y, x1 - x0, 16.0f}, t, bottom > 0.0f ? bottom : 11.5f);
    };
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
        f->setBounds(Rectangle<float>(Fader::CAP_W + 14.0f, len).withCentre({cx, top + len * 0.5f}).expanded(Fader::ROOM).toNearestInt());
        f->onTouch = [touchLayer, pf] { touchLayer(pf()); };
        print(Print::SLOT, {cx - 2.5f, top + Fader::MARGIN + Fader::CAP_H * 0.5f, 5.0f, len - Fader::CAP_H - 2.0f * Fader::MARGIN});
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
    /* a knob on the program's own SPLIT POINT */
    auto splitKnob = [&](float cx, float cy, float d) {
        auto *k = add<Knob>([this] { return proc.pp(G_SPLIT_POINT); }, seed++ * 7 + 3);
        k->setBounds(Rectangle<float>(d, d).withCentre({cx, cy}).toNearestInt());
        k->onTouch = [this] {
            auto f = progField(G_SPLIT_POINT, "Split Point");
            touch("Split Point", [f] { return f.text(f.get()); });
        };
        print(Print::SCALE, Rectangle<float>(d + 12.0f, d + 12.0f).withCentre({cx, cy}));
        legend(cx, cy + d * 0.5f + 7.0f, "Split Point");
    };

    /* ===== the upper row (the panel 1720 x 760) ===== */
    /* MASTER */
    bar(56, 276, TOPBAR, "MASTER");
    gknob(88, 110, 42, "volume", "Volume", false);
    lknob(140, 110, 42, pk(L_DIST), "Distortion");
    lknob(192, 110, 42, pk(L_LAYER_VOL), "Layer Vol");
    splitKnob(244, 110, 42);
    gknob(88, 196, 42, "transpose", "Transpose", true);
    lknob(140, 196, 42, pk(L_UNI_DETUNE), "Uni Detune");
    lknob(192, 196, 42, pk(L_PB_UP), "Bend Up");
    lknob(244, 196, 42, pk(L_PB_DOWN), "Bend Down");
    ltoggle(88, 284, pk(L_UNISON), "Unison");
    ltoggle(140, 284, pk(L_GLIDE), "Glide");
    btn(192, 284, [this] { proc.command(Problem12Processor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); }, "Hold");
    btn(244, 284, [this] { proc.command(Problem12Processor::C_PANIC, 0); }, [] { return false; }, "Panic", false, true);

    /* ARPEGGIATOR */
    bar(286, 466, TOPBAR, "ARPEGGIATOR");
    lknob(320, 110, 42, pk(L_ARP_MODE), "Mode");
    lknob(376, 110, 42, pk(L_ARP_RANGE), "Range");
    lknob(432, 110, 42, pk(L_ARP_REPEAT), "Repeats");
    lknob(320, 196, 42, pk(L_DIVIDE), "Divide");
    lknob(376, 196, 42, pk(L_BPM), "BPM");
    btn(432, 196, [this] { tapTempo(); touch("BPM", [this] { return layerText(L_BPM, proc.value(layer(), L_BPM)); }); }, [this] {
        return proc.beatLed[layer()].load() && proc.value(layer(), L_ARP_ON) != 0;
    }, "Tap Tempo");
    ltoggle(320, 284, pk(L_ARP_ON), "Arpeggiator");
    ltoggle(376, 284, pk(L_ARP_LATCH), "Latch");

    /* LOW FREQUENCY OSCILLATORS: 1-4 chosen with their buttons, their LEDs moving */
    bar(476, 730, TOPBAR, "LFO");
    for (int k = 0; k < 4; k++) {
        float y = 100.0f + 52.0f * (float)k;
        btn(514, y, [this, k] { ovLfo = k; touch("LFO " + String(k + 1), [this, k] { return layerText(lfoP(k, LF_SHAPE), proc.value(layer(), lfoP(k, LF_SHAPE))); }); },
            [this, k] { return ovLfo == k; }, {});
        print(Print::LEGEND, {480.0f, y - 7.0f, 12.0f, 14.0f}, String(k + 1), 12.0f);
    }
    {
        std::vector<juce::Point<float>> at;
        for (int k = 0; k < 4; k++)
            at.push_back({548.0f, 100.0f + 52.0f * (float)k});
        auto *l = add<Leds>(at, [this](int k) {
            float v = proc.lfoNow[layer()][k].load();
            return proc.value(layer(), lfoP(k, LF_AMT)) > 0 ? juce::jmax(0.0f, v) : 0.0f;
        });
        l->setBounds(536, 84, 24, 190);
    }
    auto lfo = [this](int which) { return std::function<int()>([this, which] { return lfoP(ovLfo, which); }); };
    lknob(588, 110, 42, lfo(LF_FREQ), "Frequency");
    lknob(642, 110, 42, lfo(LF_AMT), "Amount");
    lknob(696, 110, 42, lfo(LF_SHAPE), "Shape");
    lknob(588, 196, 42, lfo(LF_DEST), "Destination");
    lknob(642, 196, 42, lfo(LF_PHASE), "Phase");
    lknob(696, 196, 42, lfo(LF_SLEW), "Slew");
    ltoggle(615, 284, lfo(LF_SYNC), "Sync");
    ltoggle(669, 284, lfo(LF_RESET), "Key Sync");

    /* the display, the program, the layers */
    {
        auto *d = add<OverDisplay>(*this);
        d->setBounds(OV_GLASS.toNearestInt());
    }
    const float DX = OV_BEZEL.getX();
    btn(DX + 30, 254, [this] { stepProgram(-1); }, [] { return false; }, "Program -");
    btn(DX + 86, 254, [this] { stepProgram(1); }, [] { return false; }, "Program +");
    btn(DX + 164, 254, [this] { proc.editLayer = proc.editLayer.load() ? 0 : 1; }, [this] { return proc.editLayer.load() == 1; }, "Edit Layer B");
    auto *sp = btn(DX + 220, 254, [this] { proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_SPLIT ? LM_SINGLE : LM_SPLIT); },
                   [this] { return proc.progValue(G_LAYER_MODE) == LM_SPLIT; }, "Split A|B");
    sp->param = [this] { return proc.pp(G_LAYER_MODE); };
    auto *st = btn(DX + 276, 254, [this] { proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_STACK ? LM_SINGLE : LM_STACK); },
                   [this] { return proc.progValue(G_LAYER_MODE) == LM_STACK; }, "Stack A+B");
    st->param = [this] { return proc.pp(G_LAYER_MODE); };
    gtoggle(DX + 30, 306, "voices", "12 Voices");
    gtoggle(DX + 86, 306, "quality", "High Quality");
    btn(DX + 164, 306, [this] { writeDialog(); }, [] { return false; }, "Write");
    btn(DX + 220, 306, [this] { proc.setCompare(!proc.compare); }, [this] { return proc.compare; }, "Compare");
    btn(DX + 276, 306, [this] { proc.command(Problem12Processor::C_COPY_AB, 0); touch("Layers", [] { return juce::String("A copied to B"); }); },
        [] { return false; }, "Copy A > B");

    /* MODULATION: sixteen slots, one shown (its LED lit; the others glow when they do something) */
    bar(740, 966, TOPBAR, "MODULATION");
    {
        std::vector<juce::Point<float>> at;
        for (int i = 0; i < 16; i++)
            at.push_back({770.0f + 24.0f * (float)(i % 8), i < 8 ? 82.0f : 102.0f});
        auto *l = add<Leds>(at, [this](int i) {
            if (i == modSlot)
                return 1.0f;
            bool used = proc.value(layer(), modP(i, M_SRC)) != 0 && proc.value(layer(), modP(i, M_DST)) != 0 && proc.value(layer(), modP(i, M_AMT)) != 0;
            return used ? 0.3f : 0.0f;
        });
        l->setBounds(758, 72, 196, 42);
        print(Print::LEGEND, {744.0f, 75.0f, 14.0f, 14.0f}, "1", 10.0f);
        print(Print::LEGEND, {744.0f, 95.0f, 14.0f, 14.0f}, "9", 10.0f);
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
        k->setBounds(Rectangle<float>(42.0f, 42.0f).withCentre({780.0f, 150.0f}).toNearestInt());
        legend(780, 178, "Slot");
    }
    auto mod = [this](int which) { return std::function<int()>([this, which] { return modP(modSlot, which); }); };
    lknob(852, 150, 42, mod(M_SRC), "Source");
    lknob(924, 150, 42, mod(M_DST), "Destination");
    lknob(852, 244, 50, mod(M_AMT), "Amount");

    /* AUXILIARY ENVELOPES: 3 and 4 */
    bar(1328, 1664, TOPBAR, "ENVELOPES 3 + 4");
    for (int e = 0; e < 2; e++)
        btn(1370, 98.0f + 52.0f * (float)e, [this, e] { ovEnv = e; touch("Envelope " + String(e + 3), [this, e] { return layerText(envP(e, E_DEST), proc.value(layer(), envP(e, E_DEST))); }); },
            [this, e] { return ovEnv == e; }, "Envelope " + String(e + 3));
    auto env = [this](int which) { return std::function<int()>([this, which] { return envP(ovEnv, which); }); };
    ltoggle(1370, 250, env(E_REP), "Repeat");
    lknob(1460, 100, 40, env(E_DEST), "Destination");
    lknob(1530, 100, 40, env(E_AMT), "Amount");
    lknob(1600, 100, 40, env(E_VEL), "Velocity");
    {
        const int stg[5] = {E_DEL, E_ATT, E_DEC, E_SUS, E_REL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(1440.0f + 46.0f * (float)i, 148.0f, 154.0f, env(stg[i]), nm[i]);
    }

    /* ===== the lower row =====
     * OSCILLATORS and DELAY as the LFOs: four buttons choose one, its knobs shown once; beside the buttons a small
     * display shows all four at a glance (a click on a line chooses it too). Their knob rows share their heights with
     * the sections between them; a hairline under both at 640, under it the oscillators' common knobs and the tag */
    const float R1 = 412.0f, R2 = 498.0f, R3 = 572.0f, HAIR = 640.0f;
    auto chooser = [&](float x0, int &sel, bool delays) {
        for (int k = 0; k < 4; k++) {
            float y = 410.0f + 52.0f * (float)k;
            btn(x0 + 44.0f, y, [this, &sel, k, delays] {
                sel = k;
                int p = delays ? dlyP(k, D_TIME) : oscP(k, O_SHAPE);
                touch(String(delays ? "Delay " : "Oscillator ") + String(k + 1), [this, p] { return layerText(p, proc.value(layer(), p)); });
            }, [&sel, k] { return sel == k; }, {});
            print(Print::LEGEND, {x0 + 6.0f, y - 7.0f, 12.0f, 14.0f}, String(k + 1), 12.0f);
        }
        auto *gl = add<Glance>(*this, sel, delays);
        gl->setBounds(Rectangle<float>(x0 + 90.0f, 386.0f, delays ? 84.0f : 128.0f, 204.0f).toNearestInt());
    };

    /* OSCILLATORS: one of four shown */
    bar(56, 572, LOWBAR, "OSCILLATORS");
    chooser(56, ovOsc, false);
    {
        auto osc = [this](int which) { return std::function<int()>([this, which] { return oscP(ovOsc, which); }); };
        const float X[5] = {316, 372, 428, 484, 540};
        const int P1[5] = {O_SHAPE, O_WAVEL, O_WAVER, O_PITCH, O_FINE};
        const char *N1[5] = {"Shape", "Wave L", "Wave R", "Pitch", "Fine"};
        const int P2[5] = {O_LEVEL, O_SHMOD, O_FM, O_AM, O_GLIDE};
        const char *N2[5] = {"Level", "Shape Mod", "FM", "AM", "Glide"};
        for (int c = 0; c < 5; c++) {
            lknob(X[c], R1, 40, osc(P1[c]), N1[c]);
            lknob(X[c], R2, 40, osc(P2[c]), N2[c]);
        }
        ltoggle(400, R3, osc(O_SYNC), "Sync");    /* (centred under the knobs) */
        ltoggle(456, R3, osc(O_KEY), "Key");
        print(Print::BAR, {74.0f, HAIR, 480.0f, 1.0f}, {}, 0.0f);   /* (a hairline over the common knobs) */
        const int CP[6] = {L_SUB, L_SLOP, L_FM_MODE, L_GLIDE_MODE, L_KEY_ASSIGN, L_UNI_MODE};
        const char *CN[6] = {"Sub Octave", "Slop", "FM Mode", "Glide Mode", "Key Assign", "Unison Mode"};
        for (int i = 0; i < 6; i++)
            lknob(89.0f + 90.0f * (float)i, 690.0f, 36, pk(CP[i]), CN[i]);
    }

    /* CHARACTER over FEEDBACK: one column */
    bar(582, 702, LOWBAR, "CHARACTER");
    lknob(615, 412, 40, pk(L_GIRTH), "Girth");
    lknob(669, 412, 40, pk(L_AIR), "Air");
    lknob(615, 512, 40, pk(L_HACK), "Hack");
    lknob(669, 512, 40, pk(L_DECIMATE), "Decimation");
    lknob(642, 612, 44, pk(L_DRIVE), "Drive");

    /* LOW-PASS FILTER */
    bar(712, 934, LOWBAR, "LOW-PASS FILTER");
    lknob(754, 402, 54, pk(L_CUTOFF), "Frequency");
    lknob(832, 402, 44, pk(L_RESO), "Resonance");
    lknob(898, 402, 38, pk(L_KEYAMT), "Key Amount");
    lknob(754, 478, 42, pk(L_FENV_AMT), "Env Amount");
    lknob(820, 478, 42, pk(L_FVEL), "Velocity");
    ltoggle(872, 478, pk(L_POLE4), "4 Pole", true);
    ltoggle(908, 478, pk(L_FREP), "Repeat", true);
    {
        const int stg[5] = {L_FDEL, L_FATT, L_FDEC, L_FSUS, L_FREL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(739.0f + 42.0f * (float)i, 520.0f, 186.0f, pk(stg[i]), nm[i]);
    }

    /* HIGH-PASS FILTER */
    bar(944, 1034, LOWBAR, "HIGH-PASS");
    lknob(989, 412, 44, pk(L_HPF_CUT), "Frequency");
    lknob(989, 494, 44, pk(L_HPF_RES), "Resonance");
    lknob(989, 576, 40, pk(L_HPF_KEY), "Key Amount");

    /* AMPLIFIER */
    bar(1044, 1264, LOWBAR, "AMPLIFIER");
    lknob(1076, 402, 38, pk(L_AENV_AMT), "Env Amount");
    lknob(1128, 402, 38, pk(L_AVEL), "Velocity");
    lknob(1180, 402, 38, pk(L_PAN_SPREAD), "Pan Spread");
    lknob(1232, 402, 38, pk(L_PGM_VOL), "Volume");
    ltoggle(1154, 474, pk(L_AREP), "Repeat", true);   /* (centred over the faders) */
    {
        const int stg[5] = {L_ADEL, L_AATT, L_ADEC, L_ASUS, L_AREL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(1070.0f + 42.0f * (float)i, 520.0f, 186.0f, pk(stg[i]), nm[i]);
    }

    /* DELAY: one of four shown (HP: its filter a high-pass, else a low-pass) */
    /* FEEDBACK: its own narrow section, as on the classic layout */
    bar(1274, 1356, LOWBAR, "FEEDBACK");
    lknob(1315, 412, 42, pk(L_FB_AMT), "Amount");
    lknob(1315, 512, 42, pk(L_FB_TUNE), "Tuning");

    bar(1366, 1664, LOWBAR, "DELAY");
    chooser(1366, ovDly, true);
    {
        auto dly = [this](int which) { return std::function<int()>([this, which] { return dlyP(ovDly, which); }); };
        lknob(1584, R1, 40, dly(D_TIME), "Time");
        lknob(1636, R1, 40, dly(D_AMT), "Amount");
        lknob(1584, R2, 40, dly(D_FB), "Feedback");
        lknob(1636, R2, 40, dly(D_FILT), "Filter");
        lknob(1610, R3 + 8.0f, 40, dly(D_PAN), "Pan");
        ltoggle(1584, 690, dly(D_SYNC), "Sync");
        ltoggle(1636, 690, dly(D_MODE), "HP");
    }
}

/* ------------------------------------------------------------------------------ the picture --- */
void Panel::paintOverview(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float px = 1.0f / jmax(0.25f, sc);
    const float CAP = 40.0f;
    auto all = Rectangle<float>(0.0f, 0.0f, (float)W, (float)H);
    g.fillAll(Colour(0xff0c0c0d));
    auto metal = all.withTrimmedLeft(CAP).withTrimmedRight(CAP);
    if (collecting) {                             /* (the sections' names only) */
        szoom::record({OV_BEZEL.getX() - 14.0f, 44.0f, OV_BEZEL.getWidth() + 28.0f, 300.0f},
                      {OV_BEZEL.getCentreX() - 110.0f, 52.0f, 220.0f, 36.0f});
        for (auto &p : ovPrint)
            if (p.kind == Print::BAR && p.r.getHeight() >= 2.0f) {
                const float bottom = p.size > 100.0f ? p.size : p.r.getY() < 100.0f ? 330.0f : 748.0f;
                szoom::record(Rectangle<float>(p.r.getX() - 4.0f, p.r.getY() - 4.0f, p.r.getWidth() + 8.0f, bottom + 4.0f - p.r.getY()),
                              szoom::tabFor(p.text, font(Face::title, 12.5f).withExtraKerningFactor(0.14f), p.r.getX(), p.r.getY(), p.r.getHeight(),
                                            Justification::centred, p.r.getWidth()));
            }
        return;
    }
    /* the desktop look (as REEVES and TREEGONE): a black powder-coated sheet as a camera sees it: charcoal in the light, so the
     * parts' shadows can be darker than it */
    g.setGradientFill(ColourGradient(Colour(0xff232427), 0.0f, metal.getY(), Colour(0xff1d1e20), 0.0f, metal.getBottom(), false));
    g.fillRect(metal);
    {
        /* its fine texture: a powder-coated, finely grained steel (the sheet of a classic poly). A tile of tiny grains
         * made at the screen's own pixels: a height field of fine noise, each grain lit on the lamp's side and shaded on
         * the other, so the sheet reads as a matte metal at arm's length and as grain up close */
        const float phys = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int T = 256;
        Image tile(Image::ARGB, T, T, true);
        {
            std::vector<float> n((size_t)(T * T)), h((size_t)(T * T));
            Random rnd(1212);
            for (auto &v : n) v = rnd.nextFloat();
            auto at = [T](const std::vector<float> &a, int x, int y) { return a[(size_t)(((y + T) % T) * T + ((x + T) % T))]; };
            for (int y = 0; y < T; y++)              /* (the grains: the noise softened over a pixel or two) */
                for (int x = 0; x < T; x++) {
                    float sum = 0.0f;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++)
                            sum += at(n, x + dx, y + dy) * ((dx == 0 && dy == 0) ? 4.0f : (dx == 0 || dy == 0) ? 2.0f : 1.0f);
                    h[(size_t)(y * T + x)] = sum / 16.0f;
                }
            const auto &L = rvart::light();
            const float lx = -0.6f - 0.4f * L.u, ly = -0.8f - 0.2f * L.v;   /* (towards the lamp: above) */
            Image::BitmapData bd(tile, Image::BitmapData::writeOnly);
            for (int y = 0; y < T; y++)
                for (int x = 0; x < T; x++) {
                    float gx = at(h, x + 1, y) - at(h, x - 1, y), gy = at(h, x, y + 1) - at(h, x, y - 1);
                    float sh = -(gx * lx + gy * ly) * 2.2f + (at(h, x, y) - 0.5f) * 0.35f;   /* (lit side up, a little tone) */
                    sh = jlimit(-1.0f, 1.0f, sh);
                    float a = std::abs(sh) * (sh > 0.0f ? 0.06f : 0.08f);
                    auto c = sh > 0.0f ? Colour(0xffe6e2da) : Colours::black;
                    bd.setPixelColour(x, y, c.withAlpha(a));
                }
        }
        g.setFillType(FillType(tile, AffineTransform::scale(1.0f / phys)));
        g.fillRect(metal);
        g.setOpacity(1.0f);
    }
    /* the end cheeks: oiled wood */
    drawWood(g, {0.0f, 0.0f, CAP, (float)H}, 11, true);          /* (wooden end cheeks, as a classic poly's) */
    drawWood(g, {(float)W - CAP, 0.0f, CAP, (float)H}, 23, false);
    /* the name over the display: engraved, cream and cyan */
    {
        auto lf = font(Face::logo, 26.0f).withExtraKerningFactor(0.22f);
        auto nf = font(Face::logo, 26.0f).withExtraKerningFactor(0.06f);
        const float wName = textWidth(lf, "PROBLEM"), wNum = textWidth(nf, "12"), gap = 14.0f;
        const float x0 = OV_BEZEL.getCentreX() - (wName + gap + wNum) * 0.5f;
        auto pr = Rectangle<float>(x0, 54.0f, wName + 8.0f, 32.0f);
        auto nr = Rectangle<float>(x0 + wName + gap, 54.0f, wNum + 8.0f, 32.0f);
        g.setFont(lf);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.drawText("PROBLEM", pr.translated(0.0f, -1.0f), Justification::centredLeft, false);
        g.setColour(col::legend);
        g.drawText("PROBLEM", pr, Justification::centredLeft, false);
        g.setFont(nf);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.drawText("12", nr.translated(0.0f, -1.0f), Justification::centredLeft, false);
        g.setColour(col::glow);
        g.drawText("12", nr, Justification::centredLeft, false);
        /* a thin cyan rule under the name, broken where the lamp does not reach */
        g.setColour(col::glowPrint.withAlpha(0.5f));
        g.fillRect(x0, 88.0f, wName + gap + wNum, 1.0f);
    }
    /* (the display and the program buttons: a section too, its name the logo) */
    szoom::record({OV_BEZEL.getX() - 14.0f, 44.0f, OV_BEZEL.getWidth() + 28.0f, 300.0f},
                  {OV_BEZEL.getCentreX() - 110.0f, 52.0f, 220.0f, 36.0f});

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
                g.setColour(col::legend.withAlpha(0.18f));
                g.fillRect(p.r);
                break;
            }
        {
            /* a section: its name in a thin cyan outline */
            const float bottom = p.size > 100.0f ? p.size : p.r.getY() < 100.0f ? 330.0f : 748.0f;   /* (size: its own bottom) */
            auto fr = Rectangle<float>(p.r.getX() - 4.0f, p.r.getCentreY(), p.r.getWidth() + 8.0f, bottom - p.r.getCentreY());
            drawSectionFrame(g, fr, p.text);
            szoom::record(Rectangle<float>(p.r.getX() - 4.0f, p.r.getY() - 4.0f, p.r.getWidth() + 8.0f, bottom + 4.0f - p.r.getY()),
                          szoom::tabFor(p.text, font(Face::title, 12.5f).withExtraKerningFactor(0.14f), p.r.getX(), p.r.getY(), p.r.getHeight(),
                                        Justification::centred, p.r.getWidth()));
            break;
        }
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
    drawTag(g, Rectangle<float>(140.0f, 40.0f).withCentre({1466.0f, 698.0f}));   /* (under the delays' display) */
    g.setColour(col::legend);                    /* LIGHT and GRAPHICS HQ (their buttons in the top strip) */
    g.setFont(font(Face::title, 10.5f));
    g.drawText("LIGHT", Rectangle<float>(1362.0f - 40.0f, 25.0f, 80.0f, 14.0f), Justification::centred, false);
    g.drawText("GRAPHICS HQ", Rectangle<float>(1442.0f - 45.0f, 25.0f, 90.0f, 14.0f), Justification::centred, false);

    /* a few years of use (worn round the knobs played most), and the lamp's reflection here and there */
    std::vector<Point<float>> played{{754, 402}, {88, 110}, {1204, 244}, {588, 110}, {316, 412}, {1584, 412}, {320, 110}};
    std::vector<Rectangle<float>> keep{OV_BEZEL, OV_BEZEL.withY(44.0f).withHeight(50.0f)};
    for (auto *c : overPage.getChildren())
        if (c->isVisible())
            keep.push_back(c->getBounds().toFloat());
    rvart::wear(g, metal, px, played, keep);
    /* every part's shadow, in one pass over the sheet and its print: one lamp, up on the left. The wooden cheeks and
     * the displays' frames stand out of the panel too */
    std::vector<Rectangle<float>> glasses{OV_GLASS};       /* (the display, and the small ones beside the buttons) */
    for (auto *c : overPage.getChildren())
        if (dynamic_cast<Glance *>(c) != nullptr)
            glasses.push_back(c->getBounds().toFloat());
    auto bezelOf = [](Rectangle<float> glass) { return glass == OV_GLASS ? OV_BEZEL : glass.expanded(7.0f, 6.0f); };
    std::vector<rvart::Caster> parts{{{CAP * 0.5f - 20.0f, (float)H * 0.5f}, CAP * 0.5f + 20.0f, (float)H, 1.0f, 13.0f, false},
                                     {{(float)W - CAP * 0.5f + 20.0f, (float)H * 0.5f}, CAP * 0.5f + 20.0f, (float)H, 1.0f, 13.0f, false}};
    for (auto &gl : glasses) {
        auto bz = bezelOf(gl);
        parts.push_back({bz.getCentre(), bz.getWidth() * 0.5f, bz.getHeight() * 0.5f, 9.0f, 6.0f, false});
    }
    for (auto *c : overPage.getChildren()) {
        if (!c->isVisible())
            continue;
        auto b = c->getBounds().toFloat();
        if (auto *kn = dynamic_cast<Knob *>(c))
            parts.push_back(rvart::knobCaster(Knob::capOf(b), kn->bodySeed(), rvart::BLACK));
        else if (auto *bt = dynamic_cast<Btn *>(c)) {
            auto cap = bt->cap() + b.getPosition();
            parts.push_back({cap.getCentre(), cap.getWidth() * 0.5f, cap.getHeight() * 0.5f, 2.4f, 4.5f, false});
        }
    }
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(metal.toNearestInt());
        rvart::castShadows(g, metal, parts);
    }
    for (auto &gl : glasses) {
        drawDisplayBezel(g, bezelOf(gl), gl);
        /* the picture's own light, spilling onto its frame and a little of the sheet round it */
        auto r = bezelOf(gl).expanded(26.0f);
        Graphics::ScopedSaveState ss(g);
        g.excludeClipRegion(gl.toNearestInt());
        g.addTransform(AffineTransform::scale(1.0f, r.getHeight() / r.getWidth(), r.getCentreX(), r.getCentreY()));
        auto q = Rectangle<float>(r.getWidth(), r.getWidth()).withCentre(r.getCentre()).expanded(r.getWidth() * 0.2f);
        ColourGradient spill(col::glow.withAlpha(0.075f), q.getCentreX(), q.getCentreY(), col::glow.withAlpha(0.0f), q.getRight(), q.getCentreY(), true);
        spill.addColour(0.55, col::glow.withAlpha(0.045f));
        g.setGradientFill(spill);
        g.fillEllipse(q);
    }
    /* the knobs and the buttons themselves (each a little different); their lines, lights and presses drawn on top */
    for (auto *c : overPage.getChildren()) {
        if (!c->isVisible())
            continue;
        auto b = c->getBounds().toFloat();
        if (auto *kn = dynamic_cast<Knob *>(c))
            rvart::knobBody(g, Knob::capOf(b), kn->bodySeed(), rvart::BLACK, false);
        else if (auto *bt = dynamic_cast<Btn *>(c))
            rvart::buttonBody(g, bt->cap() + b.getPosition(), 1, false, bt->bodySeed(), false);
    }
    rvart::lampOverAll(g, all);                  /* (sheet, wood and parts in the same light) */
}

std::vector<szoom::Section> Panel::zoomSections()
{
    /* the sections: a click on a section's name zooms it (the names' places recorded as the picture prints them; only
     * the names, nothing rendered: opening the window stays quick) */
    collecting = true;
    auto v = szoom::collect([this](juce::Graphics &g) { paintOverview(g, 1.0f); });
    collecting = false;
    return v;
}
