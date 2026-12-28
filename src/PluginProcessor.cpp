/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id.endsWith("fenv_amt"); }

using namespace pt;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout Problem12Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int l = 0; l < 2; l++) {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(l ? "layerB" : "layerA", l ? "Layer B" : "Layer A", " | ");
        for (int p = 0; p < NLAYER; p++) {
            const ParamDef &d = LAYER[p];
            juce::String name = juce::String(l ? "B " : "A ") + d.name;
            group->addChild(std::make_unique<juce::AudioParameterInt>(
                juce::ParameterID{layerId(l, p), 1}, name, d.lo, d.hi, d.def,
                juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                    char t[32];
                    paramText(p, v, t, sizeof t);
                    return juce::String(t);
                })));
        }
        layout.add(std::move(group));
    }
    for (int p = 0; p < NPROGRAM; p++) {
        const ParamDef &d = PROGRAM[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                const ParamDef &q = PROGRAM[p];
                if (q.kind == K_CHOICE)
                    return juce::String(q.choice[juce::jlimit(q.lo, q.hi, v)]);
                static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
                return juce::String(N[v % 12]) + juce::String(v / 12 - 2);
            })));
    }
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"voices", 1}, "Voices",
                                                            juce::StringArray{"6 Voices", "12 Voices"}, 1));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"host_sync", 1}, "Host Sync", true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"quality", 1}, "Quality",
                                                            juce::StringArray{"ECO (1x)", "HIGH (2x)"}, 1));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"transpose", 1}, "Transpose", -2, 2, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"volume", 1}, "Master Volume", juce::NormalisableRange<float>(0.0f, 1.0f), 0.7f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return v <= 0.0001f ? juce::String("-inf") : juce::String(20.0f * std::log10(v * v * 2.0f), 1) + " dB";
        })));
    return layout;
}

Problem12Processor::Problem12Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PROBLEM12", createLayout())
{
    for (int l = 0; l < 2; l++)
        for (int p = 0; p < NLAYER; p++)
            lparam[l][p] = apvts.getParameter(layerId(l, p));
    for (int p = 0; p < NPROGRAM; p++)
        pparam[p] = apvts.getParameter(PROGRAM[p].id);
    keepLegacyBank();
    loadUserPrograms();
    live = FACTORY[0];
    applyProgram(FACTORY[0], true);
    setupRemote();
}

/* the phone remote: what a phone on the Wi-Fi gets (layer A), the programs, HOLD and PANIC */
void Problem12Processor::setupRemote()
{
    using K = swtd::remote::Kind;
    auto a = [](const char *id) { return juce::String("a_") + id; };
    for (auto [id, label] : {std::pair{"cutoff", "Cutoff"}, {"reso", "Resonance"}, {"fenv_amt", "Env Amount"}, {"keyamt", "Key Amount"},
                             {"hpf_cut", "HPF"}, {"drive", "Drive"}})
        remote.addParam(a(id), label, "FILTER");
    for (auto [id, label] : {std::pair{"fatt", "F Attack"}, {"fdec", "F Decay"}, {"fsus", "F Sustain"}, {"frel", "F Release"},
                             {"aatt", "A Attack"}, {"adec", "A Decay"}, {"asus", "A Sustain"}, {"arel", "A Release"}})
        remote.addParam(a(id), label, "ENVELOPES");
    for (auto [id, label] : {std::pair{"girth", "Girth"}, {"air", "Air"}, {"hack", "Hack"}, {"decimate", "Decimation"},
                             {"fb_amt", "Feedback"}, {"dist", "Distortion"}, {"slop", "Slop"}, {"vcm", "VCM"}, {"sub", "Sub Octave"}})
        remote.addParam(a(id), label, "CHARACTER");
    remote.addParam(a("arp_on"), "Arp", "PERFORM", K::toggle);
    remote.addParam(a("unison"), "Unison", "PERFORM", K::toggle);
    remote.addParam(a("glide"), "Glide", "PERFORM", K::toggle);
    remote.addParam(a("arp_mode"), "Arp Mode", "PERFORM", K::choice);
    remote.addParam(a("uni_detune"), "Detune", "PERFORM");
    remote.addParam(a("layer_vol"), "Volume", "PERFORM");
    remote.addAction("hold", "Hold", "PERFORM", [this] { command(C_HOLD, holdNow.load() ? 0 : 1); }, K::pad);
    remote.addAction("panic", "Panic", "PERFORM", [this] { command(C_PANIC); }, K::pad);
    remote.setLitGetter("hold", [this] { return holdNow.load(); });
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}

int Problem12Processor::value(int l, int p) const { return (int)std::lround(lparam[l][p]->convertFrom0to1(lparam[l][p]->getValue())); }
int Problem12Processor::progValue(int p) const { return (int)std::lround(pparam[p]->convertFrom0to1(pparam[p]->getValue())); }
void Problem12Processor::setValue(int l, int p, int v)
{
    auto *q = lparam[l][p];
    v = juce::jlimit(LAYER[p].lo, LAYER[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}
void Problem12Processor::setProgValue(int p, int v)
{
    auto *q = pparam[p];
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)juce::jlimit(PROGRAM[p].lo, PROGRAM[p].hi, v)));
    swtd::gestureEnd(q);
}

void Problem12Processor::command(Cmd c, int a)
{
    /* the layer tools act on the parameters (the host hears of them); the rest at the next block */
    if (c == C_COPY_AB || c == C_COPY_BA || c == C_SWAP) {
        for (int i = 0; i < NLAYER; i++) {
            int va = value(0, i), vb = value(1, i);
            if (c == C_COPY_AB)
                setValue(1, i, va);
            else if (c == C_COPY_BA)
                setValue(0, i, vb);
            else {
                setValue(0, i, vb);
                setValue(1, i, va);
            }
        }
        return;
    }
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, a};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, a};
    fifo.finishedWrite(n1 + n2);
}

/* ------------------------------------------------------------------------------- programs --- */
void Problem12Processor::applyProgram(const Program &p, bool toHost)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    if (toHost) {
        for (int l = 0; l < 2; l++)
            for (int i = 0; i < NLAYER; i++) {
                auto *q = lparam[l][i];
                q->setValueNotifyingHost(q->convertTo0to1((float)p.layer[l][i]));
            }
        for (int i = 0; i < NPROGRAM; i++)
            if (i != G_EDIT_B)
                pparam[i]->setValueNotifyingHost(pparam[i]->convertTo0to1((float)p.prog[i]));
    }
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

void Problem12Processor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    program = index;
    compare = false;
    applyProgram(index < NFACTORY ? FACTORY[index] : userPrograms[(size_t)(index - NFACTORY)], true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String Problem12Processor::getProgramName(int index)
{
    if (index >= 0 && index < NFACTORY)
        return juce::String(FACTORY[index].name);
    if (index >= NFACTORY && index < programCount())
        return juce::String(userPrograms[(size_t)(index - NFACTORY)].name);
    return {};
}

juce::String Problem12Processor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void Problem12Processor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}

Program Problem12Processor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < NLAYER; i++)
            p.layer[l][i] = (int16_t)value(l, i);
    for (int i = 0; i < NPROGRAM; i++)
        p.prog[i] = (int16_t)progValue(i);
    return p;
}

void Problem12Processor::setCompare(bool on)
{
    if (on == compare)
        return;
    if (on) {
        editKept = currentProgram();
        compare = true;
        applyProgram(program < NFACTORY ? FACTORY[program] : userPrograms[(size_t)(program - NFACTORY)], true);
    } else {
        compare = false;
        applyProgram(editKept, true);
    }
}

juce::File Problem12Processor::programFolder()
{
    return swtd::folder::of("PROBLEM 12").getChildFile("Programs");
}

void Problem12Processor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    swtd::reach::mark(x);
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < NLAYER; i++)
            x.setAttribute(layerId(l, i), (int)p.layer[l][i]);
    for (int i = 0; i < NPROGRAM; i++)
        x.setAttribute(PROGRAM[i].id, (int)p.prog[i]);
}

bool Problem12Processor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < NLAYER; i++)
            p.layer[l][i] = (int16_t)juce::jlimit(LAYER[i].lo, LAYER[i].hi, x.getIntAttribute(layerId(l, i), LAYER[i].def));
    for (int i = 0; i < NPROGRAM; i++)
        p.prog[i] = (int16_t)juce::jlimit(PROGRAM[i].lo, PROGRAM[i].hi, x.getIntAttribute(PROGRAM[i].id, PROGRAM[i].def));
    return true;
}

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had PROBLEM 12 before keeps the rest,
 * written once as their own programs into Programs/Legacy (new players start without it). Their own programs are
 * never touched. */
void Problem12Processor::keepLegacyBank()
{
    bool usedBefore = winsize::file("PROBLEM 12").existsAsFile() || swtd::folder::of("PROBLEM 12").isDirectory();
    if (!welcome::firstRun("PROBLEM 12", usedBefore))
        return;
    auto folder = programFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    for (int i = 0; i < NLEGACY; i++) {
        juce::XmlElement x("PROBLEM12PROGRAM");
        programToXml(LEGACY[i], x);
        auto f = folder.getChildFile(juce::String(i + 1).paddedLeft('0', 3) + " "
                                     + juce::File::createLegalFileName(juce::String(LEGACY[i].name)) + ".problem12");
        if (!f.existsAsFile())
            x.writeTo(f);
    }
}

void Problem12Processor::loadUserPrograms()
{
    userPrograms.clear();
    userGroup.clear();
    auto folder = programFolder();
    auto load = [&](const juce::File &f, const juce::String &group) {
            if (auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount))
                if (xml->hasTagName("PROBLEM12PROGRAM")) {
                    Program p;
                    if (programFromXml(*xml, p)) {
                        userPrograms.push_back(p);
                        userGroup.push_back(group);
                    }
                }
    };
    /* the user's own first, then every subfolder (imported banks, the player's categories, any depth), Legacy last */
    for (auto &e : swtd::presets::scan(folder, juce::String("*") + FILE_EXT))
        load(e.file, e.category);
}

int Problem12Processor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("PROBLEM12PROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + FILE_EXT)))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean && userGroup[i].isEmpty()) {
            program = NFACTORY + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ------------------------------------------------------------------------------- the block --- */
bool Problem12Processor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Problem12Processor::prepareToPlay(double sampleRate, int)
{
    std::vector<juce::RangedAudioParameter *> all(&lparam[0][0], &lparam[0][0] + 2 * NLAYER);
    all.insert(all.end(), std::begin(pparam), std::end(pparam));
    glide.prepare(sampleRate, all);
    uiMidi.reset(sampleRate);
    engine.setQuality(apvts.getRawParameterValue("quality")->load() > 0.5f ? 1 : 0);
    sentQuality = engine.quality();
    engine.prepare(sampleRate);
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = cur;
    }
    pendingSet.store(true);
    sentVoices = -1;
    lastGain = -1.0f;
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void Problem12Processor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    int tr = (int)std::lround(apvts.getRawParameterValue("transpose")->load()) * 12;
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    engine.setMpe(mpeOn.load());
    if (m.isNoteOn()) {
        engine.noteChannel(ch);
        engine.noteOn(juce::jlimit(0, 127, m.getNoteNumber() + tr), m.getFloatVelocity());
        engine.noteChannel(0);
    }
    else if (m.isNoteOff()) {
        engine.noteOff(juce::jlimit(0, 127, m.getNoteNumber() + tr));
    } else if (m.isPitchWheel())
        engine.mpeBend(ch, (float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())
        engine.mpePressure(ch, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())
        engine.pressure((float)m.getAfterTouchValue() / 127.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
        engine.sustain(m.isSustainPedalOn());
    else if (m.isController()) {
        int cc = m.getControllerNumber();
        float v = (float)m.getControllerValue() / 127.0f;
        if (cc == 74 && mpeOn.load() && ch >= 2) { engine.mpeSlide(ch, mpeSlide.map(v)); return; }   /* (MPE slide: that note's) */
        switch (cc) {
        case 1: engine.modWheel(v); break;
        case 2: engine.breath(v); break;
        case 4: engine.foot(v); break;
        case 11: engine.expression(v); break;
        case 16: engine.slider(0, v, -1.0f); break;     /* the touch sliders: position 16, 17; pressure 18, 19 */
        case 17: engine.slider(1, v, -1.0f); break;
        case 18: engine.slider(0, -1.0f, v); break;
        case 19: engine.slider(1, -1.0f, v); break;
        case 74:                                      /* brightness: around where the LPF knob is, never instead of it */
            engine.brightness(((float)m.getControllerValue() - 64.0f) / 64.0f);
            break;
        case 120: engine.panic(); break;
        case 123: engine.allOff(); break;
        case 121:
            engine.bend(0.0f);
            engine.modWheel(0.0f);
            engine.pressure(0.0f);
            engine.sustain(false);
            engine.brightness(0.0f);
            break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
        std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void Problem12Processor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(buffer.getNumChannels() > 1 ? 1 : 0);

    int q = apvts.getRawParameterValue("quality")->load() > 0.5f ? 1 : 0;
    if (q != sentQuality) {
        engine.setQuality(q);
        sentQuality = q;
    }
    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int l = 0; l < 2; l++)
                for (int i = 0; i < NLAYER; i++) {
                    sentL[l][i] = p.layer[l][i];
                    glide.to(l * NLAYER + i, (float)p.layer[l][i], true);      /* (a whole program: no gliding) */
                }
            for (int i = 0; i < NPROGRAM; i++) {
                sentP[i] = p.prog[i];
                glide.to(2 * NLAYER + i, (float)p.prog[i], true);
            }
        }
    }
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < NLAYER; i++) {
            int v = (int)std::lround(lparam[l][i]->convertFrom0to1(lparam[l][i]->getValue()));
            if (v != sentL[l][i]) {
                if (!glide.to(l * NLAYER + i, (float)v))
                    engine.setParam(l, i, (float)v);
                sentL[l][i] = (int16_t)v;
            }
        }
    for (int i = 0; i < NPROGRAM; i++) {
        int v = progValue(i);
        if (v != sentP[i]) {
            if (!glide.to(2 * NLAYER + i, (float)v))
                engine.setProgramParam(i, (float)v);
            sentP[i] = (int16_t)v;
        }
    }
    const auto setKnob = [&](int i, float v) {
        if (i < 2 * NLAYER)
            engine.setParam(i / NLAYER, i % NLAYER, v);
        else
            engine.setProgramParam(i - 2 * NLAYER, v);
    };
    glide.settle(setKnob);
    int voices = apvts.getRawParameterValue("voices")->load() > 0.5f ? 12 : 6;
    if (voices != sentVoices) {
        engine.setVoices(voices);
        sentVoices = voices;
    }
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            if (c.c == C_HOLD)
                engine.hold(c.a != 0);
            else if (c.c == C_PANIC) {
                engine.panic();
                std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
            }
        };
        for (int i = 0; i < n1; i++)
            run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++)
            run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }

    bool sync = apvts.getRawParameterValue("host_sync")->load() > 0.5f;
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm())
                bpm = *b;
            playing = pos->getIsPlaying();
            if (auto qq = pos->getPpqPosition())
                ppq = *qq;
        }
    engine.host(playing, ppq, bpm, sync);

    uiMidi.removeNextBlockOfMessages(midi, n);

    int done = 0;
    auto render = [&](int from, int len) {
        glide.render(len, setKnob, [&](int at, int k) { engine.render(L + from + at, R + from + at, k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            render(done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        render(done, n - done);

    for (int v = 0; v < MAXV; v++) {
        voiceLevel[v].store(engine.voiceLevel(v), std::memory_order_relaxed);
        voiceLayer[v].store(engine.voiceLayer(v), std::memory_order_relaxed);
    }
    for (int l = 0; l < 2; l++) {
        beatLed[l].store(engine.clockBeat(l), std::memory_order_relaxed);
        for (int k = 0; k < 4; k++)
            lfoNow[l][k].store(engine.lfoValue(l, k), std::memory_order_relaxed);
    }
    bpmNow.store(engine.bpmNow(0), std::memory_order_relaxed);
    holdNow.store(engine.holding(), std::memory_order_relaxed);

    float vol = apvts.getRawParameterValue("volume")->load();
    float gain = vol * vol * 2.0f;
    if (lastGain < 0.0f)
        lastGain = gain;
    buffer.applyGainRamp(0, 0, n, lastGain, gain);
    if (buffer.getNumChannels() > 1)
        buffer.applyGainRamp(1, 0, n, lastGain, gain);
    lastGain = gain;
    float pk = 0.0f;
    for (int i = 0; i < n; i++)
        pk = juce::jmax(pk, std::fabs(L[i]), std::fabs(R[i]));
    outLevel.store(juce::jmax(pk, outLevel.load(std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    for (int c = 2; c < buffer.getNumChannels(); c++)
        buffer.clear(c, 0, n);
}

/* ------------------------------------------------------------------------------ state --- */
void Problem12Processor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("mpe", mpeOn.load(), nullptr);
    mpeSlide.save(state);
    state.setProperty("uiView", uiView.load(), nullptr);
    state.setProperty("editLayer", editLayer.load(), nullptr);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("PROBLEM12PROGRAM");
    programToXml(currentProgram(), *pg);
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, destData);
}

void Problem12Processor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, sizeInBytes), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("PROBLEM12PROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = (int)state.getProperty("program", 0);
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    mpeOn = (bool)state.getProperty("mpe", false);
    mpeSlide.load(state);
    uiView = juce::jlimit(0, 1, (int)state.getProperty("uiView", 0));
    editLayer = (int)state.getProperty("editLayer", 0);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        for (int l = 0; l < 2; l++)
            for (int i = 0; i < NLAYER; i++)
                p.layer[l][i] = (int16_t)value(l, i);
        for (int i = 0; i < NPROGRAM; i++)
            p.prog[i] = (int16_t)progValue(i);
        applyProgram(p, false);
    }
}

juce::AudioProcessorEditor *Problem12Processor::createEditor() { return new Problem12Editor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Problem12Processor(); }
