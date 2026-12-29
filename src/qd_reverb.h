// qd_reverb.h - Quad Dreamz reverbs: PLATE, ROOM, CHAMBER, HALL (an allpass loop) and REVERSE (a rising tap bank).
//
// SPDX-License-Identifier: MIT
//
// The 1989 unit's hardware was designed by Keith Barr, and its reverbs are built the way he described his own
// reverbs for years afterwards (Spin Semiconductor application notes, his forum posts): the input is smeared by a
// short chain of allpass filters (DIFFUSION), then injected into ONE big loop made of several stages, each stage an
// allpass or two (DENSITY) and a plain delay, with a little gain and damping in every stage; the outputs are taps
// taken from the delays. This file is our own code written from that published structure (no code copied). The
// lengths, gains and damping curves are ours, tuned by ear and by measurement to the ranges in the unit's manual
// (DECAY 00-99, DIFFUSION 1-9, DENSITY 1-9, LOW / HIGH FREQUENCY DECAY -00..-60).
//
// Type sets the size of the loop, the build-up of the opening and the colour. "2" (the 3 BAND EQ>REVERB configuration,
// where the unit has more DSP time for the reverb) adds a third allpass to every stage: a denser, smoother tail.
//
// Tuning:       DECAY -> RT60 comes from a per-type table measured on captures of a real unit (see rt60()). The
//               reverb output goes through a fixed one-pole low-pass (the unit's static tone, -5 dB at 4 kHz, -10 dB at
//               8 kHz); HIGH FREQUENCY DECAY 0 leaves the loop open (no damping), as the unit does.
//
// Signal flow:  in (mono) -> [build-up bank: ROOM / CHAMBER / HALL only, a short run of taps with rising gains that
//               makes the reverb swell in instead of starting with discrete echoes] -> 4 input allpasses (Diffusion)
//               -> + loop stage 0 -> stage 1 -> stage 2 (+ in, inverted) -> stage 3 -> back to stage 0.
//               stage = [allpass (mod) -> allpass -> (allpass) -> delay -> HF damp -> LF damp -> gain].
//               L / R = signed taps from the four delays -> tone low-pass.
// REVERSE:      in -> 2 allpasses -> 1.3 s line -> 24 taps whose gains rise with age, cut at REVERSE TIME
//               -> 2 allpasses (Density) per side.

#pragma once

#include "qd_dsp.h"

namespace qdd {

class Reverb
{
public:
    enum Type { Plate, Room, Chamber, Hall, Reverse };

    Reverb()
    {
        // sized for 96 kHz; above that the lengths are clamped by the lines (still stable, a little smaller)
        for (auto& a : inAp_) a.allocate(1024);
        for (int i = 0; i < 4; ++i)
        {
            apA_[i].allocate(4096);
            apB_[i].allocate(2048);
            apC_[i].allocate(1024);
            dl_[i].allocate(16384);
        }
        bld_.allocate(32768);    // build-up bank: up to ~300 ms at 96 kHz
        rev_.allocate(120000);   // reverse: up to 1.2 s at 96 kHz (131072 floats)
        for (auto& a : revAp_) a.allocate(1024);
        for (auto& a : revOutAp_) a.allocate(2048);
    }

    void prepare(float fs)
    {
        fs_ = fs;
        clear();
        update(true);
    }

    void tend(int frames)      // the same lines as clear()
    {
        for (auto& a : inAp_) a.tend(frames);
        for (int i = 0; i < 4; ++i) { apA_[i].tend(frames); apB_[i].tend(frames); apC_[i].tend(frames); dl_[i].tend(frames); }
        bld_.tend(frames);
        rev_.tend(frames);
        for (auto& a : revAp_) a.tend(frames);
        for (auto& a : revOutAp_) a.tend(frames);
    }

    void clear()
    {
        for (auto& a : inAp_) a.clear();
        for (int i = 0; i < 4; ++i) { apA_[i].clear(); apB_[i].clear(); apC_[i].clear(); dl_[i].clear(); hf_[i].clear(); lf_[i].clear(); }
        bld_.clear();
        tone_[0].clear(); tone_[1].clear(); toneShelf_.clear(); toneHi_.clear(); toneTop_.clear();
        rev_.clear();
        for (auto& a : revAp_) a.clear();
        for (auto& a : revOutAp_) a.clear();
        loop_ = 0.0f;
        for (float& p : modPh_) p = 0.0f;
        modPh_[1] = 0.25f; modPh_[2] = 0.5f; modPh_[3] = 0.75f;
    }

    // type 0..4, rich = the "2" variant, decay 0..99, diffusion 1..9, density 1..9, loDecay / hiDecay 0..60
    void set(int type, bool rich, float decay, float diffusion, float density, float loDecay, float hiDecay)
    {
        type = std::max(0, std::min(4, type));
        const bool changed = type != type_ || rich != rich_;
        type_ = type; rich_ = rich;
        decay_ = clampf(decay, 0.0f, 99.0f);
        diff_ = clampf(diffusion, 1.0f, 9.0f);
        dens_ = clampf(density, 1.0f, 9.0f);
        lo_ = clampf(loDecay, 0.0f, 60.0f);
        hi_ = clampf(hiDecay, 0.0f, 60.0f);
        update(changed);
    }

    // RT60 in seconds for a type and DECAY (the loop is tuned so the MEASURED RT60 of the impulse response lands on
    // this). Per-type table at DECAY 0, 10, ... 80, 90, 99, interpolated in log space. Measured points (DECAY 00-80)
    // come from captures of a real unit (Freesound, mansardian, CC BY 4.0; the DIFFUSION of each capture varies, so
    // a dip such as HALL 00 -> 10 is the unit's own). Entries marked "extr." are NOT measured: DECAY 90 and 99 extend
    // the last measured ratio per 10 steps (x1.75 PLATE / ROOM / CHAMBER, x1.27 HALL), capped at 30 s; ROOM 30 / 40,
    // CHAMBER 10-30 and PLATE 00 had no capture and sit on the log-space trend between their neighbours.
    static float rt60(int type, float decay)
    {
        static const float tab[4][11] = {
            //  00      10     20     30     40     50     60     70     80     90 extr.  99 extr.
            { 0.40f, 0.54f, 0.79f, 1.11f, 1.62f, 2.43f, 3.70f, 6.15f, 10.99f, 19.23f, 30.0f },   // PLATE (00 extr.)
            { 0.62f, 0.57f, 0.88f, 1.25f, 1.78f, 2.54f, 3.91f, 6.33f, 11.23f, 19.65f, 30.0f },   // ROOM (30, 40 interp.)
            { 0.59f, 0.72f, 0.88f, 1.07f, 1.30f, 1.95f, 3.00f, 4.86f,  8.58f, 15.02f, 24.8f },   // CHAMBER (10-30 interp.)
            { 0.90f, 0.85f, 0.99f, 1.30f, 1.85f, 2.56f, 3.35f, 4.45f,  5.66f,  7.19f,  8.9f } }; // HALL
        if (type < 0 || type > 3) return 0.0f;
        const float d = clampf(decay, 0.0f, 99.0f);
        const float pos = d < 90.0f ? d * 0.1f : 9.0f + (d - 90.0f) * (1.0f / 9.0f);   // 0 .. 10
        const int i = std::min(9, (int)pos);
        const float f = pos - (float)i;
        return tab[type][i] * std::pow(tab[type][i + 1] / tab[type][i], f);
    }
    // REVERSE TIME in milliseconds
    static float reverseMs(float decay) { return 60.0f + 1140.0f * clampf(decay, 0.0f, 99.0f) / 99.0f; }

    void process(float in, float& outL, float& outR)
    {
        if (type_ == Reverse) { processReverse(in, outL, outR); return; }

        // build-up bank (ROOM / CHAMBER / HALL): the input arrives as a run of taps with rising gains, so the reverb
        // swells in smoothly; the input allpasses then smear the taps into a continuous noise-like rise
        float b = in;
        if (bldN_ > 0)
        {
            bld_.write(in);
            b = 0.0f;
            for (int k = 0; k < bldN_; ++k) b += bldG_[k] * bld_.tap(bldT_[k]);
        }

        // input diffusion
        float x = b;
        for (int i = 0; i < 4; ++i) x = inAp_[i].process(x, gIn_);

        // the loop
        float s = loop_ + x;
        for (int i = 0; i < 4; ++i)
        {
            modPh_[i] += modInc_[i];
            if (modPh_[i] >= 1.0f) modPh_[i] -= 1.0f;
            const float m = (float)lenA_[i] + modDepth_ * sinCycles(modPh_[i]);
            s = apA_[i].processMod(s, gA_, m);
            s = apB_[i].process(s, -gB_);
            if (rich_) s = apC_[i].process(s, gB_);
            dl_[i].write(s);
            s = dl_[i].tap(lenD_[i]);
            s += hfMix_ * (hf_[i].process(s, hfA_) - s);   // HIGH DECAY 0: hfMix_ = 0, an exact bypass
            s = s - loK_ * lf_[i].process(s, lfA_);
            s *= gain_[i];
            if (i == 1) s -= x * 0.6f;   // second injection, inverted: left and right decorrelate from the start
        }
        loop_ = flush(s);

        // output taps
        float l = dl_[0].tap(tapL_[0]) + 0.8f * dl_[2].tap(tapL_[1]) - 0.6f * dl_[1].tap(tapL_[2]) - 0.4f * dl_[3].tap(tapL_[3]);
        float r = dl_[1].tap(tapR_[0]) + 0.8f * dl_[3].tap(tapR_[1]) - 0.6f * dl_[0].tap(tapR_[2]) - 0.4f * dl_[2].tap(tapR_[3]);
        // the unit's static tone (fixed, in both converter modes): one-pole low-pass + a broad cut around 4.5 kHz + a small high shelf + a 14 kHz low-pass
        if (lateG_ > 0.0f)   // HALL: a second, later set of taps fills the gap before the loop comes round
        {
            l += lateG_ * (dl_[0].tap(lateL_[0]) + 0.8f * dl_[2].tap(lateL_[1]) - 0.6f * dl_[1].tap(lateL_[2]) - 0.4f * dl_[3].tap(lateL_[3]));
            r += lateG_ * (dl_[1].tap(lateR_[0]) + 0.8f * dl_[3].tap(lateR_[1]) - 0.6f * dl_[0].tap(lateR_[2]) - 0.4f * dl_[2].tap(lateR_[3]));
        }
        outL = toneTop_.process(toneHi_.process(toneShelf_.process(tone_[0].process(outScale_ * l, toneA_), 0), 0), 0);
        outR = toneTop_.process(toneHi_.process(toneShelf_.process(tone_[1].process(outScale_ * r, toneA_), 1), 1), 1);
    }

private:
    void update(bool lengthsToo)
    {
        const float sr = fs_ / 48000.0f;
        static const float size[4] = { 0.56f, 0.40f, 0.68f, 1.0f };
        static const int baseA[4] = { 1129, 1381, 1291, 1499 };
        static const int baseB[4] = { 563, 761, 659, 701 };
        static const int baseC[4] = { 353, 431, 389, 467 };
        static const int baseD[4] = { 7151, 6029, 6781, 5113 };
        static const int baseIn[4] = { 142, 107, 379, 277 };
        if (type_ == Reverse)
        {
            const float T = reverseMs(decay_) * 0.001f * fs_;
            const int maxD = rev_.maxDelay() - 2;
            uint32_t seed = 0x51ED27u;
            for (int k = 0; k < kRevTaps; ++k)
            {
                seed = seed * 1664525u + 1013904223u;
                const float jl = ((float)(seed >> 8) / 16777216.0f - 0.5f) * 0.06f;
                seed = seed * 1664525u + 1013904223u;
                const float jr = ((float)(seed >> 8) / 16777216.0f - 0.5f) * 0.06f;
                const float pos = ((float)k + 0.5f) / (float)kRevTaps;
                revTapL_[k] = std::max(1, std::min(maxD, (int)(T * (pos + jl / (float)kRevTaps * 8.0f))));
                revTapR_[k] = std::max(1, std::min(maxD, (int)(T * (pos + jr / (float)kRevTaps * 8.0f))));
                revG_[k] = std::pow(pos, 1.6f);
            }
            float sum = 0.0f;
            for (int k = 0; k < kRevTaps; ++k) sum += revG_[k] * revG_[k];
            const float norm = 0.55f / std::sqrt(sum);
            for (int k = 0; k < kRevTaps; ++k) revG_[k] *= norm;
            for (int i = 0; i < 2; ++i) revAp_[i].setLength((int)((float)baseIn[i] * sr));
            revOutAp_[0].setLength((int)(331.0f * sr)); revOutAp_[1].setLength((int)(467.0f * sr));
            revOutAp_[2].setLength((int)(389.0f * sr)); revOutAp_[3].setLength((int)(521.0f * sr));
            gDensRev_ = 0.25f + 0.05f * dens_;
            gInRev_ = 0.30f + 0.055f * diff_;
            return;
        }
        const float sz = size[type_];
        if (lengthsToo)
        {
            for (int i = 0; i < 4; ++i)
            {
                inAp_[i].setLength(std::max(1, (int)((float)baseIn[i] * sr * (0.6f + 0.4f * sz))));
                lenA_[i] = std::max(8, (int)((float)baseA[i] * sr * sz));
                lenA_[i] = std::min(lenA_[i], apA_[i].line().maxDelay() - 40);
                apB_[i].setLength((int)((float)baseB[i] * sr * sz));
                apC_[i].setLength((int)((float)baseC[i] * sr * sz));
                lenD_[i] = std::max(16, std::min((int)((float)baseD[i] * sr * sz), dl_[i].maxDelay()));
                // output taps at fixed fractions of the delays; kTapScale pulls them earlier (a shorter first arrival
                // and a faster build-up, as measured on the unit's ROOM / CHAMBER / HALL)
                static const float kTapScale[4] = { 1.0f, 0.62f, 1.25f, 0.3f };
                const float ts = kTapScale[type_];
                tapL_[i] = std::max(1, (int)((float)lenD_[i] * (0.31f + 0.13f * (float)i) * ts));
                tapR_[i] = std::max(1, (int)((float)lenD_[(i + 1) & 3] * (0.27f + 0.15f * (float)i) * ts));
                tapR_[i] = std::min(tapR_[i], lenD_[i]);
                static const float kLateScale[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
                lateL_[i] = std::max(1, (int)((float)lenD_[i] * (0.31f + 0.13f * (float)i) * kLateScale[type_]));
                lateR_[i] = std::max(1, std::min(lenD_[i], (int)((float)lenD_[(i + 1) & 3] * (0.27f + 0.15f * (float)i) * kLateScale[type_])));
            }
            // build-up bank per type: taps spread over [t0, t1] ms, gain rising as u^pw (u = 0..1 across the span),
            // random signs, normalised to unit energy. CHAMBER / HALL have none (the loop taps alone build up as fast as the unit).
            struct Build { float t0, t1, pw, fl; int n; uint32_t seed; };   // fl = gain floor at the start; seed = tap layout
            static const Build build[4] = { { 0.0f, 62.0f, 1.0f, 0.35f, 20, 0x2BF15DAu },    // PLATE: a short swell (the unit peaks ~80 ms)
                                            { 20.0f, 150.0f, 1.5f, 0.05f, 32, 0x26418DBu },  // ROOM: swells in, peak ~170 ms
                                            { 0.0f, 0.0f, 1.0f, 0.05f, 0, 1u },      // CHAMBER
                                            { 0.0f, 0.0f, 1.0f, 0.05f, 0, 1u } };    // HALL
            const Build& bd = build[type_];
            bldN_ = bd.n;
            uint32_t seed = bd.seed;
            float sum = 0.0f, sq = 0.0f;
            for (int k = 0; k < bd.n; ++k)
            {
                seed = seed * 1664525u + 1013904223u;
                const float jit = ((float)(seed >> 8) / 16777216.0f - 0.5f) * 0.9f;   // stratified jitter, +-0.45 slot
                const float u = clampf(((float)k + 0.5f + jit) / (float)bd.n, 0.0f, 1.0f);
                bldT_[k] = std::max(1, std::min(bld_.maxDelay(), (int)((bd.t0 + (bd.t1 - bd.t0) * u) * 0.001f * fs_)));
                bldG_[k] = std::pow(bd.fl + (1.0f - bd.fl) * u, bd.pw);
                sq += bldG_[k] * bldG_[k];
            }
            // signs: random, but steered so the taps sum to about their RMS (flat gain at low frequencies; pure
            // random signs would cancel the lows and leave a comb)
            const float target = std::sqrt(std::max(sq, 1e-6f));
            for (int k = 0; k < bd.n; ++k)
            {
                seed = seed * 1664525u + 1013904223u;
                const bool rnd = (seed & 0x30000u) == 0;   // 1 in 4 random
                const bool pos = rnd ? ((seed & 0x40000u) != 0) : (sum <= target * (float)(k + 1) / (float)bd.n);
                if (!pos) bldG_[k] = -bldG_[k];
                sum += bldG_[k];
            }
            for (int k = 0; k < bd.n; ++k) bldG_[k] /= std::sqrt(std::max(sum, 1e-6f));
            modDepth_ = (type_ == Plate ? 6.0f : 9.0f) * sr;
            static const float rates[4] = { 0.61f, 0.79f, 0.53f, 0.97f };
            for (int i = 0; i < 4; ++i) modInc_[i] = rates[i] / fs_;
        }
        gIn_ = 0.30f + 0.055f * diff_;
        gA_ = 0.35f + 0.045f * dens_;
        gB_ = 0.85f * gA_;
        // loop gain: one pass through all four stages is (almost exactly) the sum of the delay and allpass lengths
        // (an allpass of length N delays the energy of a signal by N on average), so a pass of T seconds must lose
        // 60 * T / RT60 dB. kLoopCal absorbs the small extra loss that the damping and the modulated allpass cause.
        static const float kLoopCal[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        const float rt = rt60(type_, decay_);
        for (int i = 0; i < 4; ++i)
        {
            const float L = (float)(lenA_[i] + lenD_[i] + (int)((float)baseB[i] * sr * sz) + (rich_ ? (int)((float)baseC[i] * sr * sz) : 0));
            gain_[i] = std::min(0.99995f, std::pow(10.0f, -3.0f * L * kLoopCal[type_] / (rt * fs_)));
        }
        // HIGH FREQUENCY DECAY: in-loop low-pass, 0 = open (the unit does not damp at 0), -60 = dark. Colour per type.
        // Above ~12 the curve is the per-type one; below that it opens smoothly to fully open at 0.
        static const float typeTop[4] = { 15000.0f, 11000.0f, 7500.0f, 9500.0f };
        const float open = std::min(20000.0f, 0.45f * fs_);
        const float fcType = typeTop[type_] * std::pow(0.07f, hi_ / 60.0f);
        const float w = clampf(1.0f - hi_ * (1.0f / 12.0f), 0.0f, 1.0f);
        const float fc = fcType * std::pow(open / typeTop[type_], w);
        hfA_ = onePoleCoef(fc, fs_);
        hfMix_ = clampf(hi_ * (1.0f / 3.0f), 0.0f, 1.0f);
        static const float kLateG[4] = { 0.0f, 0.0f, 0.0f, 0.7f };
        lateG_ = kLateG[type_];
        toneA_ = onePoleCoef(2200.0f, fs_);
        toneShelf_.peaking(fs_, 4500.0f, 2.5f, -1.2f);
        toneHi_.highShelf(fs_, 3000.0f, -1.4f);
        toneTop_.lowPass(fs_, std::min(16000.0f, 0.4f * fs_), 0.707f);   // the unit falls steeply at the top
        // LOW FREQUENCY DECAY: remove part of the lows on every pass
        lfA_ = onePoleCoef(220.0f, fs_);
        loK_ = 0.55f * lo_ / 60.0f;
        outScale_ = 0.42f;
    }

    void processReverse(float in, float& outL, float& outR)
    {
        float x = in;
        for (int i = 0; i < 2; ++i) x = revAp_[i].process(x, gInRev_);
        rev_.write(x);
        float l = 0.0f, r = 0.0f;
        for (int k = 0; k < kRevTaps; ++k) { l += revG_[k] * rev_.tap(revTapL_[k]); r += revG_[k] * rev_.tap(revTapR_[k]); }
        l = revOutAp_[0].process(revOutAp_[1].process(l, gDensRev_), gDensRev_);
        r = revOutAp_[2].process(revOutAp_[3].process(r, gDensRev_), gDensRev_);
        outL = l; outR = r;
    }

    static constexpr int kRevTaps = 24;
    float fs_ = 48000.0f;
    int type_ = Hall;
    bool rich_ = false;
    float decay_ = 50, diff_ = 7, dens_ = 7, lo_ = 0, hi_ = 20;

    Allpass inAp_[4];
    Allpass apA_[4], apB_[4], apC_[4];
    Delay dl_[4];
    OnePole hf_[4], lf_[4];
    int lenA_[4] = { 1, 1, 1, 1 }, lenD_[4] = { 1, 1, 1, 1 };
    int tapL_[4] = { 1, 1, 1, 1 }, tapR_[4] = { 1, 1, 1, 1 };
    float gain_[4] = { 0, 0, 0, 0 };
    float hfMix_ = 0.0f, gIn_ = 0.6f, gA_ = 0.6f, gB_ = 0.5f, hfA_ = 0.5f, lfA_ = 0.02f, loK_ = 0.0f, outScale_ = 0.4f;
    float modPh_[4] = { 0, 0.25f, 0.5f, 0.75f }, modInc_[4] = { 0, 0, 0, 0 }, modDepth_ = 8.0f;
    float loop_ = 0.0f;

    static constexpr int kMaxBld = 32;
    Delay bld_;
    int bldN_ = 0;
    int bldT_[kMaxBld] = {};
    float bldG_[kMaxBld] = {};
    OnePole tone_[2];
    Biquad toneShelf_, toneHi_, toneTop_;
    float toneA_ = 0.3f;
    int lateL_[4] = { 1, 1, 1, 1 }, lateR_[4] = { 1, 1, 1, 1 };
    float lateG_ = 0.0f;

    Delay rev_;
    Allpass revAp_[2], revOutAp_[4];
    int revTapL_[kRevTaps] = {}, revTapR_[kRevTaps] = {};
    float revG_[kRevTaps] = {};
    float gDensRev_ = 0.5f, gInRev_ = 0.6f;
};

}  // namespace qdd
