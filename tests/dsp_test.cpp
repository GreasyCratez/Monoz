// dsp_test.cpp - Monoz: the things that are measured, not assumed.
//   decimator stop band, oscillator tuning and aliasing, filter slopes, where self-oscillation starts and at
//   what pitch, bass loss with resonance, the Russian filter's options, every factory program, the
//   sequencer / arpeggiator, a sample-rate sweep and a random-parameter fuzz.
// SPDX-License-Identifier: MIT

#include "monoz_bank.h"
#include "monoz_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

static int gFail = 0;

static void check(bool ok, const char* what, double val = 0.0)
{
    if (ok) std::printf("  ok   %-58s %10.3f\n", what, val);
    else { std::printf("  FAIL %-58s %10.3f\n", what, val); ++gFail; }
}

// Magnitude of one frequency in a buffer (Hann window), as amplitude.
static double tone(const std::vector<float>& x, int from, int n, double hz, double fs)
{
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * 3.141592653589793 * i / (n - 1));
        const double ph = 2.0 * 3.141592653589793 * hz * i / fs;
        re += w * x[(size_t)(from + i)] * std::cos(ph);
        im += w * x[(size_t)(from + i)] * std::sin(ph);
    }
    return 4.0 * std::sqrt(re * re + im * im) / n;
}
static double dB(double a) { return 20.0 * std::log10(a + 1.0e-12); }

// Frequency from positive zero crossings.
static double zeroHz(const std::vector<float>& x, int from, int n, double fs)
{
    double first = -1.0, last = -1.0;
    int count = 0;
    for (int i = from + 1; i < from + n; ++i)
        if (x[(size_t)i - 1] <= 0.0f && x[(size_t)i] > 0.0f) {
            const double t = (i - 1) + (0.0 - x[(size_t)i - 1]) / (x[(size_t)i] - x[(size_t)i - 1]);
            if (first < 0.0) first = t;
            last = t;
            ++count;
        }
    return count > 1 ? (count - 1) * fs / (last - first) : 0.0;
}

static double rmsOf(const std::vector<float>& x, int from, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += (double)x[(size_t)(from + i)] * x[(size_t)(from + i)];
    return std::sqrt(s / n);
}

static void play(mz::Engine& e, const float* v, int note, int vel, int onFrames, int offFrames,
                 std::vector<float>& L, std::vector<float>& R, double fs = 48000.0, bool second = false)
{
    e.prepare(fs);
    e.setParams(v);
    e.reset();
    e.setTransport(false, false, 0.0, 120.0);
    L.assign((size_t)(onFrames + offFrames), 0.0f);
    R.assign((size_t)(onFrames + offFrames), 0.0f);
    if (note >= 0) e.noteOn(note, vel);
    if (second) e.noteOn(note + 7, vel);
    int d = 0;
    static const int sizes[5] = { 64, 37, 128, 1, 96 };
    int k = 0;
    while (d < onFrames) { const int n = std::min(sizes[k++ % 5], onFrames - d); e.process(&L[(size_t)d], &R[(size_t)d], n); d += n; }
    if (note >= 0) e.noteOff(note);
    if (second) e.noteOff(note + 7);
    while (d < onFrames + offFrames) { const int n = std::min(sizes[k++ % 5], onFrames + offFrames - d); e.process(&L[(size_t)d], &R[(size_t)d], n); d += n; }
}

static void plain(float* v)
{
    using namespace mz;
    programValues(numPrograms() - 1, v);         // Init Saw: no slop, ideal oscillators, filter open
    v[p_level] = 80;
}

int main()
{
    using namespace mz;
    std::printf("Monoz DSP tests (%d parameters, %d programs)\n", (int)kParams, numPrograms());

    std::printf("decimator\n");
    {
        Halfband h;
        std::vector<float> out(8192);
        for (int i = 0; i < 8192; ++i) {
            const double a = 2.0 * 3.141592653589793 * 30000.0 / 96000.0;
            out[(size_t)i] = h.process((float)std::sin(a * (2 * i)), (float)std::sin(a * (2 * i + 1)));
        }
        check(dB(tone(out, 2048, 4096, 18000.0, 48000.0)) < -70.0, "30 kHz in -> 18 kHz alias out (dB)", dB(tone(out, 2048, 4096, 18000.0, 48000.0)));
        Halfband h2;
        for (int i = 0; i < 8192; ++i) {
            const double a = 2.0 * 3.141592653589793 * 10000.0 / 96000.0;
            out[(size_t)i] = h2.process((float)std::sin(a * (2 * i)), (float)std::sin(a * (2 * i + 1)));
        }
        check(std::fabs(dB(tone(out, 2048, 4096, 10000.0, 48000.0))) < 0.2, "10 kHz passes (dB)", dB(tone(out, 2048, 4096, 10000.0, 48000.0)));
    }

    Engine e;
    std::vector<float> L, R;
    float v[kParams];

    std::printf("oscillators\n");
    {
        plain(v);
        play(e, v, 69, 100, 48000, 100, L, R);
        const double hz = zeroHz(L, 12000, 30000, 48000.0);
        check(std::fabs(hz - 440.0) < 0.3, "A4 saw is 440 Hz", hz);
        // aliasing: a high saw, the loudest partial that is not a harmonic
        play(e, v, 96, 100, 48000, 100, L, R);                 // C7, 2093 Hz
        const double f0 = 440.0 * std::exp2((96 - 69) / 12.0);
        const double fund = tone(L, 8192, 32768, f0, 48000.0);
        double worst = 0.0;
        for (int k = 12; k < 40; ++k) {                         // harmonics that fold back from above 24 kHz
            double f = k * f0;
            f = std::fmod(f, 48000.0);
            if (f > 24000.0) f = 48000.0 - f;
            if (f < 100.0 || std::fabs(std::fmod(f, f0)) < 40.0 || f0 - std::fabs(std::fmod(f, f0)) < 40.0) continue;
            worst = std::max(worst, tone(L, 8192, 32768, f, 48000.0));
        }
        check(dB(worst / fund) < -55.0, "C7 saw: worst alias below the fundamental (dB)", dB(worst / fund));
        // pulse + sub: sub is one octave down
        plain(v);
        v[p_mix_a] = 0; v[p_mix_suba] = 100;
        play(e, v, 69, 100, 48000, 100, L, R);
        check(std::fabs(zeroHz(L, 12000, 30000, 48000.0) - 220.0) < 0.3, "Sub A is one octave under A", zeroHz(L, 12000, 30000, 48000.0));
        v[p_mix_suba] = 0; v[p_mix_subb] = 100;
        play(e, v, 69, 100, 48000, 100, L, R);
        check(std::fabs(zeroHz(L, 12000, 30000, 48000.0) - 110.0) < 0.3, "Sub B is two octaves under B", zeroHz(L, 12000, 30000, 48000.0));
        // sync: A's pitch follows B
        plain(v);
        v[p_a_sync] = 1; v[p_a_tune] = 5; v[p_a_oct] = 1;
        play(e, v, 57, 100, 48000, 100, L, R);
        const double a = tone(L, 8192, 32768, 220.0, 48000.0), bb = tone(L, 8192, 32768, 220.0 * 1.3348 * 2, 48000.0);
        check(a > 0.02 && a > 2.0 * bb, "hard sync: the pitch is Osc B's", dB(a));
    }

    std::printf("filters (at the oversampled rate, 96 kHz)\n");
    {
        const double fs2 = 96000.0;
        auto gainAt = [&](int model, double fc, double res01, double hz, double level) {
            FilterSlot f;
            f.setModel(model);
            f.r.set(false, false, 0.0f);
            const float g = (float)std::tan(3.141592653589793 * fc / fs2);
            const float r = f.resonance((float)res01);
            std::vector<float> o(32768);
            for (int i = 0; i < 32768; ++i)
                o[(size_t)i] = f.tick((float)(level * std::sin(2.0 * 3.141592653589793 * hz * i / fs2)), g, r);
            return dB(tone(o, 8192, 16384, hz, fs2) / level);
        };
        const double s1 = gainAt(kFiltCrisp, 500.0, 0.0, 4000.0, 0.05) - gainAt(kFiltCrisp, 500.0, 0.0, 8000.0, 0.05);
        check(s1 > 21.0 && s1 < 26.0, "Crisp 24: dB per octave, far above cutoff", s1);
        const double s2 = gainAt(kFiltCascade12, 500.0, 0.0, 4000.0, 0.05) - gainAt(kFiltCascade12, 500.0, 0.0, 8000.0, 0.05);
        check(s2 > 10.0 && s2 < 13.5, "Cascade 12: dB per octave", s2);
        const double s3 = gainAt(kFiltRusLP, 500.0, 0.0, 4000.0, 0.02) - gainAt(kFiltRusLP, 500.0, 0.0, 8000.0, 0.02);
        check(s3 > 10.0 && s3 < 14.0, "Russian LP: dB per octave", s3);
        // bass loss: the pass band drops as resonance rises (the hardware does this)
        const double loss = gainAt(kFiltCrisp, 2000.0, 0.0, 80.0, 0.05) - gainAt(kFiltCrisp, 2000.0, 0.6, 80.0, 0.05);
        check(loss > 9.0 && loss < 16.0, "Crisp 24: bass lost at resonance 60 (dB)", loss);
        const double loss2 = gainAt(kFiltDriven, 2000.0, 0.0, 80.0, 0.05) - gainAt(kFiltDriven, 2000.0, 0.6, 80.0, 0.05);
        check(loss2 < loss - 3.0, "Driven 24 keeps more bass (dB lost)", loss2);
        // drive: a loud input is compressed (the stages slew), a quiet one is not
        const double comp = gainAt(kFiltCrisp, 4000.0, 0.0, 200.0, 0.05) - gainAt(kFiltCrisp, 4000.0, 0.0, 200.0, 3.0);
        check(comp > 1.0, "Crisp 24: a hot mixer is compressed (dB)", comp);

        // self-oscillation: silent input, where does it start and at what pitch
        auto ring = [&](int model, double fc, double res01, bool scream, double& hz) {
            FilterSlot f;
            f.setModel(model);
            f.r.set(false, scream, 0.0f);
            const float g = (float)std::tan(3.141592653589793 * fc / fs2);
            const float r = f.resonance((float)res01);
            Rng rng;
            std::vector<float> o(96000);
            for (int i = 0; i < 96000; ++i) o[(size_t)i] = f.tick((i < 64 ? 0.2f : 2.0e-5f) * rng.bi(), g, r);
            double mean = 0.0;
            for (int i = 60000; i < 90000; ++i) mean += o[(size_t)i];
            mean /= 30000.0;
            for (int i = 60000; i < 90000; ++i) o[(size_t)i] -= (float)mean;      // a biased stage leaves an offset: not a tone
            hz = zeroHz(o, 60000, 30000, fs2);
            return rmsOf(o, 60000, 30000);
        };
        double hz = 0.0;
        check(ring(kFiltCrisp, 1000.0, 0.55, false, hz) < 0.002, "Crisp 24: resonance 55 does not oscillate", ring(kFiltCrisp, 1000.0, 0.55, false, hz));
        const double lvl = ring(kFiltCrisp, 1000.0, 0.72, false, hz);
        check(lvl > 0.05, "Crisp 24: resonance 72 oscillates (rms)", lvl);
        check(std::fabs(hz / 1000.0 - 1.0) < 0.04, "... at the cutoff frequency (Hz)", hz);
        ring(kFiltCrisp, 4000.0, 1.0, false, hz);
        check(hz < 4000.0 && hz > 3680.0, "... at 4 kHz, full resonance: a little flat, under 8 % (Hz)", hz);
        check(ring(kFiltCascade24, 1000.0, 0.8, false, hz) > 0.05, "Cascade 24 oscillates", ring(kFiltCascade24, 1000.0, 0.8, false, hz));
        check(ring(kFiltCascade12, 1000.0, 1.0, false, hz) < 0.002, "Cascade 12 never oscillates", ring(kFiltCascade12, 1000.0, 1.0, false, hz));
        check(ring(kFiltRusLP, 1000.0, 1.0, false, hz) < 0.01, "Russian: stable without Scream", ring(kFiltRusLP, 1000.0, 1.0, false, hz));
        const double scr = ring(kFiltRusLP, 1000.0, 1.0, true, hz);
        check(scr > 0.3, "Russian + Scream: howls (rms)", scr);
        check(hz < 1000.0 && hz > 300.0, "... and the howl sits under the cutoff (slew pulls it down)", hz);
    }

    std::printf("voice\n");
    {
        // the filter tracks the keyboard: self-oscillating filter 1, no oscillators, Key Amt 100
        plain(v);
        v[p_mix_a] = 0; v[p_f1_res] = 90; v[p_f1_cut] = 40; v[p_f1_key] = 100;
        play(e, v, 60, 100, 48000, 100, L, R);
        const double h1 = zeroHz(L, 24000, 20000, 48000.0);
        play(e, v, 72, 100, 48000, 100, L, R);
        const double h2 = zeroHz(L, 24000, 20000, 48000.0);
        check(h1 > 100.0 && std::fabs(h2 / h1 - 2.0) < 0.04, "Key Amt 100: an octave up doubles the filter's pitch", h2 / h1);
        check(std::fabs(h1 / cutoffHz(40.0f) - 1.0) < 0.06, "Cutoff 40 at middle C is 320 Hz (resonance 90 pulls it a little flat)", h1);

        // amp envelope: silent before the note, quiet after the release
        plain(v);
        play(e, v, 48, 100, 24000, 48000, L, R);
        check(rmsOf(L, 12000, 8000) > 0.05, "a held note sounds (rms)", rmsOf(L, 12000, 8000));
        check(rmsOf(L, 24000 + 40000, 8000) < 1.0e-4, "silent after the release", rmsOf(L, 24000 + 40000, 8000));
        // no thump: the first 2 ms hold no big step
        float mx = 0.0f;
        for (int i = 1; i < 96; ++i) mx = std::max(mx, std::fabs(L[(size_t)i] - L[(size_t)i - 1]));
        check(mx < 0.2f, "note-on has no click (largest step)", mx);

        // glide
        plain(v);
        v[p_glide] = 60; v[p_glide_auto] = 0;
        e.prepare(48000.0); e.setParams(v); e.reset();
        L.assign(48000, 0.0f); R.assign(48000, 0.0f);
        e.noteOn(48, 100); e.process(L.data(), R.data(), 4800);
        e.noteOn(60, 100); e.process(L.data(), R.data(), 480);
        check(e.currentPitch() > 48.0f && e.currentPitch() < 59.5f, "glide: the pitch is on its way", e.currentPitch());
        e.process(L.data(), R.data(), 48000);
        check(std::fabs(e.currentPitch() - 60.0f) < 0.05f, "glide: and arrives", e.currentPitch());

        // note priority Low
        plain(v);
        v[p_g_prio] = 0;
        e.setParams(v); e.reset();
        e.noteOn(60, 100); e.noteOn(64, 100); e.process(L.data(), R.data(), 2400);
        check(std::fabs(e.currentPitch() - 60.0f) < 0.01f, "priority Low keeps the lower key", e.currentPitch());
        e.noteOff(60); e.process(L.data(), R.data(), 2400);
        check(std::fabs(e.currentPitch() - 64.0f) < 0.01f, "... and falls back to the held one", e.currentPitch());
    }

    std::printf("sequencer and arpeggiator\n");
    {
        plain(v);
        v[p_seq_on] = 1; v[p_clk_div] = 2; v[p_seq_len] = 4; v[p_arp_gate] = 50;
        v[p_s01] = 0; v[p_s02] = 12; v[p_s03] = kStepRest; v[p_s04] = 7;
        e.prepare(48000.0); e.setParams(v); e.reset(); e.setTransport(false, false, 0.0, 120.0);
        L.assign(48000, 0.0f); R.assign(48000, 0.0f);
        e.noteOn(48, 100);
        const int stepLen = 6000;                              // 1/16 at 120 bpm
        float pit[4]; bool gt[4];
        for (int s = 0; s < 4; ++s) {
            e.process(L.data(), R.data(), stepLen / 4);
            pit[s] = e.currentPitch(); gt[s] = e.gate();
            e.process(L.data(), R.data(), stepLen - stepLen / 4);
        }
        check(pit[0] == 48.0f && pit[1] == 60.0f && pit[3] == 55.0f, "sequence: root, +12, rest, +7 from the held key", pit[3]);
        check(gt[0] && gt[1] && !gt[2] && gt[3], "sequence: the rest is silent", gt[2]);
        e.noteOff(48);
        e.process(L.data(), R.data(), stepLen * 2);
        check(!e.gate(), "sequence stops with the key", e.gate());

        plain(v);
        v[p_arp_mode] = 1; v[p_arp_oct] = 2; v[p_clk_div] = 2;
        e.setParams(v); e.reset(); e.setTransport(false, false, 0.0, 120.0);
        e.noteOn(48, 100); e.noteOn(52, 100);
        float seen[4];
        for (int s = 0; s < 4; ++s) { e.process(L.data(), R.data(), stepLen / 2); seen[s] = e.currentPitch(); e.process(L.data(), R.data(), stepLen / 2); }
        check(seen[0] == 48.0f && seen[1] == 52.0f && seen[2] == 60.0f && seen[3] == 64.0f, "arp up, two octaves", seen[3]);
        // host clock: steps land on the song position
        e.reset(); e.setParams(v);
        e.setTransport(true, true, 0.0, 120.0);
        e.noteOn(48, 100); e.noteOn(52, 100);
        e.process(L.data(), R.data(), 480);
        check(e.gate(), "host playing: the first step fires at the bar", e.gate());
    }

    std::printf("factory programs\n");
    {
        bool allOk = true;
        double lo = 99.0, hi = -99.0;
        for (int pr = 0; pr < numPrograms(); ++pr) {
            programValues(pr, v);
            for (int rate = 0; rate < 2; ++rate) {
                const double fs = rate ? 44100.0 : 48000.0;
                const int on = (int)(fs * 2.5), off = (int)fs;
                play(e, v, 40, 110, on, off, L, R, fs, true);
                double pk = 0.0;
                bool fin = true;
                for (size_t i = 0; i < L.size(); ++i) {
                    if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false;
                    pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
                }
                const double rl = rmsOf(L, 0, on), rr = rmsOf(R, 0, on);
                const double loud = dB(std::sqrt(0.5 * (rl * rl + rr * rr)));
                const bool ok = fin && pk < 0.995 && pk > 0.05 && std::fabs(dB(rl) - dB(rr)) < 3.0;
                if (!ok) { std::printf("  FAIL %-18s fs %.0f peak %.3f loud %.1f dB L %.1f R %.1f\n", programName(pr), fs, pk, loud, dB(rl), dB(rr)); allOk = false; }
                if (rate == 0) { std::printf("       %-18s peak %.3f  %6.1f dB\n", programName(pr), pk, loud); lo = std::min(lo, loud); hi = std::max(hi, loud); }
            }
        }
        check(allOk, "every program: finite, under full scale, not silent, centred");
        check(hi - lo < 14.0, "programs within 14 dB of each other (held two notes)", hi - lo);
    }

    std::printf("sample rates and fuzz\n");
    {
        bool ok = true;
        for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0 }) {
            programValues(0, v);
            play(e, v, 36, 110, (int)fs, (int)(fs / 2), L, R, fs);
            for (float s : L) if (!std::isfinite(s) || std::fabs(s) > 1.0f) ok = false;
            if (rmsOf(L, (int)(fs / 4), (int)(fs / 4)) < 0.01) ok = false;
        }
        check(ok, "44.1 / 48 / 88.2 / 96 kHz render");

        Rng rng;
        rng.s = 12345u;
        e.prepare(48000.0);
        defaults(v);
        e.setParams(v);
        e.reset();
        L.assign(512, 0.0f); R.assign(512, 0.0f);
        bool fin = true;
        double pk = 0.0;
        for (int blk = 0; blk < 48000 * 25 / 128; ++blk) {
            for (int k = 0; k < 6; ++k) {
                const int i = (int)(rng.uni() * kParams) % kParams;
                const ParamDef& d = paramDef(i);
                v[i] = std::round(d.mn + rng.uni() * (d.mx - d.mn));
            }
            if (blk % 300 == 0) { for (int i = 0; i < kParams; ++i) { const ParamDef& d = paramDef(i); v[i] = std::round(d.mn + rng.uni() * (d.mx - d.mn)); } }
            v[p_level] = 100;
            e.setParams(v);
            if (blk % 7 == 0) e.noteOn(24 + (int)(rng.uni() * 72), 1 + (int)(rng.uni() * 126));
            if (blk % 11 == 0) e.noteOff(24 + (int)(rng.uni() * 72));
            if (blk % 97 == 0) e.allOff();
            if (blk % 13 == 0) { e.setBend(rng.bi()); e.setWheel(rng.uni()); e.setPressure(rng.uni()); }
            e.setTransport((blk / 500) % 2 == 1, true, blk * 128.0 / 48000.0 * 2.0, 60.0 + rng.uni() * 140.0);
            const int n = 1 + (int)(rng.uni() * 511);
            e.process(L.data(), R.data(), n);
            for (int i = 0; i < n; ++i) {
                if (!std::isfinite(L[(size_t)i]) || !std::isfinite(R[(size_t)i])) fin = false;
                pk = std::max(pk, (double)std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
            }
        }
        check(fin, "25 s of random parameters, notes and controllers: finite");
        check(pk <= 1.0, "... and never over full scale (peak)", pk);
    }

    std::printf(gFail ? "\n%d FAILED\n" : "\nall passed\n", gFail);
    return gFail ? 1 : 0;
}
