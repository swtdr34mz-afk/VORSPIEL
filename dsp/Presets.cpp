/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include "Presets.h"
#include <cstdio>
#include <initializer_list>
#include <utility>

namespace vs
{
Program FACTORY[NFACTORY];

static void make(Program &p, const char *name, std::initializer_list<std::pair<int, int>> v)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &kv : v)
        p.p[kv.first] = (int16_t)kv.second;
}

void makeFactory()
{
    make(FACTORY[0], "Init Patch", {});
    /* a wide brass poly: two saws a few cents apart, the filter blooming with the key, a touch of FM glass from the
       MULTI ENGINE past the filter, a light ensemble; the wheel opens the filter */
    make(FACTORY[1], "SIGNATURE Poly", {
        {P_V1_WAVE, W_SAW}, {P_V1_PITCH, 474}, {P_V2_WAVE, W_SAW}, {P_V2_PITCH, 556}, {P_V2_SHAPE, 90}, {P_MIX_1, 1000}, {P_MIX_2, 930},
        {P_M_ENGINE, M_VPM}, {P_M_VPM, 1}, {P_M_OCT, 2}, {P_M_SHAPE, 180}, {P_VPM_SMOD, 24}, {P_VPM_DEC, -35}, {P_M_ROUTE, 1}, {P_MIX_M, 330},
        {P_CUTOFF, 560}, {P_RESO, 170}, {P_EGINT, 770}, {P_DRIVE, 1}, {P_KEYTRK, 1}, {P_VEL_EG, 70}, {P_VEL_AMP, 40},
        {P_EA, 215}, {P_ED, 610}, {P_ES, 470}, {P_ER, 500}, {P_AA, 90}, {P_AD, 640}, {P_AS, 860}, {P_AR, 480},
        {P_LFO_RATE, 700}, {P_LFO_TGT, LT_PITCH}, {P_WHEEL_TGT, WT_CUTOFF}, {P_WHEEL_RNG, 40},
        {P_FXM_ON, 1}, {P_FXM_TYPE, 1}, {P_FXM_ENS, 1}, {P_FXM_SPEED, 330}, {P_FXM_DEPTH, 560},
        {P_FXD_MODE, DR_REVERB}, {P_FXD_REV, 3}, {P_FXD_TIME, 460}, {P_FXD_DEPTH, 190}, {P_VINTAGE, 60}, {P_PGMLVL, 5}});
    /* a slow, melting pad: a folded triangle against a square whose width breathes, the choir oscillator far back,
       everything soft into a long smooth reverb */
    make(FACTORY[2], "SIGNATURE Pad", {
        {P_V1_WAVE, W_TRI}, {P_V1_SHAPE, 230}, {P_V1_PITCH, 482}, {P_V2_WAVE, W_SQR}, {P_V2_SHAPE, 420}, {P_V2_PITCH, 548}, {P_MIX_1, 900}, {P_MIX_2, 720},
        {P_M_ENGINE, M_USR}, {P_M_USR, 2}, {P_M_SHAPE, 700}, {P_MIX_M, 480}, {P_CUTOFF, 610}, {P_RESO, 130}, {P_EGINT, 660}, {P_KEYTRK, 1}, {P_LOWCUT, 0},
        {P_EA, 720}, {P_ED, 800}, {P_ES, 560}, {P_ER, 780}, {P_AA, 640}, {P_AD, 700}, {P_AS, 940}, {P_AR, 740},
        {P_LFO_RATE, 260}, {P_LFO_INT, 215}, {P_LFO_TGT, LT_SHAPE}, {P_LFO_OSC, LO_12}, {P_WHEEL_TGT, WT_CUTOFF}, {P_WHEEL_RNG, 30},
        {P_FXM_ON, 1}, {P_FXM_TYPE, 0}, {P_FXM_CHO, 2}, {P_FXM_SPEED, 190}, {P_FXM_DEPTH, 520},
        {P_FXD_MODE, DR_REVERB}, {P_FXD_REV, 1}, {P_FXD_TIME, 620}, {P_FXD_DEPTH, 330}, {P_VINTAGE, 70}, {P_PGMLVL, -25}});
    /* a mono bass that talks: the saw with its octave below (the voice mode's sub), VCO 2 synced and thrown by the
       pitch EG for the bite, the filter driven hard */
    make(FACTORY[3], "SIGNATURE Bass", {
        {P_V1_WAVE, W_SAW}, {P_V1_OCT, 1}, {P_V2_WAVE, W_SQR}, {P_V2_OCT, 1}, {P_V2_SHAPE, 160}, {P_V2_PITCH, 700}, {P_SYNCRING, SR_SYNC}, {P_PEG_TGT, 0}, {P_PEG_INT, 760},
        {P_MIX_1, 1023}, {P_MIX_2, 560}, {P_CUTOFF, 400}, {P_RESO, 430}, {P_EGINT, 860}, {P_DRIVE, 2}, {P_KEYTRK, 1}, {P_VEL_EG, 80},
        {P_EA, 0}, {P_ED, 470}, {P_ES, 190}, {P_ER, 260}, {P_AA, 0}, {P_AD, 520}, {P_AS, 780}, {P_AR, 190},
        {P_VMODE, VM_MONO}, {P_VDEPTH, 380}, {P_PORTA, 240}, {P_PORTAMODE, 0}, {P_LEGATO, 0}, {P_WHEEL_TGT, WT_CUTOFF}, {P_WHEEL_RNG, 45},
        {P_VINTAGE, 30}, {P_PGMLVL, 40}});
}
} // namespace vs
