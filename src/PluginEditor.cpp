/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "WindowSize.h"
#include "../common/SwtdPicture.h"

using namespace vsui;
using namespace vs;
using Panel = VorspielPanel;

namespace
{
constexpr float KR = 24.0f, KRS = 19.0f, KRB = 39.0f;   /* a knob's radius, a small one's, CUTOFF's */
constexpr float KEYH = 17.0f;                    /* the keys' height */
constexpr float LS = 13.5f, LP = 11.5f, LT = 14.5f;   /* the legends' size; a switch's positions; the titles */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */
/* the three rows of controls (their middles), the strip below */
constexpr float R1 = 106.0f, R2 = 254.0f, R3 = 402.0f, RS = 552.0f, RS1 = RS - 24.0f, RS2 = RS + 64.0f, TOPY = 40.0f, BOTY = 462.0f, MIDY = 476.0f;
constexpr float HELPX = 567.0f, HELPY = R3 + 48.0f, HELPD = 36.0f;   /* "?" and Ko-fi: the pair's middle, under the MULTI ENGINE's display */
constexpr float TITLE = 60.0f;                   /* a title's middle above its row's */

bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        swtd::MidiLearn::showMenuFor(c, p);       /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}
int intOf(juce::RangedAudioParameter *p) { return p ? (int)std::lround(p->convertFrom0to1(p->getValue())) : 0; }
} // namespace

/* ------------------------------------------------------------------------------- a knob --- */
class Knob : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Knob(Panel &p, Target t, juce::String lbl) : panel(p), target(std::move(t)), label(std::move(lbl)) {}

    /* its body is printed with the panel (its shadow falls past its bounds); here only its line */
    juce::Point<float> at;                       /* (the middle of its place on the panel) */
    float R = KR;
    void paint(juce::Graphics &g) override { drawKnobLine(g, at - getPosition().toFloat(), R, juce::jlimit(0.0f, 1.0f, shownPos)); }
    bool hitTest(int x, int y) override
    {
        return knobTop(at - getPosition().toFloat(), R).getDistanceFrom({(float)x, (float)y}) <= R * KNOB_OUT + 3.0f;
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
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = hostMenu(*this, e, target());
        if (rightClick)
            return;
        startY = e.position.y;
        if (auto *p = target()) {
            startV = p->getValue();
            swtd::gestureBegin(p);
            held = p;
            panel.touch(label, p);
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        if (!p)
            return;
        float dy = startY - e.position.y;
        bool fine = e.mods.isShiftDown();
        int lo = p->getRange().getStart(), hi = p->getRange().getEnd(), range = hi - lo;
        if (range <= 60) {                       /* a few values: a step every so many pixels */
            float px = juce::jlimit(3.0f, 18.0f, 200.0f / (float)juce::jmax(1, range)) * (fine ? 3.0f : 1.0f);
            int v0 = (int)std::lround(p->convertFrom0to1(startV));
            int raw = v0 + (int)std::lround(dy / px);
            if (raw > hi || raw < lo)            /* past an end: the way back starts right there */
                startY = e.position.y + (float)((raw > hi ? hi : lo) - v0) * px;
            set(p, juce::jlimit(lo, hi, raw));
        } else {                                 /* many: the travel in 220 pixels (fine: 900) */
            float span = fine ? 900.0f : 220.0f, v = startV + dy / span;
            if (v > 1.0f || v < 0.0f)
                startY = e.position.y + ((v > 1.0f ? 1.0f : 0.0f) - startV) * span;
            set(p, (int)std::lround(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, v))));
        }
        panel.touch(label, p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        swtd::gestureEnd(held);                  /* (always, and the one that was opened) */
        held = nullptr;
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        if (!p)
            return;
        int d = swtd::wheelSteps(this, w);
        const int lo = p->getRange().getStart(), hi = p->getRange().getEnd();
        if (hi - lo > 200 && !juce::ModifierKeys::currentModifiers.isShiftDown())
            d *= 8;                              /* (1024 steps: a notch is eight, with SHIFT one) */
        if (d == 0)
            return;
        const int v = juce::jlimit(lo, hi, p->get() + d);
        if (v == p->get())
            return;
        swtd::gestureTouch(this, p);
        set(p, v);
        panel.touch(label, p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (auto *p = target()) {
            swtd::gestureBegin(p);
            p->setValueNotifyingHost(p->getDefaultValue());
            swtd::gestureEnd(p);
            panel.touch(label, p);
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = target();
        f.label = label;
        return f;
    }

private:
    void set(juce::RangedAudioParameter *p, int v)
    {
        if ((int)std::lround(p->convertFrom0to1(p->getValue())) != v)
            p->setValueNotifyingHost(p->convertTo0to1((float)v));
    }
    Panel &panel;
    Target target;
    juce::RangedAudioParameter *held = nullptr;
    juce::String label;
    float shownPos = -1.0f, startY = 0.0f, startV = 0.0f;
    bool rightClick = false;
};

/* ------------------------------------------------------------------------------ a button --- */
/* a key of a row, or (led) an LED with its word under it: a click chooses it */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on, juce::String lbl)
        : onPress(std::move(press)), isOn(std::move(on)), label(std::move(lbl))
    {
        setRepaintsOnMouseActivity(true);
    }
    std::function<juce::RangedAudioParameter *()> param;
    juce::Rectangle<float> face;                 /* (in its own coordinates; round it, room for the glow) */
    bool led = false;
    void paint(juce::Graphics &g) override
    {
        if (led)
            drawLed(g, {face.getCentreX(), face.getY() + 7.0f}, 7.0f, lit ? 1.0f : 0.0f);
        else
            drawKey(g, face, lit, down, isMouseOver(), getX() * 31 + getY());
    }
    bool hitTest(int x, int y) override
    {
        return face.expanded(0.0f, 5.0f).contains((float)x, (float)y);
    }
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
            if (lit && !led)
                toFront(false);                  /* (its light falls on both neighbours) */
            repaint();
        }
    }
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
        if (down) {
            down = false;
            repaint();
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = param ? param() : nullptr;
        f.label = label;
        return f;
    }

private:
    std::function<void()> onPress;
    std::function<bool()> isOn;
    juce::String label;
    bool lit = false, down = false;
};

/* -------------------------------------------------------------------------- a lever switch --- */
class Lever : public juce::Component, public Panel::Live
{
public:
    /* vals: the parameter's value at each position, from the top */
    Lever(Panel &p, std::function<juce::RangedAudioParameter *()> t, std::vector<int> v, juce::String lbl)
        : panel(p), target(std::move(t)), vals(std::move(v)), label(std::move(lbl)) {}
    std::function<void(int)> then;               /* (after a throw: its new value) */
    static float slotH(size_t n) { return n > 3 ? 62.0f : n > 2 ? 50.0f : 42.0f; }
    void paint(juce::Graphics &g) override
    {
        drawLever(g, getLocalBounds().toFloat().getCentre(), (int)vals.size(), pos, slotH(vals.size()));
    }
    void poll() override
    {
        const int v = intOf(target());
        int k = pos;
        for (size_t i = 0; i < vals.size(); i++)
            if (vals[i] == v)
                k = (int)i;
        if (k != pos) {
            pos = k;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        from = -1;
        if (hostMenu(*this, e, target()))
            return;
        poll();
        const int n = (int)vals.size();
        int k = juce::jlimit(0, n - 1, (int)std::floor(((float)e.y - ((float)getHeight() - span()) * 0.5f) / (span() / (float)n)));
        if (k == pos && n == 2)
            k = 1 - pos;                         /* (a click on the lever itself flips it over) */
        else if (k == pos)
            k = (pos + 1) % n;
        from = k;
        held = target();                         /* (one gesture from the press to the release) */
        swtd::gestureBegin(held);
        throwTo(k);
    }
    void mouseUp(const juce::MouseEvent &) override { swtd::gestureEnd(std::exchange(held, nullptr)); }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (from >= 0 && std::abs(e.getDistanceFromDragStartY()) > 7)
            throwTo(from + juce::roundToInt((float)e.getDistanceFromDragStartY() / 16.0f));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (int d = swtd::wheelSteps(this, w))
        {
            swtd::gestureTouch(this, target());
            throwTo(pos - (d > 0 ? 1 : -1));
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = target();
        f.label = label;
        return f;
    }

private:
    float span() const { return slotH(vals.size()) + 14.0f; }
    void throwTo(int k)
    {
        k = juce::jlimit(0, (int)vals.size() - 1, k);
        auto *p = target();
        if (k == pos || !p)
            return;
        pos = k;
        p->setValueNotifyingHost(p->convertTo0to1((float)vals[(size_t)k]));
        if (then)
            then(vals[(size_t)k]);
        panel.touch(label, p);
        repaint();
    }
    Panel &panel;
    std::function<juce::RangedAudioParameter *()> target;
    std::vector<int> vals;
    juce::String label;
    int pos = 0, from = -1;
    juce::RangedAudioParameter *held = nullptr;
};

static void glassOver(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    /* smoked glass flush in the panel: the window lies in it softly, no edges; a hair of light round it */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.055f), r.getX(), r.getY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.45f, r.getBottom(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::transparentBlack, r.getX(), r.getBottom() - 8.0f, Colours::black.withAlpha(0.45f), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    /* the pane's cut edges: dark where it meets the panel, the left and right ones catching the light, thin and uneven */
    g.setColour(Colours::black);
    g.drawRect(r, 1.0f);
    auto e = r.reduced(1.3f);
    ColourGradient v(Colours::white.withAlpha(0.55f), 0.0f, e.getY(), Colours::white.withAlpha(0.12f), 0.0f, e.getBottom(), false);
    v.addColour(0.35, Colours::white.withAlpha(0.22f));
    g.setGradientFill(v);
    g.fillRect(e.getX(), e.getY(), 0.6f, e.getHeight());
    v = ColourGradient(Colours::white.withAlpha(0.10f), 0.0f, e.getY(), Colours::white.withAlpha(0.42f), 0.0f, e.getBottom(), false);
    g.setGradientFill(v);
    g.fillRect(e.getRight() - 0.6f, e.getY(), 0.6f, e.getHeight());
    g.setColour(Colours::white.withAlpha(0.10f));
    g.fillRect(e.getX(), e.getY(), e.getWidth(), 0.5f);
}

class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<bool()> on) : isOn(std::move(on)) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { drawLed(g, getLocalBounds().toFloat().getCentre(), 6.0f, lit ? 1.0f : 0.0f); }
    void poll() override
    {
        bool l = isOn();
        if (l != lit) {
            lit = l;
            repaint();
        }
    }

private:
    std::function<bool()> isOn;
    bool lit = false;
};

/* ---------------------------------------------------------------- LOW SPLIT's key, on a small display --- */
class NoteScreen : public juce::Component, public Panel::Live
{
public:
    explicit NoteScreen(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override;
    void poll() override
    {
        const int n = panel.proc.gvalue(G_LOW_NOTE);
        if (n != note) {
            note = n;
            repaint();
        }
    }

private:
    Panel &panel;
    int note = -1;
};

/* ------------------------------------------------------- the MULTI ENGINE's type (7 segments) --- */
class Seg : public juce::Component, public Panel::Live
{
public:
    explicit Seg(Panel &p) : panel(p) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics &g) override
    {
        drawSevenSeg(g, getLocalBounds().toFloat(), text, nullptr, 6);
        glassOver(g, getLocalBounds().toFloat());
    }
    void poll() override
    {
        auto t = panel.multiName();
        if (t != text) {
            text = t;
            repaint();
        }
    }
    juce::RangedAudioParameter *param() const
    {
        const int part = panel.proc.editPart(), e = panel.proc.value(part, P_M_ENGINE);
        return panel.proc.param(part, e == M_NOISE ? P_M_NOISE : e == M_VPM ? P_M_VPM : P_M_USR);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = param();
        if (hostMenu(*this, e, p))
            return;
        juce::PopupMenu m;                       /* a click: every type at once */
        const int e0 = panel.proc.value(panel.proc.editPart(), P_M_ENGINE), n = e0 == M_NOISE ? 4 : e0 == M_VPM ? 16 : 8;
        for (int i = 0; i < n; i++)
            m.addItem(i + 1, e0 == M_NOISE ? NOISE_N[i] : e0 == M_VPM ? VPM_N[i] : USR_N[i], true, intOf(p) == i);
        juce::Component::SafePointer<Seg> sp(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [sp, p](int r) {
            if (sp == nullptr || r <= 0)
                return;
            swtd::gestureBegin(p);
            p->setValueNotifyingHost(p->convertTo0to1((float)(r - 1)));
            swtd::gestureEnd(p);
        });
    }

private:
    Panel &panel;
    juce::String text;
};

/* ----------------------------------------------------------------------- the L.F. COMP's meter --- */
class Vu : public juce::Component, public Panel::Live
{
public:
    explicit Vu(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { drawVuNeedle(g, getLocalBounds().toFloat().getCentre(), (float)getWidth() * 0.5f - 2.0f, v); }
    void poll() override
    {
        /* (the printed scale: 0 3 6 12 20 dB, a quarter of the way each) */
        static constexpr float DB[5] = {0.0f, 3.0f, 6.0f, 12.0f, 20.0f};
        const float d = juce::jlimit(0.0f, 20.0f, panel.proc.reduction.load());
        int q = 0;
        while (q < 3 && d > DB[q + 1])
            q++;
        const float want = ((float)q + (d - DB[q]) / (DB[q + 1] - DB[q])) * 0.25f;
        const float n = v + (want - v) * 0.28f;  /* (a needle has weight) */
        if (std::fabs(n - shown) > 0.004f) {
            shown = n;
            repaint();
        }
        v = n;
    }

private:
    Panel &panel;
    float v = 0.0f, shown = 0.0f;
};

/* ----------------------------------------------- the display: the program and its wave, or an edit page --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(col::oledBg);
        g.fillRect(r);
        ColourGradient gl(col::oled.withAlpha(0.06f), r.getCentreX(), r.getCentreY(), col::oled.withAlpha(0.0f), r.getRight(), r.getCentreY(), true);
        g.setGradientFill(gl);
        g.fillRect(r);
        auto in = r.reduced(14.0f, 9.0f);
        const int pg = panel.page();
        if (pg == Panel::PG_PLAY) {
            auto top = in.removeFromTop(29.0f);
            text(g, num, top.removeFromLeft(52.0f), 25.0f, Justification::centredLeft, 1.0f);
            text(g, name, top, 25.0f, Justification::centredLeft, 1.0f);
            text(g, line2, in.removeFromTop(20.0f), 16.0f, Justification::centredLeft, 0.72f);
            /* the wave: one or more turns of the sound, standing still on its rising edge */
            auto w = in.reduced(0.0f, 2.0f);
            g.setColour(col::oled.withAlpha(0.13f));
            g.drawHorizontalLine((int)w.getCentreY(), w.getX(), w.getRight());
            if (!wave.empty()) {
                Path p;
                for (size_t i = 0; i < wave.size(); i++) {
                    const float x = w.getX() + w.getWidth() * (float)i / (float)(wave.size() - 1), y = w.getCentreY() - wave[i] * w.getHeight() * 0.48f;
                    i ? p.lineTo(x, y) : p.startNewSubPath(x, y);
                }
                g.setColour(col::oled.withAlpha(0.22f));
                g.strokePath(p, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour(col::oled);
                g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
            }
        } else {
            static const char *const T[Panel::NPAGES] = {"", "VOICE", "WHEEL & VELOCITY", "LFO", "MULTI ENGINE", "MOD EFFECT", "DELAY / REVERB", "GLOBAL"};
            auto top = in.removeFromTop(18.0f);
            text(g, T[pg], top.removeFromLeft(170.0f), 15.0f, Justification::centredLeft, 0.72f);
            text(g, line2, top, 15.0f, Justification::centredRight, 1.0f);
            g.setColour(col::oled.withAlpha(0.25f));
            g.drawHorizontalLine((int)top.getBottom() + 2, r.getX() + 14.0f, r.getRight() - 14.0f);
        }
        /* the cells are children: the glass goes over them in paintOverChildren */
    }
    void paintOverChildren(juce::Graphics &g) override { glassOver(g, getLocalBounds().toFloat()); }
    static void text(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float h, juce::Justification j, float a)
    {
        g.setFont(font(Face::mono, h));
        g.setColour(col::oled.withAlpha(0.13f * a));
        g.drawText(t, r.translated(0.0f, 0.8f), j, true);
        g.setColour(col::oled.withAlpha(a));
        g.drawText(t, r, j, true);
    }
    void poll() override
    {
        const int part = panel.proc.editPart(), pg = panel.page();
        juce::String s = panel.shown(), n = panel.proc.programName(part) + (panel.proc.edited(part) ? " *" : ""), l2 = s;
        if (s.isEmpty() && pg == Panel::PG_PLAY) {
            l2 = panel.proc.gvalue(G_VOICES) ? "16 voices" : "8 voices";
            if (panel.proc.gvalue(G_SUB)) {
                static const char *const T[3] = {"layer", "xfade", "split"};
                const int ty = panel.proc.gvalue(G_TYPE);
                l2 << ", " << T[ty];
                if (ty != TT_LAYER) {
                    char t[8];
                    valueText(GLOBALS[G_SPLIT], panel.proc.gvalue(G_SPLIT), t, sizeof t);
                    l2 << " " << t;
                }
                l2 << (part ? ", main: " : ", sub: ") << panel.proc.programName(1 - part);
            } else {
                char t[24];
                depthText(panel.proc.value(part, P_VMODE), panel.proc.value(part, P_VDEPTH), t, sizeof t);
                l2 << ", " << panel.textOf(panel.proc.param(part, P_VMODE)).toLowerCase();
                if (panel.proc.value(part, P_VMODE) != VM_POLY || panel.proc.value(part, P_VDEPTH) > 0)
                    l2 << ", " << t;
            }
        }
        const juce::String nr = juce::String(panel.proc.getCurrentProgram() + 1).paddedLeft('0', 3);
        bool ch = n != name || l2 != line2 || nr != num || pg != page;
        name = n;
        line2 = l2;
        num = nr;
        page = pg;
        if (pg == Panel::PG_PLAY) {
            const bool on = panel.proc.meter.load() > 0.003f;
            if (on)
                grab();
            else if (!still) {
                wave.assign(200, 0.0f);
                still = true;
                ch = true;
            }
            ch = ch || on;
        }
        if (ch)
            repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (panel.page() == Panel::PG_PLAY && !e.mods.isPopupMenu())
            panel.programMenu(getScreenBounds());
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (panel.page() == Panel::PG_PLAY)
            if (int d = swtd::wheelSteps(this, w))
                panel.stepProgram(d > 0 ? -1 : 1);
    }

private:
    void grab()
    {
        still = false;
        float b[NSCOPE], pk = 0.02f;
        const int w0 = panel.proc.scopeW.load();
        for (int i = 0; i < NSCOPE; i++) {
            b[i] = panel.proc.scope[(size_t)((w0 + i) % NSCOPE)].load(std::memory_order_relaxed);
            pk = juce::jmax(pk, std::fabs(b[i]));
        }
        int at = 0;                              /* the trigger: up through nought, after the deepest point */
        float lo = 0.0f;
        int lowest = 0;
        for (int i = 0; i < NSCOPE / 2 - 8; i++)
            if (b[i] < lo) {
                lo = b[i];
                lowest = i;
            }
        for (int i = lowest; i < NSCOPE / 2; i++)
            if (b[i] < 0.0f && b[i + 1] >= 0.0f) {
                at = i;
                break;
            }
        wave.resize(200);
        const float g = 0.9f / pk;
        for (int i = 0; i < 200; i++) {
            const float x = (float)i * (float)(NSCOPE / 2 - 2) / 200.0f;
            const int k = at + (int)x;
            wave[(size_t)i] = g * (b[k] + (x - std::floor(x)) * (b[k + 1] - b[k]));
        }
    }
    Panel &panel;
    juce::String name, line2, num;
    int page = 0;
    bool still = false;
    std::vector<float> wave;
};
void NoteScreen::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(col::oledBg);
    g.fillRect(r);
    char t[16];
    valueText(GLOBALS[G_LOW_NOTE], juce::jmax(0, note), t, sizeof t);
    Oled::text(g, t, r, 23.0f, juce::Justification::centred, 1.0f);
    glassOver(g, r);
}

/* one value on an edit page: drag, wheel, double-click (default); a choice opens its list */
class Cell : public juce::Component, public Panel::Live
{
public:
    Cell(Panel &p, int i) : panel(p), idx(i) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        if (!prm)
            return;
        auto r = getLocalBounds().toFloat().reduced(3.0f, 1.0f);
        if (isMouseOverOrDragging()) {
            g.setColour(col::oled.withAlpha(0.10f));
            g.fillRoundedRectangle(r, 3.0f);
        }
        r = r.reduced(5.0f, 1.0f);
        Oled::text(g, label, r.removeFromTop(14.0f), 12.5f, Justification::centredLeft, 0.66f);
        auto bar = r.removeFromBottom(4.0f).withTrimmedBottom(1.0f);
        Oled::text(g, value, r, 16.0f, Justification::centredLeft, 1.0f);
        g.setColour(col::oled.withAlpha(0.18f));
        g.fillRect(bar);
        g.setColour(col::oled.withAlpha(0.85f));
        const float mid = signedRange ? 0.5f : 0.0f, a = jmin(mid, pos), b = jmax(mid, pos);
        g.fillRect(bar.withX(bar.getX() + bar.getWidth() * a).withWidth(jmax(1.5f, bar.getWidth() * (b - a))));
    }
    void poll() override
    {
        juce::String l;
        auto *p = panel.cellParam(idx, l);
        setVisible(p != nullptr);
        if (p != prm)
            swtd::gestureEnd(std::exchange(held, nullptr));
        const float x = p ? p->getValue() : 0.0f;
        auto v = p ? panel.textOf(p) : juce::String();
        if (p != prm || l != label || v != value || x != pos) {
            prm = p;
            label = l;
            value = v;
            pos = x;
            auto *ip = dynamic_cast<juce::AudioParameterInt *>(p);
            signedRange = ip && (ip->getRange().getStart() < 0 || (ip->getRange().getEnd() == 1023 && std::fabs(p->getDefaultValue() - 0.5f) < 0.01f && value.containsChar('%')));
            repaint();
        }
    }
    bool isChoice() const { return prm && choices() > 1; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        menu = hostMenu(*this, e, prm);
        if (menu || !prm)
            return;
        start = prm->getValue();
        held = prm;
        swtd::gestureBegin(prm);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(prm);
        if (menu || !p || p != held)
            return;
        const auto rg = p->getRange();
        const int n = rg.getEnd() - rg.getStart();
        const float px = n <= 20 ? 14.0f * (float)n : 220.0f, v = start + (float)(-e.getDistanceFromDragStartY() + e.getDistanceFromDragStartX()) / (px * (e.mods.isShiftDown() ? 4.0f : 1.0f));
        put(p, (int)std::lround(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, v))));
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        swtd::gestureEnd(std::exchange(held, nullptr));
        if (menu || !prm || e.mouseWasDraggedSinceMouseDown())
            return;
        const int n = choices();
        if (n == 2) {
            swtd::gestureBegin(prm);
            put(prm, lo() + 1 - (intOf(prm) - lo()));
            swtd::gestureEnd(prm);
        }
        else if (n > 2) {
            juce::PopupMenu m;
            for (int i = 0; i < n; i++)
                m.addItem(i + 1, prm->getText(prm->convertTo0to1((float)(lo() + i)), 40), true, intOf(prm) == lo() + i);
            juce::Component::SafePointer<Cell> sp(this);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [sp, p = prm, l = lo()](int r) {
                if (sp != nullptr && r > 0) {
                    swtd::gestureBegin(p);
                    sp->put(p, l + r - 1);
                    swtd::gestureEnd(p);
                }
            });
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !prm || choices() > 1)
            return;
        swtd::gestureBegin(prm);
        prm->setValueNotifyingHost(prm->getDefaultValue());
        swtd::gestureEnd(prm);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(prm);
        int d = p ? swtd::wheelSteps(this, w) : 0;
        if (d == 0)
            return;
        if (p->getRange().getLength() > 200)
            d *= 8;
        const int v = juce::jlimit(p->getRange().getStart(), p->getRange().getEnd(), p->get() + d);
        if (v != p->get()) {
            swtd::gestureTouch(this, p);
            put(p, v);
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = prm;
        f.label = label;
        return f;
    }

private:
    int lo() const { return dynamic_cast<juce::AudioParameterInt *>(prm)->getRange().getStart(); }
    int choices() const                          /* how many, if it is a list of words (else 0) */
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(prm);
        if (!p)
            return 0;
        const int n = p->getRange().getEnd() - p->getRange().getStart() + 1;
        auto t = prm->getText(prm->convertTo0to1((float)p->getRange().getStart()), 40);
        return n <= 16 && !t.containsOnly("0123456789+-%") ? n : 0;
    }
    static void put(juce::RangedAudioParameter *p, int v)
    {
        if (intOf(p) != v)
            p->setValueNotifyingHost(p->convertTo0to1((float)v));
    }
    Panel &panel;
    int idx;
    juce::RangedAudioParameter *prm = nullptr, *held = nullptr;
    juce::String label, value;
    float pos = 0.0f, start = 0.0f;
    bool menu = false, signedRange = false;
};

/* ========================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    comps.push_back(std::move(c));
    return raw;
}

Panel::VorspielPanel(VorspielProcessor &p) : proc(p)
{
    setLookAndFeel(&look);
    build();
    for (auto *l : live)
        l->poll();
    startTimerHz(30);
}
Panel::~VorspielPanel()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

/* a value in words: what depends on another setting is said as it is meant there */
juce::String Panel::textOf(juce::RangedAudioParameter *p) const
{
    if (!p)
        return {};
    for (int part = 0; part < 2; part++) {
        if (p == proc.param(part, P_VDEPTH)) {
            char t[24];
            depthText(proc.value(part, P_VMODE), proc.value(part, P_VDEPTH), t, sizeof t);
            return t;
        }
        if (p == proc.param(part, P_LFO_RATE) && proc.value(part, P_LFO_MODE) == LM_BPM)
            return BPM_DIV_N[juce::jlimit(0, NBPMDIV - 1, proc.value(part, P_LFO_RATE) * NBPMDIV / 1023)];
        if (p == proc.param(part, P_LFO_RATE)) {
            const float x = (float)proc.value(part, P_LFO_RATE) / 1023.0f;
            const float hz = proc.value(part, P_LFO_MODE) == LM_SLOW ? 0.05f * std::exp2(x * 9.129f) : 0.5f * std::exp2(x * 12.451f);
            return hz >= 1000.0f ? juce::String(hz * 0.001f, 2) + " kHz" : juce::String(hz, hz < 10.0f ? 2 : hz < 100.0f ? 1 : 0) + " Hz";
        }
    }
    if (p == proc.gparam(G_TEMPO) && proc.hostBpm.load() > 0.0f)
        return "host " + juce::String(proc.hostBpm.load(), 1);
    return p->getCurrentValueAsText();
}

void Panel::touch(const juce::String &label, juce::RangedAudioParameter *p)
{
    shownLabel = label;
    shownValue = textOf(p);
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}
void Panel::message(const juce::String &m)
{
    msg = m;
    shownLabel.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}
juce::String Panel::shown() const
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (msg.isNotEmpty() && now - shownAt < SHOW_FOR + 0.6)
        return msg;
    if (shownLabel.isNotEmpty() && now - shownAt < SHOW_FOR)
        return shownLabel + "  " + shownValue;
    return {};
}
juce::String Panel::multiName() const
{
    const int part = proc.editPart();
    switch (proc.value(part, P_M_ENGINE)) {
    case M_NOISE: return NOISE_N[proc.value(part, P_M_NOISE)];
    case M_VPM: return VPM_N[proc.value(part, P_M_VPM)];
    default: return USR_N[proc.value(part, P_M_USR)];
    }
}

void Panel::setPage(int p)
{
    pageNow = pageNow == p ? PG_PLAY : p;        /* (the lit button again: back to the program) */
    for (auto *l : live)
        l->poll();
    for (auto &c : comps)
        c->repaint();
}

/* the edit pages: what stands in cell i */
juce::RangedAudioParameter *Panel::cellParam(int i, juce::String &name) const
{
    struct C { const char *n; int p; bool global; };
    static const C NONE{"", -1, false};
    static const std::vector<C> PAGES[NPAGES] = {
        {},
        {{"PROGRAM LEVEL", P_PGMLVL, false}, {"ANALOG DRIFT", P_VINTAGE, false}, {"PORTA MODE", P_PORTAMODE, false}, {"EG LEGATO", P_LEGATO, false}, {"SPLIT POINT", G_SPLIT, true}},
        {{"WHEEL TO", P_WHEEL_TGT, false}, {"WHEEL RANGE", P_WHEEL_RNG, false}, {"BEND UP", P_BEND_UP, false}, {"BEND DOWN", P_BEND_DN, false}, {"TOUCH > CUTOFF", P_AT_CUT, false}, {"VEL > EG", P_VEL_EG, false}, {"VEL > AMP", P_VEL_AMP, false}},
        {{"LFO TO", P_LFO_TGT, false}, {"OSCILLATORS", P_LFO_OSC, false}, {"KEY SYNC", P_LFO_KSYNC, false}, {"VOICE SYNC", P_LFO_VSYNC, false}, {"RATE", P_LFO_RATE, false}, {"INT", P_LFO_INT, false}},
        {{"SHIFT-SHAPE", P_M_ALT, false}, {"ROUTING", P_M_ROUTE, false}, {"FEEDBACK", P_VPM_FB, false}, {"NOISE DEPTH", P_VPM_NOISE, false}, {"SHAPE MOD INT", P_VPM_SMOD, false}, {"MOD ATTACK", P_VPM_ATT, false}, {"MOD DECAY", P_VPM_DEC, false}, {"MOD KEYTRACK", P_VPM_KEY, false}},
        {{"EFFECT", P_FXM_TYPE, false}, {"KIND", -2, false}, {"SPEED", P_FXM_SPEED, false}, {"DEPTH", P_FXM_DEPTH, false}},
        {{"DELAY KIND", P_FXD_DLY, false}, {"REVERB KIND", P_FXD_REV, false}, {"TIME", P_FXD_TIME, false}, {"DEPTH", P_FXD_DEPTH, false}},
        {{"MASTER TUNE", G_TUNE, true}, {"QUALITY", G_QUALITY, true}, {"VOICE LIMIT", -3, true}, {"SPLIT POINT", G_SPLIT, true}, {"TEMPO", G_TEMPO, true}}};
    const auto &pg = PAGES[pageNow];
    const C &c = i < (int)pg.size() ? pg[(size_t)i] : NONE;
    name = c.n;
    const int part = proc.editPart();
    if (c.p == -2) {
        static const int S[4] = {P_FXM_CHO, P_FXM_ENS, P_FXM_PHA, P_FXM_FLA};
        return proc.param(part, S[proc.value(part, P_FXM_TYPE) & 3]);
    }
    if (c.p == -3)                               /* (the instrument's, not a program's) */
        return proc.apvts.getParameter("voice_limit");
    if (c.p < 0)
        return nullptr;
    return c.global ? proc.gparam(c.p) : proc.param(part, c.p);
}

void Panel::stepProgram(int d)
{
    int n = proc.programCount();
    if (n <= 0)
        return;
    proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader(proc.editPart() ? "INTO THE SUB TIMBRE" : "PROGRAMS");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, FACTORY[i].name, true, proc.getCurrentProgram() == i);
    if (!proc.userPrograms.empty()) {
        juce::String cat = "\x01";
        for (size_t i = 0; i < proc.userPrograms.size(); i++) {
            auto c = proc.userCategories[i];
            if (c != cat) {
                m.addSectionHeader(c.isEmpty() ? juce::String("YOUR PROGRAMS") : c.toUpperCase());
                cat = c;
            }
            int idx = NFACTORY + (int)i;
            m.addItem(idx + 1, proc.userPrograms[i].name, true, proc.getCurrentProgram() == idx);
        }
    }
    m.addSeparator();
    m.addItem(10001, "Write program...");
    m.addItem(10002, "Open program folder");
    m.addItem(10003, "Read the folder again");
    juce::Component::SafePointer<Panel> sp(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen), [sp](int r) {
        if (sp == nullptr || r <= 0)
            return;
        if (r == 10001)
            sp->writeDialog();
        else if (r == 10002) {
            auto f = VorspielProcessor::programFolder();
            f.createDirectory();
            f.startAsProcess();
        } else if (r == 10003)
            sp->proc.loadUserPrograms();
        else
            sp->proc.setCurrentProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    if (dialog != nullptr)
        return;
    int part = proc.editPart();
    auto *w = new juce::AlertWindow("WRITE", "Save this program " + juce::String(part ? "(the SUB timbre) " : "") + "as your own:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", proc.programName(part), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog = w;
    juce::Component::SafePointer<Panel> sp(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([sp, w, part](int r) {
        if (sp == nullptr || r != 1)
            return;
        auto name = w->getTextEditorContents("name").trim();
        if (name.isEmpty())
            return;
        sp->message(sp->proc.writeProgram(part, name) >= 0 ? "WRITTEN: " + name : juce::String("COULD NOT WRITE"));
    }), true);
}

/* --------------------------------------------------------------------------- the layout --- */
void Panel::build()
{
    using RP = juce::RangedAudioParameter;
    using J = juce::Justification;
    auto part = [this] { return proc.editPart(); };
    auto P = [this, part](int p) { return std::function<RP *()>([this, part, p] { return proc.param(part(), p); }); };
    auto Gp = [this](int g) { return std::function<RP *()>([this, g] { return proc.gparam(g); }); };
    auto legend = [this](const juce::String &t, float cx, float cy, float w = 90.0f, float size = LS) {
        legends.push_back({t, {cx - w * 0.5f, cy - 9.0f, w, 18.0f}, size});
    };
    auto title = [&](const juce::String &t, float cx, float cy, float w = 200.0f) { legend(t, cx, cy - TITLE, w, LT); };
    auto knob = [&](std::function<RP *()> t, const juce::String &tipName, const juce::String &lbl, float cx, float cy, float R = KR, float w = 96.0f) {
        auto *k = add<Knob>(*this, t, tipName);
        k->at = {cx, cy};
        k->R = R;
        k->setBounds(juce::Rectangle<float>(R * 2.0f * KNOB_OUT + 6.0f, R * 2.0f * KNOB_OUT + 6.0f).withCentre({cx, cy}).toNearestInt());
        if (lbl.isNotEmpty())
            legend(lbl, cx, cy + (R > KR ? R + 21.0f + (R - KR) * 0.2f : 48.0f - (KR - R) * 1.4f), w);
        return k;
    };
    /* a lever: its slot printed with the panel, its positions' names (or wave symbols) beside it, its name below */
    auto lever = [&](std::function<RP *()> t, const juce::String &tipName, const juce::String &lbl, float cx, float cy, std::vector<std::pair<juce::String, int>> v,
                     float ext = 0.0f, bool waves = false, float w = 86.0f) {
        std::vector<int> vals;
        for (auto &q : v)
            vals.push_back(q.second);
        auto *l = add<Lever>(*this, t, vals, tipName);
        /* the slot and the names beside it stand in the middle of their column together (ext: how far the names reach) */
        const float mid = cx;
        if (ext <= 0.0f)
            for (auto &q : v)
                ext = juce::jmax(ext, 14.0f + (waves ? 17.0f : textWidth(font(Face::title, LP).withExtraKerningFactor(0.045f), q.first)));
        cx = std::round(mid - (ext - 9.0f) * 0.5f);
        const float h = Lever::slotH(vals.size());
        l->setBounds(juce::Rectangle<float>(44.0f, h + 40.0f).withCentre({cx, cy}).toNearestInt());
        slots.push_back({{cx, cy}, h});
        const float reach = h * 0.5f - 8.0f;
        for (size_t i = 0; i < v.size(); i++) {
            const float y = cy + (v.size() < 2 ? 0.0f : 2.0f * (float)i / (float)(v.size() - 1) - 1.0f) * (reach + 1.0f);
            if (waves)
                legends.push_back({{}, {cx + 14.0f, y - 5.0f, 17.0f, 10.0f}, 0.0f, v[i].second == W_SQR ? 3 : v[i].second == W_TRI ? 0 : 1});
            else
                legends.push_back({v[i].first, {cx + 14.0f, y - 8.0f, 60.0f, 16.0f}, LP, -1, J::centredLeft});
        }
        if (lbl.isNotEmpty())
            legend(lbl, mid, cy + 48.0f, w);
        return l;
    };
    /* keys: a row of them in one slot, its name in a line above, each key's name below it */
    struct K {
        juce::String tip, name;
        std::function<void()> press;
        std::function<bool()> on;
        std::function<RP *()> prm;
    };
    auto keyAt = [&](const K &k, juce::Rectangle<float> r) {
        auto *b = add<Btn>(k.press, k.on ? k.on : [] { return false; }, k.tip);
        b->param = k.prm;
        b->setBounds(r.expanded(16.0f).getSmallestIntegerContainer());
        b->face = r - b->getPosition().toFloat();
        return b;
    };
    auto keys = [&](float x0, float cy, float w, const std::vector<K> &v) {
        keyRows.push_back({x0, cy - KEYH * 0.5f, w * (float)v.size(), KEYH});
        for (size_t i = 0; i < v.size(); i++) {
            juce::Rectangle<float> r(x0 + w * (float)i, cy - KEYH * 0.5f, w, KEYH);
            keyAt(v[i], r);
            legend(v[i].name, r.getCentreX(), cy + 22.0f, w + 4.0f, LP);
        }
    };
    auto header = [&](const juce::String &t, float x0, float x1, float y) {   /* a name in the middle of its line */
        const float tw = textWidth(font(Face::title, LT).withExtraKerningFactor(0.045f), t) * 0.5f + 9.0f, cx = (x0 + x1) * 0.5f;
        legend(t, cx, y, x1 - x0, LT);
        lines.push_back({x0, y, cx - tw, y});
        lines.push_back({cx + tw, y, x1, y});
    };
    /* an octave switch: the lever and its LEDs, as on the hardware */
    auto octave = [&](int p, const juce::String &tipName, float cx, float cy) {
        lever(P(p), tipName, "OCTAVE", cx, cy, {{"", 3}, {"", 2}, {"", 1}, {"", 0}}, 43.0f);
        cx = std::round(cx - 17.0f);              /* (as the lever moved) */
        static const char *const N[4] = {"2'", "4'", "8'", "16'"};
        for (int i = 0; i < 4; i++) {
            const float y = cy + ((float)i - 1.5f) * 16.0f;
            auto *l = add<Led>([this, part, p, i] { return proc.value(part(), p) == 3 - i; });
            l->setBounds(juce::Rectangle<float>(34.0f, 34.0f).withCentre({cx + 20.0f, y}).toNearestInt());
            legends.push_back({N[i], {cx + 29.0f, y - 8.0f, 22.0f, 16.0f}, LP, -1, J::centredLeft});
        }
    };
    auto rule = [this](float x, float y0, float y1) { lines.push_back({x, y0, x, y1}); };
    /* a section for the zoom: its area, its name's place in the top row */
    auto section = [this](float x0, float y0, float x1, float y1, float tx, float ty, float tw) {
        sections.push_back({{x0, y0, x1 - x0, y1 - y0}, {tx - tw * 0.5f, ty - 11.0f, tw, 22.0f}});
    };

    /* The upper part stands on one grid: every column COL wide, every section a whole number of them (the EGs four and a
     * half, so that the LFO's five fit under their four), each control in the middle of its column, each name in the
     * middle of what it names. */
    static constexpr float COL = 87.0f, X0 = 45.0f;
    static constexpr float XV = X0 + 3.0f * COL, XM = XV + 6.0f * COL, XF = XM + COL, XE = XF + 3.0f * COL, XX = XE + 4.5f * COL, XL = XX + 3.0f * COL, XR = XL + COL;
    auto col = [](float x0, float i) { return x0 + COL * (i + 0.5f); };
    auto area = [&](float x0, float x1, float tx, float ty) {
        section(x0, TOPY - 16.0f, x1, MIDY, tx, ty - TITLE, 90.0f);
        if (x1 < XR)
            rule(x1, TOPY, BOTY);
    };

    /* ---- MASTER, TIMBRE */
    knob(Gp(G_VOLUME), "VOLUME", "MASTER", col(X0, 0.25f), R1);
    knob(P(P_PORTA), "PORTAMENTO", "PORTAMENTO", col(X0, 1.75f), R1, KR, 104.0f);
    knob(Gp(G_BALANCE), "BALANCE", "MAIN / SUB", col(X0, 0.25f), R2);
    knob(Gp(G_SPREAD), "VOICE SPREAD", "SPREAD", col(X0, 1.75f), R2);
    title("TIMBRE", col(X0, 1), R3, 100.0f);
    lever(Gp(G_TYPE), "TIMBRE TYPE", "TYPE", col(X0, 0), R3, {{"SPLIT", TT_SPLIT}, {"XFADE", TT_XFADE}, {"LAYER", TT_LAYER}});
    lever(Gp(G_EDIT), "PANEL", "PANEL", col(X0, 1), R3, {{"MAIN", 0}, {"SUB", 1}});
    knob(P(P_VDEPTH), "VOICE MODE DEPTH", "DEPTH", col(X0, 2), R3);
    area(X0, XV, col(X0, 1), R3);

    /* ---- VCO 1, VCO 2, MULTI ENGINE, MODULATION */
    title("VCO 1", col(XV, 1.5f), R1);
    title("VCO 2", col(XV, 1.5f), R2);
    title("MULTI ENGINE", col(XV, 2.5f), R3);
    title("MODULATION", col(XV, 4.5f), R1);
    const float ewave = 42.0f, emod = 50.0f;      /* (a column's levers stand in one line, whatever their names' lengths) */
    for (int o = 0; o < 2; o++) {
        const float y = o ? R2 : R1;
        const juce::String n = o ? "VCO 2 " : "VCO 1 ";
        const int b = o ? P_V2_WAVE : P_V1_WAVE;
        lever(P(b), n + "WAVE", "WAVE", col(XV, 0), y, {{"", W_SQR}, {"", W_TRI}, {"", W_SAW}}, ewave, true);
        octave(b + 1, n + "OCTAVE", col(XV, 1), y);
        knob(P(b + 2), n + "PITCH", "PITCH", col(XV, 2), y);
        knob(P(b + 3), n + "SHAPE", "SHAPE", col(XV, 3), y);
    }
    lever(P(P_PEG_TGT), "PITCH EG", "PITCH EG", col(XV, 4), R1, {{"VCO 2", 0}, {"VCO 1+2", 1}, {"ALL", 2}}, emod);
    knob(P(P_PEG_INT), "PITCH EG INT", "INT", col(XV, 5), R1);
    lever(P(P_SYNCRING), "SYNC / RING", "SYNC / RING", col(XV, 4), R2, {{"RING", SR_RING}, {"OFF", SR_OFF}, {"SYNC", SR_SYNC}}, emod);
    knob(P(P_XMOD), "CROSS MOD", "CROSS MOD", col(XV, 5), R2);
    lever(P(P_M_ENGINE), "MULTI ENGINE", "TYPE", col(XV, 0), R3, {{"NOISE", M_NOISE}, {"VPM", M_VPM}, {"USR", M_USR}}, ewave)->then = [this](int) { message("MULTI  " + multiName()); };
    octave(P_M_OCT, "MULTI OCTAVE", col(XV, 1), R3);
    {
        auto *s = add<Seg>(*this);
        s->setBounds(juce::Rectangle<float>(152.0f, 44.0f).withCentre({col(XV, 2.5f), R3}).toNearestInt());
        knob([s] { return s->param(); }, "MULTI TYPE", "SELECT", col(XV, 4), R3);
    }
    knob(P(P_M_SHAPE), "MULTI SHAPE", "SHAPE", col(XV, 5), R3);
    area(XV, XM, col(XV, 1.5f), R1);

    /* ---- MIXER */
    title("MIXER", col(XM, 0), R1, 84.0f);
    knob(P(P_MIX_1), "VCO 1 LEVEL", "VCO 1", col(XM, 0), R1);
    knob(P(P_MIX_2), "VCO 2 LEVEL", "VCO 2", col(XM, 0), R2);
    knob(P(P_MIX_M), "MULTI LEVEL", "MULTI", col(XM, 0), R3);
    area(XM, XF, col(XM, 0), R1);

    /* ---- FILTER */
    title("FILTER", col(XF, 1), R1, 80.0f);
    knob(P(P_CUTOFF), "CUTOFF", "CUTOFF", col(XF, 1), R1 + 15.0f, KRB);
    knob(P(P_RESO), "RESONANCE", "RESONANCE", col(XF, 0.25f), R2);
    knob(P(P_EGINT), "EG INT", "EG INT", col(XF, 1.75f), R2);
    lever(P(P_DRIVE), "DRIVE", "DRIVE", col(XF, 0), R3, {{"100", 2}, {"50", 1}, {"0%", 0}});
    lever(P(P_LOWCUT), "LOW CUT", "LOW CUT", col(XF, 1), R3, {{"ON", 1}, {"OFF", 0}});
    lever(P(P_KEYTRK), "KEYTRACK", "KEYTRACK", col(XF, 2), R3, {{"100", 2}, {"50", 1}, {"0%", 0}});
    area(XF, XE, col(XF, 1), R1);

    /* ---- AMP EG, EG, LFO */
    const float em = (XE + XX) * 0.5f, c4 = (XX - XE) / 4.0f, c5 = (XX - XE - 4.0f) / 5.0f;
    title("AMP EG", em, R1);
    title("EG", em, R2);
    title("LFO", em, R3);
    const char *EN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    for (int i = 0; i < 4; i++) {
        const float x = em + c4 * ((float)i - 1.5f);
        knob(P(P_AA + i), "AMP " + juce::String(EN[i]), EN[i], x, R1);
        knob(P(P_EA + i), "EG " + juce::String(EN[i]), EN[i], x, R2);
    }
    lever(P(P_LFO_WAVE), "LFO WAVE", "WAVE", em - 2.0f * c5, R3, {{"", W_SQR}, {"", W_TRI}, {"", W_SAW}}, 0.0f, true);
    lever(P(P_LFO_MODE), "LFO MODE", "MODE", em - c5, R3, {{"BPM", LM_BPM}, {"SLOW", LM_SLOW}, {"FAST", LM_FAST}});
    knob(P(P_LFO_RATE), "LFO RATE", "RATE", em, R3);
    knob(P(P_LFO_INT), "LFO INT", "INT", em + c5, R3);
    lever(P(P_LFO_TGT), "LFO TARGET", "TARGET", em + 2.0f * c5, R3, {{"CUTOFF", LT_CUTOFF}, {"SHAPE", LT_SHAPE}, {"PITCH", LT_PITCH}});
    area(XE, XX, em, R1);

    /* ---- MOD EFFECT, DELAY / REVERB, VELOCITY */
    const float efx = 46.0f;
    title("MOD EFFECT", col(XX, 1), R1);
    title("DELAY / REVERB", col(XX, 1), R2);
    title("VELOCITY", col(XX, 1.5f), R3);
    lever(P(P_FXM_ON), "MOD EFFECT", "", col(XX, 0), R1, {{"ON", 1}, {"OFF", 0}}, efx);
    knob(P(P_FXM_SPEED), "MOD EFFECT SPEED", "SPEED", col(XX, 1), R1);
    knob(P(P_FXM_DEPTH), "MOD EFFECT DEPTH", "DEPTH", col(XX, 2), R1);
    lever(P(P_FXD_MODE), "DELAY / REVERB", "", col(XX, 0), R2, {{"DELAY", DR_DELAY}, {"OFF", DR_OFF}, {"REV", DR_REVERB}}, efx);
    knob(P(P_FXD_TIME), "DELAY / REVERB TIME", "TIME", col(XX, 1), R2);
    knob(P(P_FXD_DEPTH), "DELAY / REVERB DEPTH", "DEPTH", col(XX, 2), R2);
    lever(Gp(G_VOICES), "VOICES", "VOICES", col(XX, 0), R3, {{"16", 1}, {"8", 0}}, efx);
    knob(P(P_VEL_EG), "EG VELOCITY", "EG", col(XX, 1), R3);
    knob(P(P_VEL_AMP), "AMP VELOCITY", "AMP", col(XX, 2), R3);
    area(XX, XL, col(XX, 1), R1);

    /* ---- L.F. COMP */
    title("L.F. COMP", col(XL, 0), R1, 84.0f);
    {
        auto *v = add<Vu>(*this);
        v->setBounds(juce::Rectangle<float>(62.0f, 62.0f).withCentre({col(XL, 0), R1}).toNearestInt());
        vu = v->getBounds().toFloat();
    }
    knob(Gp(G_LFC_GAIN), "L.F. COMP GAIN", "GAIN", col(XL, 0), R2);
    lever(Gp(G_LFC), "L.F. COMP", "", col(XL, 0), R3, {{"ON", 1}, {"OFF", 0}});
    area(XL, XR, col(XL, 0), R1);

    /* ================ the strip: VOICE MODE and SUB, ARPEGGIATOR, the display, PROGRAM EDIT and LOW SPLIT, PROGRAM; the same gap
     * between all, two rows of controls beside the display */
    const float yh = RS1 - 36.0f;
    header("VOICE MODE", 45.0f, 277.0f, yh);
    keys(47.0f, RS2, 46.0f, {{"SUB ON", "SUB ON", [this] { proc.setGlobal(G_SUB, proc.gvalue(G_SUB) ? 0 : 1); if (!proc.gvalue(G_SUB)) proc.setGlobal(G_EDIT, 0); },
                              [this] { return proc.gvalue(G_SUB) != 0; }, Gp(G_SUB)}});
    keys(47.0f, RS1, 46.0f, {{"VOICE MODE", "SELECT", [this, part] { proc.setValue(part(), P_VMODE, (proc.value(part(), P_VMODE) + 1) % 4); touch("DEPTH", proc.param(part(), P_VDEPTH)); },
                              {}, P(P_VMODE)}});
    static const char *const VN[4] = {"POLY", "MONO", "UNISON", "CHORD"};
    for (int m = 0; m < 4; m++) {
        const float x = 120.0f + 45.0f * (float)m;
        auto *b = keyAt({VN[m], "", [this, part, m] { proc.setValue(part(), P_VMODE, m); touch("DEPTH", proc.param(part(), P_VDEPTH)); }, [this, part, m] { return proc.value(part(), P_VMODE) == m; },
                         P(P_VMODE)}, {x - 21.0f, RS1 - 8.0f, 42.0f, 36.0f});
        b->led = true;
        legend(VN[m], x, RS1 + 22.0f, 46.0f, LP);
    }
    section(33.0f, MIDY, 296.0f, MIDY + 176.0f, 161.0f, yh, 100.0f);
    header("ARPEGGIATOR", 316.0f, 688.0f, yh);
    keys(318.0f, RS1, 47.0f, {{"ARP ON", "ON", [this, part] { proc.setValue(part(), P_ARP_ON, proc.value(part(), P_ARP_ON) ? 0 : 1); }, [this, part] { return proc.value(part(), P_ARP_ON) != 0; }, P(P_ARP_ON)},
                             {"LATCH", "LATCH", [this, part] { proc.setValue(part(), P_ARP_LATCH, proc.value(part(), P_ARP_LATCH) ? 0 : 1); }, [this, part] { return proc.value(part(), P_ARP_LATCH) != 0; }, P(P_ARP_LATCH)}});
    knob(P(P_ARP_TYPE), "ARP TYPE", "TYPE", 462.0f, RS1, KRS, 66.0f);
    knob(P(P_ARP_RANGE), "ARP RANGE", "RANGE", 530.0f, RS1, KRS, 66.0f);
    knob(P(P_ARP_RATE), "ARP RATE", "RATE", 598.0f, RS1, KRS, 66.0f);
    knob(Gp(G_TEMPO), "TEMPO", "TEMPO", 666.0f, RS1, KRS, 66.0f);
    section(306.0f, MIDY, 704.0f, MIDY + 120.0f, 502.0f, yh, 110.0f);
    {
        auto *o = add<Oled>(*this);
        auto r = juce::Rectangle<float>(464.0f, 128.0f).withCentre({959.0f, RS});
        o->setBounds(r.toNearestInt());
        for (int i = 0; i < NCELLS; i++) {
            auto *c = new Cell(*this, i);
            comps.emplace_back(c);
            live.push_back(c);
            cells.push_back(c);
            o->addAndMakeVisible(*c);
            const float cw = 438.0f / 4.0f, ch = 46.0f;
            c->setBounds(juce::Rectangle<float>(13.0f + cw * (float)(i % 4), 32.0f + ch * (float)(i / 4), cw, ch - 1.0f).toNearestInt());
        }
    }
    header("PROGRAM EDIT", 1230.0f, 1674.0f, yh);
    static const char *const PN[8] = {"PLAY", "VOICE", "WHEEL", "LFO", "MULTI", "MOD FX", "DLY/REV", "GLOBAL"};
    std::vector<K> pk;
    for (int i = 0; i < 8; i++)
        pk.push_back({juce::String("PAGE ") + PN[i], PN[i], [this, i] { setPage(i); }, [this, i] { return pageNow == i; }, {}});
    keys(1232.0f, RS1, 55.0f, pk);
    /* LOW SPLIT: the low keys an octave or two down, from which key, how loud */
    header("LOW SPLIT", 1230.0f, 1674.0f, RS2 - 36.0f);
    keys(1232.0f, RS2, 55.0f, {{"LOW SPLIT OCTAVE", "OCTAVE", [this] { proc.setGlobal(G_LOW_OCT, (proc.gvalue(G_LOW_OCT) + 1) % 3); touch("LOW OCTAVE", proc.gparam(G_LOW_OCT)); }, {}, Gp(G_LOW_OCT)}});
    static const char *const LN[3] = {"0", "-1", "-2"};
    for (int m = 0; m < 3; m++) {
        const float x = 1319.0f + 36.0f * (float)m;
        auto *b = keyAt({"LOW SPLIT OCTAVE", "", [this, m] { proc.setGlobal(G_LOW_OCT, m); touch("LOW OCTAVE", proc.gparam(G_LOW_OCT)); }, [this, m] { return proc.gvalue(G_LOW_OCT) == m; }, Gp(G_LOW_OCT)},
                        {x - 17.0f, RS2 - 8.0f, 34.0f, 36.0f});
        b->led = true;
        legend(LN[m], x, RS2 + 22.0f, 34.0f, LP);
    }
    {
        auto *n = add<NoteScreen>(*this);
        n->setBounds(juce::Rectangle<float>(76.0f, 34.0f).withCentre({1482.0f, RS2}).toNearestInt());
    }
    knob(Gp(G_LOW_NOTE), "LOW SPLIT POINT", "SPLIT", 1563.0f, RS2, KRS, 66.0f);
    knob(Gp(G_LOW_LEVEL), "LOW SPLIT LEVEL", "LEVEL", 1644.0f, RS2, KRS, 66.0f);
    section(1218.0f, RS2 - 52.0f, 1686.0f, RS2 + 56.0f, 1452.0f, RS2 - 36.0f, 100.0f);
    header("PROGRAM", 1713.0f, 1915.0f, yh);
    keys(1715.0f, RS1, 49.5f, {{"PREV", "PREV", [this] { stepProgram(-1); }, {}, {}}, {"NEXT", "NEXT", [this] { stepProgram(1); }, {}, {}}, {"WRITE", "WRITE", [this] { writeDialog(); }, {}, {}},
                              {"PANIC", "PANIC", [this] { proc.command(VorspielProcessor::C_PANIC); message("ALL NOTES OFF"); }, {}, {}}});
}

std::vector<szoom::Section> Panel::zoomSections() { return sections; }

/* ------------------------------------------------------------------------ the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float wood = 25.0f;
    auto face = Rectangle<float>(wood, 0.0f, (float)W - 2.0f * wood, (float)H);
    drawPanelFace(g, face, sc);
    drawWood(g, {0.0f, 0.0f, wood, (float)H}, sc, 13, true);
    drawWood(g, {(float)W - wood, 0.0f, wood, (float)H}, sc, 14, false);
    {   /* where the panel meets the wood: a dark gap; the panel's folded upper edge */
        for (float x : {wood, (float)W - wood}) {
            g.setColour(Colours::black.withAlpha(0.9f));
            g.fillRect(x - 1.0f, 0.0f, 2.0f, (float)H);
        }
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.16f), 0.0f, 0.0f, Colours::transparentWhite, 0.0f, 2.6f, false));
        g.fillRect(face.withHeight(2.6f));
    }
    for (float x : {wood, (float)W - wood}) {    /* the cheeks stand higher: the left one shades the panel, the right one lends it a little of its warmth */
        const bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(left ? Colours::black.withAlpha(0.42f) : Colour(0xff9c5c38).withAlpha(0.13f), x, 0.0f, Colour(left ? 0x00000000 : 0x009c5c38), x + (left ? 13.0f : -20.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 13.0f, (float)H) : Rectangle<float>(x - 20.0f, 0.0f, 20.0f, (float)H));
    }
    drawWear(g, face.reduced(4.0f, 14.0f), 1.0f / jmax(1.0f, sc));
    /* the knobs */
    std::vector<Knob *> kn;
    for (auto *c : getChildren())
        if (auto *k = dynamic_cast<Knob *>(c))
            kn.push_back(k);
    std::stable_sort(kn.begin(), kn.end(), [](Knob *a, Knob *b) { return a->at.y < b->at.y; });
    int seed = 1;
    for (auto *k : kn)
        drawKnobBody(g, k->at, k->R, seed++);
    g.setColour(Colour(0xffd6d5cf).withAlpha(0.88f));
    for (auto &l : lines)
        g.drawLine(l, 1.2f);
    for (auto &l : legends) {
        if (l.icon >= 0) {
            g.setColour(col::legend);
            drawWaveIcon(g, l.r, l.icon, 1.3f);
        } else
            drawLegend(g, l.text, l.r, l.size, l.just);
    }
    for (auto &r : keyRows)
        drawKeySlot(g, r);
    drawVuFace(g, vu.getCentre(), vu.getWidth() * 0.5f - 2.0f);
    /* the name at the lower right, the maker small under the display, both ending on one line */
    drawWordmark(g, {1691.0f, RS + 63.0f, 224.0f, 42.0f}, "vorspiel", "POLYPHONIC SYNTHESIZER");
    drawTag(g, {959.0f - 45.0f, RS + 76.0f, 90.0f, 18.0f});
    {   /* dust and fluff, between the parts */
        std::vector<Rectangle<float>> parts;
        for (auto *c : getChildren())
            if (auto *b = dynamic_cast<Btn *>(c))    /* (their bounds have the glow's room round them) */
                parts.push_back((b->face + b->getPosition().toFloat()).expanded(4.0f));   /* (and its slot) */
            else if (auto *k = dynamic_cast<Knob *>(c))
                parts.push_back(Rectangle<float>(k->R * 1.9f, k->R * 1.9f).withCentre(k->at));
            else if (dynamic_cast<Led *>(c) == nullptr && dynamic_cast<Lever *>(c) == nullptr)
                parts.push_back(c->getBounds().toFloat().expanded(2.0f));
        for (auto &q : slots)
            parts.push_back(Rectangle<float>(18.0f, q.h + 4.0f).withCentre(q.c));
        std::vector<Rectangle<float>> print{{1789.0f, RS + 55.0f, 130.0f, 52.0f}, {909.0f, RS + 71.0f, 100.0f, 28.0f}, {HELPX - 36.0f, HELPY - 17.0f, 72.0f, 34.0f}};
        for (auto &l : legends) {
            const float tw = l.icon >= 0 ? l.r.getWidth() : textWidth(font(Face::title, l.size).withExtraKerningFactor(0.045f), l.text);
            print.push_back(l.just == Justification::centredLeft || l.icon >= 0 ? l.r.withWidth(tw) : l.r.withSizeKeepingCentre(tw, l.r.getHeight()));
        }
        for (auto *c : getChildren())
            if (dynamic_cast<Led *>(c) != nullptr)
                print.push_back(Rectangle<float>(12.0f, 12.0f).withCentre(c->getBounds().toFloat().getCentre()));
        drawDust(g, face.reduced(2.0f, 3.0f), parts, print, 620, 14, 4711);
    }
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) {
            background = keptFace->img;
            backgroundScale = full;
        }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background;
        keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    /* a knob moved from outside (a learned controller, the host's automation): its name and value on the display */
    if (int i = watch.poll(proc); i >= 0)
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(proc.getParameters()[i]))
            if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() == false)
                touch(rp->getName(40).toUpperCase(), rp);
}

/* ============================================================================== the editor === */
VorspielEditor::VorspielEditor(VorspielProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, VorspielPanel::W, VorspielPanel::H);
    zoom.setSections(panel.zoomSections());
    const double W = VorspielPanel::W, H = VorspielPanel::H;
    /* the window: never larger than the screen; the first time at most its own size and ~70 % of the screen (FL Studio
     * puts its own frame round it), after that as it was left */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 1.6, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    const double first = juce::jmin(1.0, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("VORSPIEL", first);
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "VORSPIEL");
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c))
            return k->tip();
        if (auto *b = dynamic_cast<Btn *>(&c))
            return b->tip();
        if (auto *l = dynamic_cast<Lever *>(&c))
            return l->tip();
        if (auto *l = dynamic_cast<Cell *>(&c))
            return l->tip();
        return {};
    });
    if (welcome::pending("VORSPIEL")) {
        welcome::Card::Info wi;
        wi.plugin = "VORSPIEL";
        wi.title = "VORSPIEL";
        wi.glow = vsui::col::cyan;
        for (int i = 1; i < NFACTORY && i <= 3; i++)
            wi.signature.add(juce::String(FACTORY[i].name).fromFirstOccurrenceOf("SIGNATURE ", false, false));
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<VorspielEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

/* "?" and Ko-fi: side by side under the MULTI ENGINE's display */
void VorspielEditor::placeHelp()
{
    const float w = (float)VorspielPanel::W, h = (float)VorspielPanel::H;
    help.kofiAt((HELPX + HELPD * 0.5f) / w, HELPY / h);
    help.place((HELPX - HELPD * 0.5f) / w, HELPY / h, 27.0f / w);
}

void VorspielEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    float s = (float)getWidth() / (float)VorspielPanel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("VORSPIEL", (double)s);
}

juce::AudioProcessorEditor *VorspielProcessor::createEditor()
{
    auto *e = new VorspielEditor(*this);
    return e;
}
