/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include "Engine.h"
#include <algorithm>
#include <vector>

namespace vs
{
/* ------------------------------------------------------------------ tables --- */
const float *blepTables()
{
    /* F1VE's: a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once (the
     * band-limited step) and its residual once more (the ramp's), 1024 points a sample. Made once, shared */
    static const std::vector<float> t = [] {
        const int H = BL_H, OS = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) {
                term *= (x / (2 * k)) * (x / (2 * k));
                s += term;
            }
            return s;
        };
        std::vector<double> h(N), B(N), R(N);
        for (int i = 0; i < N; i++) {
            double x = -H + (double)i / OS, r = x / H;
            double w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            double sc = x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x);
            h[i] = fc * sc * w;
        }
        double acc = 0;
        B[0] = 0;
        for (int i = 1; i < N; i++)
            B[i] = (acc += 0.5 * (h[i - 1] + h[i]) / OS);
        double total = B[2 * H * OS];
        for (int i = 0; i < N; i++)
            B[i] /= total;
        acc = 0;
        R[0] = 0;
        for (int i = 1; i < N; i++) {
            double x0 = -H + (double)(i - 1) / OS, x1 = -H + (double)i / OS;
            double e0 = B[i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0)
                e0 = B[i - 1];
            R[i] = (acc += 0.5 * (e0 + e1) / OS);
        }
        double drift = R[2 * H * OS];
        std::vector<float> out(2 * N);
        for (int i = 0; i < N; i++) {
            out[i] = (float)B[i];
            out[N + i] = (float)(R[i] - drift * std::min(1.0, (double)i / (2 * H * OS)));
        }
        out[N - 1] = 1.0f;
        out[2 * N - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
const float U_DET[MAXV] = {0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, -0.9f, 0.9f, -0.62f, 0.62f, -0.12f, 0.12f, -0.38f};
const float SPREAD[MAXV] = {-1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, 0.9f, -0.9f, 0.6f, -0.6f, 0.4f, -0.4f, 0.12f, -0.12f};
constexpr float VOICE_GAIN = 0.20f;   /* (four-note chords well under the limiter) */
inline float kn(int v) { return (float)v * (1.0f / 1023.0f); }
/* The envelopes' knobs (0..100 % -> seconds: the attack to the top, decay and release to -60 dB), straight in log
 * time between the points. From PROBLEM 6's measured tables until a prologue is measured */
constexpr int ENV_N = 8;
const float ENV_PCT[ENV_N] = {0, 14.29f, 28.57f, 42.86f, 57.14f, 71.43f, 85.71f, 100};
const float ENV_ATT[ENV_N] = {0.001f, 0.012f, 0.06f, 0.18f, 0.5f, 1.3f, 3.0f, 6.0f};
const float ENV_DEC[ENV_N] = {0.008f, 0.06f, 0.19f, 0.5f, 1.4f, 4.2f, 11.0f, 24.0f};
inline float envTab(const float *t, float v)
{
    float x = v * 100.0f;
    int i = 0;
    while (i < ENV_N - 2 && x > ENV_PCT[i + 1])
        i++;
    float f = std::clamp((x - ENV_PCT[i]) / (ENV_PCT[i + 1] - ENV_PCT[i]), 0.0f, 1.0f);
    return std::exp(std::log(t[i]) + f * (std::log(t[i + 1]) - std::log(t[i])));
}
inline float portaSec(float v) { return 0.002f * std::exp2(v * 11.3f); }   /* .. ~5 s */
} // namespace

/* ------------------------------------------------------------------- setup --- */
Engine::Engine()
{
    tab = blepTables();
    for (int i = 0; i < NPART; i++)
        for (int p = 0; p < NPARAM; p++)
            Q_[i][p] = (int16_t)PARAMS[p].def;
    for (int g = 0; g < NGLOBAL; g++)
        G[g] = GLOBALS[g].def;
    uint32_t s = 0x7654321u;
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        v.idx = i;
        v.seed = 0x9E3779B9u * (uint32_t)(i + 1);
        for (float &x : v.vt)
            x = rndF(s);
        v.o1.clear();
        v.o2.clear();
        v.o1.ph = 0.37f * (float)i - std::floor(0.37f * (float)i);   /* (free-running: never all in phase) */
        v.o2.ph = 0.61f * (float)i - std::floor(0.61f * (float)i);
        v.lph = 0.43f * (float)i - std::floor(0.43f * (float)i);
    }
}

void Engine::prepare(double sampleRate)
{
    sr = (float)sampleRate;
    dcK = 1.0f - 2.0f * PI * 8.0f / sr;
    aout.prepare(sr);
    comp.prepare(sr);
    for (auto &P : parts) {
        P.mod.prepare(sr);
        P.dly.prepare(sr);
    }
    for (int i = 0; i < MAXV; i++)
        V[i].m.prepare(i, sr);
    easeOk = false;
    quiet = 1 << 20;
    panic();
}

void Engine::setProgram(int part, const Program &p)
{
    for (int i = 0; i < NPARAM; i++)
        setParam(part, i, p.p[i]);
}

void Engine::setParam(int part, int p, int v)
{
    if (p < 0 || p >= NPARAM)
        return;
    part &= 1;
    v = std::clamp(v, PARAMS[p].lo, PARAMS[p].hi);
    if (Q_[part][p] == v)
        return;
    Q_[part][p] = (int16_t)v;
    if (p == P_VMODE)                            /* (switched: what plays lets go, the next key plays anew) */
        partOff(part);
    if ((p == P_ARP_ON || p == P_ARP_LATCH) && v == 0) {
        Part &P = parts[part];
        for (int &s : P.snd)
            if (s >= 0) {
                stopKey(part, s);
                s = -1;
            }
        P.an = 0;
        P.fresh = true;
        if (p == P_ARP_LATCH)                    /* (the keys still held stay in it) */
            for (int i = 0; i < P.n; i++) {
                P.ak[P.an] = P.keys[i];
                P.av[P.an++] = P.vel[i];
            }
    }
}

void Engine::setGlobal(int g, int v)
{
    if (g < 0 || g >= NGLOBAL)
        return;
    v = std::clamp(v, GLOBALS[g].lo, GLOBALS[g].hi);
    bool layout = (g == G_VOICES || g == G_SUB || g == G_TYPE) && G[g] != v;
    G[g] = v;
    if (layout)
        allOff();                                /* (the voices are shared out anew) */
}

void Engine::pool(int part, int &first, int &count) const
{
    const int n = G[G_VOICES] ? 16 : 8;
    if (!G[G_SUB]) {
        first = 0;
        count = part == 0 ? n : 0;
    } else {
        first = part == 0 ? 0 : n / 2;
        count = n / 2;
    }
    /* VOICE LIMIT: shared out between the timbres, from the first voices of each; a key always sounds whole (a duo's two
       voices, a chord's notes), whatever the limit */
    if (vLimit < MAXV && count > 0) {
        int need = 1;
        if (Q_[part][P_VMODE] == VM_POLY && Q_[part][P_VDEPTH] > 0)
            need = 2;
        else if (Q_[part][P_VMODE] == VM_CHORD) {
            need = 0;
            for (int i = 0; i < 4; i++)
                need += CHORDS[chordOf(Q_[part][P_VDEPTH])][i] >= 0;
        }
        const int mine = !G[G_SUB] ? vLimit : part == 0 ? (vLimit + 1) / 2 : vLimit / 2;
        count = std::min(count, std::max(mine, need));
    }
}

void Engine::setVoiceLimit(int n)
{
    n = std::clamp(n, 1, MAXV);
    if (n == vLimit)
        return;
    vLimit = n;
    for (int p = 0; p < NPART; p++) {            /* (turned down while they sound: the voices above it are out on a short curve) */
        int f, c;
        pool(p, f, c);
        for (int i = 0; i < MAXV; i++) {
            Voice &v = V[i];
            if (v.part != p || (i >= f && i < f + c) || v.key < 0)
                continue;
            v.pend = v.gate = v.sus = false;
            if (v.fade >= 1.0f)
                v.fade = 0.9999f;
        }
    }
}

float Engine::W(int part, int p, int wt) const
{
    float x = E(part, p);
    if (Q_[part][P_WHEEL_TGT] == wt)
        x = clampf(x + mwV * (float)Q_[part][P_WHEEL_RNG] * 0.01f, 0.0f, 1.0f);
    return x;
}

void Engine::clock(double b, bool playing, double ppq)
{
    bpm = (float)std::clamp(b, 20.0, 400.0);
    hostRuns = playing;
    hostPos = ppq * 0.25;
}

/* ------------------------------------------------------------------- notes --- */
float Engine::xfade(int part, int note) const
{
    if (!G[G_SUB] || G[G_TYPE] != TT_XFADE)
        return 1.0f;
    float x = clampf((float)(note - G[G_SPLIT]) / 18.0f, -1.0f, 1.0f);   /* MAIN fades in over three octaves */
    return std::sqrt(0.5f * (1.0f + (part == 0 ? x : -x))) * 1.2f;
}

void Engine::noteOn(int note, float vel)
{
    if (note < 0 || note > 127)
        return;
    uint8_t m = 1;
    if (partOn(1))
        m = G[G_TYPE] == TT_SPLIT ? (note < G[G_SPLIT] ? 2 : 1) : 3;
    noteParts[note] = m;
    for (int p = 0; p < NPART; p++)
        if (m & (1 << p))
            keyPart(p, note, vel, true);
}

void Engine::noteOff(int note)
{
    if (note < 0 || note > 127)
        return;
    uint8_t m = noteParts[note] ? noteParts[note] : 1;
    noteParts[note] = 0;
    for (int p = 0; p < NPART; p++)
        if (m & (1 << p))
            keyPart(p, note, 0.0f, false);
}

/* a key in a list, the newest last */
static void listDel(int8_t *k, float *v, int &n, int note)
{
    for (int i = 0; i < n; i++)
        if (k[i] == note) {
            for (int j = i; j < n - 1; j++) {
                k[j] = k[j + 1];
                v[j] = v[j + 1];
            }
            n--;
            return;
        }
}
static void listAdd(int8_t *k, float *v, int &n, int note, float vel)
{
    listDel(k, v, n, note);
    if (n < NKEYS) {
        k[n] = (int8_t)note;
        v[n++] = vel;
    }
}

void Engine::keyPart(int part, int note, float vel, bool down)
{
    Part &P = parts[part];
    if (Q_[part][P_ARP_ON]) {
        if (down) {
            if (P.held == 0 && Q_[part][P_ARP_LATCH])
                P.an = 0;                        /* (LATCH: the first new key starts a new set) */
            if (P.an == 0)
                P.fresh = true;
            P.held++;
            listAdd(P.ak, P.av, P.an, note, vel);
        } else {
            P.held = std::max(P.held - 1, 0);
            if (!Q_[part][P_ARP_LATCH])
                listDel(P.ak, P.av, P.an, note);
        }
        if (down)
            listAdd(P.keys, P.vel, P.n, note, vel);
        else
            listDel(P.keys, P.vel, P.n, note);
        if (!down)
            stopKey(part, note);                 /* (held since before the arpeggiator went on) */
        return;
    }
    P.held = 0;
    if (down)
        listAdd(P.keys, P.vel, P.n, note, vel);
    else
        listDel(P.keys, P.vel, P.n, note);
    const int vm = Q_[part][P_VMODE];
    if (vm == VM_MONO || vm == VM_UNISON)
        monoUpdate(part, down);
    else if (down)
        playKey(part, note, vel);
    else
        stopKey(part, note);
}

/* one key's voices, by the voice mode */
void Engine::playKey(int part, int note, float vel)
{
    const int16_t *Q = Q_[part];
    evN++;
    const int vm = Q[P_VMODE];
    const int at = note < G[G_LOW_NOTE] ? std::max(note - 12 * G[G_LOW_OCT], 0) : note;   /* LOW SPLIT: what the key sounds as (the key itself stays the key) */
    if (vm == VM_CHORD) {
        const int8_t *c = CHORDS[chordOf(Q[P_VDEPTH])];
        for (int i = 0; i < 4; i++)
            if (c[i] >= 0)
                put(part, note, std::min(at + c[i], 127), i, vel, true);
    } else if (vm == VM_POLY) {
        put(part, note, at, 0, vel, true);
        if (Q[P_VDEPTH] > 0)
            put(part, note, at, 1, vel, true);
    } else {
        const bool leg = parts[part].mono >= 0 && Q[P_LEGATO];
        parts[part].mono = note;
        int f, c;
        pool(part, f, c);
        const int n = vm == VM_MONO ? std::min(3, c) : c;
        for (int k = 0; k < n; k++) {
            Voice &v = V[f + k];
            v.part = part;
            v.slot = k;
            v.kgain = xfade(part, note);
            v.pend = false;
            startVoice(v, note, vm == VM_MONO ? std::max(at - 12 * k, 0) : at, vel, !leg, true);
        }
        for (int k = n; k < c; k++)
            if (V[f + k].key >= 0 && V[f + k].gate)
                releaseVoice(V[f + k]);
    }
}

void Engine::stopKey(int part, int note)
{
    if (parts[part].mono == note)
        parts[part].mono = -1;
    for (auto &v : V) {
        if (v.part != part)
            continue;
        if (v.pend && v.pkey == note)
            v.pend = false;
        else if (v.key == note && v.gate)
            releaseVoice(v);
    }
}

/* MONO, UNISON: the last key held plays */
void Engine::monoUpdate(int part, bool newKey)
{
    Part &P = parts[part];
    if (P.n == 0) {
        if (P.mono >= 0)
            stopKey(part, P.mono);
        P.mono = -1;
        return;
    }
    const int note = P.keys[P.n - 1];
    if (note == P.mono && !newKey)
        return;
    playKey(part, note, P.vel[P.n - 1]);
}

void Engine::put(int part, int key, int note, int slot, float vel, bool retrig)
{
    int i = findVoice(part, key, slot);
    if (i < 0)
        return;
    Voice &v = V[i];
    v.ev = evN;
    if (v.key >= 0 && v.note != note && v.ae.v > 0.002f) {   /* taken while it sounds: out first, then the new note */
        v.fade = 0.9999f;
        v.pend = true;
        v.pnote = note;
        v.pkey = key;
        v.pslot = slot;
        v.pvel = vel;
        v.pkg = xfade(part, key);
        v.part = part;
        return;
    }
    v.part = part;
    v.slot = slot;
    v.kgain = xfade(part, key);
    startVoice(v, key, note, vel, retrig, parts[part].n > 1);
}

int Engine::findVoice(int part, int key, int slot)
{
    int f, c;
    pool(part, f, c);
    int best = -1;
    for (int i = f; i < f + c; i++)              /* the same key again: its voice */
        if (V[i].key == key && V[i].slot == slot && V[i].part == part && V[i].ev != evN)
            return i;
    uint32_t oldest = 0xffffffffu;
    for (int i = f; i < f + c; i++)              /* a free one, the longest free */
        if (V[i].key < 0 && V[i].ev != evN && V[i].age < oldest) {
            oldest = V[i].age;
            best = i;
        }
    if (best >= 0)
        return best;
    float lo = 1e9f;
    for (int i = f; i < f + c; i++)              /* a released one, the quietest */
        if (!V[i].gate && V[i].ev != evN && !V[i].pend && V[i].ae.v < lo) {
            lo = V[i].ae.v;
            best = i;
        }
    if (best >= 0)
        return best;
    oldest = 0xffffffffu;
    for (int i = f; i < f + c; i++)              /* else the oldest note */
        if (V[i].ev != evN && V[i].age < oldest) {
            oldest = V[i].age;
            best = i;
        }
    return best;
}

void Engine::startVoice(Voice &v, int key, int note, float vel, bool retrig, bool legato)
{
    const int16_t *Q = Q_[v.part];
    v.key = key;
    v.low = key < G[G_LOW_NOTE];
    v.note = note;
    v.vel = vel;
    v.ch = noteCh;
    v.t = (float)note;
    const int lp = std::min(v.slot, MAXV - 1);
    if (Q[P_PORTA] > 0 && anyPitch[v.part] && (Q[P_PORTAMODE] == 1 || (legato && parts[v.part].n > 1))) {
        v.p = lastPitch[v.part][lp];
        v.gr = std::max(std::fabs(v.t - v.p), 0.5f) / portaSec(kn(Q[P_PORTA]));
    } else {
        v.p = v.t;
        v.gr = 0.0f;
    }
    lastPitch[v.part][lp] = v.t;
    anyPitch[v.part] = true;
    v.gate = true;
    v.sus = false;
    v.age = ++ageN;
    v.starts++;
    if (v.ae.v < 0.002f)
        v.dk = 0.0f;
    if (retrig || v.ae.st == ES_IDLE || v.ae.st == ES_REL) {
        v.fe.st = ES_ATT;                        /* (from where it is: an analog envelope restarts from its level) */
        v.ae.st = ES_ATT;
        v.m.start(sr);
        if (Q[P_LFO_KSYNC])
            v.lph = parts[v.part].lph = 0.0f;   /* (VOICE SYNC: the timbre's one starts over) */
    }
}

void Engine::releaseVoice(Voice &v)
{
    v.gate = false;
    if (susOn) {
        v.sus = true;
        return;
    }
    if (v.fe.st != ES_IDLE)
        v.fe.st = ES_REL;
    if (v.ae.st != ES_IDLE)
        v.ae.st = ES_REL;
}

void Engine::sustain(bool on)
{
    susOn = on;
    if (!on)
        for (auto &v : V)
            if (v.sus) {
                v.sus = false;
                releaseVoice(v);
            }
}

void Engine::partOff(int part)
{
    Part &P = parts[part];
    P.n = P.an = P.held = 0;
    P.mono = -1;
    P.fresh = true;
    for (int &s : P.snd)
        s = -1;
    for (auto &v : V)
        if (v.part == part) {
            v.pend = v.sus = false;
            if (v.key >= 0) {
                v.gate = false;
                if (v.fe.st != ES_IDLE)
                    v.fe.st = ES_REL;
                if (v.ae.st != ES_IDLE)
                    v.ae.st = ES_REL;
            }
        }
}

void Engine::allOff()
{
    std::memset(noteParts, 0, sizeof noteParts);
    partOff(0);
    partOff(1);
}

void Engine::panic()
{
    allOff();
    susOn = false;
    for (auto &v : V) {
        v.key = -1;
        v.gate = false;
        v.fe = v.ae = Env();
        v.s1 = v.s2 = v.adu = v.lc = v.last1 = v.ml = 0.0f;
        v.os1 = HalfBand();
        v.os2 = HalfBand();
        v.o1.r.clear();
        v.o2.r.clear();
        v.m.clear();
        v.smOk = false;
        v.fade = 1.0f;
        v.amp = v.aes = 0.0f;
    }
    for (auto &P : parts) {
        P.mod.clear();
        P.dly.clear();
    }
    comp.clear();
    std::memset(outL, 0, sizeof outL);
    std::memset(outR, 0, sizeof outR);
    gpos = CH;
    dcL = dcR = dcxL = dcxR = 0.0f;
    aout.reset();
}

int Engine::voicesSounding() const
{
    int n = 0;
    for (auto &v : V)
        if (v.ae.st != ES_IDLE)
            n++;
    return n;
}

/* --------------------------------------------------------- the arpeggiator --- */
void Engine::arp(int part)
{
    Part &P = parts[part];
    const int16_t *Q = Q_[part];
    if (!Q[P_ARP_ON])
        return;
    auto hush = [&] {
        for (int &s : P.snd)
            if (s >= 0) {
                const int m = P.mono;
                stopKey(part, s);
                if (m == s)
                    P.mono = -1;
                s = -1;
            }
    };
    const double div = ARP_DIV[std::clamp((int)Q[P_ARP_RATE], 0, NARPDIV - 1)], dt = (double)CH / sr * bpm / 240.0;
    if (P.an == 0) {
        hush();
        P.fresh = true;
        return;
    }
    long idx;
    double frac;
    if (hostRuns) {                              /* on the host's grid */
        const double x = hostPos / div;
        idx = (long)std::floor(x + 1e-6);
        frac = x - (double)idx;
        if (P.fresh)
            P.step = 0;
        if (P.fresh && frac > 0.25) {            /* (a key between two steps waits for the next one) */
            P.idx = idx;
            P.fresh = false;
        } else if (P.fresh)
            P.idx = idx - 1;
        P.fresh = false;
        P.ph = 0.0;
    } else {
        if (P.fresh) {                           /* free: the first key starts it */
            P.fresh = false;
            P.step = 0;
            P.ph = 0.0;
            P.idx = -1;
        } else
            P.ph += dt / div;
        idx = (long)std::floor(P.ph);
        frac = P.ph - (double)idx;
        if (idx > 1000000) {
            P.ph -= (double)idx;
            idx = 0;
            P.idx = -1;
        }
    }
    if (idx == P.idx) {
        if (frac > 0.6)
            hush();
        return;
    }
    P.idx = idx;
    hush();
    const int range = std::clamp((int)Q[P_ARP_RANGE], 1, 4), n = P.an, tot = n * range, type = Q[P_ARP_TYPE];
    int ord[NKEYS];
    for (int i = 0; i < n; i++)
        ord[i] = i;
    if (type != AT_MANUAL)
        std::sort(ord, ord + n, [&](int a, int b) { return P.ak[a] < P.ak[b]; });
    auto nth = [&](int k, float &vel) {
        k = ((k % tot) + tot) % tot;
        vel = P.av[ord[k % n]];
        return std::min((int)P.ak[ord[k % n]] + 12 * (k / n), 127);
    };
    float vel = 1.0f;
    const int s = P.step++;
    if (P.step > 1 << 20)
        P.step = 0;
    int cnt = 1, k = s;
    if (type == AT_FALL)
        k = tot - 1 - s % tot;
    else if (type == AT_RISEFALL && tot > 1) {
        int per = 2 * tot - 2, q = s % per;
        k = q < tot ? q : per - q;
    } else if (type == AT_RANDOM || type == AT_POLYRANDOM) {
        k = (int)(rndU(rnd) % (uint32_t)tot);
        if (type == AT_POLYRANDOM && Q[P_VMODE] == VM_POLY)
            cnt = std::min(tot, 1 + (int)(rndU(rnd) % 3u));
    }
    for (int i = 0; i < cnt; i++) {
        int nt = nth(k + i * std::max(1, tot / std::max(cnt, 1)), vel);
        bool dup = false;
        for (int j = 0; j < i; j++)
            dup = dup || P.snd[j] == nt;
        if (dup)
            continue;
        P.snd[i] = nt;
        playKey(part, nt, vel);
    }
}

/* --------------------------------------------------------------- envelopes --- */
void Engine::envChunk(Env &e, bool amp, const Voice &v, float *tgt, float *k, int *mode)
{
    const int16_t *Q = Q_[v.part];
    const int b = amp ? P_AA : P_EA;
    const float tsc = 1.0f + v.vt[3] * 0.16f * (float)Q[P_VINTAGE] * (1.0f / 127.0f);
    *mode = 0;
    if (e.st == ES_ATT && e.v >= 1.0f)
        e.st = ES_DEC;
    /* (an RC's curve: attack aims past the top, 1.3, and stops at 1; decay and release fall exponentially) */
    switch (e.st) {
    case ES_ATT:
        *tgt = 1.3f;
        *k = 1.0f - std::exp(-1.0f / (envTab(ENV_ATT, kn(Q[b])) * 0.6824f * tsc * sr));
        *mode = 2;
        break;
    case ES_DEC:
        *tgt = kn(Q[b + 2]);
        *k = 1.0f - std::exp(-1.0f / (envTab(ENV_DEC, kn(Q[b + 1])) * 0.14476f * tsc * sr));
        *mode = 1;
        break;
    case ES_REL:
        *tgt = 0.0f;
        *k = 1.0f - std::exp(-1.0f / (envTab(ENV_DEC, kn(Q[b + 3])) * 0.14476f * tsc * sr));
        *mode = 1;
        break;
    default:
        *tgt = e.v;
        *k = 0.0f;
    }
}

/* a triangle folded back at +-1, over and over: SHAPE's way with the triangle */
static inline float fold(float x)
{
    float t = 0.25f * x + 0.25f;
    t -= std::floor(t);
    return 1.0f - 4.0f * std::fabs(t - 0.5f);
}

/* --------------------------------------------------------------- the voice --- */
void Engine::voiceChunk(Voice &v, float *Lo, float *Ro)
{
    const int part = v.part;
    const int16_t *Q = Q_[part];
    const float dt = (float)CH / sr, isr = 1.0f / sr;
    const float va = (float)Q[P_VINTAGE] * (1.0f / 127.0f);
    {                                            /* a slow wander, always a little */
        if (--v.drn <= 0) {
            v.dt1 = rndF(v.seed);
            v.dt2 = rndF(v.seed);
            v.drn = (int)((1.5f + 2.5f * (float)(rndU(v.seed) & 1023u) / 1023.0f) / dt);
        }
        float kd = 1.0f - std::exp(-dt / 1.2f);
        v.dr1 += (v.dt1 - v.dr1) * kd;
        v.dr2 += (v.dt2 - v.dr2) * kd;
    }
    if (v.gr > 0.0f)
        v.p = v.p < v.t ? std::min(v.p + v.gr * dt, v.t) : std::max(v.p - v.gr * dt, v.t);
    else
        v.p = v.t;
    if (mpe && v.ch >= 2) {
        v.mbend = chBend[v.ch];
        v.mpress = chPress[v.ch];
        v.mslide = chSlide[v.ch];
    } else
        v.mbend = v.mpress = v.mslide = 0.0f;
    /* the voice's place in its stack: the detune and the level the mode's DEPTH gives it */
    const float depth = E(part, P_VDEPTH), spr = easeG[G_SPREAD] * (1.0f / 127.0f);
    const int vm = Q[P_VMODE];
    float det = 0.0f, lvl = 1.0f;
    if (vm == VM_POLY && Q[P_VDEPTH] > 0) {
        det = (v.slot ? 1.0f : -1.0f) * (1.0f + 24.0f * depth * depth);
        lvl = 0.72f;
    } else if (vm == VM_MONO)
        lvl = v.slot == 0 ? 1.15f : v.slot == 1 ? 0.95f * std::min(depth * 2.0f, 1.0f) : 0.95f * std::max(depth * 2.0f - 1.0f, 0.0f);
    else if (vm == VM_UNISON) {
        int f, c;
        pool(part, f, c);
        det = U_DET[v.slot % MAXV] * 50.0f * depth * (0.3f + 0.7f * depth);
        lvl = 1.7f / std::sqrt((float)std::max(c, 1));
    } else if (vm == VM_CHORD)
        lvl = 0.75f;
    if (v.low)
        lvl *= std::pow(easeG[G_LOW_LEVEL] * (1.0f / 127.0f), 1.6f);
    const float bendS = (bendV >= 0.0f ? bendV * (float)Q[P_BEND_UP] : bendV * (float)Q[P_BEND_DN]) + v.mbend * 48.0f;
    const float base = v.p + easeG[G_TUNE] * 0.01f + bendS + det * 0.01f;
    const float c1 = va * (v.vt[0] * 7.0f + v.dr1 * 4.0f) + 0.4f * v.dr1, c2 = va * (v.vt[1] * 7.0f + v.dr2 * 4.0f) + 0.4f * v.dr2;
    const float n1 = base + 12.0f * (float)(Q[P_V1_OCT] - 1) + 0.01f * (pitchCents((int)std::lround(ease[part][P_V1_PITCH])) + c1);
    const float n2 = base + 12.0f * (float)(Q[P_V2_OCT] - 1) + 0.01f * (pitchCents((int)std::lround(ease[part][P_V2_PITCH])) + c2);
    const float nm = base + 12.0f * (float)(Q[P_M_OCT] - 1);
    int os = G[G_QUALITY] ? 4 : 2;
    if (sr > 80000.0f)
        os /= 2;
    if (sr > 160000.0f)
        os = 1;
    const float fos = sr * (float)os, iso = 1.0f / (float)os, wk = PI / fos, wmax = std::min(0.30f * fos, 24000.0f);
    float et[2], ek[2];
    int em[2];
    envChunk(v.fe, false, v, &et[0], &ek[0], &em[0]);
    envChunk(v.ae, true, v, &et[1], &ek[1], &em[1]);
    const float at = std::clamp(prV + v.mpress, 0.0f, 1.0f);
    const float egi = bipolar((int)std::lround(W(part, P_EGINT, WT_EGINT) * 1023.0f));
    const float r = W(part, P_RESO, WT_RESO);
    const float vEg = 1.0f - (float)Q[P_VEL_EG] * (1.0f / 127.0f) * (1.0f - v.vel);
    const float vAmp = 1.0f - (float)Q[P_VEL_AMP] * (1.0f / 127.0f) * (1.0f - v.vel) * 0.95f;
    static const float DRV[3] = {1.0f, 2.6f, 6.5f};
    float tgt[NSM];
    const float g1 = E(part, P_MIX_1), g2 = E(part, P_MIX_2), gm = W(part, P_MIX_M, WT_MULTI);
    tgt[SM_G1] = 0.62f * g1 * (0.4f + 0.6f * g1);
    tgt[SM_G2] = 0.62f * g2 * (0.4f + 0.6f * g2);
    tgt[SM_GM] = 0.62f * gm * (0.4f + 0.6f * gm);
    tgt[SM_CUT] = W(part, P_CUTOFF, WT_CUTOFF) * 10.2f + 0.5f * (float)Q[P_KEYTRK] * (v.p - 60.0f) * (1.0f / 12.0f) + va * v.vt[2] * 0.22f +
                  v.mslide * 3.0f + at * (float)Q[P_AT_CUT] * (4.0f / 127.0f);
    tgt[SM_ENV] = egi * (0.35f + 0.65f * std::fabs(egi)) * 9.0f * vEg;
    tgt[SM_AMP] = vAmp;
    tgt[SM_PGM] = VOICE_GAIN * lvl * v.kgain * std::pow(10.0f, ease[part][P_PGMLVL] * 0.005f);
    tgt[SM_PAN] = std::clamp(SPREAD[v.idx] * spr * 0.85f, -1.0f, 1.0f);
    tgt[SM_I1] = std::min(hzOf(n1) * isr, 0.45f);
    tgt[SM_I2] = std::min(hzOf(n2) * isr, 0.45f);
    tgt[SM_IM] = std::min(hzOf(nm) * isr, 0.45f);
    tgt[SM_S1] = W(part, P_V1_SHAPE, WT_SHAPE1);
    tgt[SM_S2] = W(part, P_V2_SHAPE, WT_SHAPE2);
    tgt[SM_SM] = W(part, P_M_SHAPE, WT_SHAPEM);
    const float xm = W(part, P_XMOD, WT_XMOD);
    tgt[SM_XM] = xm * xm * 3.5f;                 /* octaves */
    float li = ease[part][P_LFO_INT] * (1.0f / 511.0f);
    if (Q[P_WHEEL_TGT] == WT_LFOINT)
        li = clampf(li + mwV * (float)Q[P_WHEEL_RNG] * 0.01f, -1.0f, 1.0f);
    tgt[SM_LFO] = li * std::fabs(li);
    tgt[SM_K] = 1.55f * std::pow(1.0f - r, 1.6f) + 0.05f - 0.17f * r * r * r;   /* the damping: below zero it sings */
    tgt[SM_DRV] = DRV[Q[P_DRIVE] % 3];
    tgt[SM_LC] = Q[P_LOWCUT] ? 1.0f : 0.0f;
    if (!v.smOk) {
        for (int i = 0; i < NSM; i++)
            v.sm[i] = tgt[i];
        v.smOk = true;
    }
    float cur[NSM], stp[NSM];
    for (int i = 0; i < NSM; i++) {
        cur[i] = v.sm[i];
        stp[i] = (tgt[i] - v.sm[i]) * (1.0f / (float)CH);
        v.sm[i] = tgt[i];
    }
    /* the LFO: the voice's own; VOICE SYNC: the timbre's */
    float lhz;
    const float lr = W(part, P_LFO_RATE, WT_LFORATE);
    if (Q[P_LFO_MODE] == LM_BPM)
        lhz = bpm / (240.0f * BPM_DIV[std::clamp((int)(lr * (float)NBPMDIV), 0, NBPMDIV - 1)]);
    else if (Q[P_LFO_MODE] == LM_SLOW)
        lhz = 0.05f * std::exp2(lr * 9.129f);    /* .. 28 Hz */
    else
        lhz = 0.5f * std::exp2(lr * 12.451f);    /* .. 2.8 kHz */
    float lph = Q[P_LFO_VSYNC] ? parts[part].lph : v.lph;
    const float linc = lhz * isr;
    const int lw = Q[P_LFO_WAVE], lt = Q[P_LFO_TGT], lo = Q[P_LFO_OSC];
    const bool l1 = lo == LO_ALL || lo == LO_12, l2 = lo != LO_MULTI, lm = lo == LO_ALL || lo == LO_MULTI;
    /* the pitch EG */
    float pci = pegCents((int)std::lround(W(part, P_PEG_INT, WT_PEG) * 1023.0f)) * (1.0f / 1200.0f);
    const int pt = Q[P_PEG_TGT];
    const float pe1 = pt >= 1 ? pci : 0.0f, pe2 = pci, pem = pt == 2 ? pci : 0.0f;
    const bool sync = Q[P_SYNCRING] == SR_SYNC, ring = Q[P_SYNCRING] == SR_RING;
    const int w1 = Q[P_V1_WAVE], w2 = Q[P_V2_WAVE];
    Wave wa, wb;
    auto setW = [](Wave &w, int kind) {
        w.wSin = 0.0f;
        w.wSaw = kind == W_SAW ? 1.0f : 0.0f;
        w.wTri = kind == W_TRI ? 1.0f : 0.0f;
        w.wPul = kind == W_SQR ? 0.85f : 0.0f;
        w.pw = 0.5f;
        w.dc = 0.0f;
    };
    setW(wa, w1);
    setW(wb, w2);
    auto shapeW = [](Wave &w, int kind, float s) {
        if (kind == W_SQR) {
            w.pw = 0.5f - 0.478f * s;
            w.dc = 2.0f * w.pw - 1.0f;
        } else if (kind == W_SAW) {              /* saw + s * saw half a turn on */
            const float n = 1.0f / (1.0f + 0.25f * s);
            w.wSaw = (1.0f + s) * n;
            w.wPul = s * n;
        }
    };
    const float need1 = cur[SM_G1] + tgt[SM_G1], need2 = cur[SM_G2] + tgt[SM_G2], needM = cur[SM_GM] + tgt[SM_GM];
    const bool post = Q[P_M_ROUTE] != 0;
    MultiCtl mc;
    mc.engine = Q[P_M_ENGINE];
    mc.type = mc.engine == M_NOISE ? Q[P_M_NOISE] : mc.engine == M_VPM ? Q[P_M_VPM] : Q[P_M_USR];
    mc.alt = bipolar((int)std::lround(ease[part][P_M_ALT]));
    mc.fb = ease[part][P_VPM_FB] * 0.01f;
    mc.noise = ease[part][P_VPM_NOISE] * 0.01f;
    mc.smod = ease[part][P_VPM_SMOD] * 0.01f;
    mc.att = ease[part][P_VPM_ATT] * 0.01f;
    mc.dec = ease[part][P_VPM_DEC] * 0.01f;
    mc.key = ease[part][P_VPM_KEY] * 0.01f;
    mc.note = nm;
    mc.sr = sr;
    const float steal = 1.0f / (0.0045f * sr), dkStep = 1.0f / (0.003f * sr), vcaK = 1.0f - std::exp(-1.0f / (0.0005f * sr));
    const float lcK = 1.0f - std::exp(-2.0f * PI * 220.0f * isr);
    float amax = 0.0f, yos[4];
    for (int s = 0; s < CH; s++) {
        for (int i = 0; i < NSM; i++)
            cur[i] += stp[i];
        Env *En[2] = {&v.fe, &v.ae};
        for (int i = 0; i < 2; i++) {
            Env &e = *En[i];
            if (em[i] == 2) {
                e.v += (et[i] - e.v) * ek[i];
                if (e.v >= 1.0f) {
                    e.v = 1.0f;
                    e.st = ES_DEC;
                    ek[i] = 0.0f;
                }
            } else if (em[i] == 1)
                e.v += (et[i] - e.v) * ek[i];
        }
        v.aes += (v.ae.v - v.aes) * vcaK;
        float ae = v.aes;
        if (v.fade < 1.0f) {                     /* taken: out on a smooth curve, then the note it was taken for */
            v.fade -= steal;
            if (v.fade <= 0.0f) {
                v.fade = 1.0f;
                v.fe = v.ae = Env();
                v.aes = 0.0f;
                if (v.pend) {
                    v.pend = false;
                    v.slot = v.pslot;
                    v.kgain = v.pkg;
                    startVoice(v, v.pkey, v.pnote, v.pvel, true, true);
                } else
                    v.key = -1;
                v.smOk = false;
                break;                           /* (the new note's own chunk is next: at most 16 samples of silence) */
            }
            float f = v.fade;
            ae *= f * f * (3.0f - 2.0f * f);
        }
        if (v.dk < 1.0f) {                       /* from silence: a soft 3 ms start, whatever the oscillators stand on */
            v.dk = std::min(v.dk + dkStep, 1.0f);
            ae *= v.dk * v.dk * (3.0f - 2.0f * v.dk);
        }
        lph += linc;
        lph -= std::floor(lph);
        const float lfv = (lw == W_SQR ? (lph < 0.5f ? 1.0f : -1.0f) : lw == W_SAW ? 1.0f - 2.0f * lph
                          : lph < 0.25f ? 4.0f * lph : lph < 0.75f ? 2.0f - 4.0f * lph : 4.0f * lph - 4.0f) * cur[SM_LFO];
        float i1 = cur[SM_I1] * iso, i2 = cur[SM_I2] * iso, im = cur[SM_IM];
        float o1 = pe1 * v.fe.v, o2 = pe2 * v.fe.v, om = pem * v.fe.v;
        if (lt == LT_PITCH) {
            const float x = lfv * 2.0f;
            if (l1) o1 += x;
            if (l2) o2 += x;
            if (lm) om += x;
        }
        if (o1 != 0.0f) i1 = std::min(i1 * fexp2(clampf(o1, -6.0f, 6.0f)), 0.45f);
        if (o2 != 0.0f) i2 = std::min(i2 * fexp2(clampf(o2, -6.0f, 6.0f)), 0.45f);
        if (om != 0.0f) im = std::min(im * fexp2(clampf(om, -6.0f, 6.0f)), 0.45f);
        const float ls = lt == LT_SHAPE ? lfv : 0.0f;
        const float s1 = clampf(cur[SM_S1] + (l1 ? ls : 0.0f), 0.0f, 1.0f), s2 = clampf(cur[SM_S2] + (l2 ? ls : 0.0f), 0.0f, 1.0f);
        shapeW(wa, w1, s1);
        shapeW(wb, w2, s2);
        const float f1 = 1.0f + 4.0f * s1, f2 = 1.0f + 4.0f * s2;
        float mu = 0.0f, mPrev = v.ml;
        if (needM > 1e-6f)
            mu = v.m.tick(mc, im, cur[SM_SM] + (lm ? ls : 0.0f));
        v.ml = mu;
        const float oct = cur[SM_CUT] + cur[SM_ENV] * v.fe.v + (lt == LT_CUTOFF ? lfv * 6.0f : 0.0f);
        const float hz = std::min(18.0f * fexp2(clampf(oct, -1.5f, 10.8f)), wmax);
        const float w = wk * hz, g = w < 0.9f ? tanW(w) : std::tan(std::min(w, 1.35f));
        const float k0 = cur[SM_K], drv = cur[SM_DRV], ga = 0.5f + 0.05f / drv, make = 1.0f / std::pow(drv, 0.62f);
        const bool xOn = cur[SM_XM] > 1e-5f, use2 = need2 > 1e-6f, use1 = need1 > 1e-6f || ring || sync || xOn;
        for (int q = 0; q < os; q++) {
            int wr1 = 0, wr2 = 0;
            float wd1 = 0.0f, wd2 = 0.0f, a = 0.0f, b = 0.0f;
            if (use1) {
                a = v.o1.tick(tab, wa, i1, -1.0f, wr1, wd1);
                if (w1 == W_TRI && s1 > 0.0f)
                    a = fold(a * f1);
            }
            if (use2) {
                float inc = xOn ? std::min(i2 * fexp2(cur[SM_XM] * v.last1), 0.45f) : i2;
                b = v.o2.tick(tab, wb, inc, sync && wr1 ? wd1 : -1.0f, wr2, wd2);
                if (w2 == W_TRI && s2 > 0.0f)
                    b = fold(b * f2);
                if (ring)
                    b *= a;
            }
            v.last1 = a;
            const float md = mPrev + (mu - mPrev) * ((float)(q + 1) * iso);
            float x = cur[SM_G1] * a + cur[SM_G2] * b + (post ? 0.0f : cur[SM_GM] * md) + 1.5e-5f * rndF(v.seed);
            /* the drive: a stage that rounds off a little lopsided, evenly loud at its three settings */
            x = softTAD(x * drv * ga * 1.55f + (drv - 1.0f) * 0.02f, v.adu) * make * 1.25f;
            /* the filter: two poles solved without a delay; the ring's own level damps it, so it sings but never runs
               away, and a loud input takes the peak down as in the circuit */
            const float k = k0 + 0.55f * v.s1 * v.s1;
            const float hp = (x * (1.0f + 0.12f * (1.6f - std::min(k0, 1.6f))) - (k + g) * v.s1 - v.s2) / (1.0f + g * (g + k));
            const float bp = g * hp + v.s1;
            v.s1 = clampf(g * hp + bp, -6.0f, 6.0f);
            const float lp = g * bp + v.s2;
            v.s2 = clampf(g * bp + lp, -8.0f, 8.0f);
            yos[q] = softT(lp * 0.62f) * (1.0f / 0.62f);   /* (the VCA's own rounding, up here: no fold-over) */
        }
        float y;
        if (os == 4) {                           /* (one after the other: as arguments of one call their order is the
                                                    compiler's choice, and a swapped pair folds the top back down) */
            const float d0 = v.os2.down(yos[0], yos[1]);
            const float d1 = v.os2.down(yos[2], yos[3]);
            y = v.os1.down(d0, d1);
        } else
            y = os == 2 ? v.os1.down(yos[0], yos[1]) : yos[0];
        if (post)
            y += cur[SM_GM] * mu * 1.1f;
        v.lc += (y - v.lc) * lcK;
        y -= cur[SM_LC] * v.lc;
        const float amp = clampf(cur[SM_AMP] * ae, 0.0f, 1.2f);
        amax = std::max(amax, amp);
        const float out = y * amp * cur[SM_PGM];
        const float th = (cur[SM_PAN] + 1.0f) * (0.25f * PI);
        Lo[s] += out * std::cos(th) * 1.41421f;
        Ro[s] += out * std::sin(th) * 1.41421f;
    }
    v.lph = lph;
    v.amp = amax;
    if (v.ae.st == ES_REL && v.ae.v < 3.2e-4f && !v.pend) {   /* finished */
        v.fe = v.ae = Env();
        v.amp = v.aes = 0.0f;
        v.fade = 1.0f;
        v.smOk = false;
        if (!v.gate)
            v.key = -1;
    }
    v.s1 = flushDn(v.s1);
    v.s2 = flushDn(v.s2);
    v.lc = flushDn(v.lc);
    v.os1.flush();
    v.os2.flush();
}

/* ------------------------------------------------------------------ render --- */
void Engine::chunk()
{
    std::memset(outL, 0, sizeof outL);
    std::memset(outR, 0, sizeof outR);
    {   /* the knobs eased */
        const float k = easeOk ? 1.0f - std::exp(-(float)CH / (0.025f * sr)) : 1.0f;
        for (int p = 0; p < NPART; p++)
            for (int i = 0; i < NPARAM; i++)
                ease[p][i] += ((float)Q_[p][i] - ease[p][i]) * k;
        for (int g = 0; g < NGLOBAL; g++)
            easeG[g] += ((float)G[g] - easeG[g]) * k;
        easeOk = true;
    }
    for (int p = 0; p < NPART; p++)
        if (partOn(p))
            arp(p);
    hostPos += (double)CH / sr * bpm / 240.0;
    bool active = false;                         /* nothing sounding for a second: nothing to compute */
    for (auto &v : V)
        if (v.key >= 0 || v.ae.st != ES_IDLE) {
            active = true;
            break;
        }
    if (active)
        quiet = 0;
    if (idle()) {
        for (int i = 0; i < CH; i++, scopeW = (scopeW + 1) % NSCOPE)
            scopeB[scopeW] = 0.0f;
        meterLvl = 0.0f;
        comp.redDb = 0.0f;
        return;
    }
    float peak = 0.0f;
    const float bal = easeG[G_BALANCE];
    for (int p = 0; p < NPART; p++) {
        float bl[CH] = {}, br[CH] = {};
        const int16_t *Q = Q_[p];
        for (auto &v : V)
            if (v.part == p && (v.key >= 0 || v.ae.st != ES_IDLE))
                voiceChunk(v, bl, br);
        {   /* the timbre's shared LFO */
            const float lr = W(p, P_LFO_RATE, WT_LFORATE);
            const float hz = Q[P_LFO_MODE] == LM_BPM ? bpm / (240.0f * BPM_DIV[std::clamp((int)(lr * (float)NBPMDIV), 0, NBPMDIV - 1)])
                             : Q[P_LFO_MODE] == LM_SLOW ? 0.05f * std::exp2(lr * 9.129f) : 0.5f * std::exp2(lr * 12.451f);
            parts[p].lph += hz * (float)CH / sr;
            parts[p].lph -= std::floor(parts[p].lph);
        }
        const int mt = Q[P_FXM_TYPE], ms = Q[mt == 0 ? P_FXM_CHO : mt == 1 ? P_FXM_ENS : mt == 2 ? P_FXM_PHA : P_FXM_FLA];
        parts[p].mod.run(bl, br, CH, Q[P_FXM_ON] != 0, mt, ms, kn(Q[P_FXM_SPEED]), kn(Q[P_FXM_DEPTH]));
        parts[p].dly.run(bl, br, CH, Q[P_FXD_MODE], Q[P_FXD_DLY], Q[P_FXD_REV], kn(Q[P_FXD_TIME]), kn(Q[P_FXD_DEPTH]), bpm);
        float g = 1.0f;
        if (G[G_SUB])                            /* (two timbres: their sum as loud as one) */
            g = 0.78f * std::min(1.0f, (p == 0 ? 127.0f - bal : bal) * (1.0f / 63.0f));
        for (int i = 0; i < CH; i++) {
            outL[i] += bl[i] * g;
            outR[i] += br[i] * g;
        }
    }
    for (int i = 0; i < CH; i++)
        peak = std::max(peak, std::max(std::fabs(outL[i]), std::fabs(outR[i])));
    if (!active)
        quiet = peak < 1e-5f ? quiet + 1 : 0;
    float lev = 0.0f;
    const float vol = std::pow(easeG[G_VOLUME] * (1.27f / 127.0f), 1.3f);
    comp.run(outL, outR, CH, G[G_LFC] != 0, easeG[G_LFC_GAIN] * (1.0f / 1023.0f));
    for (int i = 0; i < CH; i++) {
        float xl = outL[i] * vol, xr = outR[i] * vol;
        dcL = xl - dcxL + dcK * dcL;
        dcR = xr - dcxR + dcK * dcR;
        dcxL = xl;
        dcxR = xr;
        outL[i] = dcL;
        outR[i] = dcR;
        lev = std::max(lev, std::max(std::fabs(dcL), std::fabs(dcR)));
    }
    dcL = flushDn(dcL);
    dcR = flushDn(dcR);
    aout.process(outL, outR, CH);
    if (aout.tookNaN())                          /* a NaN somewhere upstream: clear what holds it */
        panic();
    for (int i = 0; i < CH; i++, scopeW = (scopeW + 1) % NSCOPE)
        scopeB[scopeW] = 0.5f * (outL[i] + outR[i]);
    meterLvl = std::max(lev, meterLvl * 0.97f);
}

void Engine::render(float *L, float *R, int n)
{
    for (int i = 0; i < n; i++) {
        if (gpos >= CH) {
            chunk();
            gpos = 0;
        }
        L[i] = outL[gpos];
        R[i] = outR[gpos];
        gpos++;
    }
}
} // namespace vs
