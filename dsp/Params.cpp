/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace vs
{
const float BPM_DIV[NBPMDIV] = {4, 2, 1, 0.75f, 0.5f, 0.375f, 1 / 3.0f, 0.25f, 0.1875f, 1 / 6.0f, 0.125f, 1 / 12.0f, 1 / 16.0f, 1 / 24.0f, 1 / 32.0f, 1 / 48.0f, 1 / 64.0f};
const char *const BPM_DIV_N[NBPMDIV] = {"4", "2", "1", "3/4", "1/2", "3/8", "1/3", "1/4", "3/16", "1/6", "1/8", "1/12", "1/16", "1/24", "1/32", "1/48", "1/64"};
const float ARP_DIV[NARPDIV] = {0.5f, 0.375f, 0.25f, 0.1875f, 0.125f, 1 / 12.0f, 1 / 16.0f, 1 / 24.0f, 1 / 32.0f};
const int8_t CHORDS[NCHORD][4] = {{0, 7, -1, -1}, {0, 2, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, -1}, {0, 5, 7, -1}, {0, 3, 7, 10}, {0, 4, 7, 10},
    {0, 5, 7, 10}, {0, 4, 7, 11}, {0, 4, 8, -1}, {0, 3, 6, -1}, {0, 3, 6, 10}, {0, 3, 7, 11}, {0, 4, 6, 11}};
const char *const CHORD_N[NCHORD] = {"5th", "sus2", "m", "Maj", "sus4", "m7", "7", "7sus4", "Maj7", "aug", "dim", "m7b5", "mMaj7", "Maj7b5"};
const char *const NOISE_N[4] = {"High", "Low", "Peak", "Decim"};
const char *const VPM_N[16] = {"Sin1", "Sin2", "Sin3", "Sin4", "Saw1", "Saw2", "Squ1", "Squ2", "Fat1", "Fat2", "Air1", "Air2", "Decay1", "Decay2", "Creep", "Throat"};
const char *const USR_N[8] = {"Swarm", "Organ", "Choir", "Bell", "Pluck", "Phase", "Fifths", "Crush"};
namespace
{
const char *const WAVE_N[] = {"Square", "Triangle", "Saw"};
const char *const OCT_N[] = {"16'", "8'", "4'", "2'"};
const char *const PEG_N[] = {"VCO 2", "VCO 1+2", "All"};
const char *const SR_N[] = {"Ring", "Off", "Sync"};
const char *const ENG_N[] = {"Noise", "VPM", "User"};
const char *const ROUTE_N[] = {"Pre VCF", "Post VCF"};
const char *const HALF_N[] = {"0%", "50%", "100%"};
const char *const LMODE_N[] = {"BPM", "Slow", "Fast"};
const char *const LTGT_N[] = {"Cutoff", "Shape", "Pitch"};
const char *const LOSC_N[] = {"All", "VCO 1+2", "VCO 2", "Multi"};
const char *const VMODE_N[] = {"Poly", "Mono", "Unison", "Chord"};
const char *const PORTA_N[] = {"Auto", "On"};
const char *const ARP_N[] = {"Manual", "Rise", "Fall", "Rise Fall", "Random", "Poly Random"};
const char *const ARPDIV_N[] = {"1/2", "3/8", "1/4", "3/16", "1/8", "1/12", "1/16", "1/24", "1/32"};
const char *const FXM_N[] = {"Chorus", "Ensemble", "Phaser", "Flanger"};
const char *const CHO_N[] = {"Stereo", "Light", "Deep", "Triphase", "Harmonic", "Mono", "Feedback", "Vibrato"};
const char *const ENS_N[] = {"Stereo", "Light", "Mono"};
const char *const PHA_N[] = {"Stereo", "Fast", "Orange", "Small", "Small Reso", "Black", "Formant", "Twinkle"};
const char *const FLA_N[] = {"Stereo", "Light", "Mono", "High Sweep", "Mid Sweep", "Pan Sweep", "Mono Sweep", "Triphase"};
const char *const DR_N[] = {"Delay", "Off", "Reverb"};
const char *const DLY_N[] = {"Stereo", "Mono", "Ping Pong", "Hi Pass", "Tape", "One Tap", "Doubling", "Stereo BPM", "Mono BPM", "Ping BPM", "Hi Pass BPM", "Tape BPM"};
const char *const REV_N[] = {"Hall", "Smooth", "Arena", "Plate", "Room", "Early Ref", "Space", "Riser", "Submarine", "Horror"};
const char *const WHEEL_N[] = {"LFO Int", "Cutoff", "Resonance", "EG Int", "Shape 1", "Shape 2", "Multi Shape", "Cross Mod", "Pitch EG", "LFO Rate", "Multi Level"};
const char *const VOICES_N[] = {"8", "16"};
const char *const TYPE_N[] = {"Layer", "Xfade", "Split"};
const char *const EDIT_N[] = {"Main", "Sub"};
const char *const LOW_N[] = {"0", "-1", "-2"};
const char *const QUAL_N[] = {"Eco", "High"};
} // namespace

/* the ids never change (saved projects); the defaults are the basic program */
const ParamDef PARAMS[NPARAM] = {
    {"v1_wave", "VCO 1 Wave", 0, 2, W_SAW, K_CHOICE, WAVE_N},
    {"v1_oct", "VCO 1 Octave", 0, 3, 1, K_CHOICE, OCT_N},
    {"v1_pitch", "VCO 1 Pitch", 0, 1023, 512, K_CENT, nullptr},
    {"v1_shape", "VCO 1 Shape", 0, 1023, 0, K_KNOB, nullptr},
    {"v2_wave", "VCO 2 Wave", 0, 2, W_SAW, K_CHOICE, WAVE_N},
    {"v2_oct", "VCO 2 Octave", 0, 3, 1, K_CHOICE, OCT_N},
    {"v2_pitch", "VCO 2 Pitch", 0, 1023, 512, K_CENT, nullptr},
    {"v2_shape", "VCO 2 Shape", 0, 1023, 0, K_KNOB, nullptr},
    {"peg_tgt", "Pitch EG Target", 0, 2, 1, K_CHOICE, PEG_N},
    {"peg_int", "Pitch EG Int", 0, 1023, 512, K_EGPITCH, nullptr},
    {"syncring", "Sync / Ring", 0, 2, SR_OFF, K_CHOICE, SR_N},
    {"xmod", "Cross Mod Depth", 0, 1023, 0, K_KNOB, nullptr},
    {"m_engine", "Multi Engine", 0, 2, M_VPM, K_CHOICE, ENG_N},
    {"m_noise", "Multi Noise Type", 0, 3, 0, K_CHOICE, NOISE_N},
    {"m_vpm", "Multi VPM Type", 0, 15, 0, K_CHOICE, VPM_N},
    {"m_usr", "Multi User Type", 0, 7, 0, K_CHOICE, USR_N},
    {"m_oct", "Multi Octave", 0, 3, 1, K_CHOICE, OCT_N},
    {"m_shape", "Multi Shape", 0, 1023, 0, K_KNOB, nullptr},
    {"m_alt", "Multi Shift-Shape", 0, 1023, 512, K_BIPCT, nullptr},
    {"vpm_fb", "VPM Feedback", -100, 100, 0, K_PCT, nullptr},
    {"vpm_noise", "VPM Noise Depth", -100, 100, 0, K_PCT, nullptr},
    {"vpm_smod", "VPM Shape Mod Int", -100, 100, 0, K_PCT, nullptr},
    {"vpm_att", "VPM Mod Attack", -100, 100, 0, K_PCT, nullptr},
    {"vpm_dec", "VPM Mod Decay", -100, 100, 0, K_PCT, nullptr},
    {"vpm_key", "VPM Mod Key Track", -100, 100, 0, K_PCT, nullptr},
    {"m_route", "Multi Routing", 0, 1, 0, K_CHOICE, ROUTE_N},
    {"mix_1", "VCO 1 Level", 0, 1023, 1023, K_KNOB, nullptr},
    {"mix_2", "VCO 2 Level", 0, 1023, 0, K_KNOB, nullptr},
    {"mix_m", "Multi Level", 0, 1023, 0, K_KNOB, nullptr},
    {"cutoff", "Cutoff", 0, 1023, 1023, K_KNOB, nullptr},
    {"reso", "Resonance", 0, 1023, 0, K_KNOB, nullptr},
    {"egint", "Cutoff EG Int", 0, 1023, 512, K_BIPCT, nullptr},
    {"drive", "Filter Drive", 0, 2, 0, K_CHOICE, HALF_N},
    {"lowcut", "Low Cut", 0, 1, 0, K_ONOFF, nullptr},
    {"keytrk", "Filter Keytrack", 0, 2, 0, K_CHOICE, HALF_N},
    {"aa", "Amp Attack", 0, 1023, 0, K_KNOB, nullptr},
    {"ad", "Amp Decay", 0, 1023, 512, K_KNOB, nullptr},
    {"as", "Amp Sustain", 0, 1023, 1023, K_KNOB, nullptr},
    {"ar", "Amp Release", 0, 1023, 0, K_KNOB, nullptr},
    {"ea", "EG Attack", 0, 1023, 0, K_KNOB, nullptr},
    {"ed", "EG Decay", 0, 1023, 512, K_KNOB, nullptr},
    {"es", "EG Sustain", 0, 1023, 0, K_KNOB, nullptr},
    {"er", "EG Release", 0, 1023, 0, K_KNOB, nullptr},
    {"lfo_wave", "LFO Wave", 0, 2, W_TRI, K_CHOICE, WAVE_N},
    {"lfo_mode", "LFO Mode", 0, 2, LM_SLOW, K_CHOICE, LMODE_N},
    {"lfo_rate", "LFO Rate", 0, 1023, 512, K_LFORATE, nullptr},
    {"lfo_int", "LFO Int", -511, 511, 0, K_SIGNED, nullptr},
    {"lfo_tgt", "LFO Target", 0, 2, LT_PITCH, K_CHOICE, LTGT_N},
    {"lfo_osc", "LFO Target Osc", 0, 3, 0, K_CHOICE, LOSC_N},
    {"lfo_ksync", "LFO Key Sync", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo_vsync", "LFO Voice Sync", 0, 1, 0, K_ONOFF, nullptr},
    {"vmode", "Voice Mode", 0, 3, 0, K_CHOICE, VMODE_N},
    {"vdepth", "Voice Mode Depth", 0, 1023, 0, K_CHORD, nullptr},
    {"porta", "Portamento", 0, 1023, 0, K_KNOB, nullptr},
    {"portamode", "Portamento Mode", 0, 1, 1, K_CHOICE, PORTA_N},
    {"legato", "EG Legato", 0, 1, 0, K_ONOFF, nullptr},
    {"arp_on", "Arpeggiator", 0, 1, 0, K_ONOFF, nullptr},
    {"arp_latch", "Arp Latch", 0, 1, 0, K_ONOFF, nullptr},
    {"arp_type", "Arp Type", 0, 5, AT_RISE, K_CHOICE, ARP_N},
    {"arp_range", "Arp Range", 1, 4, 1, K_NUM, nullptr},
    {"arp_rate", "Arp Rate", 0, NARPDIV - 1, 6, K_CHOICE, ARPDIV_N},
    {"fxm_on", "Mod Effect", 0, 1, 0, K_ONOFF, nullptr},
    {"fxm_type", "Mod Effect Type", 0, 3, 0, K_CHOICE, FXM_N},
    {"fxm_cho", "Chorus Type", 0, 7, 0, K_CHOICE, CHO_N},
    {"fxm_ens", "Ensemble Type", 0, 2, 0, K_CHOICE, ENS_N},
    {"fxm_pha", "Phaser Type", 0, 7, 0, K_CHOICE, PHA_N},
    {"fxm_fla", "Flanger Type", 0, 7, 0, K_CHOICE, FLA_N},
    {"fxm_speed", "Mod Effect Speed", 0, 1023, 300, K_KNOB, nullptr},
    {"fxm_depth", "Mod Effect Depth", 0, 1023, 600, K_KNOB, nullptr},
    {"fxd_mode", "Delay / Reverb", 0, 2, DR_OFF, K_CHOICE, DR_N},
    {"fxd_dly", "Delay Type", 0, 11, 0, K_CHOICE, DLY_N},
    {"fxd_rev", "Reverb Type", 0, 9, 0, K_CHOICE, REV_N},
    {"fxd_time", "Delay / Reverb Time", 0, 1023, 512, K_KNOB, nullptr},
    {"fxd_depth", "Delay / Reverb Depth", 0, 1023, 300, K_KNOB, nullptr},
    {"vel_eg", "EG Velocity", 0, 127, 0, K_NUM, nullptr},
    {"vel_amp", "Amp Velocity", 0, 127, 0, K_NUM, nullptr},
    {"at_cut", "Aftertouch Cutoff", 0, 127, 0, K_NUM, nullptr},
    {"wheel_tgt", "Mod Wheel Target", 0, NWHEEL - 1, WT_LFOINT, K_CHOICE, WHEEL_N},
    {"wheel_rng", "Mod Wheel Range", -100, 100, 20, K_PCT, nullptr},
    {"bend_up", "Bend Range Up", 1, 12, 2, K_NUM, nullptr},
    {"bend_dn", "Bend Range Down", 1, 12, 2, K_NUM, nullptr},
    {"pgmlvl", "Program Level", -180, 60, 0, K_DB, nullptr},
    {"vintage", "Analog Drift", 0, 127, 32, K_NUM, nullptr},
};

const ParamDef GLOBALS[NGLOBAL] = {
    {"voices", "Voices", 0, 1, 1, K_CHOICE, VOICES_N},
    {"sub", "Sub Timbre", 0, 1, 0, K_ONOFF, nullptr},
    {"type", "Timbre Type", 0, 2, 0, K_CHOICE, TYPE_N},
    {"split", "Split Point", 24, 96, 60, K_NOTE, nullptr},
    {"balance", "Main / Sub Balance", 0, 127, 64, K_NUM, nullptr},
    {"edit", "Panel Edits", 0, 1, 0, K_CHOICE, EDIT_N},
    {"tune", "Master Tune", -50, 50, 0, K_SIGNED, nullptr},
    {"spread", "Voice Spread", 0, 127, 40, K_NUM, nullptr},
    {"lfc", "L.F. Comp", 0, 1, 0, K_ONOFF, nullptr},
    {"lfc_gain", "L.F. Comp Gain", 0, 1023, 512, K_KNOB, nullptr},
    {"tempo", "Tempo", 30, 300, 120, K_NUM, nullptr},
    {"quality", "Quality", 0, 1, 1, K_CHOICE, QUAL_N},
    {"volume", "Volume", 0, 127, 100, K_NUM, nullptr},
    {"low_oct", "Low Split Octave", 0, 2, 0, K_CHOICE, LOW_N},
    {"low_note", "Low Split Point", 24, 96, 48, K_NOTE, nullptr},
    {"low_level", "Low Split Level", 0, 127, 127, K_NUM, nullptr},
};

/* still for 40 steps round the middle, cent by cent beside it, then in wider steps out to an octave */
float pitchCents(int v)
{
    float x = (float)(v - 512), a = std::fabs(x) - 20.0f, c;
    if (a <= 0.0f)
        return 0.0f;
    if (a < 80.0f)
        c = a * 0.25f;                           /* .. 20 cents */
    else if (a < 230.0f)
        c = 20.0f + (a - 80.0f) * 1.2f;          /* .. 200 */
    else
        c = 200.0f + (a - 230.0f) * (1000.0f / 261.0f);
    c = std::fmin(c, 1200.0f);
    return x < 0.0f ? -c : c;
}
float bipolar(int v)
{
    float x = (float)(v - 512), a = std::fmin(std::fmax(std::fabs(x) - 12.0f, 0.0f) / 499.0f, 1.0f);
    return x < 0.0f ? -a : a;
}
float pegCents(int v)
{
    float b = bipolar(v);
    return 4800.0f * b * std::fabs(b);
}

void depthText(int mode, int d, char *out, int n)
{
    if (mode == VM_CHORD)
        std::snprintf(out, (size_t)n, "%s", CHORD_N[chordOf(d)]);
    else if (mode == VM_UNISON)
        std::snprintf(out, (size_t)n, "Detune %d", (int)std::lround((double)d * 50.0 / 1023.0));
    else if (mode == VM_MONO)
        std::snprintf(out, (size_t)n, d == 0 ? "No Sub" : d < 512 ? "Sub1 %d%%" : "Sub2 %d%%", d < 512 ? d * 100 / 511 : (d - 512) * 100 / 511);
    else if (d == 0)
        std::snprintf(out, (size_t)n, "Poly");
    else
        std::snprintf(out, (size_t)n, "Duo %d", d);
}

void valueText(const ParamDef &d, int v, char *out, int n)
{
    static const char *const NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    switch (d.kind) {
    case K_SIGNED: std::snprintf(out, (size_t)n, v ? "%+d" : "0", v); break;
    case K_CHOICE: std::snprintf(out, (size_t)n, "%s", d.choice[(v < d.lo ? d.lo : v > d.hi ? d.hi : v) - d.lo]); break;
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", v ? "On" : "Off"); break;
    case K_NOTE: std::snprintf(out, (size_t)n, "%s%d", NN[((v % 12) + 12) % 12], v / 12 - 2); break;   /* (60: C3) */
    case K_CENT: {
        float c = pitchCents(v);
        if (c == 0.0f) {
            std::snprintf(out, (size_t)n, "0 ct");
            break;
        }
        std::snprintf(out, (size_t)n, std::fabs(c) < 20.0f && c != 0.0f ? "%+.1f ct" : "%+.0f ct", (double)c);
        break;
    }
    case K_EGPITCH: std::snprintf(out, (size_t)n, std::fabs(pegCents(v)) < 0.5f ? "0 ct" : "%+.0f ct", (double)pegCents(v)); break;
    case K_BIPCT: std::snprintf(out, (size_t)n, std::fabs(bipolar(v)) < 0.005f ? "0%%" : "%+.0f%%", 100.0 * (double)bipolar(v)); break;
    case K_PCT: std::snprintf(out, (size_t)n, v ? "%+d%%" : "0%%", v); break;
    case K_DB: std::snprintf(out, (size_t)n, "%+.1f dB", (double)v * 0.1); break;
    default: std::snprintf(out, (size_t)n, "%d", v);
    }
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    std::snprintf(p.bName, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = p.b[i] = (int16_t)PARAMS[i].def;
    p.split = 60;
    p.balance = 64;
}
} // namespace vs
