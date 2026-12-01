#include <cstdlib>
/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing.
 *   Problem12Shot out.png [scale] [program] [layer B: 0/1] [section] [which] [page] */
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int prog = argc > 3 ? std::atoi(argv[3]) : 0;
    Problem12Processor proc;
    proc.setCurrentProgram(prog);
    if (argc > 4)
        proc.editLayer = std::atoi(argv[4]);
    proc.uiScale = 1.0f;
    {
        /* the processor as a host drives it: prepare, blocks with notes, its state out and back in */
        proc.setPlayConfigDetails(0, 2, 48000.0, 512);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        float peak = 0.0f;
        for (int b = 0; b < 200; b++) {
            juce::MidiBuffer m;
            if (b == 2) {
                m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 10);
                m.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8)90), 12);
                m.addEvent(juce::MidiMessage::noteOn(1, 67, (juce::uint8)80), 14);
            }
            if (b == 190)
                for (int n : {60, 64, 67})
                    m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            buf.clear();
            proc.processBlock(buf, m);
            peak = juce::jmax(peak, buf.getMagnitude(0, 512));
        }
        juce::MemoryBlock st;
        proc.getStateInformation(st);
        proc.setStateInformation(st.getData(), (int)st.getSize());
        std::printf("processed: peak %.3f, state %d bytes\n", peak, (int)st.getSize());
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(Problem12Panel::W, Problem12Panel::H);
    Problem12Panel *panel = nullptr;
    for (auto *c : ed->getChildren())
        if (auto *p = dynamic_cast<Problem12Panel *>(c))
            panel = p;
    if (const char *th = std::getenv("P12_THEME"); th != nullptr && panel != nullptr) {   /* (P12_THEME=1: the RADIO look) */
        p12ui::setTheme(std::atoi(th));
        panel->redrawPanel();
    }
    if (argc > 5 && panel != nullptr) {
        panel->show((Problem12Panel::Sec)std::atoi(argv[5]), argc > 6 ? std::atoi(argv[6]) : 0);
        if (argc > 7)
            panel->tab = std::atoi(argv[7]);
    }
    std::function<void(juce::Component *)> pollAll = [&](juce::Component *c) {
        if (auto *lv = dynamic_cast<Problem12Panel::Live *>(c))
            lv->poll();
        for (auto *k : c->getChildren())
            pollAll(k);
    };
    pollAll(ed.get());
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    return 0;
}
