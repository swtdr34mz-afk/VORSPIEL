/* VORSPIEL program tests (the plugin's processor, no editor) */
#include "PluginProcessor.h"
#include <cstdio>
using namespace vs;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %d ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    VorspielProcessor p;
    /* reported: LAYER is not saved with the program - a layered program written, a single one loaded turns
       the layer off, the layered one turns it on again with its B program and split point */
    p.setGlobal(G_EDIT, 0);
    p.setGlobal(G_VOICES, 1);
    p.setGlobal(G_MODE, 1);
    p.setGlobal(G_SPLIT, 55);
    p.setValue(1, P_CUTOFF, 33);
    p.setProgramName(1, "PadB");
    int layered = p.writeProgram(0, "zz test layer");
    p.setGlobal(G_MODE, 0);
    int single = p.writeProgram(0, "zz test single");
    CHECK(layered >= 0 && single >= 0, "could not write");
    layered = -1;                                /* (the list was sorted again: find it by name) */
    for (int i = 0; i < p.getNumPrograms(); i++)
        if (p.getProgramName(i) == "zz test layer") layered = i;
    p.setCurrentProgram(layered);
    CHECK(p.gvalue(G_MODE) == 1, "layered program: mode %d", p.gvalue(G_MODE));
    CHECK(p.gvalue(G_SPLIT) == 55, "split %d", p.gvalue(G_SPLIT));
    CHECK(p.value(1, P_CUTOFF) == 33, "B cutoff %d", p.value(1, P_CUTOFF));
    CHECK(p.programName(1) == "PadB", "B name %s", p.programName(1).toRawUTF8());
    CHECK(!p.edited(0) && !p.edited(1), "loaded counts as edited");
    p.setCurrentProgram(1);                      /* a factory program: single */
    CHECK(p.gvalue(G_MODE) == 0, "single program left the layer on");
    p.setCurrentProgram(layered);
    CHECK(p.gvalue(G_MODE) == 1, "layer did not come back");
    p.setGlobal(G_EDIT, 1);                      /* a program loaded into B leaves the layer alone */
    p.setCurrentProgram(2);
    CHECK(p.gvalue(G_MODE) == 1, "loading into B changed the mode");
    p.setGlobal(G_EDIT, 0);
    p.setGlobal(G_MODE, 2);
    CHECK(p.edited(0), "mode change not shown as edited");
    for (auto n : {"zz test layer", "zz test single"})
        VorspielProcessor::programFolder().getChildFile(juce::String(n) + ".vs").deleteFile();
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
