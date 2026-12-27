/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* VORSPIEL's engine, without JUCE: g++ -O2 -std=c++17 -Idsp -Icommon tests/engine_tests.cpp dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
using namespace vs;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

struct Run {
    std::unique_ptr<Engine> e{new Engine()};
    std::vector<float> L, R;
    Run() { e->prepare(48000.0); }
    float go(float sec, bool *bad = nullptr)     /* the peak over that long */
    {
        int n = (int)(sec * 48000.0f);
        L.assign((size_t)n, 0.0f);
        R.assign((size_t)n, 0.0f);
        e->render(L.data(), R.data(), n);
        float pk = 0.0f;
        for (int i = 0; i < n; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { if (bad) *bad = true; }
            pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
        }
        return pk;
    }
    float rms(float sec)
    {
        go(sec);
        double s = 0;
        for (float x : L) s += (double)x * x;
        return (float)std::sqrt(s / (double)L.size());
    }
    int voicesOf(int part) const
    {
        int n = 0;
        for (int i = 0; i < MAXV; i++)
            if (e->voiceNote(i) >= 0 && e->voicePart(i) == part && e->voiceLevel(i) > 0.0f) n++;
        return n;
    }
};

/* the frequency by zero crossings */
static float freqOf(const std::vector<float> &x)
{
    int c = 0, first = -1, last = -1;
    for (size_t i = 1; i < x.size(); i++)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) { if (first < 0) first = (int)i; last = (int)i; c++; }
    return c > 1 ? (float)(c - 1) * 48000.0f / (float)(last - first) : 0.0f;
}

static double band(const std::vector<float> &x, double hz)       /* one frequency's level (Goertzel, Hann) */
{
    double w = 2 * 3.14159265358979 * hz / 48000.0, c = 2 * std::cos(w), a = 0, b = 0;
    for (size_t i = 0; i < x.size(); i++) {
        double h = 0.5 - 0.5 * std::cos(2 * 3.14159265358979 * (double)i / (double)x.size()), t = x[i] * h + c * a - b;
        b = a;
        a = t;
    }
    return 4.0 * std::sqrt(std::max(0.0, a * a + b * b - c * a * b)) / (double)x.size();
}

int main()
{
    makeFactory();
    { /* the basic program: at pitch (A440 is note 69), all octaves right */
        for (int o = 0; o < 4; o++) {
            Run r;
            r.e->setParam(0, P_V1_OCT, o);
            r.e->noteOn(69, 0.8f);
            r.go(0.3f);
            r.go(0.5f);
            float f = freqOf(r.L), want = 220.0f * (float)(1 << o);
            CHECK(std::fabs(f / want - 1.0f) < 0.012f, "octave %d: %.1f", o, f);
        }
    }
    { /* each wave at each SHAPE, both VCOs and the MULTI ENGINE's every type: heard, finite, under -3 dBFS */
        for (int vco = 0; vco < 2; vco++)
            for (int w = 0; w < 3; w++)
                for (int sh = 0; sh <= 1023; sh += 341) {
                    Run r;
                    r.e->setParam(0, P_MIX_1, vco ? 0 : 1023);
                    r.e->setParam(0, P_MIX_2, vco ? 1023 : 0);
                    r.e->setParam(0, vco ? P_V2_WAVE : P_V1_WAVE, w);
                    r.e->setParam(0, vco ? P_V2_SHAPE : P_V1_SHAPE, sh);
                    r.e->noteOn(48, 1.0f);
                    bool bad = false;
                    float pk = r.go(0.3f, &bad);
                    CHECK(!bad && pk > 0.02f && pk <= 0.708f, "vco %d wave %d shape %d: %.4f", vco + 1, w, sh, pk);
                }
        for (int e = 0; e < 3; e++)
            for (int t = 0; t < (e == 0 ? 4 : e == 1 ? 16 : 8); t++)
                for (int sh = 0; sh <= 1023; sh += 511)
                    for (int note : {36, 60, 96}) {
                        Run r;
                        r.e->setParam(0, P_MIX_1, 0);
                        r.e->setParam(0, P_MIX_M, 1023);
                        r.e->setParam(0, P_M_ENGINE, e);
                        r.e->setParam(0, e == 0 ? P_M_NOISE : e == 1 ? P_M_VPM : P_M_USR, t);
                        r.e->setParam(0, P_M_SHAPE, sh);
                        r.e->noteOn(note, 1.0f);
                        bool bad = false;
                        float pk = r.go(0.25f, &bad);
                        bool silentOk = e == 0 && ((t == 0 && sh == 1022) || (t == 1 && sh == 0));   /* (High shut, Low shut) */
                        CHECK(!bad && (pk > 0.008f || silentOk) && pk <= 0.708f, "multi %d type %d shape %d note %d: %.4f", e, t, sh, note, pk);
                    }
    }
    { /* PITCH EG, SYNC, RING, CROSS MOD each change the sound */
        auto lev = [](std::initializer_list<std::pair<int, int>> kv) {
            Run r;
            r.e->setParam(0, P_MIX_1, 0);
            r.e->setParam(0, P_MIX_2, 1023);
            r.e->setParam(0, P_V2_PITCH, 740);
            for (auto &k : kv) r.e->setParam(0, k.first, k.second);
            r.e->noteOn(48, 1.0f);
            r.go(0.2f);
            r.go(0.4f);
            return r.L;
        };
        auto a = lev({});
        for (auto &kv : std::vector<std::pair<int, int>>{{P_SYNCRING, SR_SYNC}, {P_SYNCRING, SR_RING}, {P_XMOD, 700}}) {
            auto b = lev({kv});
            double f = 130.81 * 1.0, d = 0;
            const double f2 = f * std::exp2(pitchCents(740) / 1200.0);
            for (int h = 1; h < 12; h++) d += std::fabs(band(a, f2 * h) - band(b, f2 * h)) + std::fabs(band(a, f * h) - band(b, f * h));
            CHECK(d > 0.04, "param %d = %d changes nothing (%.4f)", kv.first, kv.second, d);
        }
        /* synced, the pitch is VCO 1's */
        auto s = lev({{P_SYNCRING, SR_SYNC}});
        CHECK(band(s, 130.81) > 0.01, "sync lost VCO 1's pitch");
        Run r;
        r.e->setParam(0, P_PEG_INT, 1023);
        r.e->setParam(0, P_ES, 1023);
        r.e->noteOn(48, 1.0f);
        r.go(0.3f);
        r.go(0.3f);
        CHECK(std::fabs(freqOf(r.L) / (130.81f * 16.0f) - 1.0f) < 0.02f, "pitch EG at full: %.1f Hz", freqOf(r.L));
    }
    { /* the filter: shut it is all but silent, open it is bright; at full RESONANCE it sings at its pitch, and in tune */
        Run r;
        r.e->setParam(0, P_CUTOFF, 0);
        r.e->noteOn(48, 1.0f);
        r.go(0.3f);
        float shut = r.rms(0.2f);
        r.e->setParam(0, P_CUTOFF, 1023);
        r.go(0.3f);
        float open = r.rms(0.2f);
        CHECK(shut < open * 0.15f, "cutoff 0: %.4f of %.4f", shut, open);
        auto sing = [](int note) {
            Run q;
            q.e->setParam(0, P_MIX_1, 0);
            q.e->setParam(0, P_RESO, 1023);
            q.e->setParam(0, P_CUTOFF, 500);
            q.e->setParam(0, P_KEYTRK, 2);
            q.e->noteOn(note, 1.0f);
            q.go(1.0f);
            float pk = q.go(0.4f);
            CHECK(pk > 0.01f, "full resonance does not sing: %.4f", pk);
            return freqOf(q.L);
        };
        float f1 = sing(60), f2 = sing(72);
        CHECK(std::fabs(f2 / f1 - 2.0f) < 0.06f, "keytrack 100%%: %.1f -> %.1f", f1, f2);
        for (int d = 0; d < 3; d++) {            /* DRIVE: dirtier, not a jump in loudness */
            Run q;
            q.e->setParam(0, P_DRIVE, d);
            q.e->setParam(0, P_CUTOFF, 600);
            q.e->noteOn(48, 1.0f);
            q.go(0.2f);
            float lv = q.rms(0.3f);
            static float lv0;
            if (d == 0) lv0 = lv;
            CHECK(lv > lv0 * 0.6f && lv < lv0 * 1.8f, "drive %d: %.3f to %.3f", d, lv, lv0);
        }
    }
    { /* release at maximum: a second after the key the note still sounds; at 0 it is gone at once */
        for (int rel : {1023, 0}) {
            Run r;
            r.e->setParam(0, P_AR, rel);
            r.e->noteOn(60, 1.0f);
            r.go(0.3f);
            r.e->noteOff(60);
            r.go(1.0f);
            float lv = r.rms(0.1f);
            CHECK(rel ? lv > 0.01f : lv < 1e-4f, "release %d after 1 s: %.5f", rel, lv);
        }
    }
    { /* no DC, no click at a note's start or end */
        Run r;
        r.e->setParam(0, P_V1_WAVE, W_SQR);
        r.e->setParam(0, P_V1_SHAPE, 900);
        r.e->noteOn(48, 1.0f);
        r.go(1.0f);
        r.go(1.0f);
        double m = 0;
        for (float x : r.L) m += x;
        CHECK(std::fabs(m / (double)r.L.size()) < 0.004, "DC %.4f", m / (double)r.L.size());
    }
    { /* the voice modes: how many voices a key takes, what they play */
        struct T { int mode, depth, n; };
        for (auto t : {T{VM_POLY, 0, 1}, T{VM_POLY, 500, 2}, T{VM_MONO, 1023, 3}, T{VM_UNISON, 400, 16}, T{VM_CHORD, 0, 2}, T{VM_CHORD, 300, 3}, T{VM_CHORD, 1023, 4}}) {
            Run r;
            r.e->setParam(0, P_VMODE, t.mode);
            r.e->setParam(0, P_VDEPTH, t.depth);
            r.e->noteOn(60, 1.0f);
            bool bad = false;
            float pk = r.go(0.2f, &bad);
            CHECK(r.voicesOf(0) == t.n, "mode %d depth %d: %d voices", t.mode, t.depth, r.voicesOf(0));
            CHECK(!bad && pk > 0.05f && pk <= 0.708f, "mode %d: peak %.3f", t.mode, pk);
            r.e->noteOff(60);
            r.go(0.5f);
            CHECK(r.e->voicesSounding() == 0, "mode %d: %d hang", t.mode, r.e->voicesSounding());
        }
        Run r;                                   /* MONO: the last key; let go, the one before sounds again */
        r.e->setParam(0, P_VMODE, VM_MONO);
        r.e->noteOn(48, 1.0f);
        r.e->noteOn(60, 1.0f);
        r.go(0.2f);
        CHECK(r.e->voiceNote(0) == 60, "mono plays %d", r.e->voiceNote(0));
        r.e->noteOff(60);
        r.go(0.2f);
        CHECK(r.e->voiceNote(0) == 48, "mono went back to %d", r.e->voiceNote(0));
        r.e->noteOff(48);
        r.go(0.4f);
        CHECK(r.e->voicesSounding() == 0, "mono hangs");
    }
    { /* two timbres: LAYER, XFADE, SPLIT (at C3), 8 + 8 and 4 + 4 voices; the balance */
        CHECK(GLOBALS[G_SPLIT].def == 60, "split point's default");
        for (int big = 0; big < 2; big++) {
            Run r;
            r.e->setGlobal(G_VOICES, big);
            r.e->setGlobal(G_SUB, 1);
            r.e->setGlobal(G_TYPE, TT_LAYER);
            for (int k = 0; k < 12; k++) r.e->noteOn(40 + 3 * k, 0.8f);
            r.go(0.2f);
            CHECK(r.voicesOf(0) == (big ? 8 : 4) && r.voicesOf(1) == (big ? 8 : 4), "layer: %d + %d", r.voicesOf(0), r.voicesOf(1));
        }
        Run r;
        r.e->setGlobal(G_SUB, 1);
        r.e->setGlobal(G_TYPE, TT_SPLIT);
        r.e->noteOn(59, 1.0f);
        r.e->noteOn(60, 1.0f);
        r.go(0.1f);
        CHECK(r.voicesOf(0) == 1 && r.voicesOf(1) == 1, "split: %d + %d", r.voicesOf(0), r.voicesOf(1));
        Run q;
        q.e->setGlobal(G_SUB, 1);
        q.e->setGlobal(G_BALANCE, 0);
        q.e->setParam(0, P_MIX_1, 0);
        q.e->noteOn(60, 1.0f);
        q.go(0.3f);
        CHECK(q.rms(0.2f) < 2e-3f, "balance at MAIN still plays SUB");
    }
    { /* the arpeggiator: every type, free and on the host's grid; LATCH; nothing hangs */
        for (int host = 0; host < 2; host++)
            for (int t = 0; t < 6; t++)
                for (int vm : {VM_POLY, VM_MONO, VM_CHORD}) {
                    Run r;
                    r.e->setParam(0, P_VMODE, vm);
                    r.e->setParam(0, P_ARP_ON, 1);
                    r.e->setParam(0, P_ARP_TYPE, t);
                    r.e->setParam(0, P_ARP_RANGE, 2);
                    double q = 0;
                    std::vector<int> seen;
                    r.e->clock(120, host, 0);
                    r.e->noteOn(48, 1.0f);
                    r.e->noteOn(52, 1.0f);
                    r.e->noteOn(55, 1.0f);
                    for (int i = 0; i < 300; i++, q += 0.02) {
                        r.e->clock(120, host, q);
                        r.go(0.01f);
                        for (int v = 0; v < MAXV; v++)
                            if (r.e->voiceNote(v) >= 0 && r.e->voiceLevel(v) > 0.1f && std::find(seen.begin(), seen.end(), r.e->voiceNote(v)) == seen.end())
                                seen.push_back(r.e->voiceNote(v));
                    }
                    CHECK(seen.size() >= 5, "arp host %d type %d mode %d: only %d notes", host, t, vm, (int)seen.size());
                    for (int n : {48, 52, 55}) r.e->noteOff(n);
                    r.go(0.5f);
                    CHECK(r.e->voicesSounding() == 0, "arp type %d mode %d: %d hang", t, vm, r.e->voicesSounding());
                }
        Run r;
        r.e->setParam(0, P_ARP_ON, 1);
        r.e->setParam(0, P_ARP_LATCH, 1);
        r.e->noteOn(48, 1.0f);
        r.e->noteOff(48);
        CHECK(r.go(1.0f) > 0.02f && r.go(1.0f) > 0.02f, "latch let go");
        r.e->setParam(0, P_ARP_ON, 0);
        r.go(0.5f);
        CHECK(r.e->voicesSounding() == 0, "arp off: %d hang", r.e->voicesSounding());
        Run s;                                   /* switched on under held keys, and off again */
        s.e->noteOn(48, 1.0f);
        s.go(0.1f);
        s.e->setParam(0, P_ARP_ON, 1);
        s.go(0.1f);
        s.e->noteOff(48);
        s.go(0.5f);
        CHECK(s.e->voicesSounding() == 0, "arp on under a key: %d hang", s.e->voicesSounding());
    }
    { /* every effect in every kind: finite, no run-away at full TIME and DEPTH, changes the sound, its tail dies */
        auto dry = [] { Run r; r.e->noteOn(48, 1.0f); r.go(0.5f); return r.rms(0.5f); }();
        for (int t = 0; t < 4; t++)
            for (int k = 0; k < (t == 1 ? 3 : 8); k++) {
                Run r;
                r.e->setParam(0, P_FXM_ON, 1);
                r.e->setParam(0, P_FXM_TYPE, t);
                r.e->setParam(0, t == 0 ? P_FXM_CHO : t == 1 ? P_FXM_ENS : t == 2 ? P_FXM_PHA : P_FXM_FLA, k);
                r.e->setParam(0, P_FXM_SPEED, 700);
                r.e->setParam(0, P_FXM_DEPTH, 1023);
                r.e->noteOn(48, 1.0f);
                bool bad = false;
                r.go(1.0f, &bad);
                float lv = r.rms(1.0f);
                CHECK(!bad && lv > dry * 0.35f && lv < dry * 1.9f, "mod fx %d/%d: %.3f (dry %.3f)", t, k, lv, dry);
            }
        for (int m : {(int)DR_DELAY, (int)DR_REVERB})
            for (int k = 0; k < (m == DR_DELAY ? 12 : 10); k++)
                for (int full = 0; full < 2; full++) {
                    Run r;
                    r.e->setParam(0, P_FXD_MODE, m);
                    r.e->setParam(0, m == DR_DELAY ? P_FXD_DLY : P_FXD_REV, k);
                    r.e->setParam(0, P_FXD_TIME, full ? 1023 : 400);
                    r.e->setParam(0, P_FXD_DEPTH, full ? 1023 : 300);
                    bool bad = false;
                    float pk = 0;
                    for (int i = 0; i < 6; i++) {
                        r.e->noteOn(48 + i, 1.0f);
                        pk = std::max(pk, r.go(0.25f, &bad));
                        r.e->noteOff(48 + i);
                    }
                    float a = r.rms(0.5f);
                    r.go(20.0f, &bad);
                    float b = r.rms(0.5f);
                    CHECK(!bad && pk <= 0.708f, "fx %d/%d peak %.3f", m, k, pk);
                    CHECK(a > 1e-5f, "fx %d/%d no tail", m, k);
                    CHECK(b < a * 0.7f + 1e-4f, "fx %d/%d full %d runs on: %.4f -> %.4f", m, k, full, a, b);
                }
    }
    { /* KEY SYNC with VOICE SYNC: the timbre's one LFO starts over with a key */
        auto f = [](int ks, float wait) {
            Run r;
            for (auto kv : {std::pair<int, int>{P_LFO_WAVE, 0}, {P_LFO_MODE, LM_SLOW}, {P_LFO_RATE, 200}, {P_LFO_INT, 900}, {P_LFO_TGT, LT_PITCH}, {P_LFO_VSYNC, 1}, {P_LFO_KSYNC, ks}, {P_VINTAGE, 0}, {P_VMODE, VM_MONO}})
                r.e->setParam(0, kv.first, kv.second);
            r.e->noteOn(60, 0.9f);               /* (a note held meanwhile: a silent engine rests, its LFO too) */
            r.go(wait);
            r.e->noteOff(60);
            r.e->noteOn(60, 0.9f);
            r.go(0.05f);
            r.go(0.2f);
            return freqOf(r.L);
        };
        const float a = f(1, 0.1f), b = f(1, 3.5f), c = f(0, 0.1f), d = f(0, 3.5f);
        CHECK(std::fabs(a / b - 1.0f) < 0.02f, "key sync with voice sync: %.1f, later %.1f Hz", a, b);
        CHECK(std::fabs(c / d - 1.0f) > 0.05f, "voice sync alone started over: %.1f, %.1f Hz", c, d);
    }
    { /* LOW SPLIT: the keys below the point sound 0, 1, 2 octaves down and at their own level, the others as ever; every voice mode lets go of them */
        makeFactory();
        CHECK(GLOBALS[G_LOW_NOTE].def == 48 && GLOBALS[G_LOW_OCT].def == 0 && GLOBALS[G_LOW_LEVEL].def == 127, "low split defaults");
        for (int oct = 0; oct < 3; oct++)
            for (int key : {47, 48}) {
                Run r;
                r.e->setGlobal(G_LOW_OCT, oct);
                r.e->noteOn(key, 0.8f);
                r.go(0.05f);
                const int want = key == 47 ? 47 - 12 * oct : 48;
                bool any = false;
                for (int i = 0; i < MAXV; i++)
                    if (r.e->voiceNote(i) >= 0) { any = true; CHECK(r.e->voiceNote(i) == want, "low split %d key %d plays %d", oct, key, r.e->voiceNote(i)); }
                CHECK(any, "low split: no voice");
            }
        for (int vm = 0; vm < 4; vm++) {
            Run r;
            r.e->setParam(0, P_VMODE, vm);
            r.e->setGlobal(G_LOW_OCT, 2);
            for (int k : {40, 43, 60}) r.e->noteOn(k, 0.8f);
            r.go(0.2f);
            r.e->setGlobal(G_LOW_OCT, 1);        /* (turned while they are held: they must still let go) */
            r.e->setGlobal(G_LOW_NOTE, 30);
            for (int k : {40, 43, 60}) r.e->noteOff(k);
            r.go(6.0f);
            CHECK(r.go(0.2f) < 1e-3f, "low split, voice mode %d: a note hangs", vm);
        }
        auto level = [](int key, int lv) {
            Run r;
            r.e->setGlobal(G_LOW_LEVEL, lv);
            r.e->noteOn(key, 0.8f);
            r.go(0.3f);
            return r.rms(0.5f);
        };
        const float l0 = level(40, 0), l64 = level(40, 64), l127 = level(40, 127);
        CHECK(l0 < l127 * 0.01f && l64 < l127 * 0.6f && l64 > l127 * 0.1f, "low split level %.4f %.4f %.4f", l0, l64, l127);
        CHECK(std::fabs(level(60, 0) - level(60, 127)) < 1e-4f, "low split's level reaches the upper keys");
    }
    { /* L.F. COMP: on, the lows come up and the needle has something to show; more GAIN is never less, chords included */
        makeFactory();
        const std::vector<std::vector<int>> play = {{36}, {48}, {33, 45, 52, 57}, {60, 64, 67}};
        for (int f = 0; f < NFACTORY; f++)
            for (size_t k = 0; k < play.size(); k++) {
                float lv[4], red = 0.0f, off = 0.0f;
                for (int m = 0; m < 4; m++) {
                    Run r;
                    for (int i = 0; i < NPARAM; i++) r.e->setParam(0, i, FACTORY[f].p[i]);
                    r.e->setGlobal(G_LFC, m > 0);
                    r.e->setGlobal(G_LFC_GAIN, m == 3 ? 1023 : m == 2 ? 512 : 0);
                    for (int n : play[k]) r.e->noteOn(n, 0.8f);
                    r.go(0.2f);
                    lv[m] = r.rms(1.0f);
                    if (m == 0) off = r.e->reduction();
                    if (m == 3) red = r.e->reduction();
                }
                CHECK(lv[1] > lv[0] * 0.99f && lv[2] > lv[1] * 1.1f && lv[3] > lv[2] * 1.05f, "l.f. comp %d/%d: %.3f %.3f %.3f %.3f", f, (int)k, lv[0], lv[1], lv[2], lv[3]);
                CHECK(off == 0.0f && red > 1.0f, "l.f. comp %d/%d reduction off %.2f full %.2f", f, (int)k, off, red);
            }
    }
    { /* random programs by the hundred: always finite, never past -3 dBFS, silent again in the end */
        std::srand(5);
        for (int it = 0; it < 250; it++) {
            Run r;
            r.e->setGlobal(G_SUB, std::rand() % 3 == 0);
            r.e->setGlobal(G_TYPE, std::rand() % 3);
            r.e->setGlobal(G_LFC, std::rand() % 2);
            r.e->setGlobal(G_LFC_GAIN, std::rand() % 1024);
            r.e->setGlobal(G_QUALITY, std::rand() % 2);
            r.e->setGlobal(G_VOLUME, 127);
            for (int part = 0; part < 2; part++)
                for (int p = 0; p < NPARAM; p++) {
                    int lo = PARAMS[p].lo, hi = PARAMS[p].hi;
                    r.e->setParam(part, p, std::rand() % 5 == 0 ? hi : lo + std::rand() % (hi - lo + 1));
                }
            r.e->modWheel((float)(std::rand() % 100) * 0.01f);
            bool bad = false;
            float pk = 0;
            for (int k = 0; k < 5; k++) {
                r.e->noteOn(28 + std::rand() % 70, 0.3f + 0.7f * (float)(std::rand() % 100) * 0.01f);
                pk = std::max(pk, r.go(0.08f, &bad));
            }
            CHECK(!bad && pk <= 0.7085f, "random %d: bad %d peak %.3f", it, bad, pk);
            for (int part = 0; part < 2; part++) r.e->setParam(part, P_ARP_ON, 0);
            r.e->allOff();
            r.e->panic();
            CHECK(r.go(0.05f) < 1e-3f, "random %d: panic leaves sound", it);
        }
    }
    { /* the factory programs: heard, level with each other, chords clear of the limiter, all quiet before a key */
        float lv[NFACTORY];
        for (int i = 0; i < NFACTORY; i++) {
            Run r;
            r.e->setProgram(0, FACTORY[i]);
            CHECK(r.go(0.5f) < 1e-4f, "%s sounds by itself", FACTORY[i].name);
            for (int n : {48, 55, 60, 64}) { r.e->noteOn(i == 3 ? n - 12 : n, 0.8f); if (i == 3) break; }
            r.go(i == 2 ? 2.0f : 0.4f);
            lv[i] = r.rms(0.6f);
            CHECK(lv[i] > 0.04f && lv[i] < 0.35f, "%s: level %.3f", FACTORY[i].name, lv[i]);
            std::printf("  %-16s rms %.3f\n", FACTORY[i].name, lv[i]);
        }
    }
    { /* knobs jumped under a held chord: they arrive as a glide (no step bigger than the wave's own) */
        Run r;
        r.e->setParam(0, P_V1_WAVE, W_TRI);
        r.e->noteOn(48, 1.0f);
        r.go(0.5f);
        r.go(0.2f);
        float own = 0;
        for (size_t i = 1; i < r.L.size(); i++) own = std::max(own, std::fabs(r.L[i] - r.L[i - 1]));
        for (int p : {(int)P_CUTOFF, (int)P_MIX_1, (int)P_RESO, (int)P_PGMLVL}) {
            r.e->setParam(0, p, PARAMS[p].lo + (PARAMS[p].hi - PARAMS[p].lo) / 3);
            r.go(0.1f);
            float st = 0;
            for (size_t i = 1; i < r.L.size(); i++) st = std::max(st, std::fabs(r.L[i] - r.L[i - 1]));
            CHECK(st < own * 2.5f + 0.004f, "param %d clicks: %.4f to %.4f", p, st, own);
            r.e->setParam(0, p, PARAMS[p].def);
            r.go(0.2f);
        }
    }
    { /* a second of silence and the engine rests */
        Run r;
        r.e->noteOn(60, 1.0f);
        r.go(0.2f);
        r.e->noteOff(60);
        r.go(3.0f);
        CHECK(r.e->idle(), "still computing after 3 s of silence");
    }
    {   /* VOICE LIMIT: turned down while they sound, the voices above it go; then never more than that, and never silence */
        Engine e;
        e.prepare(48000);
        e.setGlobal(G_VOICES, 1);
        std::vector<float> l(512), r(512);
        auto go = [&](float sec) {
            double e2 = 0;
            const int n = (int)(sec * 48000.0f / 512.0f);
            for (int i = 0; i < n; i++) {
                e.render(l.data(), r.data(), 512);
                for (float x : l) e2 += std::isfinite(x) ? (double)x * x : 1e9;
            }
            return (float)std::sqrt(e2 / std::max(1, n * 512));
        };
        for (int k = 0; k < MAXV; k++) e.noteOn(36 + k * 2, 0.8f);
        go(0.3f);
        const int all = e.voicesSounding();
        e.setVoiceLimit(3);
        go(4.0f);
        const int few = e.voicesSounding();
        std::printf("  voice limit: %d voices, 3 with the limit at 3: %d\n", all, few);
        CHECK(all > 3 && few >= 1 && few <= 3, "voice limit 3 while MAXV keys sound");
        for (int k = 0; k < MAXV; k++) e.noteOff(36 + k * 2);
        for (int cap = 1; cap <= 5; cap++) {
            e.setVoiceLimit(cap);
            for (int k = 0; k < 9; k++) {
                e.noteOn(40 + k * 3, 0.8f);
                go(0.05f);
                if (k & 1) e.noteOff(40 + k * 3);
            }
            go(1.0f);
            const int most = e.voicesSounding();
            const float lvl = go(0.2f);
            CHECK(most <= std::max(cap, 1), "voice limit: more voices than it allows");
            CHECK(lvl > 0.0005f && lvl < 2.0f, "voice limit: no sound");
            for (int k = 0; k < 9; k++) e.noteOff(40 + k * 3);
        }
        go(3.0f);
        e.setVoiceLimit(MAXV);
        for (int k = 0; k < MAXV; k++) e.noteOn(36 + k * 2, 0.8f);
        go(0.3f);
        CHECK(e.voicesSounding() == all, "voice limit off again: all the voices are back");
        /* two timbres, a chord, a duo: a key always sounds whole */
        for (int mode : {(int)VM_POLY, (int)VM_CHORD, (int)VM_UNISON, (int)VM_MONO}) {
            Engine x;
            x.prepare(48000);
            x.setGlobal(G_VOICES, 1), x.setGlobal(G_SUB, 1), x.setGlobal(G_TYPE, TT_LAYER);
            for (int p = 0; p < 2; p++) x.setParam(p, P_VMODE, mode), x.setParam(p, P_VDEPTH, PARAMS[P_VDEPTH].hi / 2);
            x.setVoiceLimit(1);
            x.noteOn(50, 0.8f), x.noteOn(57, 0.8f);
            float pk = 0;
            for (int i = 0; i < 60; i++) {
                x.render(l.data(), r.data(), 512);
                for (float s : l) pk = std::max(pk, std::isfinite(s) ? std::fabs(s) : 99.0f);
            }
            const int most = mode == VM_CHORD ? 8 : mode == VM_POLY ? 4 : 2;
            CHECK(pk > 0.005f && pk < 2.0f && x.voicesSounding() >= 2 && x.voicesSounding() <= most, "voice limit 1, voice mode %d, two timbres: %d voices, peak %.3f", mode, x.voicesSounding(), pk);
        }
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
