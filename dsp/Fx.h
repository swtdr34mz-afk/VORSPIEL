/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* A timbre's effects - MOD (chorus, ensemble, phaser, flanger, each in its kinds) into DELAY or REVERB (twelve and ten
 * kinds) - and the L.F. COMP at the very end: the lows lifted and held together. All switch on and off by fading. */
#pragma once
#include "Dsp.h"
#include "Params.h"
#include "swtd_hall.h"
#include <vector>
#include "../common/swtd_delay.h"

namespace vs
{
struct Line {
    std::vector<float> b;
    uint32_t m = 0, w = 0;
    void prepare(int n)
    {
        uint32_t s = 64;
        while (s < (uint32_t)n + 8u)
            s <<= 1;
        b.assign(s, 0.0f);
        m = s - 1;
        w = 0;
    }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    inline void put(float x) { b[w++ & m] = x; }
    inline float get(float d) const              /* d samples ago (>= 1), a cubic between the samples */
    {
        d = clampf(d, 2.0f, (float)(m - 4));
        int i = (int)d;
        float f = d - (float)i;
        uint32_t r = w - (uint32_t)i;
        float a = b[(r + 1) & m], q = b[r & m], c = b[(r - 1) & m], e = b[(r - 2) & m];
        float c1 = 0.5f * (c - a), c2 = a - 2.5f * q + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (q - c);
        return ((c3 * f + c2) * f + c1) * f + q;
    }
};

struct ModFx {
    struct Cho { int taps; float base, dep, fb, wet, dry, width, rate, hp; };
    static const Cho &cho(int type, int sub)
    {
        static const Cho C[8] = {{2, 9, 3.2f, 0, 0.7f, 0.75f, 1, 1, 0}, {2, 6, 1.4f, 0, 0.5f, 0.85f, 1, 0.8f, 0}, {2, 14, 6.5f, 0.05f, 0.8f, 0.65f, 1, 0.7f, 0},
            {3, 10, 3.0f, 0, 0.75f, 0.7f, 1, 1, 0}, {2, 8, 3.0f, 0, 0.8f, 0.75f, 1, 1, 900}, {1, 9, 3.0f, 0, 0.7f, 0.75f, 0, 1, 0},
            {2, 7, 2.6f, 0.5f, 0.6f, 0.7f, 1, 0.9f, 0}, {1, 6, 2.2f, 0, 1.0f, 0.0f, 0, 2.6f, 0}};
        static const Cho E[3] = {{3, 8, 2.4f, 0, 0.85f, 0.4f, 1, 1, 0}, {3, 6, 1.2f, 0, 0.6f, 0.6f, 1, 1, 0}, {3, 8, 2.4f, 0, 0.8f, 0.4f, 0, 1, 0}};
        static const Cho F[8] = {{1, 2.6f, 2.2f, 0.62f, 0.7f, 0.7f, 1, 0.5f, 0}, {1, 1.8f, 1.2f, 0.35f, 0.5f, 0.8f, 1, 0.5f, 0}, {1, 2.6f, 2.2f, 0.62f, 0.7f, 0.7f, 0, 0.5f, 0},
            {1, 0.9f, 0.8f, 0.72f, 0.7f, 0.7f, 1, 0.6f, 500}, {1, 2.0f, 1.4f, 0.75f, 0.7f, 0.7f, 1, 0.6f, 200}, {1, 2.4f, 2.0f, 0.6f, 0.75f, 0.65f, 2, 0.5f, 0},
            {1, 3.4f, 3.0f, 0.8f, 0.7f, 0.7f, 0, 0.4f, 0}, {3, 2.6f, 2.0f, 0.5f, 0.75f, 0.65f, 1, 0.5f, 0}};
        return type == 1 ? E[sub % 3] : type == 3 ? F[sub & 7] : C[sub & 7];
    }
    struct Pha { int st; float lo, hi, fb, rate, width; };
    static const Pha &pha(int sub)
    {
        static const Pha P[8] = {{6, 200, 3200, 0.45f, 1, 0.25f}, {4, 300, 4000, 0.3f, 3.0f, 0.25f}, {4, 150, 2400, 0.12f, 1, 0.0f}, {4, 220, 1800, 0.0f, 0.8f, 0.1f},
            {4, 220, 1800, 0.62f, 0.8f, 0.1f}, {8, 120, 2800, 0.55f, 0.7f, 0.2f}, {6, 420, 1500, 0.78f, 0.6f, 0.33f}, {8, 900, 7000, 0.6f, 1.8f, 0.5f}};
        return P[sub & 7];
    }
    Line d[2];
    float sr = 48000, ph = 0, ph2 = 0, wet = 0, fbk[2] = {}, ap[2][8] = {}, hp[2] = {}, sp = 0.3f, dp = 0.5f, bs = 8, dps = 3;
    void prepare(float rate)
    {
        sr = rate;
        for (auto &l : d)
            l.prepare((int)(rate * 0.06f));
        clear();
    }
    void clear()
    {
        for (auto &l : d)
            l.clear();
        std::memset(ap, 0, sizeof ap);
        fbk[0] = fbk[1] = hp[0] = hp[1] = wet = 0.0f;
    }
    void run(float *L, float *R, int n, bool on, int type, int sub, float speed, float depth)
    {
        if (!on && wet < 1e-4f) {
            wet = 0.0f;
            for (int i = 0; i < n; i++) {
                d[0].put(L[i]);
                d[1].put(R[i]);
            }
            return;
        }
        const float kw = 1.0f - std::exp(-1.0f / (0.02f * sr)), kp = 1.0f - std::exp(-1.0f / (0.05f * sr));
        const Cho &c = cho(type, sub);
        const Pha &p = pha(sub);
        const float hpk = c.hp > 0 ? 1.0f - std::exp(-2.0f * PI * c.hp / sr) : 0.0f, ms = sr * 0.001f;
        for (int i = 0; i < n; i++) {
            wet += ((on ? 1.0f : 0.0f) - wet) * kw;
            sp += (speed - sp) * kp;
            dp += (depth - dp) * kp;
            const float hz = 0.06f * fexp2(sp * 7.2f) * (type == 2 ? p.rate : c.rate);
            ph += hz / sr;
            ph -= std::floor(ph);
            ph2 += hz * 9.3f / sr;               /* (the ensemble's fast shimmer) */
            ph2 -= std::floor(ph2);
            float in[2] = {L[i], R[i]}, out[2];
            if (type == 2) {
                for (int ch = 0; ch < 2; ch++) {
                    float lfo = 0.5f + 0.5f * sinTurn(ph + (float)ch * p.width), x = in[ch] + p.fb * fbk[ch];
                    float f = p.lo * std::pow(p.hi / p.lo, 0.5f + (lfo - 0.5f) * (0.15f + 0.85f * dp));
                    float t = tanW(minf(PI * f / sr, 1.0f)), a = (t - 1.0f) / (t + 1.0f), y = x;
                    for (int s = 0; s < p.st; s++) {
                        float z = a * y + ap[ch][s];
                        ap[ch][s] = flushDn(y - a * z);
                        y = z;
                    }
                    fbk[ch] = softT(y);
                    out[ch] = 0.7f * (in[ch] + y);
                }
            } else {
                bs += (c.base - bs) * kp;
                dps += (c.dep - dps) * kp;
                const bool mono = c.width == 0.0f;
                for (int ch = 0; ch < 2; ch++) {
                    float x = mono ? 0.5f * (in[0] + in[1]) : in[ch];
                    d[ch].put(flushDn(x + c.fb * softT(fbk[ch])));
                }
                for (int ch = 0; ch < 2; ch++) {
                    float y = 0.0f;
                    for (int t = 0; t < c.taps; t++) {
                        float a = ph + (float)t / (float)jmaxi(c.taps, 1) * (c.taps == 2 ? 0.5f : 1.0f) + (mono ? 0.0f : (float)ch * 0.25f);
                        float m = sinTurn(a);
                        if (type == 1)
                            m = 0.75f * m + 0.25f * sinTurn(ph2 + (float)t / 3.0f + (float)ch * 0.17f);
                        y += d[ch].get((bs + dps * dp * m) * ms + 2.0f);
                    }
                    y *= c.taps > 1 ? 1.0f / std::sqrt((float)c.taps) : 1.0f;
                    fbk[ch] = y;
                    if (c.hp > 0) {
                        hp[ch] += (y - hp[ch]) * hpk;
                        y -= hp[ch];
                    }
                    out[ch] = c.dry * in[ch] + c.wet * y;
                }
                if (c.width == 2.0f) {           /* Pan Sweep: the flanged signal wandering across */
                    float a = 0.5f + 0.45f * sinTurn(ph + 0.25f), wl = out[0] - c.dry * in[0], wr = out[1] - c.dry * in[1];
                    out[0] += wl * (1.0f - 2.0f * a) * 0.8f;
                    out[1] += wr * (2.0f * a - 1.0f) * 0.8f;
                }
            }
            L[i] += (out[0] - in[0]) * wet;
            R[i] += (out[1] - in[1]) * wet;
        }
        for (float &h : hp)
            h = flushDn(h);
    }
    static int jmaxi(int a, int b) { return a > b ? a : b; }
};

struct DlyRevFx {
    Line d[2], ps;
    swtd::Hall hall;
    float sr = 48000, wetD = 0, wetR = 0, t = 0.3f, dip = 1.0f, dep = 0, lp[2] = {}, hp[2] = {}, wow = 0, psp = 0, fbSh = 0, rlp[2] = {}, rhp = 0, rt = 0.5f;
    int lastRev = -1;
    void prepare(float rate)
    {
        sr = rate;
        for (auto &l : d)
            l.prepare((int)(rate * 2.9f));
        ps.prepare((int)(rate * 0.12f));
        hall.prepare(rate, 1.9f);
        clear();
    }
    void clear()
    {
        for (auto &l : d)
            l.clear();
        ps.clear();
        hall.clear();
        wetD = wetR = lp[0] = lp[1] = hp[0] = hp[1] = rlp[0] = rlp[1] = rhp = fbSh = 0.0f;
    }
    struct Rev { float size, t0, t1, damp, pre, hp, shift, wet; };   /* shift: semitones of what is fed back in */
    static const Rev &rev(int i)
    {
        static const Rev R[10] = {{1.35f, 0.6f, 9.0f, 7500, 0.022f, 90, 0, 1}, {1.45f, 0.8f, 8.0f, 4200, 0.03f, 90, 0, 1}, {1.8f, 1.5f, 16.0f, 6500, 0.05f, 80, 0, 1},
            {1.0f, 0.4f, 6.0f, 10500, 0.006f, 140, 0, 1}, {0.6f, 0.2f, 1.8f, 6500, 0.008f, 120, 0, 1.1f}, {0.42f, 0.08f, 0.5f, 8500, 0.002f, 140, 0, 1.4f},
            {1.85f, 3.0f, 30.0f, 5200, 0.06f, 110, 0, 0.9f}, {1.7f, 2.0f, 14.0f, 6500, 0.04f, 240, 12, 0.8f}, {1.8f, 2.0f, 18.0f, 750, 0.04f, 40, 0, 1.5f},
            {1.6f, 2.0f, 14.0f, 3600, 0.05f, 100, -12, 0.8f}};
        return R[i % 10];
    }
    static float syncSec(float knob, float bpm)
    {
        static const float D[11] = {1 / 32.0f, 1 / 24.0f, 1 / 16.0f, 1 / 12.0f, 0.09375f, 0.125f, 1 / 6.0f, 0.1875f, 0.25f, 0.375f, 0.5f};
        int i = (int)clampf(knob * 11.0f, 0.0f, 10.0f);
        float s = D[i] * 240.0f / maxf(bpm, 20.0f);
        while (s > 2.7f)
            s *= 0.5f;
        return s;
    }
    void run(float *L, float *R, int n, int mode, int dsub, int rsub, float time, float depth, float bpm)
    {
        const float kw = 1.0f - std::exp(-1.0f / (0.03f * sr)), kt = 1.0f - std::exp(-1.0f / (0.12f * sr));
        if (mode != DR_DELAY && wetD < 1e-4f && wetD > 0.0f) {   /* (gone: the next time it starts empty) */
            wetD = 0.0f;
            for (auto &l : d)
                l.clear();
        }
        if (mode != DR_REVERB && wetR < 1e-4f && wetR > 0.0f) {
            wetR = 0.0f;
            hall.clear();
            ps.clear();
            fbSh = 0.0f;
        }
        const bool sync = dsub >= 7;
        const int k = sync ? (dsub == 7 ? 0 : dsub == 8 ? 1 : dsub == 9 ? 2 : dsub == 10 ? 3 : 4) : dsub;
        float sec = sync ? syncSec(time, bpm) : k == 6 ? 0.015f + 0.075f * time : 0.008f * std::pow(180.0f, time);
        const float fbA = k == 5 || k == 6 ? 0.0f : 0.88f;
        const float lpHz = k == 4 ? 3600.0f : 9500.0f, hpHz = k == 3 ? 900.0f : k == 4 ? 120.0f : 60.0f;
        const float lpk = 1.0f - std::exp(-2.0f * PI * lpHz / sr), hpk = 1.0f - std::exp(-2.0f * PI * hpHz / sr);
        const Rev &V = rev(rsub);
        const float rhk = 1.0f - std::exp(-2.0f * PI * V.hp / sr);
        const float shG = 0.36f * minf(1.0f, std::sqrt(1.3f / (V.t0 * std::pow(V.t1 / V.t0, rt))));
        const bool dOn = mode == DR_DELAY || wetD > 0.0f, rOn = mode == DR_REVERB || wetR > 0.0f;
        for (int i = 0; i < n; i++) {
            dep += (depth - dep) * kt * 4.0f;
            float l = L[i], r = R[i], wl = 0.0f, wr = 0.0f;
            if (dOn) {
                wetD += ((mode == DR_DELAY ? 1.0f : 0.0f) - wetD) * kw;
                float dGain = 1.0f;
                if (k != 4) dGain = swtd_dl_move(&t, &dip, sec, kt, 1.0f / sr, sr);   /* (a jump dips and is there: no chirp, no bent echo) */
                else t += (sec - t) * kt;
                float tt = t * sr;
                if (k == 4) {                    /* Tape: wow and flutter */
                    wow += 0.7f / sr;
                    wow -= std::floor(wow);
                    tt *= 1.0f + 0.0022f * sinTurn(wow) + 0.0005f * sinTurn(wow * 11.0f);
                }
                float a = dGain * d[0].get(tt), b = dGain * d[1].get(k == 0 ? tt * 1.004f + 60.0f : k == 6 ? tt * 1.31f : tt);
                float fb = fbA * dep, ia = l, ib = r;
                if (k == 1 || k == 4 || k == 5)
                    ia = ib = 0.5f * (l + r);
                float xa, xb;
                if (k == 2) {                    /* Ping Pong */
                    xa = 0.5f * (l + r) + fb * b;
                    xb = a;
                } else {
                    xa = ia + fb * a;
                    xb = ib + fb * b;
                }
                if (k == 4) {
                    xa = softT(xa * 1.3f) / 1.3f;
                    xb = softT(xb * 1.3f) / 1.3f;
                }
                lp[0] += (xa - lp[0]) * lpk;
                lp[1] += (xb - lp[1]) * lpk;
                hp[0] += (lp[0] - hp[0]) * hpk;
                hp[1] += (lp[1] - hp[1]) * hpk;
                d[0].put(flushDn(1.5f * softT((lp[0] - hp[0]) * (1.0f / 1.5f))));
                d[1].put(flushDn(1.5f * softT((lp[1] - hp[1]) * (1.0f / 1.5f))));
                float g = wetD * std::sqrt(maxf(dep, 0.0f)) * 0.8f;
                wl += a * g;
                wr += b * g;
            }
            if (rOn) {
                wetR += ((mode == DR_REVERB ? 1.0f : 0.0f) - wetR) * kw;
                rt += (time - rt) * kt;
                float in = 0.5f * (l + r) * wetR;
                rhp += (in - rhp) * rhk;
                in -= rhp;
                if (V.shift != 0.0f) {           /* Riser and Horror: what comes out goes back in, an octave up or down */
                    ps.put(fbSh);
                    const float ratio = fexp2(V.shift * (1.0f / 12.0f)), win = 0.07f * sr;
                    psp += (1.0f - ratio) / win;
                    psp -= std::floor(psp);
                    float p2 = psp + 0.5f;
                    p2 -= std::floor(p2);
                    float w1 = 1.0f - std::fabs(2.0f * psp - 1.0f), w2 = 1.0f - w1;
                    /* (the longer the hall rings, the more it adds up: the way back in shrinks with it) */
                    in += shG * (w1 * ps.get(psp * win + 4.0f) + w2 * ps.get(p2 * win + 4.0f));
                }
                float yl, yr, t60 = V.t0 * std::pow(V.t1 / V.t0, rt);
                hall.run(in, t60, V.damp, yl, yr, V.size, V.pre);
                fbSh = softT(0.5f * (yl + yr));
                float g = dep * V.wet * 1.15f;
                wl += yl * g;
                wr += yr * g;
            }
            L[i] = l * (1.0f - 0.25f * dep * (wetD > wetR ? wetD : wetR)) + wl;
            R[i] = r * (1.0f - 0.25f * dep * (wetD > wetR ? wetD : wetR)) + wr;
        }
        hall.flush();
        for (int c = 0; c < 2; c++) {
            lp[c] = flushDn(lp[c]);
            hp[c] = flushDn(hp[c]);
        }
        rhp = flushDn(rhp);
        fbSh = flushDn(fbSh);
    }
};

/* L.F. COMP: the lows lifted (GAIN) and held together by a compressor, then a hair of saturation. The band is split by one
 * pole only and the lift added to the untouched sound: its phase never turns past a right angle, so more GAIN is always
 * more, never a dip where the band meets the rest (two poles here made every chord quieter). */
struct LfComp {
    float sr = 48000, lp[2] = {}, e = 0, wet = 0, g = 1, redDb = 0;
    void prepare(float r)
    {
        sr = r;
        clear();
    }
    void clear() { lp[0] = lp[1] = e = wet = redDb = 0.0f; }
    void run(float *L, float *R, int n, bool on, float gain)
    {
        const float k = 1.0f - std::exp(-2.0f * PI * 140.0f / sr), kw = 1.0f - std::exp(-1.0f / (0.02f * sr));
        const float ka = 1.0f - std::exp(-1.0f / (0.006f * sr)), kr = 1.0f - std::exp(-1.0f / (0.16f * sr));
        const float want = std::pow(10.0f, (2.0f + gain * 16.0f) / 20.0f), T = 0.22f;
        float least = 1.0f;
        for (int i = 0; i < n; i++) {
            wet += ((on ? 1.0f : 0.0f) - wet) * kw;
            g += (want - g) * kw;
            float *x[2] = {&L[i], &R[i]};
            for (int c = 0; c < 2; c++)
                lp[c] += (*x[c] - lp[c]) * k;
            const float a = maxf(std::fabs(lp[0]), std::fabs(lp[1])) * g;
            e += (a - e) * (a > e ? ka : kr);
            const float gr = e > T ? std::pow(T / e, 0.6f) : 1.0f;
            least = std::fmin(least, gr);
            for (int c = 0; c < 2; c++)
                *x[c] += wet * (0.8f * softT(lp[c] * g * gr * (1.0f / 0.8f)) - lp[c]);
        }
        for (int c = 0; c < 2; c++)
            lp[c] = flushDn(lp[c]);
        e = flushDn(e);
        redDb = -20.0f * std::log10(maxf(least, 0.01f)) * wet;
    }
};
} // namespace vs
