/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* VORSPIEL's engine: a voice in the manner of a prologue, on PROBLEM 10's band-limited oscillators and half-bands.
 *
 *   voices     8 or 16; with SUB ON two timbres (LAYER, XFADE over the keys, SPLIT), half the voices each
 *   VCO 1, 2   square (SHAPE: its width), triangle (SHAPE: folded over and over), saw (SHAPE: a second saw half a
 *              turn on, up to the octave); PITCH EG to one, two or all; RING (VCO 2 times VCO 1), SYNC (VCO 2 to
 *              VCO 1), CROSS MOD (VCO 1 to VCO 2's pitch)
 *   MULTI      Multi.h; through the filter or past it
 *   VCF        two poles, DRIVE and LOW CUT, sings on its own at full RESONANCE
 *   EGs, LFO   AMP EG, EG (cutoff and pitch), an LFO in every voice, to 2.8 kHz in FAST
 *   modes      POLY (DEPTH: DUO, two voices a key), MONO (DEPTH: one and two octaves below), UNISON (DEPTH: detune),
 *              CHORD (DEPTH: which)
 *   after it   each timbre its arpeggiator and effects (Fx.h), the balance, the L.F. COMP, the output stage
 *
 * The engine renders in chunks of 16 samples (the modulation's rate); notes land on the next chunk. All calls from the
 * audio thread. */
#pragma once
#include "AnalogOut.h"
#include "Dsp.h"
#include "Fx.h"
#include "Multi.h"
#include "Params.h"

namespace vs
{
constexpr int MAXV = 16, CH = 16, NKEYS = 32, NPART = 2, NSCOPE = 1024;
enum { SM_G1, SM_G2, SM_GM, SM_CUT, SM_ENV, SM_AMP, SM_PGM, SM_PAN, SM_I1, SM_I2, SM_IM, SM_S1, SM_S2, SM_SM, SM_XM, SM_LFO, SM_K, SM_DRV, SM_LC, NSM };

class Engine
{
public:
    Engine();
    void prepare(double sampleRate);
    void setProgram(int part, const Program &p);
    void setParam(int part, int p, int v);
    int param(int part, int p) const { return Q_[part & 1][p]; }
    void setGlobal(int g, int v);
    void setVoiceLimit(int n);                   /* never more voices than this at once (MAXV: no limit) */
    int global(int g) const { return G[g]; }

    void noteOn(int note, float vel);            /* vel 0..1 */
    void noteOff(int note);
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v) { if (ch >= 0 && ch <= 16) chBend[ch] = v; }   /* -1..1 (48 semitones) */
    void mpePressure(int ch, float v) { if (ch >= 0 && ch <= 16) chPress[ch] = v; }
    void mpeSlide(int ch, float v) { if (ch >= 0 && ch <= 16) chSlide[ch] = v; }
    void sustain(bool on);
    void bend(float v) { bendV = v; }            /* -1..1 */
    void modWheel(float v) { mwV = v; }          /* 0..1 */
    void pressure(float v) { prV = v; }
    void allOff();
    void panic();
    /* the clock: the host's tempo and, while it plays, its place in quarter notes (else the arpeggiator runs free) */
    void clock(double bpm, bool playing, double ppq);

    void render(float *L, float *R, int n);

    /* for the editor and the tests */
    int voicesSounding() const;
    float voiceLevel(int v) const { return v >= 0 && v < MAXV ? V[v].amp : 0.0f; }
    int voicePart(int v) const { return V[v].part; }
    int voiceNote(int v) const { return V[v].key >= 0 ? V[v].note : -1; }
    float meter() const { return meterLvl; }
    float reduction() const { return comp.redDb; }
    const float *scope(int &w) const { w = scopeW; return scopeB; }
    bool idle() const { return quiet > (int)(sr / (float)CH); }
    void pool(int part, int &first, int &count) const;

private:
    struct Env {
        float v = 0.0f;
        uint8_t st = 0;
    };
    enum { ES_IDLE, ES_ATT, ES_DEC, ES_REL };
    struct Voice {
        int part = 0, note = -1, key = -1, slot = 0, ch = 0, idx = 0;
        long starts = 0;
        bool gate = false, sus = false, smOk = false, low = false;   /* (low: a key below LOW SPLIT's point) */
        float vel = 0.0f, kgain = 1.0f;          /* (kgain: XFADE's share by the key) */
        float p = 60.0f, t = 60.0f, gr = 0.0f;   /* pitch now, where it glides to, the glide's speed */
        Osc o1, o2;
        Multi m;
        float ml = 0.0f;                         /* (the MULTI ENGINE's last sample: it runs at the output's rate) */
        Env fe, ae;
        float s1 = 0, s2 = 0, adu = 0, lc = 0, last1 = 0;
        HalfBand os1, os2;
        float sm[NSM] = {};
        float vt[5] = {};                        /* the voice's own tuning (two), cutoff, envelope times, shape */
        float dr1 = 0, dr2 = 0, dt1 = 0, dt2 = 0, lph = 0;
        int drn = 0;
        uint32_t seed = 1, age = 0, ev = 0;
        float fade = 1.0f, amp = 0.0f, dk = 1.0f, aes = 0.0f;
        int pnote = -1, pkey = -1, pslot = 0;
        float pvel = 0.0f, pkg = 1.0f;
        bool pend = false;
        float mbend = 0.0f, mpress = 0.0f, mslide = 0.0f;
    };
    struct Part {                                /* the keys a part holds, in order */
        int8_t keys[NKEYS];
        float vel[NKEYS];
        int n = 0, mono = -1;
        float lph = 0.0f;                        /* (the LFO when the voices share it) */
        /* the arpeggiator: its keys (LATCH keeps them), its place, what sounds */
        int8_t ak[NKEYS];
        float av[NKEYS];
        int an = 0, held = 0, step = 0, snd[4] = {-1, -1, -1, -1};
        long idx = -1;
        double ph = 0.0;
        bool fresh = true;
        ModFx mod;
        DlyRevFx dly;
    };

    int16_t Q_[NPART][NPARAM] = {};
    int G[NGLOBAL] = {};
    Voice V[MAXV];
    Part parts[NPART];
    float sr = 44100.0f;
    const float *tab = nullptr;
    uint32_t ageN = 0, evN = 0, rnd = 0x2545F491u;
    float bendV = 0, mwV = 0, prV = 0;
    bool mpe = false, susOn = false;
    int noteCh = 0, vLimit = MAXV;
    float chBend[17] = {}, chPress[17] = {}, chSlide[17] = {};
    float lastPitch[NPART][MAXV] = {};
    bool anyPitch[NPART] = {};
    uint8_t noteParts[128] = {};
    float ease[NPART][NPARAM] = {}, easeG[NGLOBAL] = {};   /* the knobs eased (25 ms): no zipper, no click */
    bool easeOk = false;
    int quiet = 0;
    float outL[CH] = {}, outR[CH] = {};
    int gpos = CH;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, dcK = 0.999f, meterLvl = 0.0f;
    float bpm = 120.0f;
    bool hostRuns = false;
    double hostPos = 0.0;                        /* whole notes */
    LfComp comp;
    swtdout::AnalogOut aout;
    float scopeB[NSCOPE] = {};
    int scopeW = 0;

    float E(int part, int p) const { return ease[part][p] * (1.0f / 1023.0f); }
    float W(int part, int p, int wt) const;      /* the same with the mod wheel on it */
    bool partOn(int part) const { return part == 0 || G[G_SUB] != 0; }
    void keyPart(int part, int note, float vel, bool down);
    void playKey(int part, int note, float vel);
    void stopKey(int part, int note);
    void put(int part, int key, int note, int slot, float vel, bool retrig);
    int findVoice(int part, int key, int slot);
    void startVoice(Voice &v, int key, int note, float vel, bool retrig, bool legato);
    void releaseVoice(Voice &v);
    void monoUpdate(int part, bool newKey);
    void partOff(int part);
    void arp(int part);
    float xfade(int part, int note) const;
    void envChunk(Env &e, bool amp, const Voice &v, float *tgt, float *k, int *mode);
    void voiceChunk(Voice &v, float *Lo, float *Ro);
    void chunk();
};
} // namespace vs
