/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "WindowSize.h"
#include "ui/Render.h"

using namespace vsui;
using namespace vs;
using Panel = VorspielPanel;

namespace
{
constexpr float KD = 64.0f;                      /* a knob's size (with its scale) */
constexpr float KS = 54.0f;                      /* a small one's */
constexpr float KB = 98.0f;                      /* CUTOFF */
constexpr float BW = 40.0f, BH = 24.0f;          /* a button's face */
constexpr float LS = 13.0f, LP = 11.0f;          /* the legends' size; a switch's positions */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */
/* the three rows of controls (their middles), the strip below */
constexpr float R1 = 94.0f, R2 = 222.0f, R3 = 350.0f, RS = 500.0f, TOPY = 34.0f, MIDY = 412.0f;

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

    /* its scale and its body are printed and rendered with the panel (REEVES' knob: its shadow falls past its bounds);
       here only its line */
    void paint(juce::Graphics &g) override
    {
        rvart::knobPointer(g, capOf(getLocalBounds().toFloat()), juce::jlimit(0.0f, 1.0f, shownPos), 2.4f / juce::MathConstants<float>::pi,
                           rvart::BLACK, 1 + getX() * 7 + getY() * 131);
    }
    static juce::Rectangle<float> capOf(juce::Rectangle<float> r)
    {
        float d = juce::jmin(r.getWidth(), r.getHeight()) * 0.70f;
        return r.withSizeKeepingCentre(d, d);
    }
    bool isBipolar()
    {
        auto *ip = dynamic_cast<juce::AudioParameterInt *>(target());
        return ip != nullptr && (bip || ip->getRange().getStart() < 0);
    }
    bool bip = false;                            /* (a 0..1023 knob whose middle is nought) */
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
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on, juce::String lbl)
        : onPress(std::move(press)), isOn(std::move(on)), label(std::move(lbl))
    {
        setRepaintsOnMouseActivity(true);
    }
    std::function<juce::RangedAudioParameter *()> param;
    void paint(juce::Graphics &g) override
    {
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        int k = (lit ? 1 : 0) | (down ? 2 : 0) | (isMouseOver() ? 4 : 0);
        auto r = getLocalBounds().toFloat();
        auto face = r.withSizeKeepingCentre(BW, BH);
        if (sc != cacheScale) {
            for (auto &c : cache)
                c = juce::Image();
            cacheScale = sc;
        }
        if (cache[k].isNull()) {
            cache[k] = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(r.getWidth() * sc)), juce::jmax(1, (int)std::ceil(r.getHeight() * sc)), true);
            juce::Graphics cg(cache[k]);
            cg.addTransform(juce::AffineTransform::scale(sc));
            const int seed = getX() * 31 + getY() * 17;   /* (no two keys sit exactly alike) */
            juce::Random rnd(seed);
            float ang = (rnd.nextFloat() - 0.5f) * 0.026f, ox = (rnd.nextFloat() - 0.5f) * 0.7f, oy = (rnd.nextFloat() - 0.5f) * 0.6f;
            cg.addTransform(juce::AffineTransform::rotation(ang, face.getCentreX(), face.getCentreY()).translated(ox, oy));
            drawButton(cg, face, lit, down, isMouseOver());
            drawButtonWear(cg, face.withTrimmedBottom(2.4f).reduced(1.0f), lit, seed);
        }
        g.drawImage(cache[k], r, juce::RectanglePlacement::stretchToFit);
    }
    bool hitTest(int x, int y) override
    {
        return getLocalBounds().toFloat().withSizeKeepingCentre(BW + 8.0f, BH + 10.0f).contains((float)x, (float)y);
    }
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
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
    juce::Image cache[8];
    float cacheScale = 0.0f;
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
        const float n = (float)vals.size();
        const float t = vals.size() < 2 ? 0.0f : 2.0f * (float)pos / (n - 1.0f) - 1.0f;
        drawLever(g, getLocalBounds().toFloat().getCentre(), t, slotH(vals.size()) * 0.5f - 8.0f, getX() * 31 + getY() * 17);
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
    /* the glass: a soft reflection without edges, lighter at the top, the frame's shadow at the bottom */
    ColourGradient rf(Colours::white.withAlpha(0.07f), r.getX(), r.getY(), Colours::white.withAlpha(0.0f), r.getX(), r.getCentreY(), false);
    g.setGradientFill(rf);
    g.fillRoundedRectangle(r, 3.0f);
    ColourGradient lamp(Colours::white.withAlpha(0.05f), r.getX() + r.getWidth() * 0.18f, r.getY(), Colours::white.withAlpha(0.0f),
                r.getX() + r.getWidth() * 0.45f, r.getBottom(), false);
    g.setGradientFill(lamp);
    g.fillRoundedRectangle(r, 3.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.0f), r.getX(), r.getBottom() - 8.0f, Colours::black.withAlpha(0.5f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(Colours::black);
    g.drawRoundedRectangle(r, 3.0f, 1.2f);
    g.setColour(Colours::white.withAlpha(0.08f));
    g.drawRoundedRectangle(r.reduced(1.2f), 2.5f, 0.6f);
}

class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<bool()> on) : isOn(std::move(on)) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { drawLed(g, getLocalBounds().toFloat().getCentre(), 6.5f, lit ? 1.0f : 0.0f); }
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
    void paint(juce::Graphics &g) override { drawVuNeedle(g, getLocalBounds().toFloat().reduced(4.0f), v); }
    void poll() override
    {
        const float want = juce::jlimit(0.0f, 1.0f, std::sqrt(panel.proc.reduction.load() / 14.0f));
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
        g.fillRoundedRectangle(r, 4.0f);
        ColourGradient gl(col::oled.withAlpha(0.06f), r.getCentreX(), r.getCentreY(), col::oled.withAlpha(0.0f), r.getRight(), r.getCentreY(), true);
        g.setGradientFill(gl);
        g.fillRoundedRectangle(r.reduced(2.0f), 4.0f);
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
        if (n == 2)
            put(prm, lo() + 1 - (intOf(prm) - lo()));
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
        {{"PROGRAM LEVEL", P_PGMLVL, false}, {"ANALOG DRIFT", P_VINTAGE, false}, {"PORTAMENTO", P_PORTAMODE, false}, {"EG LEGATO", P_LEGATO, false}, {"SPLIT POINT", G_SPLIT, true}},
        {{"WHEEL TO", P_WHEEL_TGT, false}, {"WHEEL RANGE", P_WHEEL_RNG, false}, {"BEND UP", P_BEND_UP, false}, {"BEND DOWN", P_BEND_DN, false}, {"TOUCH > CUTOFF", P_AT_CUT, false}, {"VEL > EG", P_VEL_EG, false}, {"VEL > AMP", P_VEL_AMP, false}},
        {{"LFO TO", P_LFO_TGT, false}, {"OSCILLATORS", P_LFO_OSC, false}, {"KEY SYNC", P_LFO_KSYNC, false}, {"VOICE SYNC", P_LFO_VSYNC, false}, {"RATE", P_LFO_RATE, false}, {"INT", P_LFO_INT, false}},
        {{"SHIFT-SHAPE", P_M_ALT, false}, {"ROUTING", P_M_ROUTE, false}, {"FEEDBACK", P_VPM_FB, false}, {"NOISE DEPTH", P_VPM_NOISE, false}, {"SHAPE MOD INT", P_VPM_SMOD, false}, {"MOD ATTACK", P_VPM_ATT, false}, {"MOD DECAY", P_VPM_DEC, false}, {"MOD KEYTRACK", P_VPM_KEY, false}},
        {{"EFFECT", P_FXM_TYPE, false}, {"KIND", -2, false}, {"SPEED", P_FXM_SPEED, false}, {"DEPTH", P_FXM_DEPTH, false}},
        {{"DELAY KIND", P_FXD_DLY, false}, {"REVERB KIND", P_FXD_REV, false}, {"TIME", P_FXD_TIME, false}, {"DEPTH", P_FXD_DEPTH, false}},
        {{"MASTER TUNE", G_TUNE, true}, {"QUALITY", G_QUALITY, true}, {"SPLIT POINT", G_SPLIT, true}, {"TEMPO", G_TEMPO, true}}};
    const auto &pg = PAGES[pageNow];
    const C &c = i < (int)pg.size() ? pg[(size_t)i] : NONE;
    name = c.n;
    const int part = proc.editPart();
    if (c.p == -2) {
        static const int S[4] = {P_FXM_CHO, P_FXM_ENS, P_FXM_PHA, P_FXM_FLA};
        return proc.param(part, S[proc.value(part, P_FXM_TYPE) & 3]);
    }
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
    auto title = [&](const juce::String &t, float cx, float cy, float w = 200.0f) { legend(t, cx, cy - 53.0f, w, 14.5f); };
    auto knob = [&](std::function<RP *()> t, const juce::String &tipName, const juce::String &lbl, float cx, float cy, float d = KD, float w = 90.0f) {
        auto *k = add<Knob>(*this, t, tipName);
        k->setBounds(juce::Rectangle<float>(d, d).withCentre({cx, cy}).toNearestInt());
        if (lbl.isNotEmpty())
            legend(lbl, cx, cy + d * 0.5f + 10.0f, w);
        return k;
    };
    /* a lever: its slot printed with the panel, its positions' names (or wave symbols) beside it, its name below */
    auto lever = [&](std::function<RP *()> t, const juce::String &tipName, const juce::String &lbl, float cx, float cy, std::vector<std::pair<juce::String, int>> v,
                     float nameW = 46.0f, bool waves = false, float w = 74.0f) {
        std::vector<int> vals;
        for (auto &q : v)
            vals.push_back(q.second);
        auto *l = add<Lever>(*this, t, vals, tipName);
        const float h = Lever::slotH(vals.size());
        l->setBounds(juce::Rectangle<float>(40.0f, h + 34.0f).withCentre({cx, cy}).toNearestInt());
        slots.push_back({{cx, cy}, h});
        const float reach = h * 0.5f - 8.0f;
        for (size_t i = 0; i < v.size(); i++) {
            const float y = cy + (v.size() < 2 ? 0.0f : 2.0f * (float)i / (float)(v.size() - 1) - 1.0f) * (reach + 1.0f);
            if (waves)
                legends.push_back({{}, {cx + 14.0f, y - 5.0f, 17.0f, 10.0f}, 0.0f, v[i].second == W_SQR ? 3 : v[i].second == W_TRI ? 0 : 1});
            else
                legends.push_back({v[i].first, {cx + 14.0f, y - 8.0f, nameW, 16.0f}, LP, -1, J::centredLeft});
        }
        if (lbl.isNotEmpty())
            legend(lbl, cx, cy + 42.0f, w);
        return l;
    };
    auto button = [&](std::function<void()> press, std::function<bool()> on, const juce::String &tipName, const juce::String &lbl, float cx, float cy,
                      std::function<RP *()> prm = nullptr, float w = 80.0f) {
        auto *b = add<Btn>(std::move(press), std::move(on), tipName);
        b->param = std::move(prm);
        b->setBounds(juce::Rectangle<float>(BW * 2.5f, BW * 2.5f).withCentre({cx, cy}).toNearestInt());   /* (room for its glow) */
        legend(lbl, cx, cy + 25.0f, w, LP + 0.5f);
        return b;
    };
    /* an octave switch: the lever and its LEDs, as on the hardware */
    auto octave = [&](int p, const juce::String &tipName, float cx, float cy) {
        lever(P(p), tipName, "OCTAVE", cx, cy, {{"", 3}, {"", 2}, {"", 1}, {"", 0}}, 10.0f);
        static const char *const N[4] = {"2'", "4'", "8'", "16'"};
        for (int i = 0; i < 4; i++) {
            const float y = cy + ((float)i - 1.5f) * 15.5f;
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

    /* ---- MASTER, TIMBRE */
    title("MASTER", 168.0f, R1);
    knob(Gp(G_VOLUME), "VOLUME", "VOLUME", 108.0f, R1);
    knob(P(P_PORTA), "PORTAMENTO", "PORTAMENTO", 226.0f, R1, KD, 100.0f);
    knob(Gp(G_BALANCE), "BALANCE", "MAIN / SUB", 108.0f, R2);
    knob(Gp(G_SPREAD), "VOICE SPREAD", "SPREAD", 226.0f, R2);
    title("TIMBRE", 120.0f, R3, 100.0f);
    lever(Gp(G_TYPE), "TIMBRE TYPE", "TYPE", 74.0f, R3, {{"SPLIT", TT_SPLIT}, {"XFADE", TT_XFADE}, {"LAYER", TT_LAYER}});
    lever(Gp(G_EDIT), "PANEL", "PANEL", 146.0f, R3, {{"MAIN", 0}, {"SUB", 1}}, 34.0f);
    knob(P(P_VDEPTH), "VOICE MODE DEPTH", "DEPTH", 232.0f, R3);
    rule(284.0f, TOPY, 396.0f);
    section(46.0f, 26.0f, 284.0f, MIDY, 168.0f, R1 - 53.0f, 90.0f);

    /* ---- VCO 1, VCO 2, MULTI ENGINE, MODULATION */
    const float xw = 312.0f, xo = 378.0f, xp = 482.0f, xs = 572.0f, xm = 660.0f, xi = 768.0f;
    title("VCO 1", 527.0f, R1);
    title("VCO 2", 527.0f, R2);
    title("MULTI ENGINE", 527.0f, R3);
    title("MODULATION", 726.0f, R1);
    for (int o = 0; o < 2; o++) {
        const float y = o ? R2 : R1;
        const juce::String n = o ? "VCO 2 " : "VCO 1 ";
        const int b = o ? P_V2_WAVE : P_V1_WAVE;
        lever(P(b), n + "WAVE", "WAVE", xw, y, {{"", W_SQR}, {"", W_TRI}, {"", W_SAW}}, 20.0f, true);
        octave(b + 1, n + "OCTAVE", xo, y);
        knob(P(b + 2), n + "PITCH", "PITCH", xp, y)->bip = true;
        knob(P(b + 3), n + "SHAPE", "SHAPE", xs, y);
    }
    lever(P(P_PEG_TGT), "PITCH EG", "PITCH EG", xm, R1, {{"VCO 2", 0}, {"VCO 1+2", 1}, {"ALL", 2}}, 54.0f);
    knob(P(P_PEG_INT), "PITCH EG INT", "INT", xi, R1)->bip = true;
    lever(P(P_SYNCRING), "SYNC / RING", "SYNC / RING", xm, R2, {{"RING", SR_RING}, {"OFF", SR_OFF}, {"SYNC", SR_SYNC}}, 40.0f, false, 86.0f);
    knob(P(P_XMOD), "CROSS MOD", "CROSS MOD", xi, R2);
    lever(P(P_M_ENGINE), "MULTI ENGINE", "TYPE", xw, R3, {{"NOISE", M_NOISE}, {"VPM", M_VPM}, {"USR", M_USR}}, 38.0f)->then = [this](int) { message("MULTI  " + multiName()); };
    octave(P_M_OCT, "MULTI OCTAVE", xo + 12.0f, R3);
    {
        auto *s = add<Seg>(*this);
        s->setBounds(juce::Rectangle<float>(168.0f, 46.0f).withCentre({540.0f, R3 - 2.0f}).toNearestInt());
        knob([s] { return s->param(); }, "MULTI TYPE", "SELECT", 672.0f, R3);
    }
    knob(P(P_M_SHAPE), "MULTI SHAPE", "SHAPE", xi, R3);
    rule(820.0f, TOPY, 396.0f);
    section(284.0f, 26.0f, 820.0f, MIDY, 527.0f, R1 - 53.0f, 80.0f);

    /* ---- MIXER */
    title("MIXER", 873.0f, R1);
    knob(P(P_MIX_1), "VCO 1 LEVEL", "VCO 1", 873.0f, R1);
    knob(P(P_MIX_2), "VCO 2 LEVEL", "VCO 2", 873.0f, R2);
    knob(P(P_MIX_M), "MULTI LEVEL", "MULTI", 873.0f, R3);
    rule(926.0f, TOPY, 396.0f);
    section(820.0f, 26.0f, 926.0f, MIDY, 873.0f, R1 - 53.0f, 70.0f);

    /* ---- FILTER */
    title("FILTER", 1074.0f, R1, 80.0f);
    knob(P(P_CUTOFF), "CUTOFF", "", 1074.0f, R1 + 14.0f, KB);
    legend("CUTOFF", 1074.0f, R1 + 72.0f);
    knob(P(P_RESO), "RESONANCE", "RESONANCE", 1016.0f, R2 + 18.0f);
    knob(P(P_EGINT), "EG INT", "EG INT", 1132.0f, R2 + 18.0f)->bip = true;
    lever(P(P_DRIVE), "DRIVE", "DRIVE", 966.0f, R3, {{"100", 2}, {"50", 1}, {"0%", 0}}, 28.0f);
    lever(P(P_LOWCUT), "LOW CUT", "LOW CUT", 1054.0f, R3, {{"ON", 1}, {"OFF", 0}}, 28.0f);
    lever(P(P_KEYTRK), "KEYTRACK", "KEYTRACK", 1146.0f, R3, {{"100", 2}, {"50", 1}, {"0%", 0}}, 28.0f, false, 80.0f);
    rule(1220.0f, TOPY, 396.0f);
    section(926.0f, 26.0f, 1220.0f, MIDY, 1074.0f, R1 - 53.0f, 76.0f);
    for (auto q : {juce::Point<float>(1074.0f, R1 + 14.0f), juce::Point<float>(1016.0f, R2 + 18.0f), juce::Point<float>(1132.0f, R2 + 18.0f)})
        played.push_back(q);

    /* ---- AMP EG, EG, LFO */
    title("AMP EG", 1414.0f, R1);
    title("EG", 1414.0f, R2);
    title("LFO", 1414.0f, R3);
    const char *EN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    for (int i = 0; i < 4; i++) {
        const float x = 1276.0f + 92.0f * (float)i;
        knob(P(P_AA + i), "AMP " + juce::String(EN[i]), EN[i], x, R1);
        knob(P(P_EA + i), "EG " + juce::String(EN[i]), EN[i], x, R2);
    }
    lever(P(P_LFO_WAVE), "LFO WAVE", "WAVE", 1248.0f, R3, {{"", W_SQR}, {"", W_TRI}, {"", W_SAW}}, 20.0f, true);
    lever(P(P_LFO_MODE), "LFO MODE", "MODE", 1314.0f, R3, {{"BPM", LM_BPM}, {"SLOW", LM_SLOW}, {"FAST", LM_FAST}}, 36.0f);
    knob(P(P_LFO_RATE), "LFO RATE", "RATE", 1405.0f, R3);
    knob(P(P_LFO_INT), "LFO INT", "INT", 1485.0f, R3);
    lever(P(P_LFO_TGT), "LFO TARGET", "TARGET", 1547.0f, R3, {{"CUTOFF", LT_CUTOFF}, {"SHAPE", LT_SHAPE}, {"PITCH", LT_PITCH}}, 46.0f);
    rule(1606.0f, TOPY, 396.0f);
    section(1220.0f, 26.0f, 1606.0f, MIDY, 1414.0f, R1 - 53.0f, 76.0f);

    /* ---- MOD EFFECT, DELAY / REVERB, VELOCITY */
    title("MOD EFFECT", 1716.0f, R1);
    title("DELAY / REVERB", 1716.0f, R2);
    title("VELOCITY", 1748.0f, R3);
    lever(P(P_FXM_ON), "MOD EFFECT", "", 1638.0f, R1, {{"ON", 1}, {"OFF", 0}}, 28.0f);
    knob(P(P_FXM_SPEED), "MOD EFFECT SPEED", "SPEED", 1719.0f, R1, KD, 70.0f);
    knob(P(P_FXM_DEPTH), "MOD EFFECT DEPTH", "DEPTH", 1790.0f, R1, KD, 70.0f);
    lever(P(P_FXD_MODE), "DELAY / REVERB", "", 1638.0f, R2, {{"DELAY", DR_DELAY}, {"OFF", DR_OFF}, {"REV", DR_REVERB}}, 38.0f);
    knob(P(P_FXD_TIME), "DELAY / REVERB TIME", "TIME", 1719.0f, R2, KD, 70.0f);
    knob(P(P_FXD_DEPTH), "DELAY / REVERB DEPTH", "DEPTH", 1790.0f, R2, KD, 70.0f);
    lever(Gp(G_VOICES), "VOICES", "VOICES", 1638.0f, R3, {{"16", 1}, {"8", 0}}, 24.0f);
    knob(P(P_VEL_EG), "EG VELOCITY", "EG", 1719.0f, R3, KD, 60.0f);
    knob(P(P_VEL_AMP), "AMP VELOCITY", "AMP", 1790.0f, R3, KD, 60.0f);
    rule(1832.0f, TOPY, 396.0f);
    section(1606.0f, 26.0f, 1832.0f, MIDY, 1716.0f, R1 - 53.0f, 110.0f);

    /* ---- L.F. COMP */
    title("L.F. COMP", 1874.0f, R1, 84.0f);
    {
        auto *v = add<Vu>(*this);
        auto r = juce::Rectangle<float>(66.0f, 48.0f).withCentre({1874.0f, R1 + 2.0f});
        v->setBounds(r.expanded(4.0f).toNearestInt());
        vus.push_back(v->getBounds().toFloat().reduced(4.0f));
    }
    knob(Gp(G_LFC_GAIN), "L.F. COMP GAIN", "GAIN", 1874.0f, R2, KD, 70.0f);
    lever(Gp(G_LFC), "L.F. COMP", "", 1862.0f, R3, {{"ON", 1}, {"OFF", 0}}, 28.0f);
    section(1832.0f, 26.0f, 1918.0f, MIDY, 1874.0f, R1 - 53.0f, 80.0f);

    lines.push_back({56.0f, MIDY, 1904.0f, MIDY});

    /* ================ the strip: SUB, VOICE MODE, ARPEGGIATOR, the display, PROGRAM EDIT, PROGRAM */
    const float st = 436.0f, sb = 560.0f;
    auto stitle = [&](const juce::String &t, float cx, float w = 200.0f) { legend(t, cx, st + 4.0f, w, 14.5f); };
    stitle("SUB", 82.0f, 60.0f);
    button([this] { proc.setGlobal(G_SUB, proc.gvalue(G_SUB) ? 0 : 1); if (!proc.gvalue(G_SUB)) proc.setGlobal(G_EDIT, 0); },
           [this] { return proc.gvalue(G_SUB) != 0; }, "SUB ON", "ON", 82.0f, RS, Gp(G_SUB), 50.0f);
    rule(116.0f, st, sb);
    stitle("VOICE MODE", 238.0f);
    static const char *const VN[4] = {"POLY", "MONO", "UNISON", "CHORD"};
    for (int m = 0; m < 4; m++)
        button([this, part, m] { proc.setValue(part(), P_VMODE, m); touch("DEPTH", proc.param(part(), P_VDEPTH)); }, [this, part, m] { return proc.value(part(), P_VMODE) == m; },
               VN[m], VN[m], 151.0f + 58.0f * (float)m, RS, P(P_VMODE), 58.0f);
    rule(361.0f, st, sb);
    section(46.0f, MIDY, 361.0f, 576.0f, 238.0f, st + 4.0f, 110.0f);
    stitle("ARPEGGIATOR", 570.0f);
    button([this, part] { proc.setValue(part(), P_ARP_ON, proc.value(part(), P_ARP_ON) ? 0 : 1); }, [this, part] { return proc.value(part(), P_ARP_ON) != 0; }, "ARP ON", "ON",
           396.0f, RS, P(P_ARP_ON), 50.0f);
    button([this, part] { proc.setValue(part(), P_ARP_LATCH, proc.value(part(), P_ARP_LATCH) ? 0 : 1); }, [this, part] { return proc.value(part(), P_ARP_LATCH) != 0; }, "LATCH", "LATCH",
           454.0f, RS, P(P_ARP_LATCH), 58.0f);
    knob(P(P_ARP_TYPE), "ARP TYPE", "TYPE", 520.0f, RS - 3.0f, KS, 66.0f);
    knob(P(P_ARP_RANGE), "ARP RANGE", "RANGE", 588.0f, RS - 3.0f, KS, 66.0f);
    knob(P(P_ARP_RATE), "ARP RATE", "RATE", 656.0f, RS - 3.0f, KS, 66.0f);
    knob(Gp(G_TEMPO), "TEMPO", "TEMPO", 724.0f, RS - 3.0f, KS, 66.0f);
    rule(766.0f, st, sb);
    section(361.0f, MIDY, 766.0f, 576.0f, 570.0f, st + 4.0f, 120.0f);
    {
        auto *o = add<Oled>(*this);
        auto r = juce::Rectangle<float>(470.0f, 128.0f).withCentre({1014.0f, 498.0f});
        o->setBounds(r.toNearestInt());
        for (int i = 0; i < NCELLS; i++) {
            auto *c = new Cell(*this, i);
            comps.emplace_back(c);
            live.push_back(c);
            cells.push_back(c);
            o->addAndMakeVisible(*c);
            const float cw = 442.0f / 4.0f, ch = 46.0f;
            c->setBounds(juce::Rectangle<float>(14.0f + cw * (float)(i % 4), 32.0f + ch * (float)(i / 4), cw, ch - 1.0f).toNearestInt());
        }
    }
    rule(1262.0f, st, sb);
    stitle("PROGRAM EDIT", 1430.0f);
    static const char *const PN[8] = {"PLAY", "VOICE", "WHEEL", "LFO", "MULTI", "MOD FX", "DLY / REV", "GLOBAL"};
    for (int i = 0; i < 8; i++)
        button([this, i] { setPage(i); }, [this, i] { return pageNow == i; }, juce::String("PAGE ") + PN[i], PN[i], 1301.0f + 86.0f * (float)(i % 4), 470.0f + 56.0f * (float)(i / 4), nullptr, 84.0f);
    rule(1598.0f, st, sb);
    stitle("PROGRAM", 1758.0f);
    button([this] { stepProgram(-1); }, [] { return false; }, "PREV", "PREV", 1650.0f, RS);
    button([this] { stepProgram(1); }, [] { return false; }, "NEXT", "NEXT", 1722.0f, RS);
    button([this] { writeDialog(); }, [] { return false; }, "WRITE", "WRITE", 1794.0f, RS);
    button([this] { proc.command(VorspielProcessor::C_PANIC); message("ALL NOTES OFF"); }, [] { return false; }, "PANIC", "PANIC", 1866.0f, RS);
}

std::vector<szoom::Section> Panel::zoomSections() { return sections; }

/* ------------------------------------------------------------------------ the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float wood = 40.0f;
    auto face = Rectangle<float>(wood, 0.0f, (float)W - 2.0f * wood, (float)H);
    drawPanelFace(g, face, sc);
    drawWood(g, {0.0f, 0.0f, wood, (float)H}, sc, 13, true);
    drawWood(g, {(float)W - wood, 0.0f, wood, (float)H}, sc, 14, true);
    {   /* where the panel meets the wood: a dark gap, the panel's edge catching a little light */
        g.setColour(Colours::black.withAlpha(0.85f));
        g.fillRect(wood - 1.4f, 0.0f, 2.2f, (float)H);
        g.fillRect((float)W - wood - 0.8f, 0.0f, 2.2f, (float)H);
        g.setColour(Colours::white.withAlpha(0.10f));
        g.fillRect(wood + 1.0f, 0.0f, 0.8f, (float)H);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.13f), 0.0f, 0.0f, Colours::transparentWhite, 0.0f, 3.0f, false));   /* the folded upper edge */
        g.fillRect(face.withHeight(3.0f));
        g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, (float)H - 7.0f, Colours::black.withAlpha(0.6f), 0.0f, (float)H, false));
        g.fillRect(face.withTop((float)H - 7.0f));
    }
    for (auto c : {Point<float>(56.0f, 14.0f), Point<float>((float)W - 56.0f, 14.0f), Point<float>(56.0f, (float)H - 16.0f), Point<float>((float)W - 56.0f, (float)H - 16.0f)})
        drawScrew(g, c, 4.2f);
    drawWear(g, face.reduced(4.0f, 14.0f), 1.0f / jmax(1.0f, sc), played);
    g.setColour(col::line.withAlpha(0.72f));
    for (auto &l : lines)
        g.drawLine(l, 1.1f);
    for (auto &l : legends) {
        if (l.icon >= 0) {
            g.setColour(col::legend);
            drawWaveIcon(g, l.r, l.icon, 1.4f);
        } else
            drawLegend(g, l.text, l.r, l.size, l.just);
    }
    for (auto *c : getChildren())   /* the knobs' scales: printed on the panel */
        if (auto *kn = dynamic_cast<Knob *>(c))
            drawReevesScale(g, c->getBounds().toFloat(), kn->isBipolar());
    for (auto &s : slots)
        drawLeverSlot(g, s.c, s.h);
    for (auto &v : vus)
        drawVuFace(g, v);
    /* the knobs (REEVES'), each its own, with its shadow, all lit alike */
    int seed = 1;
    for (auto *c : getChildren())
        if (dynamic_cast<Knob *>(c) != nullptr)
            rvart::knobBody(g, Knob::capOf(c->getBounds().toFloat()), seed++, rvart::BLACK);
    /* the bottom strip: the name on its sticker, the maker's tag */
    drawSticker(g, {68.0f, 594.0f, 220.0f, 46.0f}, "VORSPIEL", 2212);
    drawLegend(g, "POLYPHONIC SYNTHESIZER", {302.0f, 608.0f, 230.0f, 18.0f}, 11.0f, Justification::centredLeft, col::dim);
    drawTag(g, {(float)W - 208.0f, 604.0f, 140.0f, 28.0f});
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
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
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
    help.place(0.5173f, 0.9251f, 0.016f);   /* ? and Ko-fi: under the display's middle, level with the tag */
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

void VorspielEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.5173f, 0.9251f, 0.016f);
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
