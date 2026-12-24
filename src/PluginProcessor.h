/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12 as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h), both
 * layers' parameters for the host (automation, saved with the project), the factory programs and the user's own as
 * the host's programs, MIDI in (notes, velocity, pressure, pitch bend, mod wheel, breath, foot, expression, sustain,
 * the touch sliders as CCs, CC 74 around the LPF knob), the host's tempo and position for the clocks. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../common/SwtdSlide.h"
#include <atomic>
#include "../common/SwtdGlide.h"
#include "Engine.h"
#include "SwtdMidiLearn.h"
#include "Presets.h"
#include "SwtdRemote.h"
#include "ui/Render.h"

class Problem12Processor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    Problem12Processor();
    ~Problem12Processor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PROBLEM 12"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    /* A VST3 host (Cubase, FL Studio) sizes its program parameter when the plugin opens: a patch saved later lay past
     * that size. The VST3 host is told a fixed number of slots instead; the slots past the real patches are empty. */
    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return pt::NFACTORY + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the parameters: a layer's ("a_cutoff", "b_cutoff"), the program's, the plugin's */
    static juce::String layerId(int layer, int p) { return juce::String(layer ? "b_" : "a_") + pt::LAYER[p].id; }
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *lp(int layer, int p) const { return lparam[layer][p]; }
    juce::RangedAudioParameter *pp(int p) const { return pparam[p]; }
    int value(int layer, int p) const;          /* a layer's parameter now (its integer) */
    int progValue(int p) const;
    void setValue(int layer, int p, int v);     /* (from the editor: a gesture, the host told) */
    void setProgValue(int p, int v);

    /* the panel's commands to the engine (any thread; done at the next block) */
    enum Cmd { C_HOLD, C_PANIC, C_COPY_AB, C_COPY_BA, C_SWAP };
    void command(Cmd c, int a = 0);

    /* what the engine shows (the voice LEDs, the LFO LEDs, TAP TEMPO) */
    std::atomic<float> voiceLevel[pt::MAXV] = {};
    std::atomic<int> voiceLayer[pt::MAXV] = {};
    std::atomic<bool> beatLed[2] = {};
    std::atomic<float> bpmNow{120.0f};
    std::atomic<float> lfoNow[2][4] = {};
    std::atomic<bool> holdNow{false};
    std::atomic<float> outLevel{0.0f};
    juce::MidiKeyboardState keyboardState;
    juce::MidiMessageCollector uiMidi;
    std::atomic<float> uiScale{0.9f};
    std::atomic<bool> mpeOn{false};              /* MPE: each note its own bend, pressure and slide (saved with the project) */
    swtd::MpeSlide mpeSlide;                     /* MPE slide: UP ONLY / AROUND KNOB / OFF, its depth (saved with the project) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    std::atomic<bool> uiScaleSet{false};
    std::atomic<int> uiView{0};
    juce::SharedResourcePointer<rvart::Keeper> renderedParts;   /* (the editor's rendered knobs: kept while an instance lives) */                 /* the editor's view: 0 the desktop module, 1 FADERS & KNOBS */
    std::atomic<int> editLayer{0};              /* EDIT LAYER B: the panel shows layer B */

    juce::String programName() const;
    void setProgramName(const juce::String &);

    /* the user's programs (WRITE): files in Documents/PROBLEM 12/Programs, after the factory ones; those in a folder
     * there (an imported bank) keep its name as their group */
    std::vector<pt::Program> userPrograms;
    std::vector<juce::String> userGroup;
    static juce::File programFolder();
    static constexpr const char *FILE_EXT = ".problem12";
    void loadUserPrograms();
    void keepLegacyBank();
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPrograms();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int writeProgram(const juce::String &name);
    pt::Program currentProgram() const;
    bool compare = false;
    void setCompare(bool on);

private:
    pt::Engine engine;
    juce::RangedAudioParameter *lparam[2][pt::NLAYER] = {};
    juce::RangedAudioParameter *pparam[pt::NPROGRAM] = {};
    int16_t sentL[2][pt::NLAYER] = {}, sentP[pt::NPROGRAM] = {};
    swtd::Glide glide;                       /* knobs on their way: no steps, no clicks (layer A, layer B, the program) */
    int sentVoices = -1, sentQuality = -1;
    int program = 0;
    float lastGain = -1.0f;

    mutable juce::SpinLock progLock;
    pt::Program pending, live;
    std::atomic<bool> pendingSet{false};
    pt::Program editKept;

    struct Command {
        int c, a;
    };
    juce::AbstractFifo fifo{256};
    std::array<Command, 256> cmds;

    void handleMidi(const juce::MidiMessage &m);
    void applyProgram(const pt::Program &p, bool toHost);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
public:
    static void programToXml(const pt::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, pt::Program &p);

    /* the phone remote (swtd-remote/): layer A's main knobs, the programs, HOLD and PANIC from a phone on the Wi-Fi.
     * Declared last: made after everything it reaches, gone before it. */
    swtd::remote::Remote remote{"PROBLEM 12", juce::Colour(0xffe8382f), this};

private:
    void setupRemote();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Problem12Processor)
};
