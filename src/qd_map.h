// qd_map.h - Quad Dreamz: parameter table (ids, names, ranges, choices), defaults and the program list.
//
// SPDX-License-Identifier: MIT
//
// Shared by the plugin and the tests. Defaults = the Init program (program 0, see initValues()), so the start state,
// program 0 and the MPC Sample's six knobs all start from the same plain sound; the unit's 90 programs follow.

#pragma once

#include "qd_factory.h"
#include "qd_params.h"
#include "qd_trim.h"

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace qdp {

struct ParamDef
{
    const char* id;
    const char* name;
    enum Kind { Int, Float, Bool, Choice } kind;
    float min, max, def;
    std::vector<std::string> choices;
};

// Init (program 0 and the default state): EQ flat, a slow triangle stereo chorus, one centred 300 ms mono echo and a
// medium hall, the direct signal at unity. Only parameters that every factory program sets for itself are listed, so
// these defaults change no factory program.
inline const std::vector<std::pair<int, float>>& initValues()
{
    static const std::vector<std::pair<int, float>> v = {
        { kConfig, 0 },                                         // EQ>PCH>DL>REVERB
        { kEqLoF, 200 }, { kEqLoA, 0 }, { kEqLmF, 400 }, { kEqLmW, 1 }, { kEqLmA, 0 }, { kEqMidF, 2000 }, { kEqMidW, 1 },
        { kEqMidA, 0 }, { kEqHmF, 5000 }, { kEqHmW, 1 }, { kEqHmA, 0 }, { kEqHiF, 8000 }, { kEqHiA, 0 },
        { kPtMode, 1 }, { kPtInput, 1 }, { kPtWave, 0 }, { kPtSpeed, 19 }, { kPtDepth, 40 }, { kPtFeedback, 0 },
        { kPtTrigger, 0 }, { kPtDetune, 5 },
        { kRtSeparation, 80 }, { kRtMotor, 1 }, { kRtSpeed, 1 }, { kRtHiLevel, 0 },
        { kDlType, 0 }, { kDlInput, 1 }, { kDlInMix, 0 }, { kDlLTime, 300 }, { kDlLFb, 30 }, { kDlRTime, 300 }, { kDlRFb, 30 },
        { kRvType, 3 }, { kRvIn1, 1 }, { kRvIn2, 0 }, { kRvInMix, 0 }, { kRvPreDelay, 20 }, { kRvPreMix, 0 },
        { kRvDecay, 50 }, { kRvDiffusion, 7 }, { kRvDensity, 7 }, { kRvLoDecay, 0 }, { kRvHiDecay, 20 },
        { kRvGate, 0 }, { kRvGateHold, 0 }, { kRvGateRelease, 0 }, { kRvGatedLevel, 0 }, { kRvChorus, 0 },
        { kMxDirectSel, 1 }, { kMxDirect, 62 }, { kMxMaster, 62 }, { kMxEq, 0 }, { kMxPitch, 25 }, { kMxDelay, 25 },
        { kMxReverb, 25 },
    };
    return v;
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> d = [] {
        std::vector<ParamDef> v;
        auto I = [&](const char* id, const char* nm, int lo, int hi, int def) { v.push_back({ id, nm, ParamDef::Int, (float)lo, (float)hi, (float)def, {} }); };
        auto F = [&](const char* id, const char* nm, float lo, float hi, float def) { v.push_back({ id, nm, ParamDef::Float, lo, hi, def, {} }); };
        auto B = [&](const char* id, const char* nm, bool def) { v.push_back({ id, nm, ParamDef::Bool, 0, 1, def ? 1.0f : 0.0f, {} }); };
        auto C = [&](const char* id, const char* nm, std::vector<std::string> ch, int def) {
            v.push_back({ id, nm, ParamDef::Choice, 0, (float)(ch.size() - 1), (float)def, ch }); };
        F("level", "Output", -48.0f, 12.0f, 0.0f);
        F("input", "Input", -24.0f, 24.0f, 0.0f);
        B("bypass", "Bypass", false);
        C("config", "Config", { "EQ>PCH>DL>REVERB", "ROTOR>DL>REVERB", "GRAPHIC EQ>DELAY", "5BAND EQ>PCH>DL",
                                "3 BAND EQ>REVERB", "RING MOD>DL>REV", "RESONATOR>DL>REV" }, 0);
        // REVERB
        C("rv_type", "Rev Type", { "PLATE", "ROOM", "CHAMBER", "HALL", "REVERSE" }, 3);
        C("rv_in1", "Rev Input 1", { "PRE-EQ", "POST-EQ", "PITCH OUTPUT", "DELAY MIX INPUT" }, 3);
        C("rv_in2", "Rev Input 2", { "PITCH OUTPUT", "DELAY OUTPUT" }, 0);
        I("rv_inmix", "Rev In Mix", 0, 198, 99);
        I("rv_predelay", "Pre-Delay", 0, 140, 20);
        I("rv_premix", "PreDly Mix", 0, 198, 99);
        I("rv_decay", "Rev Decay", 0, 99, 50);
        I("rv_diffusion", "Diffusion", 1, 9, 7);
        I("rv_density", "Density", 1, 9, 7);
        I("rv_lodecay", "Low Decay", 0, 60, 0);
        I("rv_hidecay", "High Decay", 0, 60, 20);
        B("rv_gate", "Rev Gate", false);
        I("rv_hold", "Gate Hold", 0, 99, 0);
        I("rv_release", "Gate Rel", 0, 99, 0);
        I("rv_gatelevel", "Gated Lvl", 0, 99, 0);
        B("rv_chorus", "Rev Chorus", false);
        // DELAY
        C("dl_type", "Delay Type", { "MONO", "STEREO", "PING PONG", "MULTI TAP" }, 1);
        C("dl_input", "Dly Input", { "PRE-EQ", "POST-EQ" }, 1);
        I("dl_inmix", "Dly In Mix", 0, 198, 99);
        I("dl_ltime", "L Delay", 0, 1500, 300);
        I("dl_lfb", "L Feedback", 0, 99, 40);
        I("dl_rtime", "R Delay", 0, 750, 300);
        I("dl_rfb", "R Feedback", 0, 99, 40);
        // PITCH
        C("pt_mode", "Pitch Mode", { "MONO CHORUS", "STEREO CHORUS", "MONO FLANGE", "STEREO FLANGE", "PITCH DETUNE",
                                     "PHASE SHIFTER" }, 1);
        C("pt_input", "Pitch Input", { "PRE-EQ", "POST-EQ" }, 1);
        C("pt_wave", "LFO Wave", { "TRIANGLE", "SQUARE" }, 0);
        I("pt_speed", "LFO Speed", 0, 99, 19);
        I("pt_depth", "LFO Depth", 0, 99, 49);
        I("pt_feedback", "Pitch Fdbk", 0, 99, 0);
        B("pt_trigger", "Trig Flange", false);
        I("pt_detune", "Detune", -99, 99, 5);
        // ROTOR
        I("rt_sep", "Rotor Sep", 0, 99, 80);
        B("rt_motor", "Motor", true);
        C("rt_speed", "Rotor Speed", { "SLOW", "FAST" }, 1);
        I("rt_hilevel", "Hi Rotor", -20, 6, 0);
        // EQ
        I("eq_lof", "Low Freq", 20, 999, 200);
        F("eq_loa", "Low Amp", -14.0f, 14.0f, 0.0f);
        I("eq_lmf", "LoMid Freq", 20, 999, 400);
        F("eq_lmw", "LoMid Width", 0.2f, 2.55f, 1.0f);
        F("eq_lma", "LoMid Amp", -14.0f, 14.0f, 0.0f);
        I("eq_mf", "Mid Freq", 200, 9999, 2000);
        F("eq_mw", "Mid Width", 0.2f, 2.55f, 1.0f);
        F("eq_ma", "Mid Amp", -14.0f, 14.0f, 0.0f);
        I("eq_hmf", "HiMid Freq", 2000, 18000, 5000);
        F("eq_hmw", "HiMid Width", 0.2f, 2.55f, 1.0f);
        F("eq_hma", "HiMid Amp", -14.0f, 14.0f, 0.0f);
        I("eq_hf", "High Freq", 2000, 18000, 8000);
        F("eq_ha", "High Amp", -14.0f, 14.0f, 0.0f);
        static const char* gid[11] = { "geq_16", "geq_32", "geq_62", "geq_126", "geq_250", "geq_500", "geq_1k", "geq_2k",
                                       "geq_4k", "geq_8k", "geq_16k" };
        static const char* gnm[11] = { "16Hz", "32Hz", "62Hz", "126Hz", "250Hz", "500Hz", "1KHz", "2KHz", "4KHz", "8KHz", "16KHz" };
        for (int i = 0; i < 11; ++i) I(gid[i], gnm[i], -14, 14, 0);
        // MIX
        C("mx_dsel", "Direct Sel", { "PRE-EQ", "POST-EQ", "POST-EQ PANNING", "POST-EQ TREMOLO" }, 1);
        I("mx_direct", "Direct Lvl", 0, 99, 50);
        I("mx_master", "Effects Lvl", 0, 99, 50);
        I("mx_eq", "EQ Out", 0, 99, 0);
        I("mx_pitch", "Pitch Out", 0, 99, 50);
        I("mx_delay", "Delay Out", 0, 99, 50);
        I("mx_reverb", "Reverb Out", 0, 99, 50);
        // Plus
        I("pn_depth", "Pan Depth", 0, 99, 99);
        I("pn_speed", "Pan Speed", 0, 99, 30);
        I("rg_shift", "Ring Shift", 1, 300, 100);
        I("rg_mix", "Ring Mix", 0, 198, 99);
        I("rg_dlmix", "Ring Dl Mix", 0, 198, 99);
        I("rs_decay", "Res Decay", 0, 99, 49);
        static const char* rid[5] = { "rs_tune1", "rs_tune2", "rs_tune3", "rs_tune4", "rs_tune5" };
        static const char* rnm[5] = { "Res 1 Tune", "Res 2 Tune", "Res 3 Tune", "Res 4 Tune", "Res 5 Tune" };
        static const int rdef[5] = { 0, 7, 12, 16, 19 };
        for (int i = 0; i < 5; ++i) I(rid[i], rnm[i], -24, 36, rdef[i]);
        I("mt_feedback", "Tap Master FB", 0, 99, 0);
        static const char* tid[8][4] = {
            { "mt1_time", "mt1_vol", "mt1_pan", "mt1_fb" }, { "mt2_time", "mt2_vol", "mt2_pan", "mt2_fb" },
            { "mt3_time", "mt3_vol", "mt3_pan", "mt3_fb" }, { "mt4_time", "mt4_vol", "mt4_pan", "mt4_fb" },
            { "mt5_time", "mt5_vol", "mt5_pan", "mt5_fb" }, { "mt6_time", "mt6_vol", "mt6_pan", "mt6_fb" },
            { "mt7_time", "mt7_vol", "mt7_pan", "mt7_fb" }, { "mt8_time", "mt8_vol", "mt8_pan", "mt8_fb" } };
        static const char* tnm[8][4] = {
            { "Tap1 Time", "Tap1 Vol", "Tap1 Pan", "Tap1 FB" }, { "Tap2 Time", "Tap2 Vol", "Tap2 Pan", "Tap2 FB" },
            { "Tap3 Time", "Tap3 Vol", "Tap3 Pan", "Tap3 FB" }, { "Tap4 Time", "Tap4 Vol", "Tap4 Pan", "Tap4 FB" },
            { "Tap5 Time", "Tap5 Vol", "Tap5 Pan", "Tap5 FB" }, { "Tap6 Time", "Tap6 Vol", "Tap6 Pan", "Tap6 FB" },
            { "Tap7 Time", "Tap7 Vol", "Tap7 Pan", "Tap7 FB" }, { "Tap8 Time", "Tap8 Vol", "Tap8 Pan", "Tap8 FB" } };
        static const int tvol[8] = { 80, 70, 62, 55, 48, 40, 32, 25 };
        static const int tpan[8] = { -70, 70, -50, 50, -30, 30, -10, 10 };
        for (int t = 0; t < 8; ++t)
        {
            I(tid[t][0], tnm[t][0], 0, 1500, 125);
            I(tid[t][1], tnm[t][1], 0, 99, tvol[t]);
            I(tid[t][2], tnm[t][2], -99, 99, tpan[t]);
            I(tid[t][3], tnm[t][3], 0, 99, 0);
        }
        C("converter", "Converter", { "16-BIT", "CLEAN" }, 0);
        // BENT
        F("b_clock", "Clock", 0.0f, 100.0f, 0.0f);
        F("b_bits", "Bits", 0.0f, 100.0f, 0.0f);
        F("b_scramble", "Scramble", 0.0f, 100.0f, 0.0f);
        F("b_leak", "Leak", 0.0f, 100.0f, 0.0f);
        F("b_drift", "Drift", 0.0f, 100.0f, 0.0f);
        F("b_overload", "Overload", 0.0f, 100.0f, 0.0f);
        C("b_chip", "Chip", { "LO", "HI", "BOTH" }, 0);
        B("b_bend", "Bend", false);
        // the default state is the Init program (program 0): a plain, centred four-effect chain
        for (const auto& x : initValues()) v[(size_t)x.first].def = x.second;
#ifndef QD_NO_TRIM
        v[kLevel].def = kProgTrim[0];   // Init, levelled
#endif
        return v;
    }();
    return d;
}

struct KV { int p; float v; };
struct ProgDef { std::string name; std::vector<KV> kv; };

// 90 factory programs (numbered as on the unit), then ours: BENT programs
inline const std::vector<ProgDef>& programs()
{
    static const std::vector<ProgDef> list = [] {
        std::vector<ProgDef> out;
        char nm[40];
        for (int i = 0; i < 90; ++i)
        {
            ProgDef pd;
            std::snprintf(nm, sizeof nm, "%02d %s", i, kFactory[i].name);
            pd.name = nm;
            for (int k = 0; k < kFactory[i].n; ++k) pd.kv.push_back({ kFactory[i].kv[k].p, kFactory[i].kv[k].v });
            out.push_back(pd);
        }
        auto bent = [&](const char* name, int base, std::vector<KV> extra) {
            ProgDef pd;
            pd.name = name;
            for (int k = 0; k < kFactory[base].n; ++k) pd.kv.push_back({ kFactory[base].kv[k].p, kFactory[base].kv[k].v });
            pd.kv.push_back({ kBend, 1.0f });
            for (const KV& x : extra) pd.kv.push_back(x);
            out.push_back(pd);
        };
        bent("Bent: Clock Sag", 15, { { kBClock, 35.0f }, { kBDrift, 40.0f } });
        bent("Bent: Scrambled RAM", 6, { { kBScramble, 65.0f }, { kBChip, 2.0f } });
        bent("Bent: Leaky Tank", 0, { { kBLeak, 70.0f }, { kBDrift, 25.0f } });
        bent("Bent: Dying DAC", 70, { { kBBits, 72.0f }, { kBOverload, 45.0f }, { kBClock, 15.0f } });
        bent("Bent: Bit Rot Echo", 43, { { kBBits, 55.0f }, { kBScramble, 30.0f }, { kBChip, 1.0f } });
        // Init first (the parameter defaults), so it is the program the plugin starts on; the unit's 00..89 follow
        out.insert(out.begin(), ProgDef{ "Init", {} });
#ifndef QD_NO_TRIM
        // level rule: every program's OUTPUT carries its trim (src/qd_trim.h, from tools/level_trim.py)
        for (size_t i = 0; i < out.size() && i < sizeof kProgTrim / sizeof kProgTrim[0]; ++i)
            out[i].kv.push_back({ kLevel, kProgTrim[i] });
#endif
        return out;
    }();
    return list;
}

}  // namespace qdp
