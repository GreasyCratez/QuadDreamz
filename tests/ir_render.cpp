// ir_render.cpp - renders Quad Dreamz reverb impulse responses for comparison with captures of the 1989 unit
//
// SPDX-License-Identifier: MIT
//
// Usage: ir_render <out dir> [sample rate = 48000]
// Writes <out dir>/<TYPE>_<decay>.wav (32-bit float stereo) for PLATE, ROOM, CHAMBER, HALL, REVERSE at DECAY 05..99,
// through the whole engine (input stage, 16-bit converter path, output), config 0 (EQ>PCH>DL>REVERB), with the
// settings a capture would use: reverb only (direct, pitch, delay and EQ outputs at 0, reverb out and master 99),
// reverb input = PRE-EQ, pre-delay 0, DIFFUSION 5, DENSITY 5, low / high decay 0, gate off. EQ flat.
// The impulse is a single sample at 0.5 on both inputs. Run by tools/ir_compare.py.

#include "qd_engine.h"
#include "qd_map.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace qdp;

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int fs)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::printf("cannot write %s\n", path.c_str()); std::exit(1); }
    const uint32_t n = (uint32_t)l.size(), data = n * 8u;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(3); u16(2); u32((uint32_t)fs); u32((uint32_t)fs * 8u); u16(8); u16(32);
    std::fwrite("data", 1, 4, f); u32(data);
    for (uint32_t i = 0; i < n; ++i) { std::fwrite(&l[i], 4, 1, f); std::fwrite(&r[i], 4, 1, f); }
    std::fclose(f);
}

struct Job { int type, dec, diff; };

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: ir_render <out dir> [fs] [type:decay:diffusion ...]\n"); return 2; }
    const std::string out = argv[1];
    const int fs = argc > 2 ? std::atoi(argv[2]) : 48000;
    static const char* names[5] = { "PLATE", "ROOM", "CHAMBER", "HALL", "REVERSE" };
    static const int decays[] = { 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 99 };

    // explicit jobs ("3:50:5" = HALL, decay 50, diffusion 5) are named <TYPE>_<decay>_d<diffusion>.wav;
    // without any, the default grid at diffusion 5 is named <TYPE>_<decay>.wav
    std::vector<Job> jobs;
    for (int a = 3; a < argc; ++a)
    {
        Job j{};
        if (std::sscanf(argv[a], "%d:%d:%d", &j.type, &j.dec, &j.diff) == 3 && j.type >= 0 && j.type < 5) jobs.push_back(j);
    }
    const bool named = !jobs.empty();
    if (!named)
        for (int type = 0; type < 5; ++type)
            for (int dec : decays) jobs.push_back({ type, dec, 5 });

    const auto& d = paramDefs();
    for (const Job& job : jobs)
        {
            const int type = job.type, dec = job.dec;
            qdd::Settings s{};
            for (int i = 0; i < kNumParams; ++i) s.v[i] = d[(size_t)i].def;
            s.v[kConfig] = cfgQuad;
            s.v[kRvType] = (float)type;
            s.v[kRvIn1] = 0; s.v[kRvInMix] = 0;
            s.v[kRvPreDelay] = 0;
            s.v[kRvDecay] = (float)dec;
            s.v[kRvDiffusion] = (float)job.diff; s.v[kRvDensity] = 5;
            s.v[kRvLoDecay] = 0; s.v[kRvHiDecay] = 0;
            s.v[kRvGate] = 0; s.v[kRvChorus] = 0;
            s.v[kMxDirect] = 0; s.v[kMxMaster] = 99;
            s.v[kMxEq] = 0; s.v[kMxPitch] = 0; s.v[kMxDelay] = 0; s.v[kMxReverb] = 99;

            const float rt = type < 4 ? qdd::Reverb::rt60(type, (float)dec) : 0.0f;
            const double secs = type < 4 ? std::min(30.0, 1.5 * rt + 1.5) : 3.0;
            const size_t n = (size_t)(secs * fs);

            auto e = std::make_unique<qdd::Engine>();
            e->prepare((float)fs);
            e->set(s);
            // let the gain smoothers settle on silence before the impulse
            std::vector<float> zi(256, 0.0f), zo(256);
            for (int k = 0; k < 40; ++k) e->process(zi.data(), zi.data(), zo.data(), zo.data(), 256);

            std::vector<float> l(n), r(n), inL(n, 0.0f), inR(n, 0.0f);
            inL[0] = inR[0] = 0.5f;
            for (size_t p = 0; p < n; p += 256)
            {
                const int m = (int)std::min<size_t>(256, n - p);
                e->process(inL.data() + p, inR.data() + p, l.data() + p, r.data() + p, m);
            }
            char nm[64];
            if (named) std::snprintf(nm, sizeof nm, "%s_%02d_d%d.wav", names[type], dec, job.diff);
            else std::snprintf(nm, sizeof nm, "%s_%02d.wav", names[type], dec);
            writeWav(out + "/" + nm, l, r, fs);
        }
    std::printf("wrote %zu IRs to %s\n", jobs.size(), out.c_str());
    return 0;
}
