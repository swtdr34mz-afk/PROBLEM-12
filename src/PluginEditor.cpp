/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "PluginEditor.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "Waves.h"
#include "Syx.h"
#include <complex>

using namespace p12ui;
using namespace pt;
using Panel = Problem12Panel;

namespace
{
/* ----------------------------------------------------------------------- the panel's places --- */
/* (panel units; the desktop module's layout from its photographs) */
const juce::Rectangle<float> GLASS{628.0f, 150.0f, 504.0f, 188.0f};
const juce::Rectangle<float> BEZEL{606.0f, 64.0f, 548.0f, 330.0f};
const float COLX[4] = {691.0f, 817.0f, 943.0f, 1069.0f};
const float BW = 50.0f, BH = 26.0f;

struct FrameDef {
    float x, y, w, h;
    const char *title;
    bool arrow;
};
const FrameDef FRAMES[] = {
    {200, 430, 172, 262, "OSCILLATORS", true}, {392, 430, 142, 150, "CHARACTER", true},
    {556, 430, 180, 262, "LOW-PASS FILTER", true}, {758, 430, 180, 262, "HIGH-PASS FILTER", true},
    {960, 430, 140, 150, "AMPLIFIER", true}, {1122, 430, 140, 150, "FEEDBACK", true},
    {1284, 430, 130, 262, "DELAY", true}};

/* a right-click (or ctrl-click on the Mac) on a control: the host's own menu for its parameter (MIDI learn,
 * automation and the like); the value never changes. true: the click was the menu's */
bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *host = ed->getHostContext())
                if (auto menu = host->getContextMenuForParameter(p))
                    menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
class Knob : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Knob(Target t, int seed) : target(std::move(t)), seed(seed) {}
    Knob(std::function<void(int)> turn, std::function<juce::RangedAudioParameter *()> menuParam, int seed)
        : target(std::move(menuParam)), onTurn(std::move(turn)), seed(seed), endless(true)
    {
    }

    void paint(juce::Graphics &g) override
    {
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        auto r = getLocalBounds().toFloat();
        if (body.isNull() || sc != bodyScale) {
            bodyScale = sc;
            body = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(r.getWidth() * sc)), juce::jmax(1, (int)std::ceil(r.getHeight() * sc)), true);
            juce::Graphics bg(body);
            bg.addTransform(juce::AffineTransform::scale(sc));
            drawKnobBody(bg, r, seed, endless);
        }
        g.drawImage(body, r, juce::RectanglePlacement::stretchToFit);
        float pos = endless ? turned * 0.035f : shownPos;
        drawKnobPointer(g, endless ? r.reduced(r.getWidth() * 0.0f) : r, endless ? pos - std::floor(pos) : pos, endless);
    }
    void poll() override
    {
        if (endless)
            return;
        auto *p = target();
        float pos = p ? p->getValue() : 0.0f;
        if (pos != shownPos) {
            shownPos = pos;
            repaint();
        }
    }
    std::function<void()> onTouch;               /* (FADERS & KNOBS: the display shows what was touched) */
    bool clickList = false;                      /* a click without a turn: the parameter's list */
    void mouseEnter(const juce::MouseEvent &) override
    {
        if (onTouch)
            onTouch();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        menuClick = e.mods.isPopupMenu();
        if (menuClick) {
            hostMenu(*this, e, target ? target() : nullptr);
            return;
        }
        if (onTouch)
            onTouch();
        moved = false;
        startY = e.position.y;
        acc = 0.0f;
        if (endless)
            return;
        if (auto *p = target()) {
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
                startV = ip->get();
            else
                startV = (int)std::lround(p->getValue() * 1000.0f);
            p->beginChangeGesture();
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (menuClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        bool fine = e.mods.isShiftDown();
        if (std::abs(dy) > 2.0f)
            moved = true;
        if (onTouch)
            onTouch();
        if (endless) {
            float step = fine ? 12.0f : 6.0f;
            int n = (int)((dy - acc) / step);
            if (n != 0) {
                acc += (float)n * step;
                turned += (float)n;
                onTurn(n);
                repaint();
            }
            return;
        }
        auto *p = target();
        if (!p)
            return;
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd(), range = hi - lo;
            float px = juce::jlimit(1.2f, 18.0f, 250.0f / (float)juce::jmax(1, range)) * (fine ? 4.0f : 1.0f);
            int v = juce::jlimit(lo, hi, startV + (int)std::lround(dy / px));
            p->setValueNotifyingHost(p->convertTo0to1((float)v));
        } else {
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, (float)startV / 1000.0f + dy / (fine ? 900.0f : 230.0f)));
        }
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (menuClick) {
            menuClick = false;
            return;
        }
        if (!endless)
            if (auto *p = target())
                p->endChangeGesture();
        if (clickList && !moved && !endless)
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(target ? target() : nullptr)) {
                juce::PopupMenu m;
                int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd(), now = ip->get();
                for (int v = lo; v <= hi; v++)
                    m.addItem(v - lo + 1, static_cast<juce::RangedAudioParameter *>(ip)->getText(ip->convertTo0to1((float)v), 40), true, v == now);
                juce::Component::SafePointer<Knob> self(this);
                m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMaximumNumColumns(hi - lo > 40 ? 4 : 1),
                                [self, lo](int r) {
                                    if (self == nullptr || r <= 0)
                                        return;
                                    if (auto *q = dynamic_cast<juce::AudioParameterInt *>(self->target())) {
                                        q->beginChangeGesture();
                                        q->setValueNotifyingHost(q->convertTo0to1((float)(lo + r - 1)));
                                        q->endChangeGesture();
                                    }
                                    if (self->onTouch)
                                        self->onTouch();
                                });
            }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (d == 0)
            return;
        if (onTouch)
            onTouch();
        if (endless) {
            turned += (float)d;
            onTurn(d);
            repaint();
            return;
        }
        if (auto *p = target()) {
            p->beginChangeGesture();
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
                p->setValueNotifyingHost(p->convertTo0to1((float)juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d)));
            else
                p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + 0.01f * (float)d));
            p->endChangeGesture();
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (endless || e.mods.isPopupMenu())
            return;
        if (auto *p = target()) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }

private:
    Target target;
    std::function<void(int)> onTurn;
    int seed;
    bool endless = false, menuClick = false, moved = false;
    float shownPos = -1.0f, startY = 0.0f, acc = 0.0f, turned = 0.0f, bodyScale = 0.0f;
    juce::Image body;
    int startV = 0;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = target ? target() : nullptr; return f; }
};

/* ------------------------------------------------------------------------------ a button --- */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on, int seed, bool dark = false)
        : onPress(std::move(press)), isOn(std::move(on)), seed(seed), dark(dark)
    {
        setRepaintsOnMouseActivity(true);
    }
    void paint(juce::Graphics &g) override
    {
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        int k = (lit ? 1 : 0) | (down ? 2 : 0) | (isMouseOver() ? 4 : 0);
        auto r = getLocalBounds().toFloat();
        auto face = r.reduced(r.getWidth() * 0.5f / 2.1f * 1.1f, r.getHeight() * 0.5f / 3.4f * 2.4f);
        face = juce::Rectangle<float>(faceW, faceH).withCentre(r.getCentre());
        if (sc != cacheScale) {
            for (auto &c : cache)
                c = juce::Image();
            cacheScale = sc;
        }
        if (cache[k].isNull()) {
            cache[k] = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(r.getWidth() * sc)), juce::jmax(1, (int)std::ceil(r.getHeight() * sc)), true);
            juce::Graphics cg(cache[k]);
            cg.addTransform(juce::AffineTransform::scale(sc));
            drawButton(cg, face, lit, down, isMouseOver(), seed, dark);
        }
        g.drawImage(cache[k], r, juce::RectanglePlacement::stretchToFit);
    }
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
            repaint();
        }
    }
    float faceW = BW, faceH = BH;                /* (FADERS & KNOBS: smaller caps too) */
    bool hitTest(int x, int y) override { return juce::Rectangle<float>(faceW + 6.0f, faceH + 6.0f).withCentre(getLocalBounds().toFloat().getCentre()).contains((float)x, (float)y); }
    std::function<juce::RangedAudioParameter *()> param;
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr))
            return;
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }

private:
    std::function<void()> onPress;
    std::function<bool()> isOn;
    int seed;
    bool dark, lit = false, down = false;
    juce::Image cache[8];
    float cacheScale = 0.0f;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* ----------------------------------------------------------------------------- LEDs --- */
class Leds : public juce::Component, public Panel::Live
{
public:
    Leds(std::vector<juce::Point<float>> at, std::function<float(int)> level) : at(std::move(at)), level(std::move(level))
    {
        shown.assign(this->at.size(), -1.0f);
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        for (size_t i = 0; i < at.size(); i++)
            drawLed(g, at[i] - getPosition().toFloat(), 7.0f, shown[i]);
    }
    void poll() override
    {
        bool ch = false;
        for (size_t i = 0; i < at.size(); i++) {
            float v = std::round(juce::jlimit(0.0f, 1.0f, level((int)i)) * 20.0f) / 20.0f;
            if (v != shown[i]) {
                shown[i] = v;
                ch = true;
            }
        }
        if (ch)
            repaint();
    }

private:
    std::vector<juce::Point<float>> at;
    std::function<float(int)> level;
    std::vector<float> shown;
};

/* ------------------------------------------------------------------- envelope / curve helpers --- */
float envSecUi(float v) { return v <= 0.0f ? 0.0005f : 0.0005f * std::exp2(v * (15.9f / 127.0f)); }
float delaySecUi(float v) { return v <= 0.5f ? 0.0f : 0.001f * std::exp2(v * (13.3f / 127.0f)); }
} // namespace

/* ======================================================================= the display (OLED) === */
class Display : public juce::Component, public Panel::Live, private juce::SettableTooltipClient
{
public:
    explicit Display(Panel &p) : panel(p) {}

    void poll() override
    {
        juce::String s = signature();
        bool moving = panel.sec == Panel::S_LFO || panel.sec == Panel::S_HOME;
        if (s != last || moving) {
            last = s;
            repaint();
        }
    }

    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(col::oledBg);
        g.fillRect(r);
        auto tabs = panel.tabs();
        int t = juce::jlimit(0, juce::jmax(0, (int)tabs.size() - 1), panel.tab);
        const Panel::Tab *tb = tabs.empty() ? nullptr : &tabs[(size_t)t];
        /* the header: the layer, the program, the section */
        {
            int L = panel.layer();
            auto badge = Rectangle<float>(8.0f, 7.0f, 20.0f, 18.0f);
            g.setColour(col::oled);
            g.fillRoundedRectangle(badge, 2.0f);
            g.setColour(col::oledBg);
            g.setFont(font(Face::title, 15.0f));
            g.drawText(L ? "B" : "A", badge, Justification::centred, false);
            int pg = panel.proc.getCurrentProgram();
            String num = pg < NFACTORY ? "F" + String(pg + 1).paddedLeft('0', 2) : "U" + String(pg - NFACTORY + 1).paddedLeft('0', 2);
            text(g, num + "  " + panel.proc.programName() + (panel.proc.compare ? "  (compare)" : ""), {34.0f, 6.0f, 300.0f, 20.0f}, 15.0f, Face::label,
                 Justification::centredLeft);
            text(g, sectionName(), {300.0f, 6.0f, r.getWidth() - 308.0f, 20.0f}, 15.0f, Face::title, Justification::centredRight);
            g.setColour(col::oledDim.withAlpha(0.6f));
            g.fillRect(8.0f, 29.0f, r.getWidth() - 16.0f, 1.0f);
        }
        auto gr = Rectangle<float>(10.0f, 34.0f, r.getWidth() - 20.0f, 84.0f);
        if (tb != nullptr)
            graphic(g, gr, *tb);
        /* the four fields, under the four soft knobs */
        if (tb != nullptr)
            for (int c = 0; c < 4; c++) {
                const auto &f = tb->f[c];
                auto col = colRect(c);
                if (!f.valid())
                    continue;
                bool hot = c == hotColumn;
                text(g, f.label, col.withHeight(16.0f), 12.5f, Face::label, Justification::centred, col::oledDim.brighter(0.4f));
                int v = f.get();
                String s = f.text ? f.text(v) : String(v);
                auto vr = col.withTrimmedTop(16.0f).withHeight(24.0f);
                if (hot) {
                    g.setColour(col::oled.withAlpha(0.12f));
                    g.fillRoundedRectangle(vr.reduced(4.0f, 0.0f), 3.0f);
                }
                text(g, s, vr, s.length() > 11 ? 15.0f : 19.0f, Face::title, Justification::centred);
                /* a bar under it: where the value is in its range */
                if (!f.list && f.hi > f.lo + 1) {
                    float x0 = col.getX() + 14.0f, x1 = col.getRight() - 14.0f, y = vr.getBottom() + 3.0f;
                    g.setColour(col::oledDim.withAlpha(0.45f));
                    g.fillRect(x0, y, x1 - x0, 1.0f);
                    float k = (float)(v - f.lo) / (float)(f.hi - f.lo);
                    if (f.lo < 0) {
                        float mid = (x0 + x1) * 0.5f, x = x0 + k * (x1 - x0);
                        g.setColour(col::oled);
                        g.fillRect(jmin(mid, x), y - 1.0f, std::fabs(x - mid) + 1.0f, 3.0f);
                    } else {
                        g.setColour(col::oled);
                        g.fillRect(x0, y - 1.0f, k * (x1 - x0), 3.0f);
                    }
                }
            }
        /* the soft keys' names */
        for (int k = 0; k < 4; k++) {
            String n = panel.softKeyName(k);
            if (n.isEmpty())
                continue;
            auto kr = Rectangle<float>(colRect(k).getX() + 6.0f, r.getBottom() - 22.0f, colRect(k).getWidth() - 12.0f, 17.0f);
            bool sel = k == t && panel.sec != Panel::S_LAYER && panel.sec != Panel::S_HOME;
            if (sel) {
                g.setColour(col::oled);
                g.fillRoundedRectangle(kr, 2.0f);
            } else {
                g.setColour(col::oledDim.withAlpha(0.7f));
                g.drawRoundedRectangle(kr, 2.0f, 0.8f);
            }
            g.setColour(sel ? col::oledBg : col::oled);
            g.setFont(font(Face::title, 12.0f));
            g.drawText(n, kr, Justification::centred, false);
        }
        drawGlass(g, r);
    }

    /* the mouse: values drag, step with the wheel, reset with a double click; names open their lists */
    void mouseDown(const juce::MouseEvent &e) override
    {
        dragCol = -1;
        int c = columnAt(e.position);
        if (e.position.y < 30.0f && e.position.x < 300.0f) {      /* the program's name */
            if (!e.mods.isPopupMenu())
                panel.programMenu(localAreaToGlobal(juce::Rectangle<int>(30, 4, 260, 24)));
            return;
        }
        if (e.position.y > (float)getHeight() - 24.0f) {          /* a soft key's name */
            int k = juce::jlimit(0, 3, (int)(e.position.x / ((float)getWidth() / 4.0f)));
            panel.softKey(k);
            return;
        }
        if (c < 0)
            return;
        if (hostMenu(*this, e, panel.fieldParam(c)))
            return;
        auto tabs = panel.tabs();
        int t = juce::jlimit(0, juce::jmax(0, (int)tabs.size() - 1), panel.tab);
        if (tabs.empty() || !tabs[(size_t)t].f[c].valid())
            return;
        dragCol = c;
        startY = e.position.y;
        acc = 0.0f;
        moved = false;
        hotColumn = c;
        if (auto *p = panel.fieldParam(c))
            p->beginChangeGesture();
        repaint();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragCol < 0 || e.mods.isPopupMenu())
            return;
        float step = e.mods.isShiftDown() ? 14.0f : 4.5f;
        auto tabs = panel.tabs();
        int t = juce::jlimit(0, juce::jmax(0, (int)tabs.size() - 1), panel.tab);
        const auto &f = tabs[(size_t)t].f[dragCol];
        int range = f.hi - f.lo;
        if (range > 300)
            step *= 0.5f;
        if (range <= 24)
            step *= 2.5f;
        int n = (int)((startY - e.position.y - acc) / step);
        if (n != 0) {
            acc += (float)n * step;
            moved = true;
            f.set(juce::jlimit(f.lo, f.hi, f.get() + n));
            repaint();
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (dragCol < 0)
            return;
        if (auto *p = panel.fieldParam(dragCol))
            p->endChangeGesture();
        if (!moved && !e.mods.isPopupMenu()) {
            auto tabs = panel.tabs();
            int t = juce::jlimit(0, juce::jmax(0, (int)tabs.size() - 1), panel.tab);
            if (tabs[(size_t)t].f[dragCol].list)
                panel.fieldMenu(dragCol, localAreaToGlobal(colRect(dragCol).toNearestInt()));
        }
        dragCol = -1;
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        int c = columnAt(e.position);
        if (c < 0 || e.mods.isPopupMenu())
            return;
        if (auto *p = panel.fieldParam(c)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        int c = columnAt(e.position);
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (c < 0 || d == 0)
            return;
        hotColumn = c;
        panel.turnField(c, d);
    }
    int hotColumn = -1;

private:
    Panel &panel;
    juce::String last;
    int dragCol = -1;
    float startY = 0.0f, acc = 0.0f;
    bool moved = false;

    juce::Rectangle<float> colRect(int c) const
    {
        float w = (float)getWidth() / 4.0f;
        return {w * (float)c, 120.0f, w, 46.0f};
    }
    int columnAt(juce::Point<float> p) const
    {
        if (p.y < 116.0f || p.y > (float)getHeight() - 24.0f)
            return -1;
        return juce::jlimit(0, 3, (int)(p.x / ((float)getWidth() / 4.0f)));
    }
    void text(juce::Graphics &g, const juce::String &s, juce::Rectangle<float> r, float size, Face f, juce::Justification j,
              juce::Colour c = col::oled)
    {
        /* the OLED's own glow under each line */
        g.setFont(font(f, size));
        g.setColour(c.withAlpha(0.18f));
        g.drawText(s, r.translated(0.0f, 0.6f), j, true);
        g.setColour(c);
        g.drawText(s, r, j, true);
    }
    juce::String sectionName() const
    {
        switch (panel.sec) {
        case Panel::S_OSC: return "OSCILLATOR " + juce::String(panel.idx + 1);
        case Panel::S_CHAR: return "CHARACTER";
        case Panel::S_LPF: return "LOW-PASS FILTER";
        case Panel::S_HPF: return "HIGH-PASS FILTER";
        case Panel::S_AMP: return "AMPLIFIER";
        case Panel::S_FB: return "FEEDBACK";
        case Panel::S_DLY: return "DELAY " + juce::String(panel.idx + 1);
        case Panel::S_LFO: return "LFO " + juce::String(panel.idx + 1);
        case Panel::S_ENV: return "ENVELOPE " + juce::String(panel.idx + 3);
        case Panel::S_MOD: return "MOD MATRIX";
        case Panel::S_ARP: return "ARPEGGIATOR";
        case Panel::S_UNI: return "UNISON";
        case Panel::S_GLIDE: return "GLIDE";
        case Panel::S_GLOBAL: return "GLOBAL";
        case Panel::S_LAYER: return "LAYERS";
        default: return "PROBLEM 12";
        }
    }
    juce::String signature() const
    {
        juce::String s;
        s << (int)panel.sec << ":" << panel.idx << ":" << panel.tab << ":" << panel.modSlot << ":" << panel.layer() << ":"
          << panel.proc.getCurrentProgram() << ":" << panel.proc.programName() << ":" << (int)panel.proc.compare;
        auto tabs = panel.tabs();
        for (auto &t : tabs)
            for (auto &f : t.f)
                if (f.valid())
                    s << "," << f.get();
        const int L = panel.layer();
        for (int i = 0; i < NLAYER; i += 3)              /* (what the pictures read) */
            s << panel.proc.value(L, i);
        return s;
    }

    /* ------------------------------------------------------------------------- the pictures --- */
    void graphic(juce::Graphics &g, juce::Rectangle<float> r, const Panel::Tab &tb)
    {
        using namespace juce;
        const int L = panel.layer();
        auto P = [&](int p) { return panel.proc.value(L, p); };
        g.setColour(col::oled);
        switch (tb.graphic) {
        case Panel::G_WAVE: {
            int o = panel.idx, shp = P(oscP(o, O_SHAPE));
            float s = (float)P(oscP(o, O_SHMOD)) / 64.0f;
            auto box = r.reduced(4.0f, 6.0f);
            g.setColour(col::oledDim.withAlpha(0.35f));
            g.fillRect(box.getX(), box.getCentreY(), box.getWidth(), 1.0f);
            if (shp == SH_OFF) {
                text(g, "OFF", box, 22.0f, Face::title, Justification::centred, col::oledDim);
                break;
            }
            Path p;
            const int N = 240;
            for (int i = 0; i <= N; i++) {
                float ph = (float)i / (float)N * 2.0f;
                float y = previewValue(shp, s, P(oscP(o, O_WAVEL)), P(oscP(o, O_WAVER)), ph - std::floor(ph));
                float x = box.getX() + box.getWidth() * (float)i / (float)N, yy = box.getCentreY() - y * box.getHeight() * 0.42f;
                if (i == 0)
                    p.startNewSubPath(x, yy);
                else
                    p.lineTo(x, yy);
            }
            g.setColour(col::oled.withAlpha(0.25f));
            g.strokePath(p, PathStrokeType(3.5f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour(col::oled);
            g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
            break;
        }
        case Panel::G_RING: {
            /* the four in their ring: who modulates this one, whom this one modulates */
            int o = panel.idx;
            float cx = r.getCentreX(), cy = r.getCentreY();
            Point<float> at[4] = {{cx - 120, cy - 22}, {cx - 40, cy - 22}, {cx + 40, cy - 22}, {cx + 120, cy - 22}};
            for (int i = 0; i < 4; i++) {
                auto b = Rectangle<float>(46.0f, 26.0f).withCentre(at[i]);
                bool me = i == o, src = i == ((o + 1) & 3);
                g.setColour(col::oled);
                if (me)
                    g.fillRoundedRectangle(b, 3.0f);
                else
                    g.drawRoundedRectangle(b, 3.0f, src ? 2.0f : 1.0f);
                g.setColour(me ? col::oledBg : col::oled);
                g.setFont(font(Face::title, 15.0f));
                g.drawText(String(i + 1), b, Justification::centred, false);
                if (i < 3) {
                    Path a;
                    a.addArrow({at[i + 1].x - 25.0f, at[i].y, at[i].x + 25.0f, at[i].y}, 1.2f, 8.0f, 7.0f);
                    g.setColour(col::oled.withAlpha(i == o ? 1.0f : 0.5f));
                    g.fillPath(a);
                }
            }
            Path back;
            back.startNewSubPath(at[0].x, at[0].y + 14.0f);
            back.lineTo(at[0].x, cy + 22.0f);
            back.lineTo(at[3].x, cy + 22.0f);
            back.lineTo(at[3].x, at[3].y + 14.0f);
            g.setColour(col::oled.withAlpha(o == 3 ? 1.0f : 0.5f));
            g.strokePath(back, PathStrokeType(1.2f));
            Path ah;
            ah.addTriangle(at[3].x - 4.0f, at[3].y + 20.0f, at[3].x + 4.0f, at[3].y + 20.0f, at[3].x, at[3].y + 13.0f);
            g.fillPath(ah);
            text(g, "OSC " + String(((o + 1) & 3) + 1) + "  MODULATES  OSC " + String(o + 1), {r.getX(), cy + 24.0f, r.getWidth(), 16.0f}, 12.0f,
                 Face::label, Justification::centred, col::oledDim.brighter(0.3f));
            break;
        }
        case Panel::G_CHAR: {
            static const char *const N[6] = {"GIRTH", "AIR", "HACK", "DECIM", "DRIVE", "DIST"};
            int v[6] = {P(L_GIRTH), P(L_AIR), P(L_HACK), P(L_DECIMATE), P(L_DRIVE), P(L_DIST)};
            float bw = 30.0f, gap = (r.getWidth() * 0.62f - 6.0f * bw) / 5.0f;
            for (int i = 0; i < 6; i++) {
                float x = r.getX() + 8.0f + (float)i * (bw + gap), hh = r.getHeight() - 22.0f;
                auto bar = Rectangle<float>(x, r.getY() + 4.0f, bw, hh);
                g.setColour(col::oledDim.withAlpha(0.6f));
                g.drawRect(bar, 1.0f);
                float k = (float)v[i] / 127.0f;
                g.setColour(col::oled);
                g.fillRect(bar.withTrimmedTop(hh * (1.0f - k)).reduced(2.0f, 1.0f));
                text(g, N[i], {x - 8.0f, bar.getBottom() + 2.0f, bw + 16.0f, 14.0f}, 10.5f, Face::label, Justification::centred, col::oledDim.brighter(0.3f));
            }
            /* DRIVE's curve */
            auto box = Rectangle<float>(r.getRight() - r.getWidth() * 0.32f, r.getY() + 4.0f, r.getWidth() * 0.3f, r.getHeight() - 8.0f);
            g.setColour(col::oledDim.withAlpha(0.5f));
            g.drawRect(box, 1.0f);
            float dr = (float)P(L_DRIVE) / 127.0f, gg = 1.0f + 22.0f * dr * dr;
            Path p;
            for (int i = 0; i <= 60; i++) {
                float x = -1.0f + 2.0f * (float)i / 60.0f;
                float y = dr > 0.0f ? (softT(gg * x + 0.12f * dr) - softT(0.12f * dr)) / (1.0f + 0.35f * std::sqrt(gg - 1.0f)) * (1.0f + 0.6f * dr) : x;
                auto pt = Point<float>(box.getCentreX() + x * box.getWidth() * 0.48f, box.getCentreY() - clampf(y, -1.2f, 1.2f) * box.getHeight() * 0.4f);
                if (i == 0)
                    p.startNewSubPath(pt);
                else
                    p.lineTo(pt);
            }
            g.setColour(col::oled);
            g.strokePath(p, PathStrokeType(1.5f));
            break;
        }
        case Panel::G_LPF:
        case Panel::G_HPF: {
            bool hp = tb.graphic == Panel::G_HPF;
            auto box = r.reduced(4.0f, 4.0f);
            grid(g, box);
            Path p;
            float fc, k = 0.0f;
            bool pole4 = P(L_POLE4) != 0;
            if (hp) {
                fc = 20.0f * std::exp2((float)P(L_HPF_CUT) * (10.0f / 127.0f));
                k = (float)P(L_HPF_RES) / 127.0f;
            } else {
                fc = 440.0f * std::exp2(((float)P(L_CUTOFF) - 98.0f) / 12.0f);
                k = (float)P(L_RESO) / 127.0f;
            }
            for (int i = 0; i <= 200; i++) {
                float f = 20.0f * std::pow(1000.0f, (float)i / 200.0f), w = f / fc;
                std::complex<float> s(0.0f, w), H;
                if (hp)
                    H = s * s / (s * s + (2.0f - 1.9f * k) * s + 1.0f);
                else if (pole4) {
                    auto a = (1.0f + s);
                    H = 1.0f / (a * a * a * a + 4.0f * k * 1.0f * 0.85f);
                    H *= 1.0f + 4.0f * k * 0.85f;
                } else
                    H = 1.0f / (s * s + (2.0f - 1.85f * k) * s + 1.0f);
                float db = 20.0f * std::log10(std::abs(H) + 1e-6f);
                float x = box.getX() + box.getWidth() * (float)i / 200.0f, y = box.getY() + box.getHeight() * (1.0f - (clampf(db, -48.0f, 24.0f) + 48.0f) / 72.0f);
                if (i == 0)
                    p.startNewSubPath(x, y);
                else
                    p.lineTo(x, y);
            }
            g.setColour(col::oled.withAlpha(0.22f));
            g.strokePath(p, PathStrokeType(4.0f));
            g.setColour(col::oled);
            g.strokePath(p, PathStrokeType(1.6f));
            String hz = fc >= 1000.0f ? String(fc / 1000.0f, fc >= 10000.0f ? 1 : 2) + " kHz" : String((int)fc) + " Hz";
            text(g, hz + (hp ? "" : pole4 ? "   24 dB" : "   12 dB"), {box.getX() + 6.0f, box.getY() + 2.0f, 200.0f, 16.0f}, 12.0f, Face::mono,
                 Justification::centredLeft, col::oledDim.brighter(0.4f));
            break;
        }
        case Panel::G_ENV: {
            int b = tb.envBase;
            if (b < 0)
                break;
            float del = delaySecUi((float)P(b)), a = envSecUi((float)P(b + 1)), d = envSecUi((float)P(b + 2)), s = (float)P(b + 3) / 127.0f,
                  rl = envSecUi((float)P(b + 4));
            auto box = r.reduced(6.0f, 6.0f);
            /* each stage's width by its time, on a gentle log (so 2 ms and 20 s both show) */
            auto wOf = [](float t) { return std::log2(1.0f + t * 200.0f); };
            float wd = del > 0.0f ? wOf(del) : 0.0f, wa = wOf(a), wdc = wOf(d), ws = 2.6f, wr = wOf(rl);
            float tot = wd + wa + wdc + ws + wr, sx = box.getWidth() / tot;
            float x = box.getX(), y0 = box.getBottom(), y1 = box.getY();
            Path p;
            p.startNewSubPath(x, y0);
            x += wd * sx;
            p.lineTo(x, y0);
            float xa = x + wa * sx;
            p.lineTo(xa, y1);
            float xd = xa + wdc * sx, ys = y0 - s * (y0 - y1);
            for (int i = 1; i <= 24; i++) {
                float t = (float)i / 24.0f;
                p.lineTo(xa + t * (xd - xa), ys + (y1 - ys) * std::exp(-4.6f * t));
            }
            float xs = xd + ws * sx;
            p.lineTo(xs, ys);
            float xr = xs + wr * sx;
            for (int i = 1; i <= 24; i++) {
                float t = (float)i / 24.0f;
                p.lineTo(xs + t * (xr - xs), y0 + (ys - y0) * std::exp(-4.6f * t));
            }
            g.setColour(col::oled.withAlpha(0.12f));
            Path fill = p;
            fill.lineTo(xr, y0);
            fill.closeSubPath();
            g.fillPath(fill);
            g.setColour(col::oled);
            g.strokePath(p, PathStrokeType(1.6f));
            float dashes[] = {3.0f, 3.0f};
            g.setColour(col::oledDim);
            g.drawDashedLine({xd, y0, xd, y1}, dashes, 2, 0.8f);
            g.drawDashedLine({xs, y0, xs, y1}, dashes, 2, 0.8f);
            break;
        }
        case Panel::G_FB: {
            int amt = P(L_FB_AMT), tune = P(L_FB_TUNE);
            auto box = r.reduced(4.0f, 4.0f);
            grid(g, box);
            float gk = clampf((float)amt / 127.0f * 0.92f, -0.95f, 0.95f), f0 = 440.0f * std::exp2(((float)tune + 24.0f - 69.0f) / 12.0f);
            Path p;
            for (int i = 0; i <= 300; i++) {
                float f = 20.0f * std::pow(1000.0f, (float)i / 300.0f), ph = 6.2831853f * f / f0;
                std::complex<float> e(std::cos(ph), -std::sin(ph));
                float db = 20.0f * std::log10(1.0f / std::abs(1.0f - gk * e));
                float x = box.getX() + box.getWidth() * (float)i / 300.0f, y = box.getCentreY() - clampf(db, -24.0f, 24.0f) / 24.0f * box.getHeight() * 0.48f;
                if (i == 0)
                    p.startNewSubPath(x, y);
                else
                    p.lineTo(x, y);
            }
            g.setColour(col::oled);
            g.strokePath(p, PathStrokeType(1.3f));
            static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            text(g, String("tuned to ") + N[tune % 12] + " " + String(tune / 12) + (tune == 36 ? "  (the key)" : "") + "   " + (amt < 0 ? "inverted" : ""),
                 {box.getX() + 6.0f, box.getY() + 2.0f, box.getWidth(), 16.0f}, 12.0f, Face::mono, Justification::centredLeft, col::oledDim.brighter(0.4f));
            break;
        }
        case Panel::G_DELAY: {
            auto box = r.reduced(6.0f, 4.0f);
            g.setColour(col::oledDim.withAlpha(0.5f));
            g.fillRect(box.getX(), box.getBottom(), box.getWidth(), 1.0f);
            float bpm = panel.proc.bpmNow.load();
            for (int k = 0; k < 4; k++) {
                float ms = P(dlyP(k, D_SYNC)) ? DLYSYNC_BEATS[dlySyncIndex(P(dlyP(k, D_TIME)))] * 60000.0f / jmax(bpm, 20.0f) : delayMs((float)P(dlyP(k, D_TIME)));
                while (ms > 1000.0f)
                    ms *= 0.5f;
                float amt = (float)P(dlyP(k, D_AMT)) / 127.0f, fb = (float)P(dlyP(k, D_FB)) / 127.0f * 0.97f;
                bool me = k == panel.idx;
                float a = amt;
                for (int e = 1; e <= 10 && a > 0.01f; e++, a *= fb) {
                    float t = ms * (float)e;
                    if (t > 2000.0f)
                        break;
                    float x = box.getX() + box.getWidth() * std::log2(1.0f + t / 20.0f) / std::log2(101.0f);
                    float h = box.getHeight() * a;
                    g.setColour(col::oled.withAlpha(me ? 1.0f : 0.35f));
                    g.fillRect(x - (me ? 1.5f : 1.0f), box.getBottom() - h, me ? 3.0f : 2.0f, h);
                }
                float pan = ((float)P(dlyP(k, D_PAN)) - 64.0f) / 64.0f;
                float px = box.getRight() - 70.0f + pan * 26.0f, py = box.getY() + 8.0f + (float)k * 15.0f;
                g.setColour(col::oledDim.withAlpha(0.6f));
                g.fillRect(box.getRight() - 96.0f, py, 52.0f, 1.0f);
                g.setColour(col::oled.withAlpha(me ? 1.0f : 0.5f));
                g.fillEllipse(Rectangle<float>(7.0f, 7.0f).withCentre({px, py}));
                text(g, String(k + 1), {box.getRight() - 40.0f, py - 7.0f, 30.0f, 14.0f}, 11.0f, Face::mono, Justification::centredLeft,
                     me ? col::oled : col::oledDim);
            }
            text(g, "L        R", {box.getRight() - 106.0f, box.getY() - 6.0f, 72.0f, 12.0f}, 9.5f, Face::mono, Justification::centred, col::oledDim);
            break;
        }
        case Panel::G_LFO: {
            int k = panel.idx, shp = P(lfoP(k, LF_SHAPE));
            auto box = r.reduced(6.0f, 8.0f);
            g.setColour(col::oledDim.withAlpha(0.35f));
            g.fillRect(box.getX(), box.getCentreY(), box.getWidth(), 1.0f);
            Path p;
            auto val = [&](float ph) {
                switch (shp) {
                case LS_TRI: return ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
                case LS_REVSAW: return 1.0f - ph;
                case LS_SAW: return ph;
                case LS_SQUARE: return ph < 0.5f ? 1.0f : 0.0f;
                case LS_PULSE1: return ph < 0.375f ? 1.0f : 0.0f;
                case LS_PULSE2: return ph < 0.25f ? 1.0f : 0.0f;
                case LS_PULSE3: return ph < 0.125f ? 1.0f : 0.0f;
                default: {
                    uint32_t x = (uint32_t)(ph * 8.0f) * 2654435761u;
                    return (float)((x >> 8) & 255) / 255.0f;
                }
                }
            };
            for (int i = 0; i <= 200; i++) {
                float ph = (float)i / 100.0f;
                float y = val(ph - std::floor(ph));
                if (shp != LS_TRI)
                    y = y * 2.0f - 1.0f;
                auto pt = Point<float>(box.getX() + box.getWidth() * (float)i / 200.0f, box.getCentreY() - y * box.getHeight() * 0.42f);
                if (i == 0)
                    p.startNewSubPath(pt);
                else
                    p.lineTo(pt);
            }
            g.setColour(col::oled);
            g.strokePath(p, PathStrokeType(1.5f));
            float now = panel.proc.lfoNow[L][k].load();
            float y = shp == LS_TRI ? now : now * 2.0f - 1.0f;
            g.setColour(col::oled);
            g.fillEllipse(Rectangle<float>(9.0f, 9.0f).withCentre({box.getRight() + 0.0f, box.getCentreY() - y * box.getHeight() * 0.42f}));
            text(g, String(MODDST_NAME[P(lfoP(k, LF_DEST))]), {box.getX(), box.getY() - 6.0f, box.getWidth() - 14.0f, 14.0f}, 11.5f, Face::mono,
                 Justification::centredRight, col::oledDim.brighter(0.4f));
            break;
        }
        case Panel::G_MATRIX: {
            int sel = panel.modSlot, top = jlimit(0, 11, sel - 2);
            for (int i = 0; i < 5; i++) {
                int s = top + i;
                auto row = Rectangle<float>(r.getX(), r.getY() + 1.0f + (float)i * 16.5f, r.getWidth(), 16.0f);
                bool me = s == sel;
                if (me) {
                    g.setColour(col::oled.withAlpha(0.9f));
                    g.fillRoundedRectangle(row, 2.0f);
                }
                Colour c = me ? col::oledBg : (P(modP(s, M_SRC)) && P(modP(s, M_DST)) ? col::oled : col::oledDim);
                int amt = P(modP(s, M_AMT));
                g.setColour(c);
                g.setFont(font(Face::mono, 13.0f));
                g.drawText("Mod " + String(s + 1).paddedLeft(' ', 2), row.withWidth(66.0f).translated(6.0f, 0.0f), Justification::centredLeft, false);
                g.drawText(MODSRC_NAME[P(modP(s, M_SRC))], row.withX(row.getX() + 76.0f).withWidth(126.0f), Justification::centredLeft, false);
                g.drawText((amt > 0 ? "+" : "") + String(amt), row.withX(row.getX() + 200.0f).withWidth(46.0f), Justification::centredRight, false);
                g.drawText(MODDST_NAME[P(modP(s, M_DST))], row.withX(row.getX() + 264.0f).withWidth(row.getWidth() - 268.0f), Justification::centredLeft, false);
            }
            break;
        }
        case Panel::G_ARP: {
            int mode = P(L_ARP_MODE), oct = P(L_ARP_RANGE) + 1, rep = P(L_ARP_REPEAT) + 1;
            int notes[3] = {0, 4, 7};
            std::vector<int> seq;
            for (int o = 0; o < oct; o++)
                for (int n : notes)
                    for (int k = 0; k < rep; k++)
                        seq.push_back(n + 12 * o);
            if (mode == AM_DOWN)
                std::reverse(seq.begin(), seq.end());
            else if (mode == AM_UPDOWN) {
                auto up = seq;
                for (int i = (int)up.size() - 2; i > 0; i--)
                    seq.push_back(up[(size_t)i]);
            } else if (mode == AM_RANDOM) {
                Random rnd(7);
                for (size_t i = seq.size(); i > 1; i--)
                    std::swap(seq[i - 1], seq[(size_t)rnd.nextInt((int)i)]);
            }
            int n = jmin(32, (int)seq.size());
            float w = r.getWidth() / 32.0f;
            for (int i = 0; i < 32; i++) {
                int v = seq[(size_t)(i % jmax(1, n))];
                float y = r.getBottom() - 6.0f - (float)v / 36.0f * (r.getHeight() - 14.0f);
                g.setColour(col::oled.withAlpha(i < n ? 1.0f : 0.35f));
                g.fillRect(r.getX() + (float)i * w + 1.0f, y, w - 3.0f, 4.0f);
            }
            if (!P(L_ARP_ON))
                text(g, "ARPEGGIATOR OFF", r, 16.0f, Face::title, Justification::centred, col::oledDim);
            break;
        }
        case Panel::G_UNI: {
            bool on = P(L_UNISON) != 0, all = P(L_UNI_MODE) != 0;
            int n = !on ? 1 : all ? (panel.proc.apvts.getRawParameterValue("voices")->load() > 0.5f ? 12 : 6) : 1;
            if (on && panel.proc.progValue(G_LAYER_MODE) != LM_SINGLE)
                n = jmax(1, n / 2);
            float det = (float)P(L_UNI_DETUNE) / 127.0f;
            static const float U[12] = {0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, -0.88f, 0.88f, -0.38f};
            for (int i = 0; i < n; i++) {
                float x = r.getCentreX() + U[i] * det * r.getWidth() * 0.42f;
                g.setColour(col::oled.withAlpha(0.5f + 0.5f * (i == 0)));
                g.fillRect(x - 1.0f, r.getY() + 6.0f, 2.0f, r.getHeight() - 14.0f);
            }
            text(g, on ? String(n) + (n == 1 ? " voice" : " voices") + " on one note" : "UNISON OFF", {r.getX(), r.getBottom() - 16.0f, r.getWidth(), 14.0f},
                 12.0f, Face::mono, Justification::centred, col::oledDim.brighter(0.4f));
            break;
        }
        case Panel::G_LAYER: {
            int mode = panel.proc.progValue(G_LAYER_MODE), split = panel.proc.progValue(G_SPLIT_POINT);
            auto kb = r.reduced(20.0f, 18.0f);
            for (int i = 0; i < 52; i++) {
                auto k = Rectangle<float>(kb.getX() + kb.getWidth() * (float)i / 52.0f, kb.getY(), kb.getWidth() / 52.0f - 1.0f, kb.getHeight());
                int note = 36 + i * 12 / 7;
                bool b = mode == LM_STACK || (mode == LM_SPLIT && note >= split);
                g.setColour(col::oled.withAlpha(mode == LM_SINGLE ? 0.55f : b ? 0.9f : 0.35f));
                g.fillRect(k);
            }
            String s = mode == LM_SINGLE ? "SINGLE: layer A, 12 voices" : mode == LM_STACK ? "STACK A + B: 6 voices each" : "SPLIT A | B at the split point";
            text(g, s, {r.getX(), r.getY() - 2.0f, r.getWidth(), 16.0f}, 12.5f, Face::mono, Justification::centred, col::oledDim.brighter(0.4f));
            break;
        }
        case Panel::G_HOME:
        default: {
            text(g, panel.proc.programName(), r.withTrimmedBottom(26.0f), 30.0f, Face::logo, Justification::centred);
            /* the twelve voices' levels, a row of bars */
            float w = r.getWidth() * 0.5f / 12.0f;
            for (int i = 0; i < 12; i++) {
                float v = panel.proc.voiceLevel[i].load();
                auto b = Rectangle<float>(r.getCentreX() - r.getWidth() * 0.25f + (float)i * w, r.getBottom() - 20.0f, w - 3.0f, 16.0f);
                g.setColour(col::oledDim.withAlpha(0.5f));
                g.drawRect(b, 0.8f);
                g.setColour(col::oled);
                g.fillRect(b.withTrimmedTop(b.getHeight() * (1.0f - jlimit(0.0f, 1.0f, v))));
            }
            break;
        }
        }
    }
    void grid(juce::Graphics &g, juce::Rectangle<float> box)
    {
        g.setColour(col::oledDim.withAlpha(0.22f));
        for (float f : {100.0f, 1000.0f, 10000.0f}) {
            float x = box.getX() + box.getWidth() * std::log(f / 20.0f) / std::log(1000.0f);
            g.fillRect(x, box.getY(), 1.0f, box.getHeight());
        }
        g.fillRect(box.getX(), box.getY() + box.getHeight() * (48.0f / 72.0f), box.getWidth(), 1.0f);
    }
};

/* ============================================================================== the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    (target != nullptr ? target : (juce::Component *)this)->addAndMakeVisible(*raw);
    if (auto *lv = dynamic_cast<Live *>(raw))
        live.push_back(lv);
    parts.push_back(std::move(c));
    return raw;
}

Panel::Problem12Panel(Problem12Processor &p) : proc(p)
{
    setLookAndFeel(&look);
    setSize(W, H);
    for (auto *pg : {&deskPage, &overPage}) {
        addAndMakeVisible(*pg);
        pg->setBounds(0, 0, W, H);
    }
    target = &deskPage;
    build();
    target = &overPage;
    buildOverview();
    target = nullptr;
    deskPage.setVisible(view() == 0);
    overPage.setVisible(view() == 1);
    phone = proc.remote.makeButton(juce::Colour(0xffd9d9d9), juce::Colour(0xff1c1c1e));
    addAndMakeVisible(*phone);
    placePhone();
    startTimerHz(30);
}
Panel::~Problem12Panel()
{
    stopTimer();
    if (dialog != nullptr)
        delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

/* ----------------------------------------------------------------------- the display's pages --- */
Panel::Field Panel::layerField(int p, const juce::String &label) const
{
    Field f;
    f.label = label;
    auto *self = this;
    f.param = [self, p] { return self->proc.lp(self->layer(), p); };
    f.get = [self, p] { return self->proc.value(self->layer(), p); };
    f.set = [self, p](int v) {
        auto *q = self->proc.lp(self->layer(), p);
        q->setValueNotifyingHost(q->convertTo0to1((float)juce::jlimit(LAYER[p].lo, LAYER[p].hi, v)));
    };
    f.lo = LAYER[p].lo;
    f.hi = LAYER[p].hi;
    f.list = LAYER[p].kind == K_CHOICE || LAYER[p].kind == K_ONOFF || LAYER[p].kind == K_OCT;
    f.text = [self, p](int v) {
        bool synced = false;
        if (LAYER[p].kind == K_LFOFREQ)
            for (int k = 0; k < 4; k++)
                if (p == lfoP(k, LF_FREQ))
                    synced = self->proc.value(self->layer(), lfoP(k, LF_SYNC)) != 0;
        if (LAYER[p].kind == K_DTIME)
            for (int k = 0; k < 4; k++)
                if (p == dlyP(k, D_TIME))
                    synced = self->proc.value(self->layer(), dlyP(k, D_SYNC)) != 0;
        char t[40];
        paramText(p, v, t, sizeof t, synced);
        return juce::String(t);
    };
    return f;
}
Panel::Field Panel::progField(int p, const juce::String &label) const
{
    Field f;
    f.label = label;
    auto *self = this;
    f.param = [self, p] { return self->proc.pp(p); };
    f.get = [self, p] { return self->proc.progValue(p); };
    f.set = [self, p](int v) {
        auto *q = self->proc.pp(p);
        q->setValueNotifyingHost(q->convertTo0to1((float)juce::jlimit(PROGRAM[p].lo, PROGRAM[p].hi, v)));
    };
    f.lo = PROGRAM[p].lo;
    f.hi = PROGRAM[p].hi;
    f.list = PROGRAM[p].kind == K_CHOICE;
    f.text = [p](int v) {
        if (PROGRAM[p].kind == K_CHOICE)
            return juce::String(PROGRAM[p].choice[juce::jlimit(PROGRAM[p].lo, PROGRAM[p].hi, v)]);
        static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        return juce::String(N[v % 12]) + juce::String(v / 12 - 2);
    };
    return f;
}
Panel::Field Panel::globalField(const char *id, const juce::String &label) const
{
    Field f;
    f.label = label;
    auto *self = this;
    juce::String sid(id);
    f.param = [self, sid] { return self->proc.apvts.getParameter(sid); };
    f.get = [self, sid] {
        auto *q = self->proc.apvts.getParameter(sid);
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(q))
            return ip->get();
        if (auto *cp = dynamic_cast<juce::AudioParameterChoice *>(q))
            return cp->getIndex();
        if (auto *bp = dynamic_cast<juce::AudioParameterBool *>(q))
            return bp->get() ? 1 : 0;
        return (int)std::lround(q->getValue() * 100.0f);
    };
    f.set = [self, sid](int v) {
        auto *q = self->proc.apvts.getParameter(sid);
        if (dynamic_cast<juce::AudioParameterFloat *>(q))
            q->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, (float)v / 100.0f));
        else
            q->setValueNotifyingHost(q->convertTo0to1((float)v));
    };
    auto *q = proc.apvts.getParameter(sid);
    f.lo = (int)q->getNormalisableRange().start;
    f.hi = (int)q->getNormalisableRange().end;
    if (dynamic_cast<juce::AudioParameterFloat *>(q)) {
        f.lo = 0;
        f.hi = 100;
    }
    f.list = dynamic_cast<juce::AudioParameterChoice *>(q) != nullptr || dynamic_cast<juce::AudioParameterBool *>(q) != nullptr;
    f.text = [self, sid](int v) {
        auto *q = self->proc.apvts.getParameter(sid);
        if (dynamic_cast<juce::AudioParameterFloat *>(q))
            return q->getText((float)v / 100.0f, 20);
        return q->getText(q->convertTo0to1((float)v), 20);
    };
    return f;
}

std::vector<Panel::Tab> Panel::tabs() const
{
    std::vector<Tab> v;
    auto T = [&](const char *name, Graphic gph, std::initializer_list<Field> fs, int envBase = -1) {
        Tab t;
        t.name = name;
        t.graphic = gph;
        t.envBase = envBase;
        int i = 0;
        for (auto &f : fs)
            if (i < 4)
                t.f[i++] = f;
        v.push_back(t);
    };
    Field none;
    switch (sec) {
    case S_OSC: {
        int o = idx;
        T("SHAPE", G_WAVE, {layerField(oscP(o, O_SHAPE), "Shape"), layerField(oscP(o, O_SHMOD), "Shape Mod"), layerField(oscP(o, O_WAVEL), "Wave Left"),
                            layerField(oscP(o, O_WAVER), "Wave Right")});
        T("PITCH", G_WAVE, {layerField(oscP(o, O_PITCH), "Pitch"), layerField(oscP(o, O_FINE), "Fine"), layerField(oscP(o, O_KEY), "Key Follow"),
                            layerField(oscP(o, O_RESET), "Wave Reset")});
        T("FM/AM/SYNC", G_RING, {layerField(oscP(o, O_LEVEL), "Level"), layerField(oscP(o, O_FM), "FM"), layerField(oscP(o, O_AM), "AM"),
                                 layerField(oscP(o, O_SYNC), "Sync")});
        T("MORE", G_WAVE, {layerField(oscP(o, O_GLIDE), "Glide"), layerField(L_SLOP, "Slop (all)"), o == 0 ? layerField(L_SUB, "Sub Octave") : none,
                           layerField(L_FM_MODE, "FM Mode")});
        break;
    }
    case S_CHAR:
        T("CHARACTER", G_CHAR, {layerField(L_GIRTH, "Girth"), layerField(L_AIR, "Air"), layerField(L_HACK, "Hack"), layerField(L_DECIMATE, "Decimation")});
        T("DRIVE", G_CHAR, {layerField(L_DRIVE, "Drive"), layerField(L_DIST, "Distortion"), none, none});
        break;
    case S_LPF:
        T("FILTER", G_LPF, {layerField(L_CUTOFF, "Frequency"), layerField(L_RESO, "Resonance"), layerField(L_KEYAMT, "Key Amount"), layerField(L_POLE4, "4-Pole")});
        T("ENVELOPE", G_ENV, {layerField(L_FENV_AMT, "Env Amount"), layerField(L_FVEL, "Velocity"), layerField(L_FDEL, "Delay"), layerField(L_FREP, "Repeat")}, L_FDEL);
        T("ADSR", G_ENV, {layerField(L_FATT, "Attack"), layerField(L_FDEC, "Decay"), layerField(L_FSUS, "Sustain"), layerField(L_FREL, "Release")}, L_FDEL);
        break;
    case S_HPF:
        T("FILTER", G_HPF, {layerField(L_HPF_CUT, "Frequency"), layerField(L_HPF_RES, "Resonance"), layerField(L_HPF_KEY, "Key Amount"), none});
        break;
    case S_AMP:
        T("ENVELOPE", G_ENV, {layerField(L_AENV_AMT, "Env Amount"), layerField(L_AVEL, "Velocity"), layerField(L_ADEL, "Delay"), layerField(L_AREP, "Repeat")}, L_ADEL);
        T("ADSR", G_ENV, {layerField(L_AATT, "Attack"), layerField(L_ADEC, "Decay"), layerField(L_ASUS, "Sustain"), layerField(L_AREL, "Release")}, L_ADEL);
        T("VOL/PAN", G_ENV, {layerField(L_PGM_VOL, "Program Vol"), layerField(L_PAN_SPREAD, "Pan Spread"), layerField(L_LAYER_VOL, "Layer Vol"),
                             layerField(L_DIST, "Distortion")}, L_ADEL);
        break;
    case S_FB:
        T("FEEDBACK", G_FB, {layerField(L_FB_AMT, "Amount"), layerField(L_FB_TUNE, "Tuning"), none, none});
        break;
    case S_DLY: {
        int d = idx;
        T("DELAY", G_DELAY, {layerField(dlyP(d, D_TIME), "Time"), layerField(dlyP(d, D_AMT), "Amount"), layerField(dlyP(d, D_FB), "Feedback"),
                             layerField(dlyP(d, D_SYNC), "Sync")});
        T("FILTER/PAN", G_DELAY, {layerField(dlyP(d, D_FILT), "LP/HP Freq"), layerField(dlyP(d, D_MODE), "Mode"), layerField(dlyP(d, D_PAN), "Pan"), none});
        break;
    }
    case S_LFO: {
        int k = idx;
        T("LFO", G_LFO, {layerField(lfoP(k, LF_FREQ), "Frequency"), layerField(lfoP(k, LF_AMT), "Amount"), layerField(lfoP(k, LF_SHAPE), "Shape"),
                         layerField(lfoP(k, LF_DEST), "Destination")});
        T("SYNC/PHASE", G_LFO, {layerField(lfoP(k, LF_SYNC), "Sync"), layerField(lfoP(k, LF_PHASE), "Phase"), layerField(lfoP(k, LF_SLEW), "Slew"),
                                layerField(lfoP(k, LF_RESET), "Wave Reset")});
        break;
    }
    case S_ENV: {
        int e = idx;
        T("ENVELOPE", G_ENV, {layerField(envP(e, E_DEST), "Destination"), layerField(envP(e, E_AMT), "Amount"), layerField(envP(e, E_VEL), "Velocity"),
                              layerField(envP(e, E_DEL), "Delay")}, envP(e, E_DEL));
        T("ADSR", G_ENV, {layerField(envP(e, E_ATT), "Attack"), layerField(envP(e, E_DEC), "Decay"), layerField(envP(e, E_SUS), "Sustain"),
                          layerField(envP(e, E_REL), "Release")}, envP(e, E_DEL));
        T("REPEAT", G_ENV, {layerField(envP(e, E_REP), "Repeat"), none, none, none}, envP(e, E_DEL));
        break;
    }
    case S_MOD: {
        Field slot;
        slot.label = "Edit Mod #";
        auto *self = const_cast<Panel *>(this);
        slot.get = [self] { return self->modSlot + 1; };
        slot.set = [self](int x) { self->modSlot = juce::jlimit(1, 16, x) - 1; };
        slot.lo = 1;
        slot.hi = 16;
        int s = modSlot;
        T("MATRIX", G_MATRIX, {slot, layerField(modP(s, M_SRC), "Source"), layerField(modP(s, M_AMT), "Amount"), layerField(modP(s, M_DST), "Destination")});
        break;
    }
    case S_ARP:
        T("ARP", G_ARP, {layerField(L_ARP_ON, "Arpeggiator"), layerField(L_ARP_MODE, "Mode"), layerField(L_ARP_RANGE, "Octaves"), layerField(L_ARP_REPEAT, "Repeats")});
        T("CLOCK", G_ARP, {layerField(L_DIVIDE, "Clock Divide"), layerField(L_BPM, "BPM"), layerField(L_ARP_LATCH, "Auto Latch"), globalField("host_sync", "Host Sync")});
        break;
    case S_UNI:
        T("UNISON", G_UNI, {layerField(L_UNISON, "Unison"), layerField(L_UNI_MODE, "Mode"), layerField(L_UNI_DETUNE, "Detune"), layerField(L_KEY_ASSIGN, "Key Assign")});
        break;
    case S_GLIDE:
        T("GLIDE", G_UNI, {layerField(L_GLIDE, "Glide"), layerField(L_GLIDE_MODE, "Mode"), layerField(L_PB_UP, "Bend Up"), layerField(L_PB_DOWN, "Bend Down")});
        break;
    case S_GLOBAL:
        T("GLOBAL", G_HOME, {globalField("voices", "Voices"), globalField("quality", "Quality"), globalField("host_sync", "Host Sync"),
                             globalField("transpose", "Transpose")});
        break;
    case S_LAYER:
        T("LAYERS", G_LAYER, {progField(G_LAYER_MODE, "Layer Mode"), progField(G_SPLIT_POINT, "Split Point"), layerField(L_LAYER_VOL, "Layer Vol"),
                              progField(G_EDIT_B, "Editing")});
        break;
    default:
        T("HOME", G_HOME, {progField(G_LAYER_MODE, "Layers"), globalField("voices", "Voices"), globalField("quality", "Quality"), layerField(L_PGM_VOL, "Volume")});
        break;
    }
    return v;
}

void Panel::show(Sec s, int i)
{
    if (s != sec || i != idx)
        tab = 0;
    sec = s;
    idx = i;
    if (display != nullptr)
        display->repaint();
}

juce::RangedAudioParameter *Panel::fieldParam(int c) const
{
    auto t = tabs();
    int k = juce::jlimit(0, juce::jmax(0, (int)t.size() - 1), tab);
    if (t.empty() || c < 0 || c > 3 || !t[(size_t)k].f[c].param)
        return nullptr;
    return t[(size_t)k].f[c].param();
}

void Panel::turnField(int c, int d)
{
    auto t = tabs();
    int k = juce::jlimit(0, juce::jmax(0, (int)t.size() - 1), tab);
    if (t.empty() || c < 0 || c > 3)
        return;
    const auto &f = t[(size_t)k].f[c];
    if (!f.valid())
        return;
    auto *p = f.param ? f.param() : nullptr;
    if (p)
        p->beginChangeGesture();
    f.set(juce::jlimit(f.lo, f.hi, f.get() + d));
    if (p)
        p->endChangeGesture();
    if (auto *dsp = dynamic_cast<Display *>(display)) {
        dsp->hotColumn = c;
        dsp->repaint();
    }
}

juce::String Panel::softKeyName(int k) const
{
    if (sec == S_LAYER) {
        static const char *const N[4] = {"EDIT A/B", "COPY A>B", "COPY B>A", "SWAP A/B"};
        return N[k];
    }
    if (sec == S_HOME) {
        static const char *const N[4] = {"PROGRAMS", "WRITE", "COMPARE", "PANIC"};
        return N[k];
    }
    auto t = tabs();
    return k < (int)t.size() && t.size() > 1 ? t[(size_t)k].name : juce::String();
}

void Panel::softKey(int k)
{
    if (sec == S_LAYER) {
        if (k == 0)
            proc.editLayer = proc.editLayer.load() ? 0 : 1;
        else
            proc.command(k == 1 ? Problem12Processor::C_COPY_AB : k == 2 ? Problem12Processor::C_COPY_BA : Problem12Processor::C_SWAP);
        return;
    }
    if (sec == S_HOME) {
        if (k == 0 && display != nullptr)
            programMenu(display->localAreaToGlobal(juce::Rectangle<int>(0, 0, display->getWidth() / 2, 30)));
        else if (k == 1)
            writeDialog();
        else if (k == 2)
            proc.setCompare(!proc.compare);
        else
            proc.command(Problem12Processor::C_PANIC);
        return;
    }
    if (k < (int)tabs().size())
        tab = k;
}

void Panel::fieldMenu(int c, juce::Rectangle<int> screen)
{
    auto t = tabs();
    int k = juce::jlimit(0, juce::jmax(0, (int)t.size() - 1), tab);
    const auto f = t[(size_t)k].f[c];
    if (!f.valid())
        return;
    juce::PopupMenu m;
    int cur = f.get();
    int cols = (f.hi - f.lo + 1) > 40 ? 3 : 1;
    for (int v = f.lo; v <= f.hi; v++)
        m.addItem(v - f.lo + 1, f.text ? f.text(v) : juce::String(v), true, v == cur);
    juce::Component::SafePointer<Panel> self(this);
    auto *p = f.param ? f.param() : nullptr;
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(170).withMinimumNumColumns(cols),
                    [self, f, p](int r) {
                        if (!self || r <= 0)
                            return;
                        if (p)
                            p->beginChangeGesture();
                        f.set(f.lo + r - 1);
                        if (p)
                            p->endChangeGesture();
                    });
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, "F" + juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    int own = 0;
    juce::String group;
    juce::PopupMenu sub;
    auto flush = [&] {
        if (sub.getNumItems() > 0)
            m.addSubMenu(group, sub);
        sub = juce::PopupMenu();
    };
    for (int i = NFACTORY; i < proc.programCount(); i++) {
        size_t u = (size_t)(i - NFACTORY);
        const juce::String &g = proc.userGroup[u];
        bool cur = i == proc.getCurrentProgram();
        if (g.isEmpty()) {
            m.addItem(i + 1, "U" + juce::String(++own).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, cur);
            continue;
        }
        if (g != group) {
            flush();
            group = g;
        }
        sub.addItem(i + 1, proc.getProgramName(i), true, cur);
    }
    flush();
    if (proc.userPrograms.empty())
        m.addItem(-1, "(WRITE keeps the sound as a program of your own)", false, false);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(260), [self](int r) {
        if (self && r > 0) {
            self->proc.setCurrentProgram(r - 1);
            self->show(S_HOME);
        }
    });
}

void Panel::stepProgram(int d)
{
    int n = proc.programCount();
    if (n <= 0)
        return;
    proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
    if (sec != S_HOME)
        show(S_HOME);
}

void Panel::stepBank(int d)
{
    /* the banks: the factory's, your own, then each imported folder */
    std::vector<int> starts{0};
    juce::String g = "\x01";
    for (int i = NFACTORY; i < proc.programCount(); i++) {
        const auto &gg = proc.userGroup[(size_t)(i - NFACTORY)];
        if (i == NFACTORY || gg != g) {
            starts.push_back(i);
            g = gg;
        }
    }
    int cur = proc.getCurrentProgram(), b = 0;
    for (int i = 0; i < (int)starts.size(); i++)
        if (cur >= starts[(size_t)i])
            b = i;
    b = ((b + d) % (int)starts.size() + (int)starts.size()) % (int)starts.size();
    proc.setCurrentProgram(starts[(size_t)b]);
    show(S_HOME);
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("WRITE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    w->addButton("Export .syx", 4);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           /* Import... takes Prophet 12 .syx files too; Export .syx: the program for a Prophet 12 */
                           if (self && (r == pfio::IMPORT || r == 4)) {
                               juce::MessageManager::callAsync([self, r] {
                                   if (self)
                                       r == 4 ? self->exportSyx() : self->importPrograms();
                               });
                               return;
                           }
                           if (self && pfio::handle(r, *self, Problem12Processor::programFolder(), Problem12Processor::FILE_EXT, "program",
                                                    [self] {
                                                        if (self) {
                                                            self->proc.rescanUser();
                                                            self->repaint();
                                                        }
                                                    },
                                                    true))
                               return;
                           if (self && r == 1)
                               pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self);
                       }),
                       true);
}

/* the programs in a Prophet 12 .syx (a program, a bank, all banks): our program files, in a bank folder of their own
 * (named after the file; one for each of its banks when it holds several); a single program among your own */
static void syxToFolder(const juce::MemoryBlock &mb, const juce::String &fileName, const juce::File &folder, pfio::Result &r, int &programs)
{
    std::vector<Program> found;
    std::vector<int> banks;
    pt::sysexToPrograms((const uint8_t *)mb.getData(), mb.getSize(), found, &banks);
    if (found.empty()) {
        r.other++;
        return;
    }
    programs += (int)found.size();
    bool many = found.size() > 1;
    bool severalBanks = false;
    for (int b : banks)
        severalBanks |= b != banks.front();
    auto base = juce::File::createLegalFileName(juce::File(fileName).getFileNameWithoutExtension()).trim();
    if (base.isEmpty())
        base = "PROBLEM 12 import";
    int digits = found.size() > 99 ? 3 : 2, n = 0;
    juce::String lastDir;
    for (size_t i = 0; i < found.size(); i++) {
        auto dir = folder;
        if (many) {
            juce::String name = base;
            if (severalBanks && banks[i] >= 0)
                name << " - " << (banks[i] < 4 ? "User " : "Factory ") << (banks[i] % 4 + 1);
            dir = folder.getChildFile(name);
            dir.createDirectory();
            if (name != lastDir) {
                lastDir = name;
                n = 0;
            }
        }
        juce::XmlElement xml("PROBLEM12PROGRAM");
        Problem12Processor::programToXml(found[i], xml);
        juce::MemoryOutputStream out;
        xml.writeTo(out);
        juce::String file = many ? juce::String(++n).paddedLeft('0', digits) + " " + juce::String(found[i].name) : juce::String(found[i].name);
        pfio::put(dir, file + Problem12Processor::FILE_EXT, out.getMemoryBlock(), r);
    }
}

void Panel::importPrograms()
{
    auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    auto start = home.getChildFile("Downloads").isDirectory() ? home.getChildFile("Downloads") : home;
    auto *fc = new juce::FileChooser("Import programs (.problem12, Prophet 12 .syx, or a .zip of them)", start,
                                     juce::String("*") + Problem12Processor::FILE_EXT + ";*.syx;*.zip", true, false, &pfio::window(*this));
    juce::Component::SafePointer<Panel> self(this);
    fc->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                    [fc, self](const juce::FileChooser &c) {
                        auto files = c.getResults();
                        if (!files.isEmpty()) {
                            auto folder = Problem12Processor::programFolder();
                            folder.createDirectory();
                            juce::Array<juce::File> ours;
                            pfio::Result r;
                            int programs = 0;
                            constexpr int MAXBYTES = 8 << 20;  /* (all four banks are under 0.5 MB) */
                            for (auto &f : files) {
                                if (f.hasFileExtension("syx")) {
                                    juce::MemoryBlock mb;
                                    if (f.getSize() <= MAXBYTES && f.loadFileAsData(mb))
                                        syxToFolder(mb, f.getFileName(), folder, r, programs);
                                    else
                                        r.failed++;
                                    continue;
                                }
                                ours.add(f);
                                if (f.hasFileExtension("zip")) {   /* a zip's .syx files (its own programs follow below) */
                                    juce::ZipFile zip(f);
                                    for (int i = 0; i < zip.getNumEntries(); i++) {
                                        auto *e = zip.getEntry(i);
                                        auto name = e->filename.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false);
                                        if (!name.endsWithIgnoreCase(".syx") || name.startsWith("._") || e->filename.contains("__MACOSX")
                                            || e->isSymbolicLink || e->uncompressedSize > MAXBYTES)
                                            continue;
                                        std::unique_ptr<juce::InputStream> in(zip.createStreamForEntry(i));
                                        juce::MemoryBlock mb;
                                        if (in != nullptr && in->readIntoMemoryBlock(mb, MAXBYTES) > 0) {
                                            syxToFolder(mb, name, folder, r, programs);
                                            r.other--;        /* (the zip's own count below takes it for "not a program") */
                                        }
                                    }
                                }
                            }
                            if (!ours.isEmpty()) {
                                auto z = pfio::importFiles(ours, folder, Problem12Processor::FILE_EXT, true);
                                r.added += z.added;
                                r.same += z.same;
                                r.other += z.other;
                                r.failed += z.failed;
                            }
                            r.other = juce::jmax(0, r.other);
                            if (self != nullptr) {
                                if (r.added > 0)
                                    self->proc.rescanUser();
                                juce::String text = pfio::summary(r, "program");
                                if (programs > 0)
                                    text = juce::String(programs) + " Prophet 12 program" + (programs == 1 ? "" : "s") + " found in the .syx.\n" + text
                                           + "\nThey are under PROGRAMS (a bank's in a folder named after the file).";
                                pfio::tell(*self, "IMPORT", text);
                                self->repaint();
                            }
                        }
                        juce::MessageManager::callAsync([fc] { delete fc; });
                    });
}

void Panel::exportSyx()
{
    auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    auto name = juce::File::createLegalFileName(proc.programName().trim());
    auto start = home.getChildFile("Downloads").isDirectory() ? home.getChildFile("Downloads") : home;
    auto *fc = new juce::FileChooser("Export the program as a Prophet 12 .syx (its edit buffer)",
                                     start.getChildFile((name.isEmpty() ? juce::String("PROBLEM 12") : name) + ".syx"), "*.syx", true, false,
                                     &pfio::window(*this));
    juce::Component::SafePointer<Panel> self(this);
    Program p = proc.currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", proc.programName().substring(0, NAME_LEN - 1).toRawUTF8());
    fc->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                    [fc, self, p](const juce::FileChooser &c) {
                        auto f = c.getResult();
                        if (f != juce::File()) {
                            if (!f.hasFileExtension("syx"))
                                f = f.withFileExtension("syx");
                            auto bytes = pt::programToSysex(p, true);
                            bool ok = f.replaceWithData(bytes.data(), bytes.size());
                            if (self != nullptr)
                                pfio::tell(*self, "EXPORT", ok ? "\"" + juce::String(p.name) + "\" written for a Prophet 12:\n" + f.getFullPathName()
                                                                       + "\n\nSend it with SysEx Librarian or MIDI-OX; it lands in the edit buffer."
                                                                 : "Could not write " + f.getFullPathName());
                        }
                        juce::MessageManager::callAsync([fc] { delete fc; });
                    });
}

void Panel::tapTempo()
{
    double now = juce::Time::getMillisecondCounterHiRes();
    if (!taps.empty() && now - taps.back() > 2000.0)
        taps.clear();
    taps.push_back(now);
    if (taps.size() > 4)
        taps.erase(taps.begin());
    if (taps.size() >= 2) {
        double avg = (taps.back() - taps.front()) / (double)(taps.size() - 1);
        int bpm = juce::jlimit(30, 250, (int)std::lround(60000.0 / avg));
        proc.setValue(layer(), L_BPM, bpm);
    }
    show(S_ARP);
    tab = 1;
}

/* ------------------------------------------------------------------------------- the build --- */
void Panel::build()
{
    using juce::Point;
    int seed = 1;
    auto button = [&](float cx, float cy, std::function<void()> press, std::function<bool()> on, bool dark = false) {
        auto *b = add<Btn>(std::move(press), std::move(on), seed++, dark);
        b->setBounds(juce::Rectangle<float>(BW * 2.0f, BH * 2.6f).withCentre({cx, cy}).toNearestInt());
        return b;
    };
    auto knob = [&](float cx, float cy, float d, Knob::Target t) {
        auto *k = add<Knob>(std::move(t), seed++ * 3 + 17);
        k->setBounds(juce::Rectangle<float>(d, d).withCentre({cx, cy}).toNearestInt());
        return k;
    };
    auto sectionIs = [this](Sec s, int i = -1) { return [this, s, i] { return sec == s && (i < 0 || idx == i); }; };

    /* MODULATION, ARPEGGIATOR, AUX ENVELOPES */
    button(163, 173, [this] { show(S_MOD); }, sectionIs(S_MOD));
    button(163, 253, [this] { show(S_MOD); }, sectionIs(S_MOD));
    auto *arp = button(287, 173, [this] {
        int v = proc.value(layer(), L_ARP_ON);
        proc.setValue(layer(), L_ARP_ON, v ? 0 : 1);
        show(S_ARP);
    }, [this] { return proc.value(layer(), L_ARP_ON) != 0; });
    arp->param = [this] { return proc.lp(layer(), L_ARP_ON); };
    button(287, 253, [this] { tapTempo(); }, [this] { return proc.beatLed[layer()].load() && (proc.value(layer(), L_ARP_ON) || sec == S_ARP); });
    button(411, 173, [this] { show(S_ENV, 0); }, sectionIs(S_ENV, 0));
    button(411, 253, [this] { show(S_ENV, 1); }, sectionIs(S_ENV, 1));
    /* LFO 1-4 and their LEDs */
    for (int k = 0; k < 4; k++)
        button(535, 143 + 52.0f * (float)k, [this, k] { show(S_LFO, k); }, sectionIs(S_LFO, k));
    {
        std::vector<Point<float>> at;
        for (int k = 0; k < 4; k++)
            at.push_back({583.0f, 143.0f + 52.0f * (float)k});
        auto *l = add<Leds>(at, [this](int k) {
            float v = proc.lfoNow[layer()][k].load();
            int amt = proc.value(layer(), lfoP(k, LF_AMT));
            return amt > 0 ? juce::jmax(0.0f, v) : 0.0f;
        });
        l->setBounds(570, 125, 26, 220);
    }
    /* the display, its soft knobs and keys */
    display = add<Display>(*this);
    display->setBounds(GLASS.toNearestInt());
    for (int c = 0; c < 4; c++) {
        auto *k = add<Knob>([this, c](int d) { turnField(c, d); }, [this, c] { return fieldParam(c); }, 900 + c);
        k->setBounds(juce::Rectangle<float>(60.0f, 60.0f).withCentre({COLX[c], 106.0f}).toNearestInt());
        button(COLX[c], 364.0f, [this, c] { softKey(c); }, [this, c] {
            auto t = tabs();
            return sec != S_HOME && sec != S_LAYER && t.size() > 1 && c == tab;
        }, true);
    }
    /* BANK and PROGRAM SELECT; GLOBAL, COMPARE, WRITE, DISPLAY PROGRAM */
    {
        auto *k = add<Knob>([this](int d) { stepBank(d); }, [] { return (juce::RangedAudioParameter *)nullptr; }, 931);
        k->setBounds(juce::Rectangle<float>(62.0f, 62.0f).withCentre({1220.0f, 122.0f}).toNearestInt());
        auto *k2 = add<Knob>([this](int d) { stepProgram(d); }, [] { return (juce::RangedAudioParameter *)nullptr; }, 937);
        k2->setBounds(juce::Rectangle<float>(62.0f, 62.0f).withCentre({1220.0f, 252.0f}).toNearestInt());
    }
    button(1300, 104, [this] { show(S_GLOBAL); }, sectionIs(S_GLOBAL));
    button(1300, 168, [this] { proc.setCompare(!proc.compare); }, [this] { return proc.compare; });
    button(1300, 232, [this] { writeDialog(); }, [] { return false; });
    button(1300, 296, [this] { show(S_HOME); }, sectionIs(S_HOME), true);
    /* the voice LEDs: A 1-6, B 7-12 */
    {
        std::vector<Point<float>> at;
        for (int i = 0; i < 12; i++)
            at.push_back({1436.0f + 34.0f * (float)(i % 6), i < 6 ? 236.0f : 282.0f});
        auto *l = add<Leds>(at, [this](int i) { return proc.voiceLevel[i].load(); });
        l->setBounds(1420, 222, 210, 76);
    }
    /* UNISON, GLIDE, HOLD */
    auto *uni = button(132, 470, [this] {
        proc.setValue(layer(), L_UNISON, proc.value(layer(), L_UNISON) ? 0 : 1);
        show(S_UNI);
    }, [this] { return proc.value(layer(), L_UNISON) != 0; });
    uni->param = [this] { return proc.lp(layer(), L_UNISON); };
    auto *gl = button(132, 548, [this] {
        proc.setValue(layer(), L_GLIDE, proc.value(layer(), L_GLIDE) ? 0 : 1);
        show(S_GLIDE);
    }, [this] { return proc.value(layer(), L_GLIDE) != 0; });
    gl->param = [this] { return proc.lp(layer(), L_GLIDE); };
    button(132, 626, [this] { proc.command(Problem12Processor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); });
    /* OSCILLATORS 1-4 */
    for (int o = 0; o < 4; o++)
        button(272, 461 + 60.0f * (float)o, [this, o] { show(S_OSC, o); }, sectionIs(S_OSC, o));
    /* the SELECTs */
    button(463, 488, [this] { show(S_CHAR); }, sectionIs(S_CHAR));
    button(646, 452, [this] { show(S_LPF); }, sectionIs(S_LPF));
    button(848, 452, [this] { show(S_HPF); }, sectionIs(S_HPF));
    button(1030, 488, [this] { show(S_AMP); }, sectionIs(S_AMP));
    button(1192, 488, [this] { show(S_FB); }, sectionIs(S_FB));
    for (int d = 0; d < 4; d++)
        button(1358, 461 + 60.0f * (float)d, [this, d] { show(S_DLY, d); }, sectionIs(S_DLY, d));
    /* the filters' knobs */
    knob(646, 532, 70, [this] { return proc.lp(layer(), L_CUTOFF); });
    knob(646, 632, 60, [this] { return proc.lp(layer(), L_RESO); });
    knob(848, 532, 70, [this] { return proc.lp(layer(), L_HPF_CUT); });
    knob(848, 632, 60, [this] { return proc.lp(layer(), L_HPF_RES); });
    /* EDIT LAYER B, SPLIT, STACK */
    button(1012, 626, [this] {
        proc.editLayer = proc.editLayer.load() ? 0 : 1;
        if (sec == S_HOME)
            show(S_LAYER);
    }, [this] { return proc.editLayer.load() == 1; });
    auto *sp = button(1108, 626, [this] {
        proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_SPLIT ? LM_SINGLE : LM_SPLIT);
        show(S_LAYER);
    }, [this] { return proc.progValue(G_LAYER_MODE) == LM_SPLIT; });
    sp->param = [this] { return proc.pp(G_LAYER_MODE); };
    auto *st = button(1204, 626, [this] {
        proc.setProgValue(G_LAYER_MODE, proc.progValue(G_LAYER_MODE) == LM_STACK ? LM_SINGLE : LM_STACK);
        show(S_LAYER);
    }, [this] { return proc.progValue(G_LAYER_MODE) == LM_STACK; });
    st->param = [this] { return proc.pp(G_LAYER_MODE); };
    /* the way to FADERS & KNOBS: a dark button over the name */
    button(1424, 46, [this] { setView(1); }, [] { return false; }, true);
    /* DISTORTION and VOLUME */
    knob(1530, 498, 74, [this] { return proc.lp(layer(), L_DIST); });
    knob(1530, 640, 74, [this] { return proc.apvts.getParameter("volume"); });
}

std::vector<szoom::Section> Panel::zoomSections()
{
    /* the display (its soft knobs and keys with it): a click on DISPLAY under it */
    std::vector<szoom::Section> v;
    auto f = font(Face::title, 13.0f);
    v.push_back({BEZEL.expanded(4.0f), szoom::tabFor("DISPLAY", f, BEZEL.getCentreX() - 34.0f, BEZEL.getBottom() + 6.0f, 18.0f)});
    return v;
}

/* --------------------------------------------------------------------------- the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    if (view() == 1)
        paintOverview(g, sc);
    else
        paintDesk(g, sc);
}

/* PHONE: beside FADERS & KNOBS VIEW on the desktop module, above the auxiliary envelopes in the other view */
void Panel::placePhone()
{
    if (phone != nullptr)
        phone->setBounds(view() == 1 ? juce::Rectangle<int>(1542, 12, 96, 24) : juce::Rectangle<int>(1290, 34, 96, 24));
}

void Panel::setView(int v)
{
    v = juce::jlimit(0, 1, v);
    proc.uiView = v;
    deskPage.setVisible(v == 0);
    overPage.setVisible(v == 1);
    placePhone();
    backgroundScale = 0.0f;
    background = juce::Image();
    if (onViewChanged)
        onViewChanged(v);
    repaint();
}

void Panel::touch(const juce::String &name, std::function<juce::String()> value)
{
    touchName = name;
    touchValue = std::move(value);
    touchMs = juce::Time::getMillisecondCounter();
}

void Panel::paintDesk(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float px = 1.0f / jmax(0.25f, sc);
    auto all = Rectangle<float>(0.0f, 0.0f, (float)W, (float)H);
    g.fillAll(Colour(0xff111111));
    auto metal = all.withTrimmedLeft(46.0f).withTrimmedRight(46.0f);
    drawPanelFace(g, metal, sc);
    drawLampReflection(g, metal, px);
    /* the wear first, the print over it (the print is under the clear coat, worn with it) */
    std::vector<Point<float>> played{{COLX[0], 106}, {COLX[1], 106}, {COLX[2], 106}, {COLX[3], 106}, {646, 532}, {1220, 252}, {1530, 640}};
    std::vector<Rectangle<float>> keep{BEZEL, {1390, 80, 240, 100}};
    drawWear(g, metal, px, played, keep);
    drawWood(g, {0.0f, 0.0f, 46.0f, (float)H}, 11, true);
    drawWood(g, {(float)W - 46.0f, 0.0f, 46.0f, (float)H}, 23, false);
    drawPanelEdge(g, metal);

    /* the rear's connectors, printed along the top edge */
    {
        struct Lb { float x; const char *t; };
        static const Lb top[] = {{150, "Headphones"}, {262, "Left"}, {322, "Right"}, {378, "Left"}, {434, "Right"}, {512, "Off / On"},
                                 {620, "Power"},      {738, "MIDI Thru"}, {818, "MIDI Out"}, {898, "MIDI In"}, {990, "Pedal 2"}, {1066, "Pedal 1"},
                                 {1146, "Sustain"},   {1232, "USB"}};
        for (auto &l : top)
            drawLegend(g, l.t, {l.x - 50.0f, 14.0f, 100.0f, 16.0f}, 11.0f, Justification::centred, col::legend.withAlpha(0.86f));
        drawLegend(g, "Main / A Outputs", {242.0f, 30.0f, 100.0f, 14.0f}, 10.5f, Justification::centred, col::legend.withAlpha(0.86f));
        drawLegend(g, "B Outputs", {356.0f, 30.0f, 100.0f, 14.0f}, 10.5f, Justification::centred, col::legend.withAlpha(0.86f));
    }
    /* the upper row's group names, standing up */
    drawVerticalTitle(g, "MODULATION", {110.0f, 213.0f}, 17.0f, col::legend);
    drawVerticalTitle(g, "ARPEGGIATOR", {234.0f, 213.0f}, 17.0f, col::legend);
    drawVerticalTitle(g, "AUX ENVELOPES", {358.0f, 213.0f}, 16.0f, col::legend);
    drawVerticalTitle(g, "LFO", {490.0f, 222.0f}, 17.0f, col::legend);
    auto under = [&](float cx, float cy, const String &t, float size = 12.5f) {
        drawLegend(g, t, {cx - 60.0f, cy + 15.0f, 120.0f, 30.0f}, size, Justification::centredTop);
    };
    under(163, 173, "Assign Mod\nSource");
    under(163, 253, "Assign Mod\nDestination");
    under(287, 173, "Arpeggiator");
    under(287, 253, "Tap Tempo");
    under(411, 173, "Envelope 3");
    under(411, 253, "Envelope 4");
    for (int k = 0; k < 4; k++)
        drawLegend(g, String(k + 1), {496.0f, 143.0f + 52.0f * (float)k - 9.0f, 14.0f, 18.0f}, 13.0f);
    /* the display's window */
    drawDisplayBezel(g, BEZEL, GLASS);
    for (int c = 0; c < 4; c++) {                         /* the soft keys' leaders, as printed under the glass */
        float x0 = GLASS.getX() + GLASS.getWidth() * (0.06f + 0.25f * (float)c), x1 = COLX[c];
        g.setColour(col::legend.withAlpha(0.75f));
        g.drawLine(x0 + 26.0f, GLASS.getBottom() + 7.0f, x1 + 10.0f, 350.0f, 1.2f);
    }
    drawLegend(g, "DISPLAY", {BEZEL.getCentreX() - 60.0f, BEZEL.getBottom() + 6.0f, 120.0f, 18.0f}, 11.5f, Justification::centred, col::dim);
    /* BANK and PROGRAM SELECT, the program buttons */
    under(1220, 140, "Bank\nSelect");
    under(1220, 270, "Program\nSelect");
    under(1300, 104, "Global");
    under(1300, 168, "Compare");
    under(1300, 232, "Write");
    under(1300, 296, "Display\nProgram");
    /* the name: PROBLEM, and a big 12 lit from behind (red light through the cut-out digits) */
    {
        g.setFont(font(Face::logo, 27.0f).withExtraKerningFactor(0.16f));
        auto pr = Rectangle<float>(1398.0f, 80.0f, 230.0f, 32.0f);
        g.setColour(Colours::black.withAlpha(0.35f));
        g.drawText("PROBLEM", pr.translated(-1.0f, 2.0f), Justification::centredLeft, false);
        g.setColour(Colour(0xfff2f1ed));
        g.drawText("PROBLEM", pr, Justification::centredLeft, false);
        GlyphArrangement ga;
        ga.addLineOfText(font(Face::logo, 104.0f).withExtraKerningFactor(-0.02f), "12", 0.0f, 0.0f);
        Path tp;
        ga.createPath(tp);
        auto tb = tp.getBounds();
        tp.applyTransform(AffineTransform::translation(1398.0f - tb.getX(), 112.0f - tb.getY()).followedBy(
            AffineTransform::scale(1.0f, 0.86f, 1398.0f, 112.0f)));
        auto tr = tp.getBounds();
        for (int i = 8; i >= 1; i--) {
            g.setColour(Colour(0xffff2418).withAlpha(0.045f));
            g.strokePath(tp, PathStrokeType((float)i * 3.2f));
        }
        g.setGradientFill(ColourGradient(Colour(0xffff8a64), tr.getX(), tr.getY(), Colour(0xffcc1208), tr.getRight(), tr.getBottom(), false));
        g.fillPath(tp);
        g.setColour(Colour(0xfffbe4da).withAlpha(0.85f));
        g.strokePath(tp, PathStrokeType(1.6f));
        g.setColour(Colours::white.withAlpha(0.22f));      /* (the lamp on the diffuser's top) */
        g.fillRect(tr.withHeight(tr.getHeight() * 0.18f).reduced(6.0f, 0.0f).withY(tr.getY() + 4.0f).withHeight(2.0f));
    }
    drawLegend(g, "Faders & Knobs View", {1456.0f, 37.0f, 180.0f, 18.0f}, 12.5f, Justification::centredLeft);
    /* the voice LEDs' numbers */
    drawLegend(g, "A", {1404.0f, 227.0f, 16.0f, 18.0f}, 14.0f);
    drawLegend(g, "B", {1404.0f, 273.0f, 16.0f, 18.0f}, 14.0f);
    for (int i = 0; i < 12; i++)
        drawLegend(g, String(i + 1), {1436.0f + 34.0f * (float)(i % 6) - 14.0f, (i < 6 ? 236.0f : 282.0f) - 25.0f, 28.0f, 14.0f}, 11.5f);

    /* the lower row */
    under(132, 470, "Unison");
    under(132, 548, "Glide");
    under(132, 626, "Hold");
    for (auto &f : FRAMES)
        drawFrame(g, {f.x, f.y, f.w, f.h}, f.title, f.arrow);
    /* the oscillators' ring: each modulates the one above, 1 the last */
    for (int o = 0; o < 4; o++)
        drawLegend(g, String(o + 1), {236.0f, 461.0f + 60.0f * (float)o - 9.0f, 14.0f, 18.0f}, 13.0f);
    g.setColour(col::legend);
    for (int o = 0; o < 3; o++) {
        Path a;
        float y0 = 461.0f + 60.0f * (float)(o + 1) - 15.0f, y1 = 461.0f + 60.0f * (float)o + 15.0f;
        a.addArrow({272.0f, y0, 272.0f, y1}, 1.6f, 8.0f, 6.0f);
        g.fillPath(a);
    }
    {
        Path ring;
        ring.startNewSubPath(298.0f, 461.0f);
        ring.lineTo(322.0f, 461.0f);
        ring.lineTo(322.0f, 641.0f);
        ring.lineTo(304.0f, 641.0f);
        g.strokePath(ring, PathStrokeType(1.6f));
        Path ah;
        ah.addTriangle(298.0f, 641.0f, 306.0f, 636.0f, 306.0f, 646.0f);
        g.fillPath(ah);
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(MathConstants<float>::halfPi, 340.0f, 551.0f));
        g.setFont(font(Face::label, 12.0f));
        g.drawText("FM / AM / Sync", Rectangle<float>(140.0f, 16.0f).withCentre({340.0f, 551.0f}), Justification::centred, false);
    }
    under(463, 488, "Select");
    under(646, 452, "Select");
    under(848, 452, "Select");
    under(1030, 488, "Select");
    under(1192, 488, "Select");
    for (int d = 0; d < 4; d++)
        drawLegend(g, String(d + 1), {1322.0f, 461.0f + 60.0f * (float)d - 9.0f, 14.0f, 18.0f}, 13.0f);
    /* the knobs' scales and names */
    drawKnobScale(g, Rectangle<float>(80.0f, 80.0f).withCentre({646.0f, 532.0f}), false);
    drawKnobScale(g, Rectangle<float>(70.0f, 70.0f).withCentre({646.0f, 632.0f}), false);
    drawKnobScale(g, Rectangle<float>(80.0f, 80.0f).withCentre({848.0f, 532.0f}), false);
    drawKnobScale(g, Rectangle<float>(70.0f, 70.0f).withCentre({848.0f, 632.0f}), false);
    drawLegend(g, "Frequency", {586.0f, 575.0f, 120.0f, 16.0f}, 12.5f);
    drawLegend(g, "Resonance", {586.0f, 670.0f, 120.0f, 16.0f}, 12.5f);
    drawLegend(g, "Frequency", {788.0f, 575.0f, 120.0f, 16.0f}, 12.5f);
    drawLegend(g, "Resonance", {788.0f, 670.0f, 120.0f, 16.0f}, 12.5f);
    drawKnobScale(g, Rectangle<float>(86.0f, 86.0f).withCentre({1530.0f, 498.0f}), false);
    drawKnobScale(g, Rectangle<float>(86.0f, 86.0f).withCentre({1530.0f, 640.0f}), false);
    drawLegend(g, "Distortion", {1470.0f, 548.0f, 120.0f, 16.0f}, 13.0f);
    {
        Path tri;                                         /* (the red mark: what the distortion feeds) */
        tri.addTriangle(1524.0f, 570.0f, 1536.0f, 570.0f, 1530.0f, 579.0f);
        g.setColour(col::redPrint);
        g.fillPath(tri);
    }
    drawLegend(g, "Volume", {1470.0f, 690.0f, 120.0f, 16.0f}, 13.0f);
    under(1012, 626, "Edit Layer B\nHold: A + B", 12.0f);
    under(1108, 626, "Split\nA | B", 12.0f);
    under(1204, 626, "Stack\nA + B", 12.0f);
    /* the maker */
    drawTag(g, {206.0f, 700.0f, 300.0f, 50.0f});
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
}

#include "Overview.inc"

/* ============================================================================== the editor === */
Problem12Editor::Problem12Editor(Problem12Processor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, Problem12Panel::W, Problem12Panel::H);
    zoom.setSections(panel.view() == 0 ? Problem12Panel::zoomSections() : std::vector<szoom::Section>{});
    panel.onViewChanged = [this](int v) { zoom.setSections(v == 0 ? Problem12Panel::zoomSections() : std::vector<szoom::Section>{}); };
    const double W = Problem12Panel::W, H = Problem12Panel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.45, 1.6, fit);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.45), (int)(H * 0.45), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("PROBLEM 12", juce::jmin(fit, 1.0));
    s = juce::jlimit(0.45, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    addAndMakeVisible(help);
    help.place(0.94f, 0.056f, 0.014f);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip();
        return f;
    });
}

void Problem12Editor::resized()
{
    help.place(0.94f, 0.056f, 0.014f);
    float s = (float)getWidth() / (float)Problem12Panel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("PROBLEM 12", (double)s);
}
