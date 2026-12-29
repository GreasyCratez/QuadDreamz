// qd_engine.h - Quad Dreamz: four simultaneous effects in the 1989 rack unit's configurations.
//
// SPDX-License-Identifier: MIT
//
// Signal flow (one configuration at a time, as on the unit; block diagrams from its reference manual and the
// "Plus" addendum):
//
//   in -> INPUT gain -> converter (soft ceiling) = x  ("pre-EQ")
//   1 EQ>PCH>DL>REVERB    x -> 3-band EQ = e;  pitch(x|e) = p;  delay(mix(x|e, p)) = d;  reverb(mix(in1, in2)) = r
//   2 ROTOR>DL>REVERB     rotor(x) = p (the unit's "Lezlie");  delay(mix(x, p)) = d;  reverb(...) = r
//   3 GRAPHIC EQ>DELAY    x -> 11-band graphic EQ = e;  delay(e|x) = d   (up to 1500 ms mono / 750 ms stereo)
//   4 5BAND EQ>PCH>DL     x -> 5-band parametric = e;  pitch = p;  delay = d (1500 / 750 ms, + MULTI TAP)
//   5 3 BAND EQ>REVERB    x -> 3-band EQ = e;  reverb(x|e) = r, the "2" reverbs, optional REVERB CHORUS
//   6 RING MOD>DL>REVERB  frequency shifter (x): down / up sidebands; p = mix(down, up); delay / reverb fed from
//                          the DEL/REVERB INPUT MIX of the two (Plus)
//   7 RESONATOR>DL>REV    five tuned resonators on x = p; delay; reverb (Plus)
//
//   out = DIRECT (x or e; Plus: e auto-panned or with tremolo) * DIRECT LEVEL
//       + MASTER * (e * EQ OUT + p * PITCH OUT + d * DELAY OUT + r * REVERB OUT)      (wet: 16-bit converter model)
//   -> BENT (output stage) -> OUTPUT gain.   BYPASS: x only.
//   Chorus / flange wet is high-passed at 150 Hz (ours, 0.2.1) so the bass stays centred.
//
// Threads: everything here runs on the audio thread. set() takes plain parameter values once per block, computes
// coefficients only when something moved, and process() is allocation-free. All buffers are sized in the constructor
// (for 96 kHz; above that times are clamped to the buffers).

#pragma once

#include "qd_dsp.h"
#include "qd_params.h"
#include "qd_reverb.h"

#include <cstring>

namespace qdd {

struct Settings
{
    float v[qdp::kNumParams];
};

// level 00..99 -> gain (00 = off, 50 = -2 dB, 99 = +4 dB: our reading of the unit's "+xx" level pages)
inline float levelGain(float v) { v = clampf(v, 0.0f, 99.0f); return v <= 0.0f ? 0.0f : 1.6f * v / 99.0f; }
inline float lfoHz(float speed) { return 0.05f * std::pow(200.0f, clampf(speed, 0.0f, 99.0f) / 99.0f); }   // 0.05..10 Hz

// maximum delay times (ms) per configuration, from the manual's page chart
inline float maxMonoMs(int cfg) { return (cfg == qdp::cfgGraphic || cfg == qdp::cfgFiveBand) ? 1500.0f : 800.0f; }
inline float maxStereoMs(int cfg) { return (cfg == qdp::cfgGraphic || cfg == qdp::cfgFiveBand) ? 750.0f : 400.0f; }

class Engine
{
public:
    Engine()
    {
        for (auto& d : dly_) d.allocate(150000);            // 1.5 s at 96 kHz + drift headroom (262144 floats)
        mtap_.allocate(150000);
        for (auto& d : pch_) d.allocate(8192);             // chorus / flange / detune, 85 ms at 96 kHz
        pre_.allocate(16384);                               // reverb pre-delay, 140 ms at 96 kHz
        for (auto& d : rot_) d.allocate(512);               // rotor Doppler
        for (auto& d : res_) d.allocate(4096);              // resonators down to C1 at 96 kHz
        std::memset(&s_, 0, sizeof s_);
        prepare(48000.0f);
    }

    void prepare(float fs)
    {
        fs_ = fs;
        rev_.prepare(fs);
        smA_ = 1.0f - std::exp(-1.0f / (0.006f * fs));    // 6 ms gain smoothing
        timeA_ = 1.0f - std::exp(-1.0f / (0.060f * fs));   // 60 ms delay-time glide
        glideA_ = 1.0f - std::exp(-1.0f / (0.040f * fs));  // 40 ms glide for tap times and resonator tuning
        reset();
    }

    void reset()
    {
        for (auto& d : dly_) d.clear();
        mtap_.clear();
        for (auto& d : pch_) d.clear();
        pre_.clear();
        for (auto& d : rot_) d.clear();
        for (auto& d : res_) d.clear();
        rev_.clear();
        for (auto& b : eq_) b.clear();
        for (auto& b : geq_) b.clear();
        wetLp_.clear();
        for (auto& o : rotX_) o.clear();
        for (auto& o : resDamp_) o.clear();
        for (auto& o : chHp_) o.clear();
        for (auto& o : hilbState_) o = 0.0f;
        for (auto& p : phaser_) p = 0.0f;
        phaserCount_ = 0; detPh_ = 0.0f; hilbPrev_ = 0.0f;
        hornHz_ = rotorFast_ ? 6.8f : 0.83f; drumHz_ = rotorFast_ ? 5.9f : 0.70f;
        pchFb_[0] = pchFb_[1] = 0.0f;
        lfoPh_ = 0.0f; panPh_ = 0.0f; ringPh_ = 0.0f; hornPh_ = 0.0f; drumPh_ = 0.25f;
        gateGain_ = 1.0f; gateHold_ = 0; gateEnv_.e = 0.0f; trigEnv_.e = 0.0f; trigArmed_ = true;
        holdL_ = holdR_ = 0.0f; holdCount_ = 0; envIn_ = envOut_ = 0.0f;
        driftL_ = driftR_ = 0.0f;
        fade_ = 1.0f; fadeDir_ = 0;
        first_ = true;
    }

    void set(const Settings& s)
    {
        const bool cfgChanged = (int)s.v[qdp::kConfig] != activeCfg_;
        if (!first_ && cfgChanged && fadeDir_ == 0) fadeDir_ = -1;      // fade out, switch, fade in
        const bool changed = first_ || std::memcmp(&s, &s_, sizeof s) != 0;
        if (!changed) return;
        using namespace qdp;
        // a new delay type or pitch mode starts from empty lines (no echoes from before the change)
        if (!first_ && (int)s.v[kDlType] != (int)s_.v[kDlType]) { for (auto& d : dly_) d.clear(); mtap_.clear(); }
        if (!first_ && (int)s.v[kPtMode] != (int)s_.v[kPtMode]) { for (auto& d : pch_) d.clear(); pchFb_[0] = pchFb_[1] = 0.0f; }
        s_ = s;
        if (first_) { activeCfg_ = (int)s.v[kConfig]; }
        computeCoefs();
        if (first_) snapAll();
        first_ = false;
    }

    void process(const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (auto& d : dly_) d.tend(n);
        mtap_.tend(n);
        for (auto& d : pch_) d.tend(n);
        pre_.tend(n);
        for (auto& d : rot_) d.tend(n);
        for (auto& d : res_) d.tend(n);
        rev_.tend(n);
        const float* V = s_.v;
        using namespace qdp;
        const bool bypass = V[kBypass] >= 0.5f;
        const bool bend = V[kBend] >= 0.5f;
        int cfg = activeCfg_;

        for (int i = 0; i < n; ++i)
        {
            // ---- input stage -------------------------------------------------------------------------------------
            float xl = inL[i] * inGain_.next();
            float xr = inR[i] * inGain_.v;
            const float dm = driveMix_.next();
            if (dm > 1e-4f)
            {
                xl += dm * (softClip(xl * 0.8f) * 1.25f - xl);
                xr += dm * (softClip(xr * 0.8f) * 1.25f - xr);
            }
            const float og = outGain_.next();
            if (bypass)
            {
                bypassMix_.target = 1.0f;
            }
            else bypassMix_.target = 0.0f;
            const float bmix = bypassMix_.next();
            if (bmix >= 0.9999f) { outL[i] = xl * og; outR[i] = xr * og; continue; }

            // ---- configuration change crossfade ------------------------------------------------------------------
            if (fadeDir_ != 0)
            {
                fade_ += (float)fadeDir_ * fadeStep_;
                if (fade_ <= 0.0f)
                {
                    fade_ = 0.0f; fadeDir_ = 1;
                    activeCfg_ = (int)V[kConfig];
                    clearSections();
                    computeCoefs();
                    cfg = activeCfg_;
                }
                else if (fade_ >= 1.0f) { fade_ = 1.0f; fadeDir_ = 0; }
            }

            // ---- EQ ----------------------------------------------------------------------------------------------
            float el = xl, er = xr;
            if (eqBands_ > 0)
            {
                for (int b = 0; b < eqBands_; ++b) { el = eq_[b].process(el, 0); er = eq_[b].process(er, 1); }
            }
            else if (cfg == cfgGraphic)
            {
                for (int b = 0; b < 11; ++b) { el = geq_[b].process(el, 0); er = geq_[b].process(er, 1); }
            }

            // ---- pitch slot: pitch / rotor / ring / resonators ---------------------------------------------------
            float pl = 0.0f, pr = 0.0f;           // pitch-slot output
            float sl2 = 0.0f, sr2 = 0.0f;         // what the delay / reverb see as "pitch output"
            if (cfg == cfgQuad || cfg == cfgFiveBand)
            {
                const bool post = V[kPtInput] >= 0.5f;
                pitch(post ? el : xl, post ? er : xr, pl, pr, bend);
                sl2 = pl; sr2 = pr;
            }
            else if (cfg == cfgRotor)
            {
                rotor(0.5f * (xl + xr), pl, pr);
                sl2 = pl; sr2 = pr;
            }
            else if (cfg == cfgRing)
            {
                float dn, up;
                ring(0.5f * (xl + xr), dn, up);
                const float t = V[kRgMix] / 198.0f, td = V[kRgDlMix] / 198.0f;
                pl = pr = dn * (1.0f - t) + up * t;
                sl2 = sr2 = dn * (1.0f - td) + up * td;
            }
            else if (cfg == cfgResonator)
            {
                resonators(0.5f * (xl + xr), pl, pr);
                sl2 = pl; sr2 = pr;
            }

            // ---- delay -------------------------------------------------------------------------------------------
            float dl = 0.0f, dr = 0.0f, dinL = 0.0f, dinR = 0.0f;
            if (hasDelay_)
            {
                float a1l = xl, a1r = xr;
                if (cfg != cfgRotor && cfg != cfgRing && cfg != cfgResonator && V[kDlInput] >= 0.5f) { a1l = el; a1r = er; }
                const float t = (cfg == cfgGraphic) ? 0.0f : V[kDlInMix] / 198.0f;
                dinL = a1l * (1.0f - t) + sl2 * t;
                dinR = a1r * (1.0f - t) + sr2 * t;
                if (bend && leak_ > 0.0f) { dinL += leak_ * lastRevL_; dinR += leak_ * lastRevR_; }
                delay(dinL, dinR, dl, dr, bend);
            }

            // ---- reverb ------------------------------------------------------------------------------------------
            float rl = 0.0f, rr = 0.0f;
            if (hasReverb_)
            {
                float il, ir;
                if (cfg == cfgThreeBand)
                {
                    const bool post = V[kRvIn1] >= 0.5f;
                    il = post ? el : xl; ir = post ? er : xr;
                }
                else
                {
                    float a1l, a1r, a2l, a2r;
                    switch ((int)V[kRvIn1])
                    {
                        case 0: a1l = xl; a1r = xr; break;
                        case 1: if (cfg == cfgQuad) { a1l = el; a1r = er; } else { a1l = xl; a1r = xr; } break;
                        case 2: a1l = sl2; a1r = sr2; break;
                        default: a1l = dinL; a1r = dinR; break;
                    }
                    if (V[kRvIn2] >= 0.5f) { a2l = dl; a2r = dr; } else { a2l = sl2; a2r = sr2; }
                    const float t = V[kRvInMix] / 198.0f;
                    il = a1l * (1.0f - t) + a2l * t;
                    ir = a1r * (1.0f - t) + a2r * t;
                }
                reverb(0.5f * (il + ir), rl, rr);
                if (cfg == cfgThreeBand && V[kRvChorus] >= 0.5f) reverbChorus(rl, rr);
                lastRevL_ = rl; lastRevR_ = rr;
            }

            // ---- mix ---------------------------------------------------------------------------------------------
            float wl = 0.0f, wr = 0.0f;
            const float gEq = gEq_.next(), gP = gPitch_.next(), gD = gDelay_.next(), gR = gRev_.next(), gM = gMaster_.next();
            if (eqBands_ > 0 || cfg == cfgGraphic) { wl += gEq * el; wr += gEq * er; }
            wl += gP * pl + gD * dl + gR * rl;
            wr += gP * pr + gD * dr + gR * rr;
            wl *= gM; wr *= gM;
            if (conv16_) { wl = wetLp_.process(wl, 0); wr = wetLp_.process(wr, 1); wl = q16(wl); wr = q16(wr); }

            // direct
            float sl, sr;
            const int dsel = (int)V[kMxDirectSel];
            if (dsel == 0 || (eqBands_ == 0 && cfg != cfgGraphic)) { sl = xl; sr = xr; }
            else { sl = el; sr = er; }
            if (dsel >= 2) panTrem(sl, sr, dsel == 2);
            const float gDir = gDirect_.next();
            sl *= gDir; sr *= gDir;

            float yl = sl + fade_ * wl, yr = sr + fade_ * wr;

            // ---- BENT: output stage ------------------------------------------------------------------------------
            if (bend) bentOut(yl, yr);

            yl = ceiling(yl * og); yr = ceiling(yr * og);
            if (bmix > 0.0f) { yl += bmix * (xl * og - yl); yr += bmix * (xr * og - yr); }
            outL[i] = yl; outR[i] = yr;
        }
    }

    // for the screen: the delay time the unit really uses (clamped to the configuration's maximum)
    static float effectiveDelayMs(float ms, int cfg, int type, bool right)
    {
        const float mx = (type == 0 && !right) ? maxMonoMs(cfg) : maxStereoMs(cfg);
        return clampf(ms, 0.0f, mx);
    }

private:
    // ------------------------------------------------------------------------------------------------------------
    void computeCoefs()
    {
        using namespace qdp;
        const float* V = s_.v;
        const int cfg = activeCfg_;
        inGain_.target = std::pow(10.0f, V[kInput] / 20.0f);
        driveMix_.target = clampf(V[kInput] / 3.0f, 0.0f, 1.0f);   // the input stage saturates as it is pushed past 0 dB
        outGain_.target = V[kLevel] <= -47.9f ? 0.0f : std::pow(10.0f, V[kLevel] / 20.0f);
        conv16_ = V[kConverter] < 0.5f;
        if (conv16_) wetLp_.lowPass(fs_, std::min(20000.0f, 0.45f * fs_), 0.707f);

        // EQ
        eqBands_ = 0;
        const float lo = V[kEqLoF], loA = V[kEqLoA], mf = V[kEqMidF], mw = V[kEqMidW], ma = V[kEqMidA];
        const float hf = V[kEqHiF], ha = V[kEqHiA];
        if (cfg == cfgQuad || cfg == cfgThreeBand)
        {
            eq_[0].lowShelf(fs_, lo, loA); eq_[1].peaking(fs_, mf, mw, ma); eq_[2].highShelf(fs_, hf, ha);
            eqBands_ = 3;
        }
        else if (cfg == cfgFiveBand)
        {
            eq_[0].lowShelf(fs_, lo, loA);
            eq_[1].peaking(fs_, V[kEqLmF], V[kEqLmW], V[kEqLmA]);
            eq_[2].peaking(fs_, mf, mw, ma);
            eq_[3].peaking(fs_, V[kEqHmF], V[kEqHmW], V[kEqHmA]);
            eq_[4].highShelf(fs_, hf, ha);
            eqBands_ = 5;
        }
        if (cfg == cfgGraphic)
        {
            static const float fc[11] = { 16, 32, 62, 126, 250, 500, 1000, 2000, 4000, 8000, 16000 };
            for (int b = 0; b < 11; ++b)
            {
                const float db = clampf(V[kGeq16 + b], -14.0f, 14.0f);
                if (fc[b] < 0.45f * fs_) geq_[b].peaking(fs_, fc[b], 1.0f, db); else geq_[b].setIdentity();
            }
        }

        hasDelay_ = cfg != cfgThreeBand;
        hasReverb_ = !(cfg == cfgGraphic || cfg == cfgFiveBand);

        // delay times (samples)
        const int type = (int)V[kDlType];
        const float mono = maxMonoMs(cfg), st = maxStereoMs(cfg);
        const float lms = clampf(V[kDlLTime], 0.0f, type == 0 ? mono : st);
        const float rms = clampf(V[kDlRTime], 0.0f, st);
        dlT_[0].target = std::max(1.0f, lms * 0.001f * fs_);
        dlT_[1].target = std::max(1.0f, rms * 0.001f * fs_);
        dlG_[0] = V[kDlLFb] / 100.0f;
        dlG_[1] = V[kDlRFb] / 100.0f;
        // multi tap: cumulative times, never past 1500 ms
        float acc = 0.0f;
        mtFbMaster_ = V[kMtFeedback] / 100.0f;
        for (int t = 0; t < 8; ++t)
        {
            const int b = kMt1Time + 4 * t;
            acc = std::min(1500.0f, acc + clampf(V[b], 0.0f, 1500.0f));
            mtTT_[t] = std::max(1.0f, acc * 0.001f * fs_);
            const float vol = V[b + 1] / 99.0f, pan = clampf(V[b + 2], -99.0f, 99.0f) / 99.0f;
            mtGL_[t] = vol * std::sqrt(0.5f * (1.0f - pan));
            mtGR_[t] = vol * std::sqrt(0.5f * (1.0f + pan));
            mtFbT_[t] = V[b + 3] / 100.0f;
        }

        // pitch
        lfoInc_ = lfoHz(V[kPtSpeed]) / fs_;
        detRatio_ = std::pow(2.0f, V[kPtDetune] / 1200.0f);
        // rotor
        rotorFast_ = V[kRtSpeed] >= 0.5f;
        rotorMotor_ = V[kRtMotor] >= 0.5f;
        rotSep_ = V[kRtSeparation] / 99.0f;
        hornGain_ = std::pow(10.0f, V[kRtHiLevel] / 20.0f);
        rotXA_ = onePoleCoef(800.0f, fs_);
        chHpA_ = onePoleCoef(150.0f, fs_);   // chorus / flange wet high-pass
        // ring
        ringInc_ = clampf(V[kRgShift], 1.0f, 300.0f) / fs_;
        // resonators: 00 = C3
        const float rt = 0.05f * std::pow(80.0f, V[kRsDecay] / 99.0f);   // 0.05..4 s
        for (int k = 0; k < 5; ++k)
        {
            const float hz = 130.8128f * std::pow(2.0f, clampf(V[kRsTune1 + k], -24.0f, 36.0f) / 12.0f);
            resNT_[k] = clampf(fs_ / hz, 2.0f, 4000.0f);
            resG_[k] = std::pow(10.0f, -3.0f * resNT_[k] / (rt * fs_));
        }
        resDampA_ = onePoleCoef(6000.0f, fs_);
        // pan / tremolo
        panInc_ = lfoHz(V[kPnSpeed]) / fs_;
        panDepth_ = V[kPnDepth] / 99.0f;

        // reverb
        rev_.set((int)V[kRvType], cfg == cfgThreeBand, V[kRvDecay], V[kRvDiffusion], V[kRvDensity], V[kRvLoDecay], V[kRvHiDecay]);
        preT_.target = clampf(V[kRvPreDelay], 0.0f, 140.0f) * 0.001f * fs_;
        preMix_ = V[kRvPreMix] / 198.0f;     // 0 = all through the pre-delay, 99 = all undelayed (our reading)
        gateOn_ = V[kRvGate] >= 0.5f;
        gateHoldN_ = (int)((0.01f + 1.5f * V[kRvGateHold] / 99.0f) * fs_);
        const float relS = 0.005f + 1.2f * std::pow(V[kRvGateRelease] / 99.0f, 1.5f);
        gateRelA_ = 1.0f - std::exp(-1.0f / (relS * fs_ * 0.25f));
        gateFloor_ = V[kRvGatedLevel] / 100.0f;

        // levels
        gDirect_.target = levelGain(V[kMxDirect]);
        gMaster_.target = levelGain(V[kMxMaster]);
        gEq_.target = levelGain(V[kMxEq]);
        gPitch_.target = levelGain(V[kMxPitch]);
        gDelay_.target = levelGain(V[kMxDelay]);
        gRev_.target = levelGain(V[kMxReverb]) * 1.5f;   // the tank is normalised quieter than the dry path
        for (Smooth* sm : { &inGain_, &outGain_, &gDirect_, &gMaster_, &gEq_, &gPitch_, &gDelay_, &gRev_, &bypassMix_, &driveMix_ })
            sm->a = smA_;
        dlT_[0].a = dlT_[1].a = preT_.a = timeA_;
        fadeStep_ = 1.0f / (0.012f * fs_);

        // BENT
        const bool bend = V[kBend] >= 0.5f;
        clockHold_ = bend ? 1 + (int)(V[kBClock] / 100.0f * 15.0f) : 1;
        bits_ = bend ? 16.0f - 12.0f * V[kBBits] / 100.0f : 16.0f;
        bitSteps_ = std::pow(2.0f, bits_ - 1.0f);
        envA_ = 1.0f - std::exp(-1.0f / (0.25f * fs_));
        scramble_ = bend ? V[kBScramble] / 100.0f : 0.0f;
        leak_ = bend ? 0.9f * V[kBLeak] / 100.0f : 0.0f;
        drift_ = bend ? V[kBDrift] / 100.0f : 0.0f;
        overload_ = bend ? V[kBOverload] / 100.0f : 0.0f;
        const int chip = (int)V[kBChip];
        swapA_ = chip == 1 ? 13 : 9;
        swapB_ = chip == 1 ? 15 : (chip == 2 ? 15 : 12);
    }

    void snapAll()
    {
        for (Smooth* sm : { &inGain_, &outGain_, &gDirect_, &gMaster_, &gEq_, &gPitch_, &gDelay_, &gRev_, &bypassMix_, &driveMix_, &dlT_[0], &dlT_[1], &preT_ })
            sm->snap(sm->target);
    }

    void clearSections()
    {
        for (auto& d : dly_) d.clear();
        mtap_.clear();
        for (auto& d : pch_) d.clear();
        pre_.clear();
        rev_.clear();
        for (auto& b : eq_) b.clear();
        for (auto& b : geq_) b.clear();
        for (auto& d : rot_) d.clear();
        for (auto& d : res_) d.clear();
        for (auto& o : rotX_) o.clear();
        for (auto& o : resDamp_) o.clear();
        for (auto& o : chHp_) o.clear();
        for (auto& o : hilbState_) o = 0.0f;
        for (auto& p : phaser_) p = 0.0f;
        hilbPrev_ = 0.0f; detPh_ = 0.0f;
        for (int k = 0; k < 5; ++k) resN_[k] = resNT_[k];
        for (int t = 0; t < 8; ++t) mtT_[t] = mtTT_[t];
        pchFb_[0] = pchFb_[1] = 0.0f;
        lastRevL_ = lastRevR_ = 0.0f;
    }

    // ------------------------------------------------------------------------------------------------------------
    // PITCH: chorus, flange, detune, phase shifter
    void pitch(float il, float ir, float& ol, float& orr, bool bend)
    {
        using namespace qdp;
        const float* V = s_.v;
        const int mode = (int)V[kPtMode];
        const float depth = V[kPtDepth] / 99.0f;
        const bool square = V[kPtWave] >= 0.5f;

        // trigger flange: an onset restarts the sweep at the top of its cycle
        if (V[kPtTrigger] >= 0.5f && (mode == 2 || mode == 3))
        {
            const float e = trigEnv_.process(0.5f * (il + ir), 0.05f, 0.0005f);
            if (trigArmed_ && e > 0.08f) { lfoPh_ = 0.5f; trigArmed_ = false; }
            if (e < 0.02f) trigArmed_ = true;
        }
        float inc = lfoInc_;
        if (bend && drift_ > 0.0f) inc *= 1.0f + drift_ * 0.5f * driftL_;
        lfoPh_ += inc;
        if (lfoPh_ >= 1.0f) lfoPh_ -= 1.0f;
        const float w0 = square ? squareWave(lfoPh_) : triWave(lfoPh_);
        const float w1 = square ? squareWave(lfoPh_ + 0.5f) : triWave(lfoPh_ + 0.5f);
        const float ms = 0.001f * fs_;
        float dbend = 0.0f;
        if (bend && drift_ > 0.0f) dbend = drift_ * 2.0f * ms * driftR_;

        switch (mode)
        {
            case 0: case 1:   // chorus: 4..24 ms, depth up to +-8 ms
            {
                const float base = 12.0f * ms, dep = 8.0f * ms * depth;
                const float fb = V[kPtFeedback] / 100.0f * 0.85f;
                const float inM = 0.5f * (il + ir);
                pch_[0].write(flush(inM + fb * pchFb_[0]));
                const float a = pch_[0].tapf(base + dep * w0 + dbend);
                if (mode == 0) { pchFb_[0] = a; ol = orr = a; }
                else
                {
                    const float b = pch_[0].tapf(base + dep * w1 - dbend);
                    pchFb_[0] = 0.5f * (a + b);
                    ol = a; orr = b;
                }
                break;
            }
            case 2: case 3:   // flange: 0.3..10 ms sweep, strong feedback
            {
                const float lo = 0.3f * ms, span = 9.7f * ms * depth;
                const float fb = V[kPtFeedback] / 100.0f * 0.92f;
                const float inM = 0.5f * (il + ir);
                const float u0 = 0.5f * (w0 + 1.0f), u1 = 0.5f * (w1 + 1.0f);
                pch_[0].write(flush(softClip(inM + fb * pchFb_[0])));
                const float a = pch_[0].tapf(lo + span * u0 * u0 + dbend);
                if (mode == 2) { pchFb_[0] = a; ol = orr = a; }
                else
                {
                    pch_[1].write(flush(softClip(inM + fb * pchFb_[1])));
                    const float b = pch_[1].tapf(lo + span * u1 * u1 - dbend);
                    pchFb_[0] = a; pchFb_[1] = b;
                    ol = a; orr = b;
                }
                break;
            }
            case 4:           // pitch detune: two crossfaded taps sliding through a 40 ms window
            {
                const float inM = 0.5f * (il + ir);
                pch_[0].write(inM);
                const float win = 40.0f * ms;
                detPh_ += (1.0f - detRatio_) / win;
                detPh_ -= std::floor(detPh_);
                const float p2 = detPh_ + 0.5f - std::floor(detPh_ + 0.5f);
                const float sw = sinCycles(0.5f * detPh_);
                const float g1 = sw * sw, g2 = 1.0f - g1;   // sin^2 / cos^2: constant gain through the crossfade
                const float a = pch_[0].tapf(2.0f + detPh_ * win) * g1 + pch_[0].tapf(2.0f + p2 * win) * g2;
                ol = orr = a;
                break;
            }
            default:          // phase shifter: six first-order allpasses swept 160 Hz .. 4 kHz
            {
                const float inM = 0.5f * (il + ir);
                if (--phaserCount_ <= 0)   // the sweep coefficient is refreshed every 16 samples (no per-sample tan)
                {
                    phaserCount_ = 16;
                    const float u = 0.5f * (triWave(lfoPh_) + 1.0f);
                    const float hz = 160.0f * std::pow(25.0f, 0.15f + 0.85f * u * depth);
                    const float t = std::tan(kPi * clampf(hz, 20.0f, 0.4f * fs_) / fs_);
                    phaserC_ = (t - 1.0f) / (t + 1.0f);
                }
                const float c = phaserC_;
                float y = inM;
                for (int k = 0; k < 6; ++k)
                {
                    const float out = c * y + phaser_[k];
                    phaser_[k] = flush(y - c * out);
                    y = out;
                }
                ol = orr = y;
                break;
            }
        }
        // chorus / flange: the wet is kept out of the bass (2-pole high-pass), so the two sides' different tap
        // lengths do not comb the dry low end differently and pull kicks to one side (0.2.1; ours, not the unit's)
        if (mode <= 3)
        {
            ol -= chHp_[0].process(ol, chHpA_); ol -= chHp_[1].process(ol, chHpA_);
            orr -= chHp_[2].process(orr, chHpA_); orr -= chHp_[3].process(orr, chHpA_);
        }
    }

    // REVERB CHORUS (3 BAND EQ>REVERB only): the stereo chorus on the reverb's output
    void reverbChorus(float& l, float& r)
    {
        const float* V = s_.v;
        lfoPh_ += lfoInc_;
        if (lfoPh_ >= 1.0f) lfoPh_ -= 1.0f;
        const float ms = 0.001f * fs_;
        const float dep = 6.0f * ms * V[qdp::kPtDepth] / 99.0f;
        pch_[0].write(l); pch_[1].write(r);
        l = pch_[0].tapf(10.0f * ms + dep * triWave(lfoPh_));
        r = pch_[1].tapf(10.0f * ms + dep * triWave(lfoPh_ + 0.5f));
    }

    // ROTOR: horn and drum, crossover at 800 Hz, Doppler + level wobble, accelerating motors
    void rotor(float x, float& ol, float& orr)
    {
        const float low = rotX_[0].process(x, rotXA_);
        const float high = x - low;
        // speeds (Hz): slow / fast, the horn spins up faster than the drum
        const float hornT = rotorMotor_ ? (rotorFast_ ? 6.8f : 0.83f) : 0.0f;
        const float drumT = rotorMotor_ ? (rotorFast_ ? 5.9f : 0.70f) : 0.0f;
        hornHz_ += (hornT - hornHz_) * (1.0f / (0.8f * fs_));
        drumHz_ += (drumT - drumHz_) * (1.0f / (3.5f * fs_));
        hornPh_ += hornHz_ / fs_; if (hornPh_ >= 1.0f) hornPh_ -= 1.0f;
        drumPh_ += drumHz_ / fs_; if (drumPh_ >= 1.0f) drumPh_ -= 1.0f;
        const float ms = 0.001f * fs_;
        const float off = 0.25f * rotSep_;     // second mic: 0 .. 90 degrees round the cabinet
        rot_[0].write(high); rot_[1].write(low);
        float hl = rot_[0].tapf(1.0f + 0.35f * ms * (1.0f + sinCycles(hornPh_)));
        float hr = rot_[0].tapf(1.0f + 0.35f * ms * (1.0f + sinCycles(hornPh_ + off)));
        hl *= hornGain_ * (0.72f + 0.28f * cosCycles(hornPh_));
        hr *= hornGain_ * (0.72f + 0.28f * cosCycles(hornPh_ + off));
        float dlw = rot_[1].tapf(1.0f + 0.12f * ms * (1.0f + sinCycles(drumPh_)));
        float drw = rot_[1].tapf(1.0f + 0.12f * ms * (1.0f + sinCycles(drumPh_ + off)));
        dlw *= 0.82f + 0.18f * cosCycles(drumPh_);
        drw *= 0.82f + 0.18f * cosCycles(drumPh_ + off);
        ol = hl + dlw;
        orr = hr + drw;
    }

    // RING MOD (Plus): a frequency shifter. Hilbert pair (two chains of four allpasses), quadrature oscillator.
    void ring(float x, float& down, float& up)
    {
        static const float ca[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static const float cb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        // each section: y[n] = c^2 (x[n] + y[n-2]) - x[n-2]   (90-degree pair after O. Niemitalo's published design)
        float a = x, b = x;
        for (int k = 0; k < 4; ++k)
        {
            float* h = &hilbState_[k * 4];
            const float ya = ca[k] * ca[k] * (a + h[3]) - h[1];
            h[1] = h[0]; h[0] = a; h[3] = h[2]; h[2] = flush(ya); a = ya;
            float* g = &hilbState_[16 + k * 4];
            const float yb = cb[k] * cb[k] * (b + g[3]) - g[1];
            g[1] = g[0]; g[0] = b; g[3] = g[2]; g[2] = flush(yb); b = yb;
        }
        const float i = a, q = hilbPrev_;
        hilbPrev_ = b;
        ringPh_ += ringInc_; if (ringPh_ >= 1.0f) ringPh_ -= 1.0f;
        const float c = cosCycles(ringPh_), s = sinCycles(ringPh_);
        up = i * c + q * s;     // checked: 1 kHz in, 100 Hz shift -> up 1100 Hz, down 900 Hz
        down = i * c - q * s;
    }

    // RESONATORS (Plus): five tuned feedback combs, damped, spread across the stereo field
    void resonators(float x, float& ol, float& orr)
    {
        static const float pan[5] = { -0.8f, -0.4f, 0.0f, 0.4f, 0.8f };
        ol = orr = 0.0f;
        for (int k = 0; k < 5; ++k)
        {
            resN_[k] += glideA_ * (resNT_[k] - resN_[k]);
            const float y = res_[k].tapf(resN_[k]);
            const float d = resDamp_[k].process(y, resDampA_);
            res_[k].write(flush(0.25f * x + resG_[k] * d));
            ol += y * (0.5f - 0.5f * pan[k]);
            orr += y * (0.5f + 0.5f * pan[k]);
        }
        ol *= 0.9f; orr *= 0.9f;
    }

    // DELAY: mono, stereo, ping pong, multi tap
    void delay(float il, float ir, float& ol, float& orr, bool bend)
    {
        using namespace qdp;
        const int type = (int)s_.v[kDlType];
        float tL = dlT_[0].next(), tR = dlT_[1].next();
        if (bend && drift_ > 0.0f)
        {
            driftL_ = driftL_ * 0.99995f + 0.003f * rng_.next();   // a slow random walk, pulled back to centre
            driftR_ = driftR_ * 0.99995f + 0.003f * rng_.next();
            driftL_ = clampf(driftL_, -1.0f, 1.0f); driftR_ = clampf(driftR_, -1.0f, 1.0f);
            tL *= 1.0f + 0.03f * drift_ * driftL_;
            tR *= 1.0f + 0.03f * drift_ * driftR_;
        }
        auto rd = [&](const Delay& d, float t) -> float {
            const float a = d.tapf(t);
            if (bend && scramble_ > 0.0f) return a + scramble_ * (d.tapScrambled((int)t, swapA_, swapB_) - a);
            return a;
        };
        switch (type)
        {
            case 0:   // mono
            {
                const float m = 0.5f * (il + ir);
                const float y = rd(dly_[0], tL);
                dly_[0].write(flush(softClip(m + dlG_[0] * y)));
                ol = orr = y;
                break;
            }
            case 1:   // stereo: two independent lines
            {
                const float a = rd(dly_[0], tL), b = rd(dly_[1], tR);
                dly_[0].write(flush(softClip(il + dlG_[0] * a)));
                dly_[1].write(flush(softClip(ir + dlG_[1] * b)));
                ol = a; orr = b;
                break;
            }
            case 2:   // ping pong: the input enters left, every repeat crosses sides
            {
                const float m = 0.5f * (il + ir);
                const float a = rd(dly_[0], tL), b = rd(dly_[1], tL);
                dly_[0].write(flush(softClip(m + dlG_[0] * b)));
                dly_[1].write(flush(softClip(dlG_[0] * a + 0.0f)));
                ol = a; orr = b;
                break;
            }
            default:  // multi tap (Plus): 8 taps after each other, own volume, pan and feedback
            {
                const float m = 0.5f * (il + ir);
                float fbSum = 0.0f;
                ol = orr = 0.0f;
                for (int t = 0; t < 8; ++t)
                {
                    mtT_[t] += glideA_ * (mtTT_[t] - mtT_[t]);
                    const float y = mtap_.tapf(mtT_[t]);
                    ol += mtGL_[t] * y; orr += mtGR_[t] * y;
                    fbSum += mtFbT_[t] * y;
                }
                mtap_.write(flush(softClip(m + mtFbMaster_ * fbSum * 0.5f)));
                break;
            }
        }
    }

    // REVERB: pre-delay with its mix, the tank, the gate
    void reverb(float x, float& ol, float& orr)
    {
        pre_.write(x);
        const float pd = pre_.tapf(std::max(1.0f, preT_.next()));
        const float in = pd * (1.0f - preMix_) + x * preMix_;
        rev_.process(in, ol, orr);
        if (gateOn_)
        {
            const float e = gateEnv_.process(x, 0.2f, 0.0008f);
            if (e > 0.03f) { gateHold_ = gateHoldN_; gateGain_ += 0.05f * (1.0f - gateGain_); }
            else if (gateHold_ > 0) --gateHold_;
            else gateGain_ += gateRelA_ * (gateFloor_ - gateGain_);
            ol *= gateGain_; orr *= gateGain_;
        }
    }

    // Plus: auto pan / tremolo on the post-EQ direct signal
    void panTrem(float& l, float& r, bool panning)
    {
        panPh_ += panInc_; if (panPh_ >= 1.0f) panPh_ -= 1.0f;
        const float w = sinCycles(panPh_);
        if (panning)
        {
            const float p = panDepth_ * w;              // equal-power pan of the mono sum: centre = 1 / 1
            const float m = 0.5f * (l + r);
            l = m * 1.41421356f * cosCycles(0.125f * (p + 1.0f));
            r = m * 1.41421356f * sinCycles(0.125f * (p + 1.0f));
        }
        else
        {
            const float g = 1.0f - panDepth_ * 0.5f * (1.0f + w);
            l *= g; r *= g;
        }
    }

    float q16(float x) const { return std::round(x * 32767.0f) * (1.0f / 32767.0f); }

    // BENT output stage: clock (sample-and-hold), bits, overload
    // the converter's rails: untouched below -1 dBFS, then a soft knee that never passes 0 dBFS (programs whose
    // rotor AM or stacked echoes peak over full scale bend here instead of clipping on the MPC's bus)
    static float ceiling(float x)
    {
        constexpr float k = 0.891f;
        const float a = std::fabs(x);
        if (a <= k) return x;
        const float t = (a - k) / (1.0f - k);
        const float y = k + (1.0f - k) * t / (1.0f + t);
        return x < 0.0f ? -y : y;
    }

    void bentOut(float& l, float& r)
    {
        if (clockHold_ > 1)
        {
            if (holdCount_ <= 0) { holdL_ = l; holdR_ = r; holdCount_ = clockHold_; }
            --holdCount_;
            l = holdL_; r = holdR_;
        }
        if (bits_ < 15.99f)
        {
            const float steps = bitSteps_;
            l = std::round(l * steps) / steps; r = std::round(r * steps) / steps;
        }
        if (overload_ > 0.0f)
        {
            // the DAC reference pulled down: driven into its rails, then levelled back to what went in (slow
            // envelope ratio, so the crunch changes the tone, not the loudness)
            const float g = 1.0f + 10.0f * overload_;
            const float inLev = std::fabs(l) + std::fabs(r);
            l = clampf(l * g, -0.7f, 0.7f);
            r = clampf(r * g, -0.7f, 0.7f);
            envIn_ = flush(envIn_ + envA_ * (inLev - envIn_));
            envOut_ = flush(envOut_ + envA_ * (std::fabs(l) + std::fabs(r) - envOut_));
            const float mk = envOut_ > 1e-6f ? clampf(envIn_ / envOut_, 0.05f, 1.0f) : 1.0f;
            l *= mk; r *= mk;
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    Settings s_;
    float fs_ = 48000.0f;
    int activeCfg_ = 0;
    bool first_ = true;
    float fade_ = 1.0f, fadeStep_ = 0.001f;
    int fadeDir_ = 0;
    float smA_ = 0.01f, timeA_ = 0.001f;

    Smooth inGain_, outGain_, gDirect_, gMaster_, gEq_, gPitch_, gDelay_, gRev_, bypassMix_, driveMix_;
    bool conv16_ = true;
    Biquad wetLp_;

    Biquad eq_[5];
    Biquad geq_[11];
    int eqBands_ = 3;
    bool hasDelay_ = true, hasReverb_ = true;

    // pitch
    Delay pch_[2];
    float pchFb_[2] = { 0, 0 };
    float lfoPh_ = 0.0f, lfoInc_ = 0.0f, detPh_ = 0.0f, detRatio_ = 1.0f;
    float phaser_[6] = {};
    float phaserC_ = 0.0f;
    int phaserCount_ = 0;
    Env trigEnv_;
    bool trigArmed_ = true;
    OnePole chHp_[4];          // chorus / flange wet high-pass: L stage 1, 2, R stage 1, 2
    float chHpA_ = 0.02f;

    // rotor
    Delay rot_[2];
    OnePole rotX_[2];
    float rotXA_ = 0.1f, hornPh_ = 0.0f, drumPh_ = 0.25f, hornHz_ = 0.0f, drumHz_ = 0.0f, rotSep_ = 0.8f, hornGain_ = 1.0f;
    bool rotorFast_ = true, rotorMotor_ = true;

    // ring
    float hilbState_[32] = {}, hilbPrev_ = 0.0f, ringPh_ = 0.0f, ringInc_ = 0.0f;

    // resonators
    Delay res_[5];
    OnePole resDamp_[5];
    float resNT_[5] = { 100, 100, 100, 100, 100 }, glideA_ = 0.001f;
    float resN_[5] = { 100, 100, 100, 100, 100 }, resG_[5] = {}, resDampA_ = 0.5f;

    // pan / tremolo
    float panPh_ = 0.0f, panInc_ = 0.0f, panDepth_ = 0.0f;

    // delay
    Delay dly_[2];
    Smooth dlT_[2];
    float dlG_[2] = { 0, 0 };
    Delay mtap_;
    float mtT_[8] = { 1, 1, 1, 1, 1, 1, 1, 1 }, mtTT_[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    float mtGL_[8] = {}, mtGR_[8] = {}, mtFbT_[8] = {}, mtFbMaster_ = 0.0f;

    // reverb
    Reverb rev_;
    Delay pre_;
    Smooth preT_;
    float preMix_ = 0.0f;
    bool gateOn_ = false;
    Env gateEnv_;
    float gateGain_ = 1.0f, gateRelA_ = 0.001f, gateFloor_ = 0.0f;
    int gateHold_ = 0, gateHoldN_ = 0;
    float lastRevL_ = 0.0f, lastRevR_ = 0.0f;

    // BENT
    int clockHold_ = 1, holdCount_ = 0;
    float holdL_ = 0.0f, holdR_ = 0.0f;
    float bitSteps_ = 32768.0f, envA_ = 0.0001f, envIn_ = 0.0f, envOut_ = 0.0f;
    float bits_ = 16.0f, scramble_ = 0.0f, leak_ = 0.0f, drift_ = 0.0f, overload_ = 0.0f;
    float driftL_ = 0.0f, driftR_ = 0.0f;
    int swapA_ = 9, swapB_ = 12;
    Rng rng_;
};

}  // namespace qdd
