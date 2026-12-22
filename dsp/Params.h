/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* VORSPIEL's parameters: a program laid out as the front panel and the PROGRAM EDIT pages of a prologue (its Owner's
 * Manual), the knobs 0..1023 as there.
 *
 * Two timbres play at once (MAIN and SUB: LAYER, XFADE or SPLIT), half the voices each. Each timbre is a whole
 * program with its own voice mode, arpeggiator and effects. Global, not in a program: VOICES, SUB ON and its type,
 * BALANCE and split point (a written program carries those four along), which timbre the panel edits, MASTER TUNE,
 * VOICE SPREAD, L.F. COMP, TEMPO, VOLUME, QUALITY. */
#pragma once
#include <cstdint>

namespace vs
{
enum WaveSel { W_SQR, W_TRI, W_SAW };
enum MultiType { M_NOISE, M_VPM, M_USR };
enum SyncRing { SR_RING, SR_OFF, SR_SYNC };
enum VoiceMode { VM_POLY, VM_MONO, VM_UNISON, VM_CHORD };
enum LfoMode { LM_BPM, LM_SLOW, LM_FAST };
enum LfoTgt { LT_CUTOFF, LT_SHAPE, LT_PITCH };
enum LfoOsc { LO_ALL, LO_12, LO_2, LO_MULTI };
enum TimbreType { TT_LAYER, TT_XFADE, TT_SPLIT };
enum ArpType { AT_MANUAL, AT_RISE, AT_FALL, AT_RISEFALL, AT_RANDOM, AT_POLYRANDOM };
enum DlyRev { DR_DELAY, DR_OFF, DR_REVERB };

/* one program (a timbre) */
enum Param {
    P_V1_WAVE, P_V1_OCT, P_V1_PITCH, P_V1_SHAPE,
    P_V2_WAVE, P_V2_OCT, P_V2_PITCH, P_V2_SHAPE,
    P_PEG_TGT, P_PEG_INT, P_SYNCRING, P_XMOD,
    /* MULTI ENGINE */
    P_M_ENGINE, P_M_NOISE, P_M_VPM, P_M_USR, P_M_OCT, P_M_SHAPE, P_M_ALT,
    P_VPM_FB, P_VPM_NOISE, P_VPM_SMOD, P_VPM_ATT, P_VPM_DEC, P_VPM_KEY, P_M_ROUTE,
    /* MIXER, FILTER */
    P_MIX_1, P_MIX_2, P_MIX_M,
    P_CUTOFF, P_RESO, P_EGINT, P_DRIVE, P_LOWCUT, P_KEYTRK,
    /* AMP EG, EG, LFO */
    P_AA, P_AD, P_AS, P_AR, P_EA, P_ED, P_ES, P_ER,
    P_LFO_WAVE, P_LFO_MODE, P_LFO_RATE, P_LFO_INT, P_LFO_TGT, P_LFO_OSC, P_LFO_KSYNC, P_LFO_VSYNC,
    /* VOICE MODE */
    P_VMODE, P_VDEPTH, P_PORTA, P_PORTAMODE, P_LEGATO,
    /* ARPEGGIATOR */
    P_ARP_ON, P_ARP_LATCH, P_ARP_TYPE, P_ARP_RANGE, P_ARP_RATE,
    /* EFFECTS */
    P_FXM_ON, P_FXM_TYPE, P_FXM_CHO, P_FXM_ENS, P_FXM_PHA, P_FXM_FLA, P_FXM_SPEED, P_FXM_DEPTH,
    P_FXD_MODE, P_FXD_DLY, P_FXD_REV, P_FXD_TIME, P_FXD_DEPTH,
    /* the rest of PROGRAM EDIT */
    P_VEL_EG, P_VEL_AMP, P_AT_CUT, P_WHEEL_TGT, P_WHEEL_RNG, P_BEND_UP, P_BEND_DN, P_PGMLVL, P_VINTAGE,
    NPARAM
};

/* global (not in a program) */
enum Global { G_VOICES, G_SUB, G_TYPE, G_SPLIT, G_BALANCE, G_EDIT, G_TUNE, G_SPREAD, G_LFC, G_LFC_GAIN, G_TEMPO, G_QUALITY, G_VOLUME,
              G_LOW_OCT, G_LOW_NOTE, G_LOW_LEVEL, NGLOBAL };   /* LOW SPLIT: the keys below NOTE, 0..2 octaves down, at their own level */

/* what the mod wheel moves (PEDAL & WHEEL) */
enum WheelTgt { WT_LFOINT, WT_CUTOFF, WT_RESO, WT_EGINT, WT_SHAPE1, WT_SHAPE2, WT_SHAPEM, WT_XMOD, WT_PEG, WT_LFORATE, WT_MULTI, NWHEEL };

enum Kind : uint8_t {
    K_KNOB,    /* 0..1023 as it is */
    K_NUM,
    K_SIGNED,
    K_CHOICE,
    K_ONOFF,
    K_NOTE,
    K_CENT,    /* 0..1023 shown as -1200..+1200 cents, fine round the middle */
    K_EGPITCH, /* 0..1023 shown as -4800..+4800 cents */
    K_BIPCT,   /* 0..1023 shown as -100..+100 % */
    K_LFORATE,
    K_CHORD,   /* the voice mode's depth: its meaning depends on the mode (the panel shows it in words) */
    K_DB,      /* tenths of a decibel */
    K_PCT
};

struct ParamDef {
    const char *id;       /* the host's id (stable: saved projects) */
    const char *name;
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};
extern const ParamDef PARAMS[NPARAM];
extern const ParamDef GLOBALS[NGLOBAL];

void valueText(const ParamDef &d, int v, char *out, int n);

/* the knobs' curves, shared by the engine and the display */
float pitchCents(int v);                  /* PITCH: 0..1023 -> cents */
float pegCents(int v);                    /* PITCH EG INT: 0..1023 -> cents */
float bipolar(int v);                     /* 0..1023 -> -1..1, still over the middle */
constexpr int NBPMDIV = 17;
extern const float BPM_DIV[NBPMDIV];      /* the LFO's BPM mode: whole notes a cycle */
extern const char *const BPM_DIV_N[NBPMDIV];
constexpr int NARPDIV = 9;
extern const float ARP_DIV[NARPDIV];      /* whole notes a step */
constexpr int NCHORD = 14;
extern const int8_t CHORDS[NCHORD][4];    /* semitones over the key, -1: none */
extern const char *const CHORD_N[NCHORD];
inline int chordOf(int depth) { int i = depth * NCHORD / 1024; return i < 0 ? 0 : i >= NCHORD ? NCHORD - 1 : i; }
extern const char *const NOISE_N[4], *const VPM_N[16], *const USR_N[8];
void depthText(int mode, int depth, char *out, int n);

constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    /* the timbres belong to the program: SUB ON, its type, balance, split point and the SUB timbre travel with it */
    int8_t sub, type, split;
    int16_t balance;
    char bName[NAME_LEN];
    int16_t b[NPARAM];
};
void programInit(Program &p);              /* the basic program: VCO 1's sawtooth, the filter open */
} // namespace vs
