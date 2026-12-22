/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* The MULTI ENGINE: the third, digital oscillator of a voice.
 *   NOISE  High (a high-pass), Low (a low-pass), Peak (a band round a centre SHIFT-SHAPE moves), Decim (held noise, its
 *          rate follows the keys); SHAPE as in the manual: 10 Hz..21 kHz, a 110..880 Hz band, 240 Hz..48 kHz
 *   VPM    a carrier phase-modulated by a second oscillator, sixteen starting points; SHAPE the depth, SHIFT-SHAPE the
 *          modulator's ratio, and the six edit parameters. The depth backs off where the sidebands would fold over
 *   USER   eight oscillators of VORSPIEL's own */
#pragma once
#include "Dsp.h"
#include "Params.h"
#include <vector>

namespace vs
{
struct VpmType {
    float ratio, index, fb, det, noise, decay;   /* decay > 0: the depth falls in about that many seconds */
    int car;                                     /* the carrier: 0 sine, 1 saw-ish, 2 square-ish */
};
inline const VpmType &vpmType(int i)
{
    static const VpmType T[16] = {
        {1.0f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, 0},   {2.0f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, 0},
        {3.0f, 0.50f, 0.0f, 0.0f, 0.0f, 0.0f, 0},   {7.0f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 0},
        {1.0f, 0.60f, 0.45f, 0.0f, 0.0f, 0.0f, 0},  {2.0f, 0.50f, 0.55f, 0.0f, 0.0f, 0.0f, 1},
        {2.0f, 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 2},   {4.0f, 0.40f, 0.25f, 0.0f, 0.0f, 0.0f, 2},
        {1.0f, 0.60f, 0.20f, 1.6f, 0.0f, 0.0f, 0},  {0.5f, 0.60f, 0.25f, 2.4f, 0.0f, 0.0f, 1},
        {1.0f, 0.45f, 0.0f, 0.0f, 0.35f, 0.0f, 0},  {3.0f, 0.40f, 0.10f, 0.0f, 0.55f, 0.0f, 0},
        {3.5f, 0.70f, 0.0f, 0.0f, 0.0f, 0.9f, 0},   {14.0f, 0.45f, 0.0f, 0.0f, 0.0f, 0.25f, 0},
        {1.01f, 0.80f, 0.30f, 0.0f, 0.0f, 0.0f, 0}, {0.5f, 0.70f, 0.15f, 0.0f, 0.12f, 0.0f, 2}};
    return T[i & 15];
}

struct MultiCtl {                                /* what one chunk needs, worked out once */
    int engine = 1, type = 0;
    float shape = 0, alt = 0;                    /* 0..1, -1..1 */
    float fb = 0, noise = 0, smod = 0, att = 0, dec = 0, key = 0;   /* -1..1 */
    float note = 60.0f, sr = 48000.0f;
};

struct Multi {
    float ph[6] = {}, m1 = 0, m2 = 0, env = 0, lp1 = 0, lp2 = 0, hold = 0, cnt = 0, bp[3][2] = {}, dcx = 0, dcy = 0;
    int envSt = 0;
    std::vector<float> str;                      /* the plucked string */
    int sw = 0;
    float slp = 0, exc = 0;
    uint32_t seed = 77;

    void prepare(int i, float sr)
    {
        str.assign((size_t)(sr / 20.0f) + 8, 0.0f);
        seed = 0x5bd1e995u * (uint32_t)(i + 3);
        clear();
    }
    void clear()
    {
        for (float &p : ph)
            p = 0.5f + 0.5f * rndF(seed);
        m1 = m2 = env = lp1 = lp2 = hold = cnt = slp = exc = dcx = dcy = 0.0f;
        std::memset(bp, 0, sizeof bp);
        std::fill(str.begin(), str.end(), 0.0f);
        envSt = 0;
    }
    void start(float sr)                         /* a key: the modulator's envelope, the string plucked */
    {
        envSt = 1;
        env = 0.0f;
        exc = sr * 0.004f;
    }
    static float blep(float p, float dt)
    {
        if (p < dt) {
            p /= dt;
            return p + p - p * p - 1.0f;
        }
        if (p > 1.0f - dt) {
            p = (p - 1.0f) / dt;
            return p * p + p + p + 1.0f;
        }
        return 0.0f;
    }
    float saw(int i, float inc)
    {
        inc = minf(inc, 0.45f);
        ph[i] += inc;
        ph[i] -= std::floor(ph[i]);
        return 2.0f * ph[i] - 1.0f - blep(ph[i], inc);
    }
    float sine(int i, float inc)
    {
        ph[i] += inc;
        ph[i] -= std::floor(ph[i]);
        return inc < 0.45f ? sinTurn(ph[i]) : 0.0f;
    }

    /* inc: the pitch, turns a sample */
    float tick(const MultiCtl &c, float inc, float shape)
    {
        shape = clampf(shape, 0.0f, 1.0f);
        const float isr = 1.0f / c.sr;
        if (c.engine == M_NOISE) {
            const float w = rndF(seed);
            switch (c.type) {
            case 0: case 1: {                    /* High, Low: two poles, 10 Hz .. 21 kHz */
                float hz = 10.0f * fexp2(shape * 11.036f), k = 1.0f - fexp2(-2.0f * PI * minf(hz, 0.45f * c.sr) * isr * 1.4427f);
                lp1 += (w - lp1) * k;
                lp2 += (lp1 - lp2) * k;
                return c.type ? lp2 * (0.8f + 2.2f * (1.0f - shape) * (1.0f - shape) * 4.0f) : (w - lp2) * 0.8f;
            }
            case 2: {                            /* Peak: a band 110..880 Hz wide */
                float f0 = 440.0f * fexp2(c.alt * 4.0f), bw = 110.0f * fexp2(shape * 3.0f);
                float g = tanW(minf(PI * f0 * isr, 1.0f)), k = minf(bw / f0, 4.0f), a = 1.0f / (1.0f + g * (g + k));
                float v1 = a * (bp[0][0] + g * (w - bp[0][1])), v2 = bp[0][1] + g * v1;
                bp[0][0] = 2.0f * v1 - bp[0][0];
                bp[0][1] = 2.0f * v2 - bp[0][1];
                return k * v1 * minf(std::sqrt(6000.0f / bw), 7.0f);
            }
            default:                             /* Decim: held, its rate follows the keys */
                cnt += minf(240.0f * fexp2(shape * 7.644f) * fexp2((c.note - 60.0f) * (1.0f / 12.0f)) * isr, 1.0f);
                if (cnt >= 1.0f) {
                    cnt -= 1.0f;
                    hold = w;
                }
                return hold * 0.8f;
            }
        }
        if (c.engine == M_VPM) {
            const VpmType &T = vpmType(c.type);
            /* the modulator's envelope: only as heard as SHAPE MOD INT (and the Decay types) make it */
            const float att = 0.002f * fexp2((c.att + 1.0f) * 5.0f), dec = (T.decay > 0.0f ? T.decay : 0.6f) * fexp2(c.dec * 4.0f);
            if (envSt == 1) {
                env += isr / att;
                if (env >= 1.0f) {
                    env = 1.0f;
                    envSt = 2;
                }
            } else
                env *= 1.0f - minf(isr * 3.0f / dec, 1.0f);
            float ratio = T.ratio * fexp2(c.alt * 2.0f);
            if (c.alt != 0.0f)
                ratio = ratio >= 1.0f ? std::round(ratio * 4.0f) * 0.25f : std::round(ratio * 8.0f) * 0.125f + 0.0f;
            ratio = maxf(ratio, 0.125f);
            float depth = shape + (T.decay > 0.0f ? shape * (env - 1.0f) * 0.92f : 0.0f) + c.smod * env;
            depth = clampf(depth, 0.0f, 1.3f);
            float idx = (0.02f + depth * (0.35f + 0.65f * depth)) * 15.0f * T.index * fexp2(c.key * (c.note - 60.0f) * (1.0f / 12.0f));
            if (depth <= 0.0f)
                idx = 0.0f;
            const float mi = inc * ratio;
            idx = clampf(idx, 0.0f, maxf((0.46f - inc) / maxf(mi, 1e-5f) - 1.0f, 0.0f));   /* (Carson's band under Nyquist) */
            const float nz = clampf(T.noise + c.noise, 0.0f, 1.0f), fb = clampf(T.fb + c.fb * 0.7f, 0.0f, 0.95f);
            ph[1] += mi * (nz > 0.0f ? 1.0f + nz * 1.5f * rndF(seed) : 1.0f);
            ph[1] -= std::floor(ph[1]);
            float mod = sinTurn(ph[1] + fb * 0.32f * (m1 + m2));
            m2 = m1;
            m1 = mod;
            ph[0] += inc;
            ph[0] -= std::floor(ph[0]);
            const float dp = idx * mod * (1.0f / (2.0f * PI));
            float y = car(T.car, ph[0] + dp, inc);
            if (T.det > 0.0f) {                  /* Fat: a second carrier, a few cents off */
                ph[2] += inc * (1.0f + T.det * 0.0023f);
                ph[2] -= std::floor(ph[2]);
                y = 0.62f * (y + car(T.car, ph[2] + dp, inc));
            }
            return y;
        }
        /* USER */
        switch (c.type) {
        case 0: {                                /* Swarm: five saws; SHAPE spreads them, SHIFT-SHAPE an octave in */
            static const float D[5] = {0.0f, -1.0f, 1.0f, -0.55f, 0.61f};
            float y = 0.0f, det = shape * shape * 0.035f + shape * 0.004f;
            for (int i = 0; i < 5; i++)
                y += saw(i, inc * (1.0f + D[i] * det)) * (i ? minf(0.25f + shape, 0.8f) : 1.0f);
            if (c.alt != 0.0f)
                y += (c.alt > 0.0f ? c.alt : -c.alt) * 1.2f * saw(5, inc * (c.alt > 0.0f ? 2.0f : 0.5f));
            return y * 0.38f;
        }
        case 1: {                                /* Organ: drawbars, SHAPE pulls them from the flutes to full */
            static const float H[6] = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f};
            static const float A[6] = {0.7f, 1.0f, 0.3f, 0.2f, 0.0f, 0.0f}, B[6] = {0.8f, 0.8f, 0.8f, 0.7f, 0.6f, 0.7f};
            float y = 0.0f;
            for (int i = 0; i < 6; i++)
                y += sine(i, inc * H[i]) * (A[i] + (B[i] - A[i]) * shape) * (i > 3 ? 1.0f + c.alt : 1.0f);
            return y * 0.36f;
        }
        case 2: {                                /* Choir: a bright source through three vowel bands, SHAPE a-e-i-o-u */
            static const float F[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};
            float x = saw(0, inc) + 0.7f * saw(1, inc * 1.0035f), p = shape * 3.999f, y = 0.12f * x;
            int i = (int)p;
            float f = p - (float)i;
            for (int b = 0; b < 3; b++) {
                float hz = (F[i][b] + (F[i + 1][b] - F[i][b]) * f) * fexp2(c.alt * 0.6f);
                float g = tanW(PI * hz * isr), k = 0.13f, a = 1.0f / (1.0f + g * (g + k));
                float v1 = a * (bp[b][0] + g * (x - bp[b][1])), v2 = bp[b][1] + g * v1;
                bp[b][0] = 2.0f * v1 - bp[b][0];
                bp[b][1] = 2.0f * v2 - bp[b][1];
                y += k * v1 * (b == 0 ? 1.6f : b == 1 ? 1.1f : 0.7f);
            }
            return y * 1.1f;
        }
        case 3: {                                /* Bell: five partials, SHAPE from harmonic to struck metal */
            static const float H[5] = {1, 2, 3, 4, 6}, M[5] = {1, 2.0f, 2.76f, 5.4f, 8.93f}, A[5] = {1, 0.6f, 0.5f, 0.35f, 0.25f};
            env = envSt == 1 ? 1.0f : env;
            envSt = 2;
            env *= 1.0f - minf(isr * (0.8f - 0.6f * c.alt), 1.0f);
            float y = 0.0f;
            for (int i = 0; i < 5; i++)
                y += sine(i, inc * (H[i] + (M[i] - H[i]) * shape)) * A[i] * (i ? 0.25f + 0.75f * env : 1.0f);
            return y * 0.45f;
        }
        case 4: {                                /* Pluck: a string (Karplus-Strong), SHAPE its brightness */
            const int n = (int)str.size();
            float x = 0.0f;
            if (exc > 0.0f) {
                exc -= 1.0f;
                x = rndF(seed);
            }
            float d = clampf(1.0f / maxf(inc, 1e-5f) - 1.0f, 2.0f, (float)(n - 3));
            float rp = (float)sw - d;
            if (rp < 0.0f)
                rp += (float)n;
            int i0 = (int)rp, i1 = i0 + 1 >= n ? 0 : i0 + 1;
            i0 = i0 >= n ? 0 : i0;
            float s = str[(size_t)i0] + (rp - std::floor(rp)) * (str[(size_t)i1] - str[(size_t)i0]);
            slp += (s - slp) * (0.25f + 0.74f * shape);
            float y = x + slp * (0.9965f + 0.0032f * c.alt);
            str[(size_t)sw] = flushDn(y);
            sw = sw + 1 >= n ? 0 : sw + 1;
            dcy = y - dcx + 0.999f * dcy;
            dcx = y;
            return dcy * 0.8f;
        }
        case 5: {                                /* Phase: phase distortion, a sine leaning into a saw, then a resonance */
            ph[0] += inc;
            ph[0] -= std::floor(ph[0]);
            float k = maxf(0.5f - 0.48f * minf(shape * 1.6f, 1.0f), minf(inc * 1.5f, 0.5f)), p = ph[0];
            float q = p < k ? 0.5f * p / k : 0.5f + 0.5f * (p - k) / (1.0f - k);
            float res = maxf(shape - 0.4f, 0.0f) * 1.66f, m = 1.0f + (c.alt + 1.0f) * 4.0f;
            m = minf(m, 0.4f / maxf(inc, 1e-5f));
            return 0.9f * sinTurn(q + 0.25f) * (1.0f - res * 0.6f) + 0.6f * res * (1.0f - p) * sinTurn(p * m);
        }
        case 6: {                                /* Fifths: root, fifth, octave; SHAPE brings them up one after another */
            float f5 = minf(shape * 2.0f, 1.0f), f8 = maxf(shape * 2.0f - 1.0f, 0.0f);
            return 0.5f * (saw(0, inc) + f5 * saw(1, inc * 1.4983f) + f8 * saw(2, inc * 2.0f * (1.0f + c.alt * 0.01f)));
        }
        default: {                               /* Crush: a sine in ever fewer steps, SHIFT-SHAPE the clock */
            ph[0] += inc;
            ph[0] -= std::floor(ph[0]);
            cnt += minf(maxf(inc * 4.0f, 1.0f - shape * 0.85f) * fexp2(-2.0f * maxf(c.alt, 0.0f)), 1.0f);
            if (cnt >= 1.0f) {
                cnt -= std::floor(cnt);
                float q = fexp2(1.0f + 7.0f * (1.0f - shape));
                hold = std::round(sinTurn(ph[0]) * q) / q;
            }
            return hold * 0.8f;
        }
        }
    }

private:
    static float car(int kind, float p, float inc)
    {
        float s = sinTurn(p);
        if (kind == 0)
            return s;
        if (kind == 1)                           /* a saw's first harmonics, those under Nyquist */
            return 0.62f * (s + (inc < 0.22f ? 0.5f * sinTurn(2.0f * p) : 0.0f) + (inc < 0.15f ? 0.333f * sinTurn(3.0f * p) : 0.0f) +
                            (inc < 0.11f ? 0.25f * sinTurn(4.0f * p) : 0.0f));
        return 0.8f * (s + (inc < 0.15f ? 0.333f * sinTurn(3.0f * p) : 0.0f) + (inc < 0.09f ? 0.2f * sinTurn(5.0f * p) : 0.0f));
    }
};
} // namespace vs
