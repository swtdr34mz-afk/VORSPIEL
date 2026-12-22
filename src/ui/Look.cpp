/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include <memory>
#include <vector>
#include "Look.h"
#include "BinaryData.h"

namespace vsui
{
/* the fonts and the tag: plain pointers, made when first drawn and freed when the last editor closes. Never function
 * statics: those are freed while the host unloads the DLL, under Windows' loader lock (PROPHET 67's lesson) */
struct Store
{
    juce::Typeface::Ptr t[4];
    juce::Image tag;
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr)
    {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowBold_ttf, BinaryData::BarlowBold_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::ShareTechMonoRegular_ttf, BinaryData::ShareTechMonoRegular_ttfSize);
        store->tag = juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
    }
    return *store;
}
UiResources::~UiResources()
{
    /* (the last editor closed: the fonts and the tag let go here, on the message thread, never when the
     * host unloads the plugin: on Windows that runs under the loader's lock) */
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}

juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(height)); }

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panel);
    setColour(PopupMenu::backgroundColourId, Colour(0xff1f2023));
    setColour(PopupMenu::textColourId, col::legend);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff8e1c20));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::orange);
    setColour(AlertWindow::backgroundColourId, Colour(0xff1f2023));
    setColour(AlertWindow::textColourId, col::legend);
    setColour(TextEditor::backgroundColourId, Colour(0xff0b0b0c));
    setColour(TextEditor::textColourId, col::legend);
    setColour(TextButton::buttonColourId, Colour(0xff2d2e31));
}

juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return get().t[0]; }

void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::orange.withAlpha(0.7f));
    g.drawRect(0, 0, w, h, 1);
}

/* ------------------------------------------------------------------------------- the knob --- */
/* A tall cylinder of satin black, seen from the player's side: its flat top a little above the middle of its foot, the
 * side below it catching the lamp in a soft stripe, a turned edge all round. No scale: the short white line is all. */
juce::Point<float> knobTop(juce::Point<float> c, float R) { return c.translated(0.0f, -R * 0.20f); }

void drawKnobBody(juce::Graphics &g, juce::Point<float> c, float R, int seed)
{
    using namespace juce;
    Random rnd(seed * 7919 + 11);
    const auto t = knobTop(c, R), b = c.translated(0.0f, R * 0.52f);
    /* the shadow: long, away from the lamp at the upper left, soft at its end; and the dark close under the foot */
    for (int i = 7; i >= 1; i--) {
        const float k = (float)i / 7.0f;
        g.setColour(Colours::black.withAlpha(0.105f));
        Path p;
        p.startNewSubPath(b);
        p.lineTo(b + Point<float>(R * 0.80f, R * 0.16f) * (0.45f + 0.55f * k));
        g.strokePath(p, PathStrokeType(R * (1.66f + 0.34f * k), PathStrokeType::curved, PathStrokeType::rounded));
    }
    auto disc = [](Point<float> m, float r) { return Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(m); };
    g.setColour(Colours::black.withAlpha(0.75f));
    g.fillEllipse(disc(b.translated(0.0f, 1.2f), R * 1.03f));
    /* the side: from the foot's circle up to the top's */
    Path side;
    side.startNewSubPath(t.x - R, t.y);
    side.lineTo(b.x - R, b.y);
    side.addCentredArc(b.x, b.y, R, R, 0.0f, MathConstants<float>::pi * 1.5f, MathConstants<float>::pi * 0.5f, false);
    side.lineTo(t.x + R, t.y);
    side.closeSubPath();
    const float v = 0.92f + 0.16f * rnd.nextFloat();
    ColourGradient sg(Colour(0xff08080a), b.x - R, 0.0f, Colour(0xff050506), b.x + R, 0.0f, false);
    sg.addColour(0.10, Colour(0xff17181b).withMultipliedBrightness(v));
    sg.addColour(0.24, Colour(0xff55585e).withMultipliedBrightness(v));
    sg.addColour(0.36, Colour(0xff2a2b2f).withMultipliedBrightness(v));
    sg.addColour(0.58, Colour(0xff0f1012));
    sg.addColour(0.90, Colour(0xff1c1d20));
    g.setGradientFill(sg);
    g.fillPath(side);
    {   /* fine upright lines: the turned skin's grip */
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(side);
        const int n = (int)(R * 2.4f);
        for (int i = 1; i < n; i++) {
            const float a = MathConstants<float>::pi * (float)i / (float)n, x = b.x - R * std::cos(a);
            g.setColour(((i & 1) ? Colours::black : Colours::white).withAlpha((i & 1) ? 0.30f : 0.045f));
            g.drawLine(x, t.y, x, b.y + R, 0.55f);
        }
        g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, b.y + R * 0.35f, Colours::black.withAlpha(0.75f), 0.0f, b.y + R, false));
        g.fillRect(disc(b, R));
    }
    /* the top: flat satin metal, its turning marks fanning the light, the edge a bright hair toward the lamp */
    auto top = disc(t, R);
    g.setGradientFill(ColourGradient(Colour(0xff303136).withMultipliedBrightness(v), t.x - R * 0.7f, t.y - R * 0.8f, Colour(0xff131316), t.x + R * 0.7f, t.y + R * 0.9f, false));
    g.fillEllipse(top);
    {
        Graphics::ScopedSaveState ss(g);
        Path cl;
        cl.addEllipse(top.reduced(1.2f));
        g.reduceClipRegion(cl);
        const float a0 = -0.80f + (rnd.nextFloat() - 0.5f) * 0.22f;
        for (int side2 = 0; side2 < 2; side2++)
            for (int i = 4; i >= 1; i--) {       /* two soft opposite fans */
                Path f;
                const float w = 0.13f * (float)i, a = a0 + (side2 ? MathConstants<float>::pi : 0.0f);
                f.addPieSegment(top, a - w, a + w, 0.0f);
                g.setColour(Colours::white.withAlpha(side2 ? 0.008f : 0.015f));
                g.fillPath(f);
            }
        for (int i = 0; i < 5; i++) {
            const float r = R * (0.25f + 0.70f * rnd.nextFloat());
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.035f));
            g.drawEllipse(disc(t, r), 0.4f);
        }
        if (rnd.nextFloat() < 0.55f) {           /* a thumb's dullness, each its own place */
            const Point<float> q = t + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * R * 0.9f;
            g.setGradientFill(ColourGradient(Colour(0xff8f8d86).withAlpha(0.07f), q.x, q.y, Colours::transparentWhite, q.x + R * 0.55f, q.y, true));
            g.fillEllipse(disc(q, R * 0.55f));
        }
        for (int i = 0; i < 3; i++) {
            const float a = rnd.nextFloat() * 6.283f, r = R * rnd.nextFloat() * 0.8f;
            g.setColour(Colour(0xffb9b6ae).withAlpha(0.20f * rnd.nextFloat()));
            g.fillEllipse(t.x + std::cos(a) * r, t.y + std::sin(a) * r, 0.7f, 0.7f);
        }
    }
    ColourGradient eg(Colour(0xffc9ccd2).withAlpha(0.85f), t.x - R * 0.62f, t.y - R * 0.78f, Colour(0xff2a2b2e).withAlpha(0.9f), t.x + R * 0.45f, t.y + R * 0.55f, false);
    eg.addColour(0.42, Colour(0xff5b5d62).withAlpha(0.8f));
    g.setGradientFill(eg);
    g.drawEllipse(top.reduced(0.5f), jmax(0.9f, R * 0.035f));
    Path lip;                                    /* the front edge, over the side: a second, thinner light */
    lip.addCentredArc(t.x, t.y, R - 0.4f, R - 0.4f, 0.0f, MathConstants<float>::pi * 1.05f, MathConstants<float>::pi * 1.50f, true);
    g.setColour(Colour(0xffd5d8dd).withAlpha(0.38f));
    g.strokePath(lip, PathStrokeType(0.8f));
}

void drawKnobLine(juce::Graphics &g, juce::Point<float> c, float R, float pos)
{
    const float a = -2.36f + 4.72f * pos, w = juce::jmax(2.2f, R * 0.115f);
    const auto t = knobTop(c, R);
    juce::Path p;
    p.addRectangle(-w * 0.5f, -R * 0.90f, w, R * 0.47f);
    g.setColour(juce::Colour(0xfff7f7f5));
    g.fillPath(p, juce::AffineTransform::rotation(a).translated(t.x, t.y));
}

/* ------------------------------------------------------------------------------- the keys --- */
/* flat bars of smoked plastic side by side in one slot, a hair of gap between them; lit, red comes through the smoke */
void drawKeySlot(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    auto o = r.expanded(2.6f, 2.4f);
    g.setColour(Colours::white.withAlpha(0.13f));
    g.fillRoundedRectangle(o.translated(0.3f, 0.9f), 2.0f);
    g.setColour(Colour(0xff020203));
    g.fillRoundedRectangle(o, 2.0f);
}
void drawKey(juce::Graphics &g, juce::Rectangle<float> r, bool lit, bool down, bool over, int seed)
{
    using namespace juce;
    Random rnd(seed * 31 + 5);
    auto k = r.reduced(0.7f, 0.0f).translated(0.0f, down ? 0.8f : 0.0f);
    if (lit) {
        for (int i = 9; i >= 1; i--) {           /* its light on the metal: gone well inside the component */
            const float e = (float)i * 1.45f;
            g.setColour(col::glow.withAlpha(0.042f));
            g.fillRoundedRectangle(k.expanded(e), 2.0f + e);
        }
        ColourGradient c(Colour(0xffff8d80), k.getCentreX() + (rnd.nextFloat() - 0.5f) * 3.0f, k.getCentreY(), Colour(0xff9c1420), k.getRight(), k.getCentreY(), true);
        c.addColour(0.30, Colour(0xfff8464a));
        c.addColour(0.72, Colour(0xffcc2430));
        g.setGradientFill(c);
    } else {
        ColourGradient c(Colour(0xff454851).withMultipliedBrightness(0.95f + 0.1f * rnd.nextFloat()), k.getX(), k.getY(), Colour(0xff22242a), k.getX(), k.getBottom(), false);
        c.addColour(0.5, Colour(0xff30333a));
        g.setGradientFill(c);
    }
    g.fillRoundedRectangle(k, 1.2f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(lit ? 0.16f : 0.10f), k.getX(), k.getY(), Colours::transparentWhite, k.getX() + k.getWidth() * 0.65f, k.getBottom(), false));
    g.fillRoundedRectangle(k, 1.2f);
    g.setColour(Colours::white.withAlpha(lit ? 0.45f : 0.24f));
    g.fillRect(k.getX() + 1.0f, k.getY(), k.getWidth() - 2.0f, 0.8f);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.fillRect(k.getX() + 1.0f, k.getBottom() - 1.0f, k.getWidth() - 2.0f, 1.0f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.07f));
        g.fillRoundedRectangle(k, 1.2f);
    }
}

/* a small red LED, flush in the panel */
void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    const float r = s * 0.5f;
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(col::glow.withAlpha(0.60f * level), c.x, c.y, col::glow.withAlpha(0.0f), c.x + s * 2.1f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 4.2f, s * 4.2f).withCentre(c));
    }
    g.setColour(Colour(0xff030303));
    g.fillEllipse(Rectangle<float>(r * 2.6f, r * 2.6f).withCentre(c));
    ColourGradient cg(Colour(0xff4a1a1c).interpolatedWith(Colour(0xffffe4de), level), c.x - r * 0.25f, c.y - r * 0.3f,
                      Colour(0xff1c090a).interpolatedWith(Colour(0xfff02030), level), c.x + r, c.y + r, true);
    g.setGradientFill(cg);
    g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.28f + 0.3f * level));
    g.fillEllipse(Rectangle<float>(r * 0.55f, r * 0.4f).withCentre(c.translated(-r * 0.32f, -r * 0.4f)));
}

/* ------------------------------------------------------------------------- seven segments --- */
void drawSevenSeg(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text, const bool *dots, int digits)
{
    using namespace juce;
    g.setColour(Colour(0xff090204));
    g.fillRoundedRectangle(r, 2.5f);
    g.setGradientFill(ColourGradient(Colour(0x38ff1828), r.getCentreX(), r.getCentreY(), Colour(0x00ff2010), r.getRight(), r.getCentreY(), true));
    g.fillRoundedRectangle(r, 2.5f);
    g.setColour(Colours::black);
    g.drawRoundedRectangle(r, 2.5f, 1.0f);
    /* a..g of each digit; the digits drawn slanted a little */
    static const uint8_t SEG[16] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x77, 0x7c, 0x39, 0x5e, 0x79, 0x71};
    auto in = r.reduced(jmin(r.getWidth() * 0.08f, 11.0f), r.getHeight() * 0.18f);
    float dw = in.getWidth() / (float)digits, h = in.getHeight(), w = dw * 0.62f, t = jmax(1.6f, h * 0.11f);
    for (int k = 0; k < digits; k++) {
        juce_wchar ch = k < text.length() ? text[k] : ' ';
        uint8_t m = 0;
        if (ch >= '0' && ch <= '9')
            m = SEG[ch - '0'];
        else if (ch == '-')
            m = 0x40;
        else {                                   /* letters as seven segments can */
            static const uint8_t AB[26] = {0x77, 0x7c, 0x39, 0x5e, 0x79, 0x71, 0x3d, 0x76, 0x06, 0x1e, 0x75, 0x38, 0x37,
                                           0x54, 0x3f, 0x73, 0x67, 0x50, 0x6d, 0x78, 0x3e, 0x1c, 0x7e, 0x76, 0x6e, 0x5b};
            juce_wchar u = CharacterFunctions::toUpperCase(ch);
            if (u >= 'A' && u <= 'Z')
                m = AB[u - 'A'];
        }
        /* an old LED display: no digit sits quite straight, no segment burns quite as bright as the others */
        auto hs = [](uint32_t v) { v ^= v >> 13; v *= 0x5bd1e995u; v ^= v >> 15; return (float)(v & 1023u) / 1023.0f; };
        float jx = (hs((uint32_t)k * 911u + 3u) - 0.5f) * dw * 0.09f, jy = (hs((uint32_t)k * 577u + 11u) - 0.5f) * h * 0.07f;
        float x0 = in.getX() + dw * (float)k + (dw - w) * 0.3f + jx, y0 = in.getY() + jy;
        auto seg = [&](int i, float ax, float ay, float bx, float by) {
            bool on = (m >> i) & 1;
            float lv = (0.62f + 0.38f * hs((uint32_t)k * 7919u + 23u)) * (0.38f + 0.62f * hs((uint32_t)(k * 16 + i) * 2654435761u));
            float tw = t * (0.86f + 0.22f * hs((uint32_t)(k * 16 + i) * 40503u + 5u));
            Path p;
            float sl = 0.08f + (hs((uint32_t)k * 131u + 1u) - 0.5f) * 0.07f;
            Point<float> a(x0 + ax * w - ay * h * sl + h * sl, y0 + ay * h), b(x0 + bx * w - by * h * sl + h * sl, y0 + by * h);
            p.startNewSubPath(a);
            p.lineTo(b);
            g.setColour(on ? Colour(0xffc8141f).interpolatedWith(Colour(0xffff2f3c), lv) : Colour(0xff24080b).withMultipliedBrightness(0.8f + 0.4f * lv));
            g.strokePath(p, PathStrokeType(tw, PathStrokeType::mitered, PathStrokeType::rounded));
            if (on) {
                g.setColour(Colour(0xffff3a48).withAlpha(0.10f + 0.28f * lv * lv));
                g.strokePath(p, PathStrokeType(tw * 2.2f, PathStrokeType::mitered, PathStrokeType::rounded));
                g.setColour(Colour(0xffff9c98).withAlpha(0.35f + 0.65f * lv * lv));
                g.strokePath(p, PathStrokeType(tw * (0.25f + 0.3f * lv), PathStrokeType::mitered, PathStrokeType::rounded));
            }
        };
        const float e = 0.1f;
        seg(0, e, 0.0f, 1.0f - e, 0.0f);
        seg(1, 1.0f, e, 1.0f, 0.5f - e * 0.6f);
        seg(2, 1.0f, 0.5f + e * 0.6f, 1.0f, 1.0f - e);
        seg(3, e, 1.0f, 1.0f - e, 1.0f);
        seg(4, 0.0f, 0.5f + e * 0.6f, 0.0f, 1.0f - e);
        seg(5, 0.0f, e, 0.0f, 0.5f - e * 0.6f);
        seg(6, e, 0.5f, 1.0f - e, 0.5f);
        bool dt = dots && dots[k];
        g.setColour(dt ? Colour(0xffff4048) : Colour(0xff24080b));
        g.fillEllipse(Rectangle<float>(t * 1.15f, t * 1.15f).withCentre({x0 + w + t * 1.4f, y0 + h}));
    }
}

/* ------------------------------------------------------------------------------- the print --- */
void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, juce::Colour c)
{
    g.setColour(c);
    g.setFont(font(Face::title, size).withExtraKerningFactor(0.045f));
    auto box = r.withSizeKeepingCentre(r.getWidth(), juce::jmax(r.getHeight(), size * 1.2f));
    g.drawFittedText(t, box.toNearestInt(), j, 1, 0.8f);
}
/* the name, printed on the metal: lower case, white, here and there a flake gone */
void drawWordmark(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &name, const juce::String &under)
{
    using namespace juce;
    auto f = font(Face::logo, r.getHeight() * 0.80f).withExtraKerningFactor(0.012f);
    GlyphArrangement ga;
    ga.addLineOfText(f, name, 0.0f, 0.0f);
    Path p;
    ga.createPath(p);
    auto b = p.getBounds();
    p.applyTransform(AffineTransform::translation(r.getRight() - b.getRight(), r.getY() - b.getY()));
    b = p.getBounds();
    Image im(Image::ARGB, jmax(1, (int)std::ceil(b.getWidth() * 3.0f)) + 6, jmax(1, (int)std::ceil(b.getHeight() * 3.0f)) + 6, true, SoftwareImageType());
    {
        Graphics ig(im);
        ig.setColour(col::legend);
        ig.fillPath(p, AffineTransform::translation(-b.getX() + 1.0f, -b.getY() + 1.0f).scaled(3.0f));
        Random rnd(77);
        Image::BitmapData bd(im, Image::BitmapData::readWrite);
        for (int i = 0; i < 46; i++) {           /* the flakes: small, hard-edged, more of them low down */
            const float x = rnd.nextFloat() * (float)im.getWidth(), y = (0.35f + 0.65f * rnd.nextFloat()) * (float)im.getHeight(), s = 0.8f + 2.6f * rnd.nextFloat() * rnd.nextFloat();
            for (int yy = (int)(y - s); yy <= (int)(y + s); yy++)
                for (int xx = (int)(x - s * 1.6f); xx <= (int)(x + s * 1.6f); xx++)
                    if (xx >= 0 && yy >= 0 && xx < im.getWidth() && yy < im.getHeight() && std::hypot(((float)xx - x) / 1.6f, (float)yy - y) < s * (0.7f + 0.4f * rnd.nextFloat()))
                        bd.setPixelColour(xx, yy, bd.getPixelColour(xx, yy).withMultipliedAlpha(0.12f));
        }
    }
    g.setOpacity(1.0f);
    g.drawImage(im, Rectangle<float>(b.getX() - 1.0f, b.getY() - 1.0f, (float)im.getWidth() / 3.0f, (float)im.getHeight() / 3.0f), RectanglePlacement::stretchToFit);
    drawLegend(g, under, {r.getX(), b.getBottom() + 3.0f, r.getWidth(), 14.0f}, 10.5f, Justification::centredRight, col::legend.withAlpha(0.85f));
}
void drawTag(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(c);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}
void drawWaveIcon(juce::Graphics &g, juce::Rectangle<float> r, int shape, float thick)
{
    using namespace juce;
    Path p;
    float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY(), w = r.getWidth();
    switch (shape) {
    case 0: p.startNewSubPath(x0, ym); p.lineTo(x0 + w * 0.25f, y0); p.lineTo(x0 + w * 0.75f, y1); p.lineTo(x1, ym); break;
    case 1: p.startNewSubPath(x0, y1); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x1, y0); p.lineTo(x1, y1); break;
    case 2: p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x1, y1); p.lineTo(x1, y0); break;
    case 3:
        p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x1, y1);
        p.lineTo(x1, y0);
        break;
    case 4: {
        const float hs[4] = {0.3f, 0.0f, 0.7f, 0.15f};
        p.startNewSubPath(x0, y0 + (y1 - y0) * hs[0]);
        for (int i = 0; i < 4; i++) {
            float xa = x0 + w * (float)i / 4.0f, xb = x0 + w * (float)(i + 1) / 4.0f, y = y0 + (y1 - y0) * hs[i];
            p.lineTo(xa, y);
            p.lineTo(xb, y);
        }
        break;
    }
    case 5:
        p.startNewSubPath(x0, ym);
        for (int i = 1; i <= 24; i++) {
            float t = (float)i / 24.0f;
            p.lineTo(x0 + w * t, ym - (y1 - y0) * 0.5f * std::sin(t * MathConstants<float>::twoPi));
        }
        break;
    default:
        p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.22f, y0); p.lineTo(x0 + w * 0.22f, y1); p.lineTo(x1, y1);
        p.lineTo(x1, y0);
    }
    g.strokePath(p, PathStrokeType(thick, PathStrokeType::mitered, PathStrokeType::square));
}

/* ------------------------------------------------------------------------------- the metal --- */
/* black anodized aluminium with a hairline finish: endless fine strokes along its length, and the studio's big window
 * lying in them as a broad upright gleam to the right and a fainter one to the left, never a beam over the parts */
void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, float sc)
{
    using namespace juce;
    const float d = jlimit(0.5f, 3.0f, sc);
    const int w = jmax(2, (int)std::ceil(r.getWidth() * d)), h = jmax(2, (int)std::ceil(r.getHeight() * d));
    Image im(Image::RGB, w, h, false, SoftwareImageType());
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        const int gx = 90;
        std::vector<float> a((size_t)(w / gx + 3)), g1((size_t)w), g2((size_t)w);
        for (int x = 0; x < w; x++) {
            const float fx = (float)x / (float)w;
            g1[(size_t)x] = fx;
            g2[(size_t)x] = std::exp(-46.0f * (fx - 0.12f) * (fx - 0.12f));
        }
        Random rnd(4711);
        float sl = 0.0f;
        for (int y = 0; y < h; y++) {
            sl = sl * 0.9f + (rnd.nextFloat() - 0.5f) * 0.5f;
            const float row = rnd.nextFloat() - 0.5f, fy = (float)y / (float)h;
            for (auto &v : a)
                v = 0.65f * row + 0.55f * (rnd.nextFloat() - 0.5f) + 0.25f * sl;
            const int off = rnd.nextInt(gx);
            /* the gleam leans with the panel's curve and narrows upward */
            const float mid = 0.845f - 0.085f * (fy - 0.5f), wd = 1.0f / (0.060f + 0.040f * fy);
            const float bend = 0.010f * fy;      /* (the panel curves up at the back: darker there) */
            for (int x = 0; x < w; x++) {
                const int q = x + off, i = q / gx;
                const float f = (float)(q % gx) / (float)gx, st = a[(size_t)i] + f * (a[(size_t)i + 1] - a[(size_t)i]);
                const float u = (g1[(size_t)x] - mid) * wd, gl = 0.115f / (1.0f + u * u * u * u * 0.9f + u * u * 0.8f) * (0.35f + 0.65f * fy);
                const float lam = gl + 0.022f * g2[(size_t)x] * (1.0f - 0.6f * fy);
                const float v = 0.060f + bend + lam + st * (0.013f + 0.20f * lam);
                const auto c8 = [](float t) { return (uint8)jlimit(0, 255, (int)(t * 255.0f + 0.5f)); };
                bd.setPixelColour(x, y, Colour(c8(v), c8(v * 1.01f), c8(v * 1.05f)));
            }
        }
    }
    g.setOpacity(1.0f);
    g.drawImage(im, r, RectanglePlacement::stretchToFit);
}

/* a few years of use over the print (px: a screen pixel in panel units) */
void drawWear(juce::Graphics &g, juce::Rectangle<float> r, float px)
{
    using namespace juce;
    Random rnd(4242);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    for (int i = 0; i < 9; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float w = 30.0f + rnd.nextFloat() * 120.0f, h = w * (0.2f + rnd.nextFloat() * 0.3f), ang = rnd.nextFloat() * 3.14f;
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
        float a = 0.02f + 0.035f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xff8a8780).withAlpha(a), c.x, c.y, Colour(0xff8a8780).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 10; k++) {
            float yy = c.y + (rnd.nextFloat() - 0.5f) * h * 0.8f, xx = c.x + (rnd.nextFloat() - 0.5f) * w * 0.6f;
            g.setColour(Colour(0xff9a968c).withAlpha(a * 0.9f));
            g.drawLine(xx - w * 0.2f, yy, xx + w * 0.2f, yy, px);
        }
    }
    for (int i = 0; i < 60; i++) {                    /* (fewer scratches: a cared-for panel) */
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 30.0f : 30.0f + rnd.nextFloat() * 120.0f;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        float w = px * (1.0f + rnd.nextFloat() * 0.6f);
        PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.16f));
        g.strokePath(p, st, AffineTransform::translation(w * 0.7f, w * 0.7f));
        g.setColour(Colour(0xffc4c1b8).withAlpha(len > 50.0f ? 0.03f + 0.035f * rnd.nextFloat() : 0.045f + 0.09f * rnd.nextFloat()));
        g.strokePath(p, st);
    }
    const int n = (int)(r.getWidth() * r.getHeight() * 0.002f / jmax(0.25f, px));
    for (int i = 0; i < n; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float s = px * (0.8f + rnd.nextFloat() * 1.4f);
        g.setColour(Colour(0xff2a2b2e).withAlpha(0.4f + 0.5f * rnd.nextFloat()));
        g.fillEllipse(c.x, c.y, s, s * (0.6f + rnd.nextFloat() * 0.8f));
    }
}
void drawScrew(juce::Graphics &g, juce::Point<float> c, float rr)
{
    using namespace juce;
    Random rnd((int64)(c.x * 13.0f + c.y * 7.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c.translated(0.4f, 0.7f)));
    ColourGradient hg(Colour(0xff6a6b6e), c.x - rr * 0.5f, c.y - rr * 0.6f, Colour(0xff141416), c.x + rr, c.y + rr, true);
    hg.addColour(0.35, Colour(0xff3a3b3e));
    g.setGradientFill(hg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    float a = 0.4f + rnd.nextFloat();
    Path p;                                            /* a hex socket */
    for (int s = 0; s < 6; s++) {
        auto q = Point<float>(0.0f, 0.0f).getPointOnCircumference(rr * 0.48f, (float)s * MathConstants<float>::pi / 3.0f);
        s ? p.lineTo(q) : p.startNewSubPath(q);
    }
    p.closeSubPath();
    g.setColour(Colour(0xff060606));
    g.fillPath(p, AffineTransform::rotation(a).translated(c));
    g.setColour(Colours::white.withAlpha(0.15f));
    g.strokePath(p, PathStrokeType(rr * 0.06f), AffineTransform::rotation(a).translated(c.translated(rr * 0.05f, rr * 0.08f)));
}

/* a wooden cheek: orange-red stain under lacquer, a fine straight grain running up it, darker to its outer edge */
void drawWood(juce::Graphics &g, juce::Rectangle<float> r, float sc, int seed, bool left)
{
    using namespace juce;
    const float d = jlimit(1.0f, 3.0f, sc);
    const int w = jmax(2, (int)std::ceil(r.getWidth() * d)), h = jmax(2, (int)std::ceil(r.getHeight() * d));
    Image im(Image::RGB, w, h, false, SoftwareImageType());
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        Random rnd(seed);
        const float p1 = rnd.nextFloat() * 6.28f, p2 = rnd.nextFloat() * 6.28f;
        std::vector<float> line((size_t)w), pore((size_t)w, 0.0f);
        std::vector<int> left2((size_t)w, 0);
        for (auto &v : line)
            v = rnd.nextFloat();
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const float yy = (float)y / d, u = (float)x / (float)w, ed = left ? u : 1.0f - u;
                const float sh = 2.2f * std::sin(yy * 0.008f + p1) + 0.7f * std::sin(yy * 0.031f + p2);
                const float q = jlimit(0.0f, (float)w - 1.01f, (float)x + sh * d);
                const float gr = line[(size_t)q] + (q - std::floor(q)) * (line[(size_t)q + 1 < (size_t)w ? (size_t)q + 1 : (size_t)q] - line[(size_t)q]);
                if (left2[(size_t)x]-- <= 0) {
                    pore[(size_t)x] = rnd.nextFloat() < 0.14f ? 0.25f + 0.35f * rnd.nextFloat() : 0.0f;
                    left2[(size_t)x] = (int)(d * (4.0f + 22.0f * rnd.nextFloat()));
                }
                const float gloss = 0.16f * std::exp(-30.0f * (ed - 0.68f) * (ed - 0.68f)) * (0.55f + 0.45f * std::sin(yy * 0.0045f + p2));
                const float b = (0.40f + 0.13f * (gr - 0.5f) + 0.06f * std::sin(yy * 0.012f + p1)) * (0.50f + 0.65f * ed) * (1.0f - pore[(size_t)x]) + gloss;
                bd.setPixelColour(x, y, Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, b * 1.30f), jlimit(0.0f, 1.0f, b * 0.47f + gloss * 0.3f), jlimit(0.0f, 1.0f, b * 0.19f + gloss * 0.3f), 1.0f));
            }
    }
    g.setOpacity(1.0f);
    g.drawImage(im, r, RectanglePlacement::stretchToFit);
}

/* ------------------------------------------------------------------------------- the levers --- */
/* the slot: a long hole with round ends milled into the panel, dark inside, its lower lip catching the light */
void drawLeverSlot(juce::Graphics &g, juce::Point<float> c, float h)
{
    using namespace juce;
    auto r = Rectangle<float>(16.0f, h).withCentre(c.translated(0.0f, 5.0f));
    g.setColour(Colours::white.withAlpha(0.16f));
    g.fillRoundedRectangle(r.translated(0.5f, 0.9f), 8.0f);
    g.setColour(Colours::black.withAlpha(0.9f));
    g.fillRoundedRectangle(r.expanded(0.6f), 8.6f);
    g.setGradientFill(ColourGradient(Colour(0xff020202), r.getX(), r.getY(), Colour(0xff1a1a1c), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 8.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.85f), 0.0f, r.getY(), Colours::transparentBlack, 0.0f, r.getY() + 14.0f, false));
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(Colours::white.withAlpha(0.10f));    /* the milled wall on the far side */
    Path wall;
    wall.addCentredArc(r.getCentreX(), r.getBottom() - 8.0f, 7.6f, 7.6f, 0.0f, 1.9f, 4.4f, true);
    g.strokePath(wall, PathStrokeType(0.9f));
}

/* the lever: a long chrome pin, seen from the player's side, so it always stands up toward the top of the panel and
 * leans with its position (its end beside the name it points at); polished side, flat satin end */
void drawLever(juce::Graphics &g, juce::Point<float> c, float t, float reach, int seed)
{
    using namespace juce;
    Random rnd(seed * 7919 + 13);
    const Point<float> foot = c + Point<float>(0.0f, t * reach * 0.42f + 16.0f), tip = c + Point<float>((rnd.nextFloat() - 0.5f) * 0.9f, t * (reach + 1.0f));
    const float wf = 3.7f, wt = 5.1f;
    for (int i = 5; i >= 1; i--) {               /* the shadow: long, over slot and panel */
        g.setColour(Colours::black.withAlpha(0.12f));
        Path sh;
        sh.startNewSubPath(foot);
        sh.lineTo(tip + Point<float>(8.0f, 13.0f));
        g.strokePath(sh, PathStrokeType(wt * 1.3f + (float)i * 0.9f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    auto dir = tip - foot;
    const float L = jmax(1.0f, dir.getDistanceFromOrigin());
    const Point<float> ax = dir / L;
    Point<float> n(-ax.y, ax.x);
    if (n.x < 0.0f)
        n = -n;                                  /* (n: to the right) */
    Path pin;
    pin.startNewSubPath(foot - n * wf);
    pin.lineTo(tip - n * wt);
    pin.lineTo(tip + n * wt);
    pin.lineTo(foot + n * wf);
    pin.closeSubPath();
    pin.addEllipse(Rectangle<float>(wf * 2.0f, wf * 1.5f).withCentre(foot));
    /* across it: the dark room, the window as a hard bright stripe, dark again, the panel's glimmer */
    ColourGradient cg(Colour(0xff222326), tip - n * wt, Colour(0xff3c3d41), tip + n * wt, false);
    cg.addColour(0.14, Colour(0xff9a9ea4));
    cg.addColour(0.26, Colour(0xffffffff));
    cg.addColour(0.38, Colour(0xffc3c7cc));
    cg.addColour(0.47, Colour(0xff3a3b3f));
    cg.addColour(0.70, Colour(0xff17181a));
    cg.addColour(0.88, Colour(0xff84888e));
    g.setGradientFill(cg);
    g.fillPath(pin);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.80f), foot, Colours::transparentBlack, foot + dir * 0.75f, false));
    g.fillPath(pin);
    auto e = Rectangle<float>(wt * 2.0f, wt * 1.72f).withCentre(tip);
    g.setColour(Colour(0xff1a1b1d));
    g.fillEllipse(e.expanded(0.4f));
    ColourGradient fc(Colour(0xffffffff), e.getX() + 1.0f, e.getY(), Colour(0xffa9adb3), e.getRight(), e.getBottom(), false);
    fc.addColour(0.5, Colour(0xffe4e6e9).withMultipliedBrightness(0.95f + 0.05f * rnd.nextFloat()));
    g.setGradientFill(fc);
    g.fillEllipse(e.reduced(0.35f));
    g.setColour(Colours::black.withAlpha(0.10f));
    g.drawEllipse(e.reduced(1.7f), 0.4f);
    if (rnd.nextFloat() < 0.5f) {
        const float an = rnd.nextFloat() * 6.28f;
        g.drawLine(tip.x - std::cos(an) * 2.6f, tip.y - std::sin(an) * 2.0f, tip.x + std::cos(an) * 1.8f, tip.y + std::sin(an) * 1.5f, 0.4f);
    }
}

/* ------------------------------------------------------------------------------- the meter --- */
/* round, as on the hardware: a pale card in a black ring, the movement hidden under a dark cover at its foot */
static juce::Point<float> vuPivot(juce::Point<float> c, float R) { return c.translated(0.0f, R * 0.50f); }
static juce::Point<float> vuAt(juce::Point<float> c, float R, float v, float len)
{
    const float a = juce::jmap(juce::jlimit(0.0f, 1.0f, v), -0.88f, 0.88f);
    return vuPivot(c, R) + juce::Point<float>(std::sin(a), -std::cos(a)) * len;
}
void drawVuFace(juce::Graphics &g, juce::Point<float> c, float R)
{
    using namespace juce;
    auto disc = [c](float r) { return Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c); };
    g.setColour(Colours::white.withAlpha(0.16f));
    g.fillEllipse(disc(R + 4.2f).translated(0.4f, 0.9f));
    g.setGradientFill(ColourGradient(Colour(0xff3a3b3f), c.x - R, c.y - R, Colour(0xff060607), c.x + R * 0.6f, c.y + R, false));
    g.fillEllipse(disc(R + 3.8f));
    g.setColour(Colour(0xff020202));
    g.fillEllipse(disc(R + 0.8f));
    ColourGradient card(Colour(0xfff4f2ea), c.x - R * 0.2f, c.y - R * 0.3f, Colour(0xffb9b5a8), c.x + R * 0.9f, c.y + R * 0.9f, true);
    g.setGradientFill(card);
    g.fillEllipse(disc(R));
    const auto pv = vuPivot(c, R);
    const float r = R * 1.02f;
    Path arc, hot;
    arc.addCentredArc(pv.x, pv.y, r, r, 0.0f, -0.88f, 0.44f, true);
    g.setColour(Colour(0xff1c1b19));
    g.strokePath(arc, PathStrokeType(0.9f));
    hot.addCentredArc(pv.x, pv.y, r + 1.0f, r + 1.0f, 0.0f, 0.44f, 0.88f, true);
    g.setColour(Colour(0xffc8202a));
    g.strokePath(hot, PathStrokeType(2.6f));
    static const char *const N[5] = {"0", "3", "6", "12", "20"};
    for (int i = 0; i < 9; i++) {
        const float v = (float)i / 8.0f;
        g.setColour(i > 6 ? Colour(0xffc8202a) : Colour(0xff1c1b19));
        g.drawLine({vuAt(c, R, v, r), vuAt(c, R, v, r + ((i & 1) ? 2.2f : 4.2f))}, (i & 1) ? 0.7f : 1.0f);
        if (!(i & 1)) {
            g.setFont(font(Face::title, R * 0.25f));
            g.drawText(N[i / 2], Rectangle<float>(16.0f, 10.0f).withCentre(vuAt(c, R, v, r - R * 0.22f)), Justification::centred, false);
        }
    }
    Graphics::ScopedSaveState ss(g);
    Path cl;
    cl.addEllipse(disc(R));
    g.reduceClipRegion(cl);
    g.setGradientFill(ColourGradient(Colour(0xff2b2c2f), 0.0f, c.y + R * 0.44f, Colour(0xff0a0a0b), 0.0f, c.y + R, false));
    g.fillRect(c.x - R, c.y + R * 0.44f, R * 2.0f, R);
    g.setColour(Colours::black.withAlpha(0.28f));
    g.fillRect(c.x - R, c.y + R * 0.44f - 1.6f, R * 2.0f, 1.6f);
}
void drawVuNeedle(juce::Graphics &g, juce::Point<float> c, float R, float v)
{
    using namespace juce;
    Path cl;
    cl.addEllipse(Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c));
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(cl);
    {
        Graphics::ScopedSaveState s2(g);
        g.reduceClipRegion(Rectangle<float>(c.x - R, c.y - R, R * 2.0f, R * 1.44f).toNearestInt());
        const auto pv = vuPivot(c, R), tp = vuAt(c, R, v, R * 1.22f);
        g.setColour(Colours::black.withAlpha(0.20f));
        g.drawLine({pv + Point<float>(1.6f, 1.6f), tp + Point<float>(1.6f, 1.6f)}, 1.2f);
        g.setColour(Colour(0xff100f0e));
        g.drawLine({pv, tp}, 1.05f);
    }
    /* the domed glass: the window's soft patch at the upper left, a shade round the rim */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.42f), c.x - R * 0.42f, c.y - R * 0.55f, Colours::transparentWhite, c.x + R * 0.10f, c.y - R * 0.05f, true));
    g.fillEllipse(Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c));
    ColourGradient rim(Colours::transparentBlack, c.x, c.y, Colours::black.withAlpha(0.42f), c.x + R, c.y, true);
    rim.addColour(0.80, Colours::transparentBlack);
    g.setGradientFill(rim);
    g.fillEllipse(Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c));
}

/* ------------------------------------------------------------------------------- the wheels --- */
/* a black rubber wheel standing in its slot, ribbed, a dished notch in its middle; pos -1 (down) .. 1 (up) */
void drawWheel(juce::Graphics &g, juce::Rectangle<float> r, float pos)
{
    using namespace juce;
    g.setColour(Colours::white.withAlpha(0.14f));
    g.fillRoundedRectangle(r.expanded(2.4f).translated(0.4f, 1.0f), 3.0f);
    g.setColour(Colour(0xff010101));
    g.fillRoundedRectangle(r.expanded(2.4f), 3.0f);
    auto w = r.reduced(2.5f, 0.0f);
    Graphics::ScopedSaveState ss(g);
    Path cl;
    cl.addRoundedRectangle(w, 2.0f);
    g.reduceClipRegion(cl);
    ColourGradient bg(Colour(0xff060607), 0.0f, w.getY(), Colour(0xff020202), 0.0f, w.getBottom(), false);
    bg.addColour(0.30, Colour(0xff2b2c2f));
    bg.addColour(0.45, Colour(0xff36383c));
    bg.addColour(0.70, Colour(0xff17181a));
    g.setGradientFill(bg);
    g.fillRect(w);
    const float R = w.getHeight() * 0.5f, cy = w.getCentreY(), rot = -pos * 0.78f;
    for (int i = -34; i <= 34; i++) {            /* the ribs, closer together toward the horizon */
        const float a = rot + (float)i * 0.072f;
        if (std::fabs(a) > 1.5f || std::abs(i) < 3)
            continue;
        const float y = cy + R * std::sin(a), h = jmax(0.5f, R * 0.034f * std::cos(a));
        g.setColour(Colours::black.withAlpha(0.62f));
        g.fillRect(w.getX(), y, w.getWidth(), h);
        g.setColour(Colours::white.withAlpha(0.13f * std::cos(a)));
        g.fillRect(w.getX(), y + h, w.getWidth(), jmax(0.4f, h * 0.45f));
    }
    if (std::fabs(rot) < 1.45f) {                /* the notch */
        const float y0 = cy + R * std::sin(rot - 0.19f), y1 = cy + R * std::sin(rot + 0.19f);
        ColourGradient ng(Colour(0xff060607), 0.0f, y0, Colour(0xff595c62), 0.0f, y1, false);
        ng.addColour(0.55, Colour(0xff222327));
        g.setGradientFill(ng);
        g.fillRect(w.getX(), y0, w.getWidth(), y1 - y0);
        g.setColour(Colours::white.withAlpha(0.30f));
        g.fillRect(w.getX(), y1 - 0.4f, w.getWidth(), 0.8f);
    }
    ColourGradient ed(Colours::black.withAlpha(0.75f), w.getX(), 0.0f, Colours::black.withAlpha(0.75f), w.getRight(), 0.0f, false);
    ed.addColour(0.14, Colours::transparentBlack);
    ed.addColour(0.86, Colours::transparentBlack);
    g.setGradientFill(ed);
    g.fillRect(w);
}
} // namespace vsui
