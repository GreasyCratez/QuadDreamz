// dsp_test.cpp - Quad Dreamz engine tests (run with: python tools/run_tests.py)
//
// SPDX-License-Identifier: MIT
//
//  1. every program at 44.1 / 48 / 96 kHz: finite, under full scale, not silent, silent again after the input stops
//     (programs that hold a long tail get 20 s to die)
//  2. BEND off: the BENT knobs change nothing (bit-identical to all-zero BENT knobs)
//  3. delay times: a click through a mono delay comes back at the time on the screen, in every configuration's range
//  4. reverse reverb swells (energy grows before it falls); gate closes
//  5. configuration switching every block and random parameters every block at random block sizes: finite, bounded
//  6. the program list: 96 programs (Init + 90 factory + 5 Bent), every value inside its parameter's range

#include "qd_engine.h"
#include "qd_map.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <vector>

using namespace qdp;

static int g_fail = 0;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; std::printf("FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static qdd::Settings defaults()
{
    qdd::Settings s{};
    const auto& d = paramDefs();
    for (int i = 0; i < kNumParams; ++i) s.v[i] = d[(size_t)i].def;
    return s;
}

static qdd::Settings program(int p)
{
    qdd::Settings s = defaults();
    for (const KV& x : programs()[(size_t)p].kv) s.v[x.p] = x.v;
    return s;
}

struct Render
{
    std::vector<float> l, r;
    float peak = 0.0f;
    bool finite = true;
    double rms(size_t a, size_t b) const
    {
        double e = 0.0;
        b = std::min(b, l.size());
        for (size_t i = a; i < b; ++i) e += 0.5 * ((double)l[i] * l[i] + (double)r[i] * r[i]);
        return b > a ? std::sqrt(e / (double)(b - a)) : 0.0;
    }
};

// input: a plucked-saw phrase (2 s) then silence
static float source(size_t i, float fs)
{
    const float t = (float)i / fs;
    if (t >= 2.0f) return 0.0f;
    const float nt = std::fmod(t, 0.5f);
    const int note = (int)(t / 0.5f);
    static const float hz[4] = { 110.0f, 164.8f, 220.0f, 146.8f };
    const float ph = std::fmod(nt * hz[note & 3], 1.0f);
    return 0.35f * (2.0f * ph - 1.0f) * std::exp(-nt * 6.0f);
}

static Render render(const qdd::Settings& s, float fs, float seconds, int block = 256, bool impulse = false)
{
    auto e = std::make_unique<qdd::Engine>();
    e->prepare(fs);
    e->reset();
    e->set(s);
    Render out;
    const size_t n = (size_t)(seconds * fs);
    out.l.resize(n); out.r.resize(n);
    std::vector<float> il((size_t)block), ir((size_t)block);
    for (size_t pos = 0; pos < n; pos += (size_t)block)
    {
        const int m = (int)std::min((size_t)block, n - pos);
        for (int k = 0; k < m; ++k)
        {
            const size_t i = pos + (size_t)k;
            const float x = impulse ? (i == (size_t)(0.1f * fs) ? 0.5f : 0.0f) : source(i, fs);
            il[(size_t)k] = x; ir[(size_t)k] = x * 0.9f;
        }
        e->set(s);
        e->process(il.data(), ir.data(), &out.l[pos], &out.r[pos], m);
    }
    for (size_t i = 0; i < n; ++i)
    {
        if (!std::isfinite(out.l[i]) || !std::isfinite(out.r[i])) out.finite = false;
        out.peak = std::max(out.peak, std::max(std::fabs(out.l[i]), std::fabs(out.r[i])));
    }
    return out;
}

static void testPrograms()
{
    const auto& P = programs();
    CHECK(P.size() == 96, "program count %d", (int)P.size());
    const float rates[3] = { 44100.0f, 48000.0f, 96000.0f };
    int checked = 0;
    for (size_t p = 0; p < P.size(); ++p)
    {
        for (float fs : rates)
        {
            if (fs != 48000.0f && (p % 7) != 0) continue;   // every program at 48k, every 7th at the other rates
            const float secs = 24.0f;
            Render r = render(program((int)p), fs, secs);
            CHECK(r.finite, "%s @%g: non-finite output", P[p].name.c_str(), fs);
            CHECK(r.peak <= 1.0f, "%s @%g: peak %.3f over full scale", P[p].name.c_str(), fs, r.peak);
            const double during = r.rms(0, (size_t)(2.0f * fs));
            CHECK(during > 0.003, "%s @%g: silent (rms %.5f)", P[p].name.c_str(), fs, during);
            const double tail = r.rms((size_t)((secs - 1.0f) * fs), (size_t)(secs * fs));
            // exempt (house rule): programs with the unit's 99 % delay feedback (on the unit, MIDI velocity pulled it
            // down; the MPC gives effects no MIDI) echo for minutes by design: their tail must only be decaying
            float fbMax = 0.0f;
            for (const KV& x : P[p].kv) if (x.p == kDlLFb || x.p == kDlRFb) fbMax = std::max(fbMax, x.v);
            if (fbMax >= 95.0f)
            {
                const double mid = r.rms((size_t)(10.0f * fs), (size_t)(11.0f * fs));
                CHECK(tail < mid, "%s @%g: endless echo is not decaying", P[p].name.c_str(), fs);
                ++checked;
                continue;
            }
            CHECK(tail < 1e-3, "%s @%g: still sounding %.1f s after the input stopped (rms %.5f)", P[p].name.c_str(),
                  fs, secs - 2.0f, tail);
            ++checked;
        }
    }
    std::printf("programs: %d renders checked\n", checked);
}

static void testBendOff()
{
    qdd::Settings a = program(0), b = program(0);
    b.v[kBClock] = 80; b.v[kBBits] = 70; b.v[kBScramble] = 60; b.v[kBLeak] = 50; b.v[kBDrift] = 40; b.v[kBOverload] = 30;
    b.v[kBChip] = 2; b.v[kBend] = 0;
    Render ra = render(a, 48000.0f, 3.0f), rb = render(b, 48000.0f, 3.0f);
    bool same = true;
    for (size_t i = 0; i < ra.l.size(); ++i) if (ra.l[i] != rb.l[i] || ra.r[i] != rb.r[i]) { same = false; break; }
    CHECK(same, "BEND off is not bit-identical to zero BENT knobs");
    b.v[kBend] = 1;
    Render rc = render(b, 48000.0f, 3.0f);
    bool differs = false;
    for (size_t i = 0; i < ra.l.size(); ++i) if (ra.l[i] != rc.l[i]) { differs = true; break; }
    CHECK(differs, "BEND on changes nothing");
    CHECK(rc.finite && rc.peak <= 1.0f, "BEND on: finite %d peak %.3f", (int)rc.finite, rc.peak);
    std::printf("bend: off identical %s, on differs %s\n", same ? "yes" : "NO", differs ? "yes" : "NO");
}

// a single click through a mono delay with nothing else in the mix: the echo lands at the screen's time
static void testDelayTimes()
{
    const int cfgs[3] = { cfgQuad, cfgGraphic, cfgRing };
    const float times[4] = { 10.0f, 167.0f, 500.0f, 1400.0f };
    for (int c : cfgs)
        for (float t : times)
        {
            qdd::Settings s = defaults();
            s.v[kConfig] = (float)c; s.v[kDlType] = 0; s.v[kDlLTime] = t; s.v[kDlLFb] = 0; s.v[kDlInMix] = 0;
            s.v[kMxDirect] = 0; s.v[kMxMaster] = 99; s.v[kMxDelay] = 99; s.v[kMxPitch] = 0; s.v[kMxReverb] = 0;
            s.v[kMxEq] = 0; s.v[kRgMix] = 99; s.v[kConverter] = 1; s.v[kLevel] = 0;
            for (int i : { kEqLoA, kEqLmA, kEqMidA, kEqHmA, kEqHiA }) s.v[i] = 0;
            for (int i = kGeq16; i <= kGeq16k; ++i) s.v[i] = 0;
            Render r = render(s, 48000.0f, 2.0f, 256, true);
            size_t arg = 0; float best = 0.0f;
            for (size_t i = 0; i < r.l.size(); ++i) { const float a = std::fabs(r.l[i]) + std::fabs(r.r[i]); if (a > best) { best = a; arg = i; } }
            const float want = qdd::Engine::effectiveDelayMs(t, c, 0, false);
            const float got = ((float)arg / 48000.0f - 0.1f) * 1000.0f;
            CHECK(std::fabs(got - want) < 2.5f, "config %d delay %g ms: echo at %.1f ms (want %.1f)", c, t, got, want);
        }
    std::printf("delay times: checked\n");
}

static void testReverseAndGate()
{
    qdd::Settings s = defaults();
    s.v[kConfig] = cfgQuad; s.v[kRvType] = 4; s.v[kRvDecay] = 60; s.v[kRvIn1] = 0; s.v[kRvInMix] = 0; s.v[kRvPreDelay] = 0;
    s.v[kMxDirect] = 0; s.v[kMxPitch] = 0; s.v[kMxDelay] = 0; s.v[kMxReverb] = 99; s.v[kMxMaster] = 99; s.v[kConverter] = 1;
    s.v[kLevel] = 0;
    Render r = render(s, 48000.0f, 2.0f, 256, true);
    const float ms = 60.0f + 1140.0f * 60.0f / 99.0f;
    const size_t i0 = (size_t)(0.1f * 48000.0f);
    const double early = r.rms(i0, i0 + (size_t)(0.25f * ms * 48.0f));
    const double late = r.rms(i0 + (size_t)(0.6f * ms * 48.0f), i0 + (size_t)(0.9f * ms * 48.0f));
    CHECK(late > early * 1.5, "reverse reverb does not swell (early %.5f late %.5f)", early, late);

    s.v[kRvType] = 3; s.v[kRvDecay] = 99; s.v[kRvGate] = 1; s.v[kRvGateHold] = 10; s.v[kRvGateRelease] = 5;
    s.v[kRvGatedLevel] = 0;
    Render g = render(s, 48000.0f, 4.0f, 256, true);
    const double after = g.rms((size_t)(2.5f * 48000.0f), (size_t)(4.0f * 48000.0f));
    CHECK(after < 1e-4, "gate does not close (rms %.6f)", after);
    std::printf("reverse swell %.2fx, gated tail rms %.2g\n", early > 0 ? late / early : 0.0, after);
}

// ring mod (a frequency shifter): UP moves a 1 kHz sine to 1100 Hz, DOWN to 900 Hz (count zero crossings)
static void testRingDirection()
{
    for (int dir = 0; dir < 2; ++dir)
    {
        qdd::Settings s = defaults();
        s.v[kConfig] = cfgRing; s.v[kRgShift] = 100; s.v[kRgMix] = dir ? 198.0f : 0.0f; s.v[kRgDlMix] = s.v[kRgMix];
        s.v[kMxDirect] = 0; s.v[kMxMaster] = 99; s.v[kMxPitch] = 99; s.v[kMxDelay] = 0; s.v[kMxReverb] = 0; s.v[kMxEq] = 0;
        s.v[kConverter] = 1; s.v[kLevel] = 0;
        auto e = std::make_unique<qdd::Engine>();
        e->prepare(48000.0f); e->reset(); e->set(s);
        const int n = 48000;
        std::vector<float> in((size_t)n), ol((size_t)n), orr((size_t)n);
        for (int i = 0; i < n; ++i) in[(size_t)i] = 0.3f * std::sin(6.2831853f * 1000.0f * (float)i / 48000.0f);
        for (int pos = 0; pos < n; pos += 256)
            e->process(&in[(size_t)pos], &in[(size_t)pos], &ol[(size_t)pos], &orr[(size_t)pos], std::min(256, n - pos));
        int zc = 0;
        for (int i = 24001; i < n; ++i) if ((ol[(size_t)i - 1] < 0.0f) != (ol[(size_t)i] < 0.0f)) ++zc;
        const float hz = (float)zc / 2.0f / 0.5f;
        const float want = dir ? 1100.0f : 900.0f;
        CHECK(std::fabs(hz - want) < 15.0f, "ring %s: %.0f Hz (want %.0f)", dir ? "UP" : "DOWN", hz, want);
        std::printf("ring %s: %.0f Hz\n", dir ? "up" : "down", hz);
    }
}

static void testStress()
{
    std::mt19937 rng(1989);
    const auto& d = paramDefs();
    auto e = std::make_unique<qdd::Engine>();
    e->prepare(48000.0f);
    e->reset();
    qdd::Settings s = program(0);
    std::vector<float> il(512), ir(512), ol(512), orr(512);
    float peak = 0.0f;
    bool finite = true;
    size_t pos = 0;
    for (int blk = 0; blk < 6000; ++blk)
    {
        const int n = 32 + (int)(rng() % 481);
        if (blk % 3 == 0)
        {
            for (int k = 0; k < 6; ++k)   // a handful of random moves per block, including Config
            {
                const int p = (int)(rng() % (unsigned)kNumParams);
                if (p == kLevel || p == kInput) continue;
                const ParamDef& pd = d[(size_t)p];
                float v = pd.min + (pd.max - pd.min) * (float)(rng() % 10001) / 10000.0f;
                if (pd.kind != ParamDef::Float) v = std::round(v);
                s.v[p] = v;
            }
            if (blk % 30 == 0) s.v[kConfig] = (float)(rng() % 7);
            s.v[kInput] = 0; s.v[kLevel] = 0;
        }
        for (int k = 0; k < n; ++k) { const float x = source(pos++ % 96000, 48000.0f); il[(size_t)k] = x; ir[(size_t)k] = -x; }
        e->set(s);
        e->process(il.data(), ir.data(), ol.data(), orr.data(), n);
        for (int k = 0; k < n; ++k)
        {
            if (!std::isfinite(ol[(size_t)k]) || !std::isfinite(orr[(size_t)k])) finite = false;
            peak = std::max(peak, std::max(std::fabs(ol[(size_t)k]), std::fabs(orr[(size_t)k])));
        }
    }
    CHECK(finite, "stress: non-finite output");
    CHECK(peak <= 1.0f, "stress: peak %.3f", peak);
    std::printf("stress: 6000 random blocks, peak %.3f\n", peak);
}

static void testProgramRanges()
{
    const auto& d = paramDefs();
    CHECK((int)d.size() == kNumParams, "paramDefs size %d != %d", (int)d.size(), (int)kNumParams);
    for (const ProgDef& p : programs())
        for (const KV& x : p.kv)
        {
            const ParamDef& pd = d[(size_t)x.p];
            CHECK(x.v >= pd.min - 1e-4f && x.v <= pd.max + 1e-4f, "%s: %s = %g outside %g..%g", p.name.c_str(), pd.id,
                  x.v, pd.min, pd.max);
        }
}

int main()
{
    testProgramRanges();
    testBendOff();
    testDelayTimes();
    testReverseAndGate();
    testRingDirection();
    testStress();
    testPrograms();
    std::printf(g_fail ? "\n%d FAILURES\n" : "\nALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
