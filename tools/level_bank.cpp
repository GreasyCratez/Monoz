// level_bank.cpp - prints the Level each factory program needs to sit at one loudness.
// Loudness = the loudest 200 ms of two held notes (so plucks and kicks count by their hit, not their silence).
// Usage: level_bank [target dB, default -13]   (tools/level_bank.py runs it and writes the values into monoz_bank.h)
// SPDX-License-Identifier: MIT
#include "monoz_bank.h"
#include "monoz_engine.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(int argc, char** argv)
{
    const double target = argc > 1 ? std::atof(argv[1]) : -13.0;
    mz::Engine e;
    e.prepare(48000.0);
    for (int pr = 0; pr < mz::numPrograms(); ++pr) {
        float v[mz::kParams];
        mz::programValues(pr, v);
        v[mz::p_level] = 70;
        e.setParams(v); e.reset(); e.setTransport(false, false, 0.0, 120.0);
        const int n = 48000 * 4;
        std::vector<float> L((size_t)n), R((size_t)n);
        e.noteOn(40, 110); e.noteOn(47, 110);
        for (int d = 0; d < n; d += 64) e.process(&L[(size_t)d], &R[(size_t)d], 64);
        double best = 0.0, pk = 0.0;
        const int w = 9600;
        for (int from = 0; from + w <= n; from += 2400) {
            double s = 0.0;
            for (int i = from; i < from + w; ++i) s += 0.5 * ((double)L[(size_t)i] * L[(size_t)i] + (double)R[(size_t)i] * R[(size_t)i]);
            best = std::max(best, s / w);
        }
        for (int i = 0; i < n; ++i) pk = std::max(pk, (double)std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
        const double loud = 10.0 * std::log10(best + 1.0e-12);
        double gain = std::pow(10.0, (target - loud) / 20.0);
        if (pk * gain > 0.78) gain = 0.78 / pk;                       // stay under the output limiter's knee
        double level = 70.0 * std::sqrt(gain);
        if (level > 100.0) level = 100.0;
        std::printf("%d|%s|%.0f|%.1f|%.3f\n", pr, mz::programName(pr), level, loud, pk);
    }
    return 0;
}
