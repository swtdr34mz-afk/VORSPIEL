/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing.
 *   VorspielShot out.png scale page [x y w h: that part of the panel, at the scale]  */
#include "PluginEditor.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    const int page = argc > 3 ? std::atoi(argv[3]) : 0;
    VorspielProcessor proc;
    juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("VORSPIEL").getChildFile("welcome.txt").replaceWithText("seen");
    /* a chord held, so the display shows a wave and the meter moves */
    proc.setCurrentProgram(1);
    proc.setGlobal(vs::G_LFC, 1);
    proc.setGlobal(vs::G_SUB, 1);
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> b(2, 512);
    juce::MidiBuffer m;
    for (int n : {36, 48, 55})
        m.addEvent(juce::MidiMessage::noteOn(1, n, 0.9f), 0);
    for (int i = 0; i < 60; i++) {
        proc.processBlock(b, m);
        m.clear();
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(VorspielPanel::W, VorspielPanel::H);
    auto &pn = dynamic_cast<VorspielEditor *>(ed.get())->getPanel();
    if (page > 0)
        pn.setPage(page);
    std::function<void(juce::Component &)> poll = [&](juce::Component &c) {
        for (auto *k : c.getChildren()) {
            if (auto *lv = dynamic_cast<VorspielPanel::Live *>(k))
                for (int i = 0; i < 12; i++)
                    lv->poll();
            poll(*k);
        }
    };
    poll(pn);
    juce::Rectangle<int> r(0, 0, VorspielPanel::W, VorspielPanel::H);
    if (argc > 7)
        r = {std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), std::atoi(argv[7])};
    juce::Image img(juce::Image::RGB, (int)((float)r.getWidth() * scale), (int)((float)r.getHeight() * scale), true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::translation((float)-r.getX(), (float)-r.getY()).scaled(scale));
        ed->paintEntireComponent(g, true);
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os{f};
    juce::PNGImageFormat().writeImageToStream(img, os);
    return 0;
}
