/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* The editor: the Prophet 12 desktop module's front panel, drawn at 1700 x 760 and scaled to the window (drag the
 * corner). As on the desktop module, the sections' SELECT buttons (OSCILLATORS 1-4, CHARACTER, the filters, AMPLIFIER,
 * FEEDBACK, DELAY 1-4, LFO 1-4, ENVELOPE 3 and 4, the modulation, the arpeggiator, UNISON, GLIDE, GLOBAL, the layers)
 * bring their parameters to the display: four at a time, under the four soft knobs above it, the soft keys below it
 * turning the pages. The display draws what it shows: the oscillator's cycle as it is, the filters' curves, the
 * envelopes, the delays' taps, the LFO moving, the matrix's sixteen slots.
 *
 * With the mouse: a value on the display drags up and down (SHIFT: finer), the wheel steps it, a double click sets
 * it back, a click on a name opens the list; the program's name opens the programs. A right click on any knob, on a
 * soft knob or on a value: the host's own menu for that parameter (MIDI learn, automation). The display zooms to the
 * whole window: a click on DISPLAY under it.
 *
 * FADERS & KNOBS (the button at the top right): a second view, the panel of the Prophet 12 keyboard and more: every
 * parameter that matters in a DAW on a knob or a fader of its own, all four oscillators and delays at once, the
 * envelopes on faders, the LFO, ENVELOPE 3/4 and the mod slot chosen with a button. Its display shows the program and
 * what was touched last; a click on a knob with a list (a shape, a destination) opens the list. DESKTOP VIEW: back. */
#pragma once
#include "TipsText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "SectionZoom.h"

class Problem12Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1700, H = 760;
    explicit Problem12Panel(Problem12Processor &);
    std::unique_ptr<juce::Component> phone;      /* PHONE: the phone remote's QR code (both views) */
    void placePhone();
    ~Problem12Panel() override;
    void paint(juce::Graphics &) override;

    Problem12Processor &proc;
    szoom::Sharp sharp;
    static std::vector<szoom::Section> zoomSections();
    int layer() const { return proc.editLayer.load(); }

    /* what the display shows: a section (and which of its four), a page of it */
    enum Sec { S_HOME, S_OSC, S_CHAR, S_LPF, S_HPF, S_AMP, S_FB, S_DLY, S_LFO, S_ENV, S_MOD, S_ARP, S_UNI, S_GLIDE, S_GLOBAL, S_LAYER };
    enum Graphic { G_NONE, G_HOME, G_WAVE, G_RING, G_CHAR, G_LPF, G_HPF, G_ENV, G_FB, G_DELAY, G_LFO, G_MATRIX, G_ARP, G_UNI, G_LAYER };
    struct Field {
        juce::String label;
        std::function<juce::RangedAudioParameter *()> param;   /* (for the host's menu; may be none) */
        std::function<int()> get;
        std::function<void(int)> set;
        int lo = 0, hi = 127;
        std::function<juce::String(int)> text;
        bool list = false;                       /* a choice: a click opens its list */
        bool valid() const { return (bool)get; }
    };
    struct Tab {
        juce::String name;
        Field f[4];
        Graphic graphic = G_NONE;
        int envBase = -1;                        /* (G_ENV: the envelope's DELAY parameter) */
    };
    Sec sec = S_HOME;
    int idx = 0, tab = 0, modSlot = 0;
    std::vector<Tab> tabs() const;
    void show(Sec s, int i = 0);
    void turnField(int column, int delta);       /* a soft knob */
    void softKey(int k);
    juce::String softKeyName(int k) const;
    juce::RangedAudioParameter *fieldParam(int column) const;
    void fieldMenu(int column, juce::Rectangle<int> screen);
    void programMenu(juce::Rectangle<int> screen);
    void stepProgram(int d);
    void stepBank(int d);
    void writeDialog();
    void importPrograms();                       /* Import...: our programs, zips of them, Prophet 12 .syx files */
    void exportSyx();                            /* Export .syx: the program for a Prophet 12 (its edit buffer) */
    void tapTempo();
    juce::Component *display = nullptr;
    std::vector<double> taps;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

    /* the views */
    int view() const { return proc.uiView.load(); }
    void setView(int v);
    std::function<void(int)> onViewChanged;
    /* FADERS & KNOBS: the LFO and the aux envelope chosen; what was touched last (its name, its value now) */
    int ovLfo = 0, ovEnv = 0;
    juce::String touchName;
    std::function<juce::String()> touchValue;
    juce::uint32 touchMs = 0;
    void touch(const juce::String &name, std::function<juce::String()> value);
    juce::String layerText(int p, int v) const { return layerField(p, {}).text(v); }
    struct Print {                               /* (what the FADERS & KNOBS view prints round its controls) */
        enum Kind { LEGEND, SCALE, SCALE_BI, SLOT, BAR, HEADER } kind;
        juce::Rectangle<float> r;
        juce::String text;
        float size = 11.0f;
    };

private:
    void timerCallback() override;
    void build();
    void buildOverview();
    void paintBackground(juce::Graphics &, float sc);
    void paintDesk(juce::Graphics &, float sc);
    void paintOverview(juce::Graphics &, float sc);
    Field layerField(int p, const juce::String &label) const;
    Field progField(int p, const juce::String &label) const;
    Field globalField(const char *id, const juce::String &label) const;

    p12ui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    template <class T, class... A> T *add(A &&...a);
    struct Page : juce::Component {
        Page() { setInterceptsMouseClicks(false, true); }
    };
    Page deskPage, overPage;
    juce::Component *target = nullptr;           /* (where add() puts what it makes) */
    std::vector<Print> ovPrint;
};

class Problem12Editor : public juce::AudioProcessorEditor
{
public:
    explicit Problem12Editor(Problem12Processor &);
    void resized() override;
    bool sized = false;

private:
    Problem12Processor &proc;
    juce::SharedResourcePointer<p12ui::UiResources> resources;
    Problem12Panel panel;
    szoom::Driver zoom{*this, panel, (float)Problem12Panel::W, (float)Problem12Panel::H, p12ui::col::legend, p12ui::col::red, &panel.sharp};
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "problem-12", kTips };
    swtd::HelpButton help { "problem-12" };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Problem12Editor)
};
