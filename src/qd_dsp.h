// qd_dsp.h - Quad Dreamz building blocks: delay lines, filters, LFO table, all allocation-free after construction.
//
// SPDX-License-Identifier: MIT

#pragma once

#include "gc_memory.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace qdd {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float flush(float x) { return std::fabs(x) < 1e-20f ? 0.0f : x; }

// Smooth saturation, unity slope at 0, bounded at +-1.5 (used in feedback paths and the converter model).
inline float softClip(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// ------------------------------------------------------------------------------------------------------------------
// Sine table (1024 points + guard), filled once at static-init time.
// ------------------------------------------------------------------------------------------------------------------
struct SineTable
{
    float t[1025];
    SineTable() { for (int i = 0; i <= 1024; ++i) t[i] = std::sin(kTwoPi * (float)i / 1024.0f); }
    // phase in cycles (any real), returns sin(2 pi phase)
    float operator()(float phase) const
    {
        phase -= std::floor(phase);
        const float f = phase * 1024.0f;
        int i = (int)f;
        if (i > 1023) i = 1023;
        const float fr = f - (float)i;
        return t[i] + (t[i + 1] - t[i]) * fr;
    }
};
inline const SineTable& sine() { static const SineTable s; return s; }
inline float sinCycles(float ph) { return sine()(ph); }
inline float cosCycles(float ph) { return sine()(ph + 0.25f); }

// Triangle in -1..1 from a phase in cycles (0 -> -1 rising)
inline float triWave(float ph) { ph -= std::floor(ph); return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph; }
// The unit's "square" LFO, rounded so the delay taps glide instead of clicking (our reading of a DSP LFO)
inline float squareWave(float ph)
{
    const float t = triWave(ph) * 4.0f;
    return clampf(t, -1.0f, 1.0f);
}

// ------------------------------------------------------------------------------------------------------------------
// Delay line with power-of-two buffer, written one sample at a time, read at integer or fractional delays.
// ------------------------------------------------------------------------------------------------------------------
class Delay
{
public:
    void allocate(int minLength)
    {
        int n = 1;
        while (n < minLength + 4) n <<= 1;
        buf_.assign((size_t)n, 0.0f);
        mask_ = n - 1;
        w_ = 0;
    }
    void clear() { buf_.clear(); w_ = 0; }
    void tend(int frames) { buf_.tend(frames); }      // once a block, before any write
    int size() const { return mask_ + 1; }
    void write(float x) { buf_[(size_t)w_] = x; w_ = (w_ + 1) & mask_; }
    // delay in samples, >= 1 means "the sample written one call ago"
    float tap(int d) const { return buf_[(size_t)((w_ - d) & mask_)]; }
    float tapScrambled(int d, int swapA, int swapB) const
    {
        int idx = (w_ - d) & mask_;
        const int ba = (idx >> swapA) & 1, bbit = (idx >> swapB) & 1;
        if (ba != bbit) idx ^= (1 << swapA) | (1 << swapB);
        return buf_[(size_t)(idx & mask_)];
    }
    float tapf(float d) const
    {
        if (d < 1.0f) d = 1.0f;
        const float maxd = (float)(mask_ - 2);
        if (d > maxd) d = maxd;
        const int di = (int)d;
        const float fr = d - (float)di;
        const float a = buf_[(size_t)((w_ - di) & mask_)];
        const float b = buf_[(size_t)((w_ - di - 1) & mask_)];
        return a + (b - a) * fr;
    }
    int maxDelay() const { return mask_ - 2; }

private:
    gc::Twin<float> buf_;      // two copies: a preset pick swaps them, it wipes nothing
    int mask_ = 0;
    int w_ = 0;
};

// Schroeder allpass on its own small buffer: y = -g x + d ; d_in = x + g y
class Allpass
{
public:
    void allocate(int maxLen) { d_.allocate(maxLen); }
    void clear() { d_.clear(); ip_ = 0.0f; }
    void tend(int frames) { d_.tend(frames); }
    void setLength(int n) { len_ = std::max(1, std::min(n, d_.maxDelay())); }
    float process(float x, float g)
    {
        const float dl = d_.tap(len_);
        const float v = x + g * dl;
        d_.write(flush(v));
        return dl - g * v;
    }
    float processMod(float x, float g, float lenf)
    {
        // first-order allpass interpolation of the fractional read (flat magnitude, so the loop does not lose highs
        // the way linear interpolation does); the fraction is kept in [0.5, 1.5) so the coefficient stays small
        const float dmax = (float)(d_.maxDelay() - 3);
        const float dd = lenf < 2.0f ? 2.0f : (lenf > dmax ? dmax : lenf);
        const int di = (int)(dd - 0.5f);
        const float fr = dd - (float)di;
        const float eta = (1.0f - fr) / (1.0f + fr);
        const float dl = flush(d_.tap(di + 1) + eta * (d_.tap(di) - ip_));
        ip_ = dl;
        const float v = x + g * dl;
        d_.write(flush(v));
        return dl - g * v;
    }
    const Delay& line() const { return d_; }

private:
    Delay d_;
    int len_ = 1;
    float ip_ = 0.0f;
};

// One-pole low-pass (coefficient a: y += a (x - y))
struct OnePole
{
    float y = 0.0f;
    float process(float x, float a) { y += a * (x - y); y = flush(y); return y; }
    void clear() { y = 0.0f; }
};

inline float onePoleCoef(float hz, float fs)
{
    hz = clampf(hz, 1.0f, 0.45f * fs);
    return 1.0f - std::exp(-kTwoPi * hz / fs);
}

// RBJ biquad, transposed direct form II
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
    void clear() { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    float process(float x, int ch)
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = flush(b1 * x - a1 * y + z2[ch]);
        z2[ch] = flush(b2 * x - a2 * y);
        return y;
    }
    void norm(float a0, float nb0, float nb1, float nb2, float na1, float na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void peaking(float fs, float f, float octaves, float dB)
    {
        if (std::fabs(dB) < 0.01f) { setIdentity(); return; }
        f = clampf(f, 10.0f, 0.45f * fs);
        octaves = clampf(octaves, 0.05f, 4.0f);
        const float A = std::pow(10.0f, dB / 40.0f);
        const float w = kTwoPi * f / fs, cw = std::cos(w), sw = std::sin(w);
        const float alpha = sw * std::sinh(0.5f * std::log(2.0f) * octaves * w / sw);
        norm(1 + alpha / A, 1 + alpha * A, -2 * cw, 1 - alpha * A, -2 * cw, 1 - alpha / A);
    }
    void lowShelf(float fs, float f, float dB)
    {
        if (std::fabs(dB) < 0.01f) { setIdentity(); return; }
        f = clampf(f, 10.0f, 0.45f * fs);
        const float A = std::pow(10.0f, dB / 40.0f);
        const float w = kTwoPi * f / fs, cw = std::cos(w), sw = std::sin(w);
        const float alpha = sw / 2.0f * std::sqrt(2.0f);   // S = 1
        const float sA = 2.0f * std::sqrt(A) * alpha;
        norm((A + 1) + (A - 1) * cw + sA, A * ((A + 1) - (A - 1) * cw + sA), 2 * A * ((A - 1) - (A + 1) * cw),
             A * ((A + 1) - (A - 1) * cw - sA), -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sA);
    }
    void highShelf(float fs, float f, float dB)
    {
        if (std::fabs(dB) < 0.01f) { setIdentity(); return; }
        f = clampf(f, 10.0f, 0.45f * fs);
        const float A = std::pow(10.0f, dB / 40.0f);
        const float w = kTwoPi * f / fs, cw = std::cos(w), sw = std::sin(w);
        const float alpha = sw / 2.0f * std::sqrt(2.0f);
        const float sA = 2.0f * std::sqrt(A) * alpha;
        norm((A + 1) - (A - 1) * cw + sA, A * ((A + 1) + (A - 1) * cw + sA), -2 * A * ((A - 1) + (A + 1) * cw),
             A * ((A + 1) + (A - 1) * cw - sA), 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sA);
    }
    void lowPass(float fs, float f, float q)
    {
        f = clampf(f, 10.0f, 0.45f * fs);
        const float w = kTwoPi * f / fs, cw = std::cos(w), sw = std::sin(w);
        const float alpha = sw / (2.0f * q);
        norm(1 + alpha, (1 - cw) / 2, 1 - cw, (1 - cw) / 2, -2 * cw, 1 - alpha);
    }
};

// Smoothed value (one-pole toward a target, per sample)
struct Smooth
{
    float v = 0.0f, target = 0.0f, a = 0.01f;
    void snap(float x) { v = target = x; }
    float next() { v = flush(v + a * (target - v)); return v; }
};

// Small deterministic noise (xorshift)
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    float next()   // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float)(int32_t)s * (1.0f / 2147483648.0f);
    }
};

// Envelope follower (peak, separate attack / release coefficients)
struct Env
{
    float e = 0.0f;
    float process(float x, float att, float rel)
    {
        const float a = std::fabs(x);
        e += (a > e ? att : rel) * (a - e);
        e = flush(e);
        return e;
    }
};

}  // namespace qdd
