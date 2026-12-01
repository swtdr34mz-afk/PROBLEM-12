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
    static constexpr float CAP_W = 26.0f, CAP_H = 17.0f, CAP_Z = 8.0f, MARGIN = 6.0f;

    juce::Rectangle<float> capAt(float pos) const
    {
        auto r = getLocalBounds().toFloat();
        float travel = r.getHeight() - CAP_H - 2.0f * MARGIN;
        float cy = r.getY() + MARGIN + CAP_H * 0.5f + (1.0f - pos) * travel;
        return juce::Rectangle<float>(CAP_W, CAP_H).withCentre({r.getCentreX(), cy});
    }
    void paint(juce::Graphics &g) override
    {
        /* the cap, rendered once (at this scale) and moved */
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        const float padX = 10.0f, padTop = 8.0f, padBottom = 10.0f;
        if (capImage.isNull() || sc != capScale) {
            capScale = sc;
            capImage = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((CAP_W + 2 * padX) * sc)), juce::jmax(1, (int)std::ceil((CAP_H + padTop + padBottom) * sc)), true);
            juce::Graphics cg(capImage);
            cg.addTransform(juce::AffineTransform::scale(sc));
            drawFaderCapRendered(cg, {padX, padTop, CAP_W, CAP_H}, seed, CAP_Z);
        }
        auto cap = capAt(juce::jmax(0.0f, shownPos)).translated(0.0f, dragging ? 0.4f : 0.0f);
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
        float travel = (float)getHeight() - CAP_H - 2.0f * MARGIN;
        return juce::jlimit(0.0f, 1.0f, 1.0f - (y - MARGIN - CAP_H * 0.5f) / juce::jmax(10.0f, travel));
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
    juce::Image capImage;
};

const juce::Rectangle<float> OV_BEZEL{890.0f, 96.0f, 326.0f, 130.0f};
const juce::Rectangle<float> OV_GLASS{904.0f, 107.0f, 298.0f, 108.0f};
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
        const bool radio = theme == RADIO;
        /* RADIO: a car radio's dot-matrix LCD (its unlit dots faintly showing), its letters blocky, all in capitals */
        auto lcd = [radio](Face f, float size) { return radio ? font(Face::mono, size * 1.08f) : font(f, size); };
        auto up = [radio](const String &t) { return radio ? t.toUpperCase() : t; };
        if (radio) {
            g.setColour(col::oled.withAlpha(0.07f));
            for (float y = r.getY() + 1.0f; y < r.getBottom(); y += 2.5f)
                for (float x = r.getX() + 1.0f; x < r.getRight(); x += 2.5f)
                    g.fillRect(x, y, 1.5f, 1.5f);
        }
        /* the header: the layer, the program, the layer mode */
        auto badge = Rectangle<float>(8.0f, 7.0f, 18.0f, 16.0f);
        g.setColour(col::oled);
        g.fillRoundedRectangle(badge, 2.0f);
        g.setColour(col::oledBg);
        g.setFont(lcd(Face::title, 13.5f));
        g.drawText(panel.layer() ? "B" : "A", badge, Justification::centred, false);
        int pg = panel.proc.getCurrentProgram();
        String num = pg < NFACTORY ? "F" + String(pg + 1).paddedLeft('0', 2) : "U" + String(pg - NFACTORY + 1).paddedLeft('0', 2);
        g.setColour(col::oled);
        g.setFont(lcd(Face::label, 13.5f));
        g.drawText(num + "  " + up(panel.proc.programName()) + (panel.proc.compare ? "  (compare)" : ""), Rectangle<float>(32.0f, 5.0f, r.getWidth() - 110.0f, 20.0f),
                   Justification::centredLeft, true);
        static const char *const LM[3] = {"SINGLE", "STACK A+B", "SPLIT A|B"};
        g.setColour(col::oledDim.brighter(0.3f));
        g.setFont(lcd(Face::title, 11.5f));
        g.drawText(LM[jlimit(0, 2, panel.proc.progValue(G_LAYER_MODE))], Rectangle<float>(r.getWidth() - 86.0f, 5.0f, 78.0f, 20.0f),
                   Justification::centredRight, false);
        g.setColour(col::oledDim.withAlpha(0.6f));
        g.fillRect(8.0f, 27.0f, r.getWidth() - 16.0f, 1.0f);

        auto body = Rectangle<float>(8.0f, 31.0f, r.getWidth() - 16.0f, r.getHeight() - 52.0f);
        if (recent()) {
            g.setColour(col::oledDim.brighter(0.5f));
            g.setFont(lcd(Face::label, 13.0f));
            g.drawText(panel.touchName, body.withHeight(18.0f), Justification::centred, true);
            g.setColour(col::oled);
            String v = panel.touchValue ? panel.touchValue() : String();
            float size = v.length() > 16 ? 19.0f : 27.0f;
            g.setFont(lcd(Face::logo, size));
            g.drawFittedText(v, body.withTrimmedTop(18.0f).toNearestInt(), Justification::centred, 1, 0.7f);
        } else {
            g.setColour(col::oled);
            g.setFont(lcd(Face::logo, 25.0f));
            g.drawFittedText(up(panel.proc.programName()), body.toNearestInt(), Justification::centred, 1, 0.7f);
        }
        /* the foot: the voices, the quality */
        bool twelve = panel.proc.apvts.getRawParameterValue("voices")->load() > 0.5f;
        bool high = panel.proc.apvts.getRawParameterValue("quality")->load() > 0.5f;
        g.setColour(col::oledDim.withAlpha(0.6f));
        g.fillRect(8.0f, r.getHeight() - 21.0f, r.getWidth() - 16.0f, 1.0f);
        g.setColour(col::oledDim.brighter(0.3f));
        g.setFont(lcd(Face::title, 11.0f));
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

/* -------------------------------------------------------------------------------- the controls --- */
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
        f->setBounds(Rectangle<float>(Fader::CAP_W + 22.0f, len).withCentre({cx, top + len * 0.5f}).toNearestInt());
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

    /* ===== the upper row ===== */
    /* MASTER */
    bar(56, 306, TOPBAR, "MASTER");
    gknob(90, 110, 42, "volume", "Volume", false);
    lknob(148, 110, 42, pk(L_DIST), "Distortion");
    lknob(206, 110, 42, pk(L_LAYER_VOL), "Layer Vol");
    splitKnob(264, 110, 42);
    gknob(90, 196, 42, "transpose", "Transpose", true);
    lknob(148, 196, 42, pk(L_UNI_DETUNE), "Uni Detune");
    lknob(206, 196, 42, pk(L_PB_UP), "Bend Up");
    lknob(264, 196, 42, pk(L_PB_DOWN), "Bend Down");
    ltoggle(90, 284, pk(L_UNISON), "Unison");
    ltoggle(148, 284, pk(L_GLIDE), "Glide");
    btn(206, 284, [this] { proc.command(Problem12Processor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); }, "Hold");
    btn(264, 284, [this] { proc.command(Problem12Processor::C_PANIC, 0); }, [] { return false; }, "Panic", false, true);

    /* ARPEGGIATOR */
    bar(320, 540, TOPBAR, "ARPEGGIATOR");
    lknob(356, 110, 42, pk(L_ARP_MODE), "Mode");
    lknob(430, 110, 42, pk(L_ARP_RANGE), "Range");
    lknob(504, 110, 42, pk(L_ARP_REPEAT), "Repeats");
    lknob(356, 196, 42, pk(L_DIVIDE), "Divide");
    lknob(430, 196, 42, pk(L_BPM), "BPM");
    btn(504, 196, [this] { tapTempo(); touch("BPM", [this] { return layerText(L_BPM, proc.value(layer(), L_BPM)); }); }, [this] {
        return proc.beatLed[layer()].load() && proc.value(layer(), L_ARP_ON) != 0;
    }, "Tap Tempo");
    ltoggle(356, 284, pk(L_ARP_ON), "Arpeggiator");
    ltoggle(430, 284, pk(L_ARP_LATCH), "Latch");

    /* LOW FREQUENCY OSCILLATORS: 1-4 chosen with their buttons, their LEDs moving */
    bar(554, 864, TOPBAR, "LFO");
    for (int k = 0; k < 4; k++) {
        float y = 100.0f + 52.0f * (float)k;
        btn(594, y, [this, k] { ovLfo = k; touch("LFO " + String(k + 1), [this, k] { return layerText(lfoP(k, LF_SHAPE), proc.value(layer(), lfoP(k, LF_SHAPE))); }); },
            [this, k] { return ovLfo == k; }, {});
        print(Print::LEGEND, {560.0f, y - 7.0f, 12.0f, 14.0f}, String(k + 1), 12.0f);
    }
    {
        std::vector<juce::Point<float>> at;
        for (int k = 0; k < 4; k++)
            at.push_back({628.0f, 100.0f + 52.0f * (float)k});
        auto *l = add<Leds>(at, [this](int k) {
            float v = proc.lfoNow[layer()][k].load();
            return proc.value(layer(), lfoP(k, LF_AMT)) > 0 ? juce::jmax(0.0f, v) : 0.0f;
        });
        l->setBounds(616, 84, 24, 190);
    }
    auto lfo = [this](int which) { return std::function<int()>([this, which] { return lfoP(ovLfo, which); }); };
    lknob(666, 110, 42, lfo(LF_FREQ), "Frequency");
    lknob(722, 110, 42, lfo(LF_AMT), "Amount");
    lknob(778, 110, 42, lfo(LF_SHAPE), "Shape");
    lknob(834, 110, 42, lfo(LF_DEST), "Destination");
    lknob(666, 196, 42, lfo(LF_PHASE), "Phase");
    lknob(722, 196, 42, lfo(LF_SLEW), "Slew");
    ltoggle(778, 196, lfo(LF_SYNC), "Sync");
    ltoggle(834, 196, lfo(LF_RESET), "Key Sync");

    /* the display, the program, the layers */
    {
        auto *d = add<OverDisplay>(*this);
        d->setBounds(OV_GLASS.toNearestInt());
    }
    btn(920, 254, [this] { stepProgram(-1); }, [] { return false; }, "Program -");
    btn(976, 254, [this] { stepProgram(1); }, [] { return false; }, "Program +");
    btn(1054, 254, [this] { proc.editLayer = proc.editLayer.load() ? 0 : 1; }, [this] { return proc.editLayer.load() == 1; }, "Edit Layer B");
    auto *sp = btn(1110, 254, [this] { proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_SPLIT ? LM_SINGLE : LM_SPLIT); },
                   [this] { return proc.progValue(G_LAYER_MODE) == LM_SPLIT; }, "Split A|B");
    sp->param = [this] { return proc.pp(G_LAYER_MODE); };
    auto *st = btn(1166, 254, [this] { proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_STACK ? LM_SINGLE : LM_STACK); },
                   [this] { return proc.progValue(G_LAYER_MODE) == LM_STACK; }, "Stack A+B");
    st->param = [this] { return proc.pp(G_LAYER_MODE); };
    gtoggle(920, 306, "voices", "12 Voices");
    gtoggle(976, 306, "quality", "High Quality");
    btn(1054, 306, [this] { writeDialog(); }, [] { return false; }, "Write");
    btn(1110, 306, [this] { proc.setCompare(!proc.compare); }, [this] { return proc.compare; }, "Compare");
    btn(1166, 306, [this] { proc.command(Problem12Processor::C_COPY_AB, 0); touch("Layers", [] { return juce::String("A copied to B"); }); },
        [] { return false; }, "Copy A > B");

    /* MODULATION: sixteen slots, one shown (its LED lit; the others glow when they do something) */
    bar(1242, 1462, TOPBAR, "MODULATION");
    {
        std::vector<juce::Point<float>> at;
        for (int i = 0; i < 16; i++)
            at.push_back({1268.0f + 24.0f * (float)(i % 8), i < 8 ? 82.0f : 102.0f});
        auto *l = add<Leds>(at, [this](int i) {
            if (i == modSlot)
                return 1.0f;
            bool used = proc.value(layer(), modP(i, M_SRC)) != 0 && proc.value(layer(), modP(i, M_DST)) != 0 && proc.value(layer(), modP(i, M_AMT)) != 0;
            return used ? 0.3f : 0.0f;
        });
        l->setBounds(1256, 72, 192, 42);
        print(Print::LEGEND, {1244.0f, 75.0f, 14.0f, 14.0f}, "1", 10.0f);
        print(Print::LEGEND, {1244.0f, 95.0f, 14.0f, 14.0f}, "9", 10.0f);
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
        k->setBounds(Rectangle<float>(42.0f, 42.0f).withCentre({1282.0f, 150.0f}).toNearestInt());
        legend(1282, 178, "Slot");
    }
    auto mod = [this](int which) { return std::function<int()>([this, which] { return modP(modSlot, which); }); };
    lknob(1352, 150, 42, mod(M_SRC), "Source");
    lknob(1422, 150, 42, mod(M_DST), "Destination");
    lknob(1352, 244, 50, mod(M_AMT), "Amount");

    /* AUXILIARY ENVELOPES: 3 and 4 */
    bar(1476, 1784, TOPBAR, "ENVELOPES 3 + 4");
    for (int e = 0; e < 2; e++)
        btn(1512, 98.0f + 52.0f * (float)e, [this, e] { ovEnv = e; touch("Envelope " + String(e + 3), [this, e] { return layerText(envP(e, E_DEST), proc.value(layer(), envP(e, E_DEST))); }); },
            [this, e] { return ovEnv == e; }, "Envelope " + String(e + 3));
    auto env = [this](int which) { return std::function<int()>([this, which] { return envP(ovEnv, which); }); };
    ltoggle(1512, 250, env(E_REP), "Repeat");
    lknob(1590, 100, 40, env(E_DEST), "Destination");
    lknob(1664, 100, 40, env(E_AMT), "Amount");
    lknob(1738, 100, 40, env(E_VEL), "Velocity");
    {
        const int stg[5] = {E_DEL, E_ATT, E_DEC, E_SUS, E_REL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(1580.0f + 46.0f * (float)i, 148.0f, 154.0f, env(stg[i]), nm[i]);
    }

    /* ===== the lower row ===== */
    /* OSCILLATORS: all four, a row each */
    bar(56, 646, LOWBAR, "OSCILLATORS");
    {
        const float X[12] = {102, 148, 194, 240, 286, 332, 378, 424, 470, 516, 566, 612};
        const char *H[12] = {"Shape", "Wave L", "Wave R", "Pitch", "Fine", "Shape Mod", "Level", "FM", "AM", "Glide", "Sync", "Key"};
        const int PRM[10] = {O_SHAPE, O_WAVEL, O_WAVER, O_PITCH, O_FINE, O_SHMOD, O_LEVEL, O_FM, O_AM, O_GLIDE};
        for (int c = 0; c < 12; c++)
            header(X[c], 364.0f, H[c]);
        for (int o = 0; o < 4; o++) {
            float y = 404.0f + 58.0f * (float)o;
            print(Print::LEGEND, {60.0f, y - 8.0f, 16.0f, 16.0f}, String(o + 1), 13.0f);
            for (int c = 0; c < 10; c++)
                lknob(X[c], y, 34, pk(oscP(o, PRM[c])), {});
            ltoggle(X[10], y, pk(oscP(o, O_SYNC)), {}, true);
            ltoggle(X[11], y, pk(oscP(o, O_KEY)), {}, true);
        }
        print(Print::BAR, {62.0f, 616.0f, 578.0f, 1.0f}, {}, 0.0f);   /* (a hairline under the rows) */
        lknob(102, 652, 36, pk(L_SUB), "Sub Octave");
        lknob(164, 652, 36, pk(L_SLOP), "Slop");
        lknob(226, 652, 36, pk(L_FM_MODE), "FM Mode");
        lknob(288, 652, 36, pk(L_GLIDE_MODE), "Glide Mode");
        lknob(350, 652, 36, pk(L_KEY_ASSIGN), "Key Assign");
        lknob(412, 652, 36, pk(L_UNI_MODE), "Unison Mode");
    }

    /* CHARACTER */
    bar(658, 768, LOWBAR, "CHARACTER");
    lknob(688, 404, 40, pk(L_GIRTH), "Girth");
    lknob(738, 404, 40, pk(L_AIR), "Air");
    lknob(688, 484, 40, pk(L_HACK), "Hack");
    lknob(738, 484, 40, pk(L_DECIMATE), "Decimation");
    lknob(713, 564, 40, pk(L_DRIVE), "Drive");

    /* LOW-PASS FILTER */
    bar(780, 1040, LOWBAR, "LOW-PASS FILTER");
    lknob(816, 402, 54, pk(L_CUTOFF), "Frequency");
    lknob(882, 402, 44, pk(L_RESO), "Resonance");
    lknob(942, 402, 40, pk(L_KEYAMT), "Key Amount");
    ltoggle(1006, 402, pk(L_POLE4), "4 Pole");
    lknob(816, 478, 42, pk(L_FENV_AMT), "Env Amount");
    lknob(882, 478, 42, pk(L_FVEL), "Velocity");
    ltoggle(1006, 478, pk(L_FREP), "Repeat");
    {
        const int stg[5] = {L_FDEL, L_FATT, L_FDEC, L_FSUS, L_FREL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(822.0f + 44.0f * (float)i, 520.0f, 186.0f, pk(stg[i]), nm[i]);
    }

    /* HIGH-PASS FILTER */
    bar(1052, 1132, LOWBAR, "HIGH-PASS");
    lknob(1092, 404, 44, pk(L_HPF_CUT), "Frequency");
    lknob(1092, 488, 44, pk(L_HPF_RES), "Resonance");
    lknob(1092, 572, 40, pk(L_HPF_KEY), "Key Amount");

    /* AMPLIFIER */
    bar(1144, 1374, LOWBAR, "AMPLIFIER");
    lknob(1174, 402, 40, pk(L_AENV_AMT), "Env Amount");
    lknob(1230, 402, 40, pk(L_AVEL), "Velocity");
    lknob(1286, 402, 40, pk(L_PAN_SPREAD), "Pan Spread");
    lknob(1342, 402, 40, pk(L_PGM_VOL), "Volume");
    ltoggle(1174, 478, pk(L_AREP), "Repeat");
    {
        const int stg[5] = {L_ADEL, L_AATT, L_ADEC, L_ASUS, L_AREL};
        const char *nm[5] = {"Delay", "Attack", "Decay", "Sustain", "Release"};
        for (int i = 0; i < 5; i++)
            fader(1178.0f + 44.0f * (float)i, 520.0f, 186.0f, pk(stg[i]), nm[i]);
    }

    /* FEEDBACK */
    bar(1386, 1466, LOWBAR, "FEEDBACK");
    lknob(1426, 404, 44, pk(L_FB_AMT), "Amount");
    lknob(1426, 488, 44, pk(L_FB_TUNE), "Tuning");

    /* DELAY: all four, a row each (HP: its filter a high-pass, else a low-pass) */
    bar(1478, 1784, LOWBAR, "DELAY");
    {
        const float X[7] = {1516, 1558, 1600, 1642, 1684, 1724, 1762};
        const char *H[7] = {"Time", "Amount", "Feedback", "Filter", "Pan", "Sync", "HP"};
        const int PRM[5] = {D_TIME, D_AMT, D_FB, D_FILT, D_PAN};
        for (int c = 0; c < 7; c++)
            header(X[c], 364.0f, H[c]);
        for (int d = 0; d < 4; d++) {
            float y = 404.0f + 58.0f * (float)d;
            print(Print::LEGEND, {1482.0f, y - 8.0f, 14.0f, 16.0f}, String(d + 1), 13.0f);
            for (int c = 0; c < 5; c++)
                lknob(X[c], y, 34, pk(dlyP(d, PRM[c])), {});
            ltoggle(X[5], y, pk(dlyP(d, D_SYNC)), {}, true);
            ltoggle(X[6], y, pk(dlyP(d, D_MODE)), {}, true);
        }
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
    /* the desktop look (as REEVES and TREEGONE): a deep black powder-coated sheet, the lamp's pool on it */
    const bool radio = theme == RADIO;           /* (RADIO: a 90s car radio's front, black plastic, silver, red light) */
    if (radio)
        g.setGradientFill(ColourGradient(Colour(0xff17181a), 0.0f, metal.getY(), Colour(0xff0b0b0c), 0.0f, metal.getBottom(), false));
    else
        g.setGradientFill(ColourGradient(Colour(0xff111113), 0.0f, metal.getY(), Colour(0xff0a0a0b), 0.0f, metal.getBottom(), false));
    g.fillRect(metal);
    {
        Random rnd(1212);                        /* (its fine texture) */
        for (int i = 0; i < 14000; i++) {
            float x = metal.getX() + rnd.nextFloat() * metal.getWidth(), y = metal.getY() + rnd.nextFloat() * metal.getHeight();
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.022f + 0.03f * rnd.nextFloat()));
            g.fillRect(x, y, 1.0f, 1.0f);
        }
    }
    rvart::lampFalloff(g, metal);
    /* the end cheeks: dark anodised aluminium */
    drawMetalCheek(g, {0.0f, 0.0f, CAP, (float)H}, false, 11);
    drawMetalCheek(g, {(float)W - CAP, 0.0f, CAP, (float)H}, true, 23);
    if (radio) {
        /* RADIO: the cheeks bright brushed silver, and the faceplate's chrome edge round the black plastic */
        for (auto cr : {Rectangle<float>(0.0f, 0.0f, CAP, (float)H), Rectangle<float>((float)W - CAP, 0.0f, CAP, (float)H)}) {
            ColourGradient sv(Colour(0xffd9dce0).withAlpha(0.55f), cr.getX(), 0.0f, Colour(0xff8d9197).withAlpha(0.55f), cr.getRight(), 0.0f, false);
            sv.addColour(0.5, Colour(0xffeef0f2).withAlpha(0.62f));
            g.setGradientFill(sv);
            g.fillRect(cr);
            Random rr((int)cr.getX() + 7);
            for (int i = 0; i < 260; i++) {           /* (its brushing) */
                float y = cr.getY() + rr.nextFloat() * cr.getHeight();
                g.setColour((rr.nextBool() ? Colours::white : Colours::black).withAlpha(0.05f + 0.05f * rr.nextFloat()));
                g.fillRect(cr.getX() + 2.0f, y, cr.getWidth() - 4.0f, 0.7f);
            }
        }
        auto edge = metal.reduced(3.0f);
        ColourGradient chrome(Colour(0xfff2f3f5), 0.0f, edge.getY(), Colour(0xff6c7076), 0.0f, edge.getBottom(), false);
        chrome.addColour(0.3, Colour(0xff9ea2a8));
        chrome.addColour(0.55, Colour(0xffe4e6e9));
        g.setGradientFill(chrome);
        g.drawRoundedRectangle(edge, 7.0f, 2.2f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.drawRoundedRectangle(edge.reduced(1.8f), 6.0f, 0.8f);
    }
    for (float x : {CAP, (float)W - CAP}) {
        bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.55f), x, 0.0f, Colours::transparentBlack, x + (left ? 12.0f : -12.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 12.0f, (float)H) : Rectangle<float>(x - 12.0f, 0.0f, 12.0f, (float)H));
    }

    /* the name over the display: engraved, cream and amber */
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
        g.setColour(col::amber);
        g.drawText("12", nr, Justification::centredLeft, false);
        /* a thin amber rule under the name, broken where the lamp does not reach */
        g.setColour(col::amberPrint.withAlpha(0.5f));
        g.fillRect(x0, 88.0f, wName + gap + wNum, 1.0f);
    }
    /* (the display and the program buttons: a section too, its name the logo) */
    szoom::record({OV_BEZEL.getX() - 14.0f, 44.0f, OV_BEZEL.getWidth() + 28.0f, 300.0f},
                  {OV_BEZEL.getCentreX() - 110.0f, 52.0f, 220.0f, 36.0f});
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
                g.setColour(col::legend.withAlpha(0.18f));
                g.fillRect(p.r);
                break;
            }
        {
            /* a section: its amber frame from its name's line down to the row's end */
            auto fr = Rectangle<float>(p.r.getX() - 4.0f, p.r.getCentreY(), p.r.getWidth() + 8.0f,
                                       (p.r.getY() < 100.0f ? 330.0f : 748.0f) - p.r.getCentreY());
            drawSectionFrame(g, fr, p.text);
            szoom::record(Rectangle<float>(p.r.getX() - 4.0f, p.r.getY() - 4.0f, p.r.getWidth() + 8.0f,
                                           (p.r.getY() < 100.0f ? 330.0f : 752.0f) - p.r.getY()),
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
    drawTag(g, {1612.0f, 662.0f, 168.0f, 50.0f});
    g.setColour(col::legend);                    /* LIGHT and GRAPHICS HQ (their buttons in the top strip) */
    g.setFont(font(Face::title, 10.5f));
    g.drawText("LIGHT", Rectangle<float>(1430.0f - 40.0f, 25.0f, 80.0f, 14.0f), Justification::centred, false);
    g.drawText("RADIO", Rectangle<float>(1350.0f - 40.0f, 25.0f, 80.0f, 14.0f), Justification::centred, false);
    g.drawText("GRAPHICS HQ", Rectangle<float>(1510.0f - 45.0f, 25.0f, 90.0f, 14.0f), Justification::centred, false);

    /* a few years of use (worn round the knobs played most), and the lamp's reflection here and there */
    std::vector<Point<float>> played{{816, 402}, {90, 110}, {1352, 244}, {666, 110}, {882, 402}, {1426, 404}, {356, 110}};
    std::vector<Rectangle<float>> keep{OV_BEZEL, OV_BEZEL.withY(44.0f).withHeight(50.0f)};
    for (auto *c : overPage.getChildren())
        if (c->isVisible())
            keep.push_back(c->getBounds().toFloat());
    rvart::wear(g, metal, px, played, keep);
    /* (no lamp reflection streak: on the big black sheet it read as a stain) */
    /* the knobs and the buttons, rendered with their shadows on the sheet (each a little different); their lines,
     * lights and presses drawn by themselves on top */
    for (auto *c : overPage.getChildren()) {
        if (!c->isVisible())
            continue;
        auto b = c->getBounds().toFloat();
        if (auto *kn = dynamic_cast<Knob *>(c))
            rvart::knobBody(g, Knob::capOf(b), kn->bodySeed(), rvart::BLACK);
        else if (auto *bt = dynamic_cast<Btn *>(c))
            rvart::buttonBody(g, bt->cap() + b.getPosition(), 1, false, bt->bodySeed());
    }
}

std::vector<szoom::Section> Panel::zoomSections()
{
    /* the sections: a click on a section's name zooms it (the names' places recorded as the picture prints them) */
    return szoom::collect([this](juce::Graphics &g) { paintOverview(g, 1.0f); });
}
