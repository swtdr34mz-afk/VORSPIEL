/* VORSPIEL program tests (the plugin's processor, no editor) */
#include "PluginProcessor.h"
#include "SwtdHelp.h"
#include "TipsText.h"
#include <cstdio>
using namespace vs;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %d ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    /* (the welcome card of a machine's first start would lie over the panel and take the clicks) */
    auto seen = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("VORSPIEL").getChildFile("welcome.txt");
    seen.getParentDirectory().createDirectory();
    seen.replaceWithText("seen");
    {   /* a fresh plugin is INIT, every value of it */
        VorspielProcessor f;
        CHECK(f.getCurrentProgram() == 0, "a fresh plugin starts on program %d", f.getCurrentProgram());
        for (int i = 0; i < NPARAM; i++) CHECK(f.value(0, i) == PARAMS[i].def, "fresh: %s", PARAMS[i].id);
    }
    for (auto &t : kTips) {   /* every tooltip can be found: its key is spelled as describe() looks for it */
        auto k = juce::String(t.key).toUpperCase().replaceCharacters("_-/.:", "     ").retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 +>&").trim();
        CHECK(k == t.key, "tooltip key %s", t.key);
    }
    for (const char *l : {"SYNC / RING", "DELAY / REVERB", "DELAY / REVERB TIME", "L.F. COMP", "L.F. COMP GAIN", "PAGE DLY / REV", "SHIFT-SHAPE"}) {
        auto k = juce::String(l).replaceCharacters("_-/.:", "     ").trim().replace("  ", " ");
        bool found = false;
        for (auto &t : kTips) found = found || k == t.key;
        CHECK(found, "no tooltip for %s", l);
    }
    VorspielProcessor p;
    /* the SUB timbre, its type, split point and balance travel with a written program; a single one switches it off */
    p.setGlobal(G_EDIT, 0);
    p.setGlobal(G_SUB, 1);
    p.setGlobal(G_TYPE, TT_SPLIT);
    p.setGlobal(G_SPLIT, 55);
    p.setGlobal(G_BALANCE, 40);
    p.setValue(1, P_CUTOFF, 333);
    p.setProgramName(1, "PadB");
    CHECK(p.writeProgram(0, "zz test layer") >= 0, "could not write");
    p.setGlobal(G_SUB, 0);
    CHECK(p.writeProgram(0, "zz test single") >= 0, "could not write");
    int layered = -1;
    for (int i = 0; i < p.getNumPrograms(); i++)
        if (p.getProgramName(i) == "zz test layer") layered = i;
    p.setGlobal(G_TYPE, 0);
    p.setGlobal(G_BALANCE, 64);
    p.setCurrentProgram(layered);
    CHECK(p.gvalue(G_SUB) == 1 && p.gvalue(G_TYPE) == TT_SPLIT && p.gvalue(G_SPLIT) == 55 && p.gvalue(G_BALANCE) == 40, "layer came back as %d %d %d %d",
          p.gvalue(G_SUB), p.gvalue(G_TYPE), p.gvalue(G_SPLIT), p.gvalue(G_BALANCE));
    CHECK(p.value(1, P_CUTOFF) == 333, "SUB cutoff %d", p.value(1, P_CUTOFF));
    CHECK(p.programName(1) == "PadB", "SUB name %s", p.programName(1).toRawUTF8());
    CHECK(!p.edited(0) && !p.edited(1), "loaded counts as edited");
    p.setCurrentProgram(1);                      /* a factory program: single */
    CHECK(p.gvalue(G_SUB) == 0, "a single program left SUB on");
    p.setCurrentProgram(layered);
    p.setGlobal(G_EDIT, 1);                      /* a program loaded into SUB leaves MAIN alone */
    p.setCurrentProgram(2);
    CHECK(p.gvalue(G_SUB) == 1 && p.programName(0) == "zz test layer", "loading into SUB changed MAIN");
    p.setGlobal(G_EDIT, 0);
    {   /* the project's state: saved, loaded into a fresh instance, everything the same */
        p.setValue(0, P_V1_PITCH, 700);
        juce::MemoryBlock mb;
        p.getStateInformation(mb);
        VorspielProcessor q;
        q.setStateInformation(mb.getData(), (int)mb.getSize());
        int diff = 0;
        for (int part = 0; part < 2; part++)
            for (int i = 0; i < NPARAM; i++) diff += p.value(part, i) != q.value(part, i);
        for (int g = 0; g < NGLOBAL; g++) diff += p.gvalue(g) != q.gvalue(g);
        CHECK(diff == 0 && q.programName(0) == p.programName(0), "state: %d differ", diff);
    }
    {   /* the INIT program's values are the ones a parameter is born with */
        p.setCurrentProgram(0);
        for (int i = 0; i < NPARAM; i++) CHECK(p.value(0, i) == PARAMS[i].def, "init: %s", PARAMS[i].id);
    }
    {   /* a CC 74 moves nothing (it is MPE's slide), notes sound through the processor, editor opens and closes */
        p.setPlayConfigDetails(0, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::controllerEvent(1, 74, 3), 0);
        m.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
        float pk = 0;
        for (int i = 0; i < 40; i++) { p.processBlock(b, m); m.clear(); pk = juce::jmax(pk, b.getMagnitude(0, 256)); }
        CHECK(p.value(0, P_CUTOFF) == 1023 && pk > 0.05f, "cc 74 / note: %d %.3f", p.value(0, P_CUTOFF), pk);
        for (int i = 0; i < 3; i++) {
            std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
            auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            CHECK(ed->getWidth() <= juce::jmin(1960, area.getWidth()) && ed->getHeight() <= area.getHeight(), "window %d x %d", ed->getWidth(), ed->getHeight());
        }
    }
    {   /* L.F. COMP on the panel: a click on its switch and a drag of its GAIN arrive, the processor reports the reduction */
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setVisible(true);
        for (auto *c : ed->getChildren())        /* "?" and Ko-fi sit under the MULTI ENGINE's display from the first moment, before any resize */
            if (dynamic_cast<swtd::HelpButton *>(c) != nullptr || dynamic_cast<swtd::KofiButton *>(c) != nullptr)
                CHECK(std::abs((float)c->getBounds().getCentreX() - 567.0f / 1960.0f * (float)ed->getWidth()) < 0.02f * (float)ed->getWidth(), "a help button at x %d", c->getBounds().getCentreX());
        const float s = (float)ed->getWidth() / 1960.0f;
        auto press = [&](float x, float y, float dy) {
            const juce::Point<float> at(x * s, y * s);
            auto *c = ed->getComponentAt(at);
            CHECK(c != nullptr && c != ed.get(), "nothing at %.0f %.0f", x, y);
            if (c == nullptr) return;
            const auto q = c->getLocalPoint(ed.get(), at);
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            auto ev = [&](juce::Point<float> w) {
                return juce::MouseEvent(src, w, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, q, now, 1, w != q);
            };
            c->mouseDown(ev(q));
            if (dy != 0.0f) c->mouseDrag(ev(q.translated(0.0f, dy)));
            c->mouseUp(ev(q.translated(0.0f, dy)));
        };
        p.setGlobal(G_LFC, 0);
        p.setGlobal(G_LFC_GAIN, 512);
        press(1859.0f, 402.0f, 0.0f);
        CHECK(p.gvalue(G_LFC) == 1, "the L.F. COMP switch did not turn on");
        press(1872.0f, 254.0f, -200.0f);
        CHECK(p.gvalue(G_LFC_GAIN) > 900, "L.F. COMP GAIN %d", p.gvalue(G_LFC_GAIN));
        /* LOW SPLIT: the key steps 0, -1, -2, 0; its LEDs and both knobs arrive */
        for (int want : {1, 2, 0}) {
            press(1259.0f, 616.0f, 0.0f);
            CHECK(p.gvalue(G_LOW_OCT) == want, "LOW SPLIT octave %d, not %d", p.gvalue(G_LOW_OCT), want);
        }
        press(1391.0f, 616.0f, 0.0f);
        CHECK(p.gvalue(G_LOW_OCT) == 2, "LOW SPLIT's -2");
        CHECK(p.gvalue(G_LOW_NOTE) == 48, "LOW SPLIT starts at %d", p.gvalue(G_LOW_NOTE));
        press(1563.0f, 616.0f, -60.0f);
        CHECK(p.gvalue(G_LOW_NOTE) > 48, "LOW SPLIT point %d", p.gvalue(G_LOW_NOTE));
        press(1644.0f, 616.0f, 90.0f);
        CHECK(p.gvalue(G_LOW_LEVEL) < 110, "LOW SPLIT level %d", p.gvalue(G_LOW_LEVEL));
        p.setGlobal(G_LOW_OCT, 0);
        p.setGlobal(G_LOW_NOTE, 48);
        p.setGlobal(G_LOW_LEVEL, 127);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::noteOn(1, 36, 0.9f), 0);
        for (int i = 0; i < 100; i++) { p.processBlock(b, m); m.clear(); }
        CHECK(p.reduction.load() > 3.0f, "reduction %.2f", p.reduction.load());
        press(1859.0f, 402.0f, 0.0f);
        CHECK(p.gvalue(G_LFC) == 0, "the L.F. COMP switch did not turn off");
    }
    for (auto n : {"zz test layer", "zz test single"})
        VorspielProcessor::programFolder().getChildFile(juce::String(n) + ".vorspiel").deleteFile();
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
