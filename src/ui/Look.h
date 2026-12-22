/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* VORSPIEL's look, after the prologue: black hairline aluminium between narrow orange-red wooden cheeks, tall satin
 * black knobs with a short white line and no scale, long chrome levers in slots, flat smoked keys side by side, red
 * light, a white display behind black glass, a round meter, the print small and technical.
 * The fonts are embedded (Barlow, Share Tech Mono: SIL OFL, fonts/). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace vsui
{
namespace col
{
const juce::Colour panel{0xff353534}, legend{0xffeeeeec}, dim{0xffa2a2a4}, line{0xffc9cacc}, glow{0xff1fd0f4}, orange{0xff4adcf6},
    cyan{0xff4adcf6}, oledBg{0xff030304}, oled{0xffe2ecf6};   /* (cyan, orange: the names the shared parts ask for) */
}
enum class Face { label, title, logo, mono };

/* the fonts and the tag: they live while an editor is open (a SharedResourcePointer in each) */
struct UiResources
{
    UiResources() = default;
    ~UiResources();
};
juce::Font font(Face f, float height);
float textWidth(const juce::Font &, const juce::String &);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override;
    juce::Font getPopupMenuFont() override { return font(Face::label, 16.0f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* a knob: c the middle of its place on the panel, R its radius. The body stands still (printed with the panel), the
 * line turns (pos 0..1) */
constexpr float KNOB_CAP = 1.06f;                /* (the cap's edge, in the knob's R) */
constexpr float KNOB_OUT = 1.13f;                /* (the grip's edge, in the knob's R) */
juce::Point<float> knobTop(juce::Point<float> c, float R);
void drawKnobShadow(juce::Graphics &, juce::Point<float> c, float R);
void drawKnobBody(juce::Graphics &, juce::Point<float> c, float R, int seed);
void drawKnobLine(juce::Graphics &, juce::Point<float> c, float R, float pos);
/* the slot a row of keys sits in, and one key */
void drawKeySlot(juce::Graphics &, juce::Rectangle<float> r);
void drawKey(juce::Graphics &, juce::Rectangle<float> r, bool lit, bool down, bool over, int seed);
void drawLed(juce::Graphics &, juce::Point<float> c, float size, float level);
void drawSevenSeg(juce::Graphics &, juce::Rectangle<float> r, const juce::String &text, const bool *dots, int digits = 3);
/* a lever switch: its slot (printed with the panel), and the chrome lever, t -1 (up) .. 1 (down) */
void drawLeverSlot(juce::Graphics &, juce::Point<float> c, float h);
void drawLever(juce::Graphics &, juce::Point<float> c, float t, float reach, int seed);
/* the L.F. COMP's round meter, its needle at 0..1 */
void drawVuFace(juce::Graphics &, juce::Point<float> c, float R);
void drawVuNeedle(juce::Graphics &, juce::Point<float> c, float R, float v);
/* a pitch or mod wheel, pos -1 .. 1 */
void drawWheel(juce::Graphics &, juce::Rectangle<float> r, float pos);
void drawLegend(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size = 12.0f,
                juce::Justification j = juce::Justification::centred, juce::Colour c = col::legend);
void drawWordmark(juce::Graphics &, juce::Rectangle<float> r, const juce::String &name, const juce::String &under);
void drawTag(juce::Graphics &, juce::Rectangle<float> r, juce::Colour c = col::legend);
/* the wave symbols the panel prints (0 triangle, 1 saw, 2 reverse saw, 3 square, 4 S&H; 5 sine, 6 pulse) */
void drawWaveIcon(juce::Graphics &, juce::Rectangle<float> r, int shape, float thick = 1.3f);
/* the metal, its few years of use, a screw, a cheek (sc: the pixels a panel unit) */
void drawPanelFace(juce::Graphics &, juce::Rectangle<float> r, float sc);
void drawDust(juce::Graphics &, juce::Rectangle<float> area, const std::vector<juce::Rectangle<float>> &keepOut, const std::vector<juce::Rectangle<float>> &print, int grains, int fibres, int seed);
void drawWear(juce::Graphics &, juce::Rectangle<float> r, float px);
void drawScrew(juce::Graphics &, juce::Point<float> c, float r);
void drawWood(juce::Graphics &, juce::Rectangle<float> r, float sc, int seed, bool left);
} // namespace vsui
