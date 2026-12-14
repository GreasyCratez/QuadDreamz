// QuadDreamz.cpp - Quad Dreamz: four simultaneous effects (EQ, pitch, delay, reverb) in seven configurations, a
// recreation of the 1989 20K-bandwidth rack multi-effect and its later "Plus" firmware, for standalone MPCs.
//
// SPDX-License-Identifier: MIT
//
// The DSP lives in src/qd_engine.h (signal flow in its header) and src/qd_reverb.h, the parameter list in
// src/qd_params.h, the parameter table / defaults / programs in src/qd_map.h, the 90 factory programs (numbers read
// from the unit's own EPROM by tools/qv_factory.py) in src/qd_factory.h. This file feeds the engine and writes the
// value text the way the unit's 2x16 LCD shows it.
//
// Threads (the MoodRing 0.1.3 way): never writes its own parameters, starts no threads, and calls the host only
// after a preset pick, to report the knobs (gc_preset_report.h).
// prepare() / reset() only raise flags; the engine is reset at the start of the next block on the audio thread.
//
// MIDI: the MPC gives effects no MIDI, so the unit's MIDI page and its eight MOD routings are not recreated.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "qd_engine.h"
#include "qd_map.h"
#include "qd_params.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace qdp;

class QuadDreamz : public mpc::Plugin
{
public:
    QuadDreamz() : mpc::Plugin(makeInfo())
    {
        for (const ParamDef& d : paramDefs())
        {
            switch (d.kind)
            {
                case ParamDef::Int: addParam(mpc::intParam(d.id, d.name, (int)d.min, (int)d.max, (int)std::lround(d.def))); break;
                case ParamDef::Float: addParam(mpc::floatParam(d.id, d.name, d.min, d.max, d.def, "", 2)); break;
                case ParamDef::Bool: addParam(mpc::boolParam(d.id, d.name, d.def >= 0.5f)); break;
                case ParamDef::Choice: addParam(mpc::choiceParam(d.id, d.name, d.choices, (int)std::lround(d.def))); break;
            }
        }
        if (numParams() != kNumParams) mpc::log("QuadDreamz: parameter count mismatch");
        for (const ProgDef& pd : programs())
        {
            std::vector<float> v((size_t)numParams());
            for (int i = 0; i < numParams(); ++i) v[(size_t)i] = param(i).def;
            for (const KV& x : pd.kv) if (x.p >= 0 && x.p < numParams()) v[(size_t)x.p] = x.v;
            addProgram(pd.name.c_str(), v);
        }
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (newFs > 0.0) { engine_.prepare((float)newFs); resetPending_.store(false); }
        if (resetPending_.exchange(false, std::memory_order_acq_rel)) engine_.reset();

        for (int i = 0; i < kNumParams; ++i) settings_.v[i] = param(i).toPlain(getNormalised(i));
        engine_.set(settings_);

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        engine_.process(inL, inR, outL, outR, ctx.numFrames);
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        char buf[48];
        const int iv = (int)std::lround(v);
        const int cfg = getInt(kConfig);
        auto put = [&](const char* fmt, auto x) { std::snprintf(buf, sizeof buf, fmt, x); out = buf; return true; };
        auto bal = [&](const char* a, const char* b) {   // stored 0..198 like the unit, shown as two 00..99 amounts
            const int r = std::clamp(iv, 0, 198);
            std::snprintf(buf, sizeof buf, "%s %02d<>%02d %s", a, (198 - r) / 2, r / 2, b);
            out = buf; return true;
        };
        auto amp = [&](float db) { return put("%+.2f dB", (double)db); };
        auto ms = [&](int x) { return put("%03d ms", x); };
        if (index >= kGeq16 && index <= kGeq16k) return put("%+d dB", iv);
        if (index >= kMt1Time && index <= kMt8Fb)
        {
            switch ((index - kMt1Time) % 4)
            {
                case 0: return put("%04d ms", iv);
                case 1: return put("%02d", iv);
                case 2: if (iv == 0) { out = "CENTER"; return true; }
                        return put(iv < 0 ? "LEFT %02d" : "RIGHT %02d", std::abs(iv));
                default: return put("%02d%%", iv);
            }
        }
        switch (index)
        {
            case kLevel:
                if (v <= -47.9f) { out = "OFF"; return true; }
                return put("%+.1f dB", (double)v);
            case kInput: return put("%+.1f dB", (double)v);
            case kRvType:
            {
                static const char* t[5] = { "PLATE", "ROOM", "CHAMBER", "HALL", "REVERSE" };
                std::snprintf(buf, sizeof buf, "%s %d", t[std::clamp(iv, 0, 4)], cfg == cfgThreeBand ? 2 : 1);
                out = buf; return true;
            }
            case kRvIn1:
            {
                if (cfg == cfgThreeBand) { out = iv >= 1 ? "POST-EQ" : "PRE-EQ"; return true; }
                const char* slot = cfg == cfgRotor ? "ROTOR" : cfg == cfgRing ? "RING" : cfg == cfgResonator ? "RESONATOR" : "PITCH";
                switch (std::clamp(iv, 0, 3))
                {
                    case 0: if (cfg == cfgQuad) { out = "PRE-EQ"; return true; } std::snprintf(buf, sizeof buf, "PRE-%s", slot); out = buf; return true;
                    case 1: if (cfg == cfgQuad) { out = "POST-EQ"; return true; } std::snprintf(buf, sizeof buf, "PRE-%s", slot); out = buf; return true;
                    case 2: std::snprintf(buf, sizeof buf, "%s OUTPUT", slot); out = buf; return true;
                    default: out = "DELAY MIX INPUT"; return true;
                }
            }
            case kRvIn2:
            {
                const char* slot = cfg == cfgRotor ? "ROTOR" : cfg == cfgRing ? "RING" : cfg == cfgResonator ? "RESONATOR" : "PITCH";
                if (iv >= 1) { out = "DELAY OUTPUT"; return true; }
                std::snprintf(buf, sizeof buf, "%s OUTPUT", slot); out = buf; return true;
            }
            case kRvInMix: return bal("1", "2");
            case kRvPreDelay: return ms(iv);
            case kRvPreMix: return bal("PRE", "POST");
            case kRvDecay:   // reverse: the unit's 00-99 plus the swell length it gives
                if (getInt(kRvType) == 4)
                {
                    std::snprintf(buf, sizeof buf, "%02d  %04d ms", iv, (int)std::lround(qdd::Reverb::reverseMs(v)));
                    out = buf; return true;
                }
                return put("%02d", iv);
            case kRvLoDecay: case kRvHiDecay: return put("-%02d", iv);
            case kRvGateHold: case kRvGateRelease: return put("%02d", iv);
            case kRvGatedLevel: return put("%02d%%", iv);
            case kDlInMix: return bal("1", cfg == cfgRotor ? "ROTOR" : cfg == cfgRing ? "RING" : cfg == cfgResonator ? "RES" : "PITCH");
            case kDlLTime: case kDlRTime:
            {
                const int type = getInt(kDlType);
                const float eff = qdd::Engine::effectiveDelayMs(v, cfg, type, index == kDlRTime);
                if (eff + 0.5f < v) return put("%04d ms MAX", (int)eff);
                return put("%04d ms", (int)std::lround(eff));
            }
            case kDlLFb: case kDlRFb: case kPtFeedback: case kMtFeedback: return put("%02d%%", iv);
            case kPtSpeed: case kPtDepth: case kRtSeparation: case kRvDiffusion: case kRvDensity:
            case kMxDirect: case kMxMaster: case kMxEq: case kMxPitch: case kMxDelay: case kMxReverb:
            case kPnDepth: case kPnSpeed: case kRsDecay:
                return put("%02d", iv);
            case kPtDetune: return put("%+03d", iv);
            case kRtHiLevel: return put("%+03d dB", iv);
            case kEqLoF: case kEqLmF: return put("%03d Hz", iv);
            case kEqMidF: return put("%04d Hz", iv);
            case kEqHmF: case kEqHiF: return put("%05d Hz", iv);
            case kEqLoA: case kEqLmA: case kEqMidA: case kEqHmA: case kEqHiA: return amp(v);
            case kEqLmW: case kEqMidW: case kEqHmW: return put("%.2f OCT", (double)v);
            case kRgShift: return put("%03d Hz", iv);
            case kRgMix: case kRgDlMix: return bal("DOWN", "UP");
            case kRsTune1: case kRsTune2: case kRsTune3: case kRsTune4: case kRsTune5:
            {
                static const char* nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                const int semis = 36 + iv;   // 0 = C3
                std::snprintf(buf, sizeof buf, "%+03d %s%d", iv, nn[((semis % 12) + 12) % 12], semis / 12);
                out = buf; return true;
            }
            case kBClock: case kBBits: case kBScramble: case kBLeak: case kBDrift: case kBOverload:
                if (iv <= 0) { out = "OFF"; return true; }
                return put("%d %%", iv);
            default: break;
        }
        return false;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Quad Dreamz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('Q', 'd', 'D', 'z');   // == "uid" in plugin.json
        i.version = 2020;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 48000 * 16;
        return i;
    }

    qdd::Engine engine_;
    qdd::Settings settings_{};
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ true };
};

GC_PLUGIN_ENTRY(QuadDreamz)
