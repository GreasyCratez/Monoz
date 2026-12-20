// monoz_engine.h - the Monoz voice: one monophonic synthesizer with two swappable filter sockets.
//
// SPDX-License-Identifier: MIT
//
// SIGNAL FLOW (everything up to the amp runs at twice the sample rate)
//
//   OSC A (saw, pulse; hard sync to B) --+
//   SUB A (square, one octave under A) --+
//   OSC B (saw, triangle, pulse) --------+--> MIXER --> [COLOR pre] --> FILTER 1 --+-- routing --> [COLOR post]
//   SUB B (square, two octaves under B) -+      ^                       FILTER 2 --+   (F1, F1>F2, F2>F1, parallel;
//   NOISE -------------------------------+      |                                       COLOR mid sits between them)
//                                               |
//                                               +---- FEEDBACK <------------------------- AMP (amp envelope) <--+
//
//   AMP --> 2x decimator --> LOW / HIGH tone --> DRIVE --> DELAY --> REVERB --> LEVEL --> out (stereo)
//
// MODULATION
//   The classic bus: three sources (filter envelope, Osc B at audio rate, LFO 1), each with an amount and a
//   Direct / Wheel switch; five destinations (A freq, A PW, B freq, B PW, filter) each pick Off / Direct / Wheel.
//   Added: Audio Mod (Osc A into filter 1's cutoff), a Mod Env (delay, attack, decay, repeat) and LFO 2, each
//   with one destination; velocity to the filter envelope and the amp; pressure to cutoff.
//   Slop: every oscillator and the filter drift a little, the way a warm board does.
//
// CONTROL RATE: envelopes, LFOs, pitch and cutoff are worked out every 8 output samples and ramped per
// sample; the audio-rate routes (Osc B and Osc A into pitch, pulse width and cutoff) are per sample.
//
// Realtime: no allocation, locks or I/O after prepare().
#ifndef MONOZ_ENGINE_H
#define MONOZ_ENGINE_H

#include "monoz_dsp.h"
#include "monoz_params.h"

#include <cstring>

namespace mz {

inline float cutoffHz(float knob) { return 20.0f * std::exp2(clampf(knob, 0.0f, 100.0f) * 0.1f); }
inline float envSec(float knob) { return 0.002f * std::pow(3500.0f, clampf(knob, 0.0f, 100.0f) * 0.01f); }
inline float lfoHz(float knob) { return 0.05f * std::pow(600.0f, clampf(knob, 0.0f, 100.0f) * 0.01f); }
inline float lfo2Hz(float knob) { return 0.02f * std::pow(2500.0f, clampf(knob, 0.0f, 100.0f) * 0.01f); }
inline float delaySec(float knob) { return 0.02f * std::pow(50.0f, clampf(knob, 0.0f, 100.0f) * 0.01f); }
inline float reverbSec(float knob) { return 0.3f * std::pow(30.0f, clampf(knob, 0.0f, 100.0f) * 0.01f); }

enum { kDestOff = 0, kDestPitch, kDestPitchB, kDestPw, kDestCut1, kDestCut2, kDestReso, kDestFb, kDestColor, kDestLevel, kDestCount };

class Engine
{
public:
    static constexpr int kCtl = 8;          // output samples per control step
    static constexpr int kMaxKeys = 16;

    Engine() { defaults(p_); dly_.allocate(); rev_.allocate(); }     // all memory is taken here

    void prepare(double sampleRate)
    {
        fs_ = (float)(sampleRate > 1000.0 ? sampleRate : 48000.0);
        fs2_ = fs_ * 2.0f;
        dly_.prepare(fs_);
        rev_.prepare(fs_);
        revKey_ = -1.0f;
        reset();
    }

    void reset()
    {
        a_.reset(0.0f); b_.reset(0.37f);
        f1_.reset(); f2_.reset(); col_.reset(); hb_.reset();
        fe_.reset(); ae_.reset();
        dly_.reset(); rev_.reset();
        nKeys_ = 0; physCount_ = 0;
        std::memset(phys_, 0, sizeof phys_);
        std::memset(sust_, 0, sizeof sust_);
        gate_ = false; droneGate_ = false; havePitch_ = false; pedal_ = false;
        curKey_ = 60; pitch_ = target_ = 60.0f; vel_ = 0.8f;
        lfoPh_ = 0.0f; lfo2Ph_ = 0.0f; lfo2Rnd_ = 0.0f; meT_ = 1.0e9f; meV_ = 0.0f;
        clockPos_ = 0.0; lastStep_ = -1; step_ = -1; arpIdx_ = -1; arpDir_ = 1; gateRemain_ = 0.0f; armed_ = false;
        wasRun_ = false; wasHold_ = false;
        g1_ = g2_ = 0.05f; amp_ = 0.0f; fbZ_ = 0.0f;
        hpAx_ = hpAy_ = hpBx_ = hpBy_ = mixDcX_ = mixDcY_ = outDcX_ = outDcY_ = fbDcX_ = fbDcY_ = 0.0f;
        eqLo_ = eqHi_ = 0.0f; levelZ_ = -1.0f; wheelZ_ = wheel_; pressZ_ = press_;
        colKey_ = -1.0f;
        driftA_ = driftB_ = driftF_ = 0.0f;
    }

    void setParams(const float* v) { std::memcpy(p_, v, sizeof p_); }
    const float* params() const { return p_; }

    // Once per host block. bpm <= 0 means unknown.
    void setTransport(bool playing, bool ppqValid, double ppq, double bpm)
    {
        bpm_ = (bpm > 20.0 && bpm < 999.0) ? (float)bpm : 120.0f;
        const bool sync = playing && ppqValid;
        if (sync) {
            const double pos = ppq / (double)clockBeats();
            if (!hostPlaying_ || std::fabs(pos - clockPos_) > 0.08) {
                clockPos_ = pos;
                const double fl = std::floor(pos);
                lastStep_ = (long long)fl - ((pos - fl) < 0.02 ? 1 : 0);
            }
        }
        hostPlaying_ = sync;
    }

    void noteOn(int note, int vel)
    {
        if (note < 0 || note > 127) return;
        if (vel < 1) vel = 1;
        const bool hold = p_[p_hold] >= 0.5f;
        if (hold && physCount_ == 0) nKeys_ = 0;                 // a new phrase replaces the latched one
        if (!phys_[note]) { phys_[note] = true; ++physCount_; }
        sust_[note] = false;
        const int before = nKeys_;
        const bool legato = gate_ && before > 0;
        addKey(note, vel);
        if (runMode()) {
            if (before == 0) startRun();
        } else {
            const int n = pick();
            if (n == note || !gate_) trigger(n, vel, legato);
        }
    }

    void noteOff(int note)
    {
        if (note < 0 || note > 127) return;
        if (phys_[note]) { phys_[note] = false; if (physCount_ > 0) --physCount_; }
        if (pedal_) { sust_[note] = true; return; }
        if (p_[p_hold] >= 0.5f) return;                           // latched: stays in the phrase
        dropKey(note);
    }

    void setPedal(bool down)
    {
        pedal_ = down;
        if (down) return;
        for (int n = 0; n < 128; ++n)
            if (sust_[n]) { sust_[n] = false; if (!phys_[n] && p_[p_hold] < 0.5f) dropKey(n); }
    }

    void setBend(float b) { bend_ = clampf(b, -1.0f, 1.0f); }
    void setWheel(float w) { wheel_ = clampf(w, 0.0f, 1.0f); }
    void setPressure(float a) { press_ = clampf(a, 0.0f, 1.0f); }

    void allOff()
    {
        nKeys_ = 0; physCount_ = 0;
        std::memset(phys_, 0, sizeof phys_);
        std::memset(sust_, 0, sizeof sust_);
        release();
    }

    // n output frames, stereo.
    void process(float* outL, float* outR, int n)
    {
        int done = 0;
        while (done < n) {
            const int m = std::min(kCtl, n - done);
            control(m);
            render(outL + done, outR + done, m);
            done += m;
        }
    }

    bool gate() const { return gate_; }
    float currentPitch() const { return pitch_; }
    int currentStep() const { return step_; }

private:
    // ------------------------------------------------------------------------------------------ keys
    bool runMode() const { return p_[p_seq_on] >= 0.5f || p_[p_arp_mode] >= 0.5f; }
    float clockBeats() const { return kClockBeats[(int)clampf(p_[p_clk_div] + 0.5f, 0.0f, 8.0f)]; }

    void addKey(int note, int vel)
    {
        int w = 0;
        for (int i = 0; i < nKeys_; ++i) if (keys_[i] != note) { keys_[w] = keys_[i]; kvel_[w] = kvel_[i]; ++w; }
        nKeys_ = w;
        if (nKeys_ >= kMaxKeys) {
            for (int i = 1; i < nKeys_; ++i) { keys_[i - 1] = keys_[i]; kvel_[i - 1] = kvel_[i]; }
            --nKeys_;
        }
        keys_[nKeys_] = (uint8_t)note; kvel_[nKeys_] = (uint8_t)vel; ++nKeys_;
    }

    void dropKey(int note)
    {
        int w = 0;
        bool had = false;
        for (int i = 0; i < nKeys_; ++i) {
            if (keys_[i] != note) { keys_[w] = keys_[i]; kvel_[w] = kvel_[i]; ++w; }
            else had = true;
        }
        nKeys_ = w;
        if (!had) return;
        if (runMode()) { if (nKeys_ == 0) release(); return; }
        if (nKeys_ == 0) { release(); return; }
        const int n = pick();
        if (n != curKey_) trigger(n, velOf(n), true);
    }

    int velOf(int note) const
    {
        for (int i = 0; i < nKeys_; ++i) if (keys_[i] == note) return kvel_[i];
        return 100;
    }

    int pick() const
    {
        if (nKeys_ <= 0) return curKey_;
        const int prio = (int)(p_[p_g_prio] + 0.5f);
        if (prio == 2) return keys_[nKeys_ - 1];
        int best = keys_[0];
        for (int i = 1; i < nKeys_; ++i)
            if (prio == 0 ? keys_[i] < best : keys_[i] > best) best = keys_[i];
        return best;
    }

    void trigger(int note, int vel, bool legato)
    {
        note = note < 0 ? 0 : (note > 127 ? 127 : note);
        curKey_ = note;
        vel_ = clampf((float)vel / 127.0f, 0.0f, 1.0f);
        target_ = (float)note;
        const bool slide = p_[p_glide] >= 0.5f && havePitch_ && (p_[p_glide_auto] < 0.5f || legato);
        if (!slide) pitch_ = target_;
        havePitch_ = true;
        if (!legato || p_[p_retrig] >= 0.5f) {
            fe_.gateOn(); ae_.gateOn();
            meT_ = 0.0f;
            if (p_[p_lfo_key] >= 0.5f) lfoPh_ = 0.0f;
        }
        gate_ = true;
    }

    void release()
    {
        gate_ = false;
        armed_ = false;
        if (p_[p_drone] < 0.5f) { fe_.gateOff(); ae_.gateOff(); }
    }

    // ------------------------------------------------------------------------------------------ arp / sequencer
    void startRun()
    {
        step_ = -1; arpIdx_ = -1; arpDir_ = 1;
        if (!hostPlaying_) { clockPos_ = 0.0; lastStep_ = -1; }       // free clock: start on the key
    }

    int stepValue(int i) const { return (int)std::lround(p_[p_s01 + i]); }

    void onStep()
    {
        if (nKeys_ == 0) return;
        const float gateFrac = p_[p_arp_gate] * 0.01f;
        if (p_[p_seq_on] >= 0.5f) {
            const int len = (int)clampf(p_[p_seq_len] + 0.5f, 1.0f, 16.0f);
            step_ = (step_ + 1) % len;
            const int val = stepValue(step_);
            if (val <= kStepRest) { if (gate_) release(); return; }
            if (val == kStepTie) { if (gate_) { gateRemain_ = gateFrac; armed_ = gateFrac < 0.995f; } return; }
            trigger(keys_[nKeys_ - 1] + val, kvel_[nKeys_ - 1], gate_);
        } else {
            uint8_t srt[kMaxKeys], sv[kMaxKeys];
            const int n = nKeys_;
            for (int i = 0; i < n; ++i) { srt[i] = keys_[i]; sv[i] = kvel_[i]; }
            for (int i = 1; i < n; ++i)
                for (int j = i; j > 0 && srt[j] < srt[j - 1]; --j) { std::swap(srt[j], srt[j - 1]); std::swap(sv[j], sv[j - 1]); }
            const int total = n * (int)clampf(p_[p_arp_oct] + 0.5f, 1.0f, 3.0f);
            const int mode = (int)(p_[p_arp_mode] + 0.5f);
            if (arpIdx_ < 0 || arpIdx_ >= total) { arpIdx_ = mode == 2 ? total - 1 : 0; arpDir_ = mode == 2 ? -1 : 1; }
            else if (mode == 1) arpIdx_ = (arpIdx_ + 1) % total;
            else if (mode == 2) arpIdx_ = (arpIdx_ + total - 1) % total;
            else if (total > 1) {
                if (arpIdx_ + arpDir_ >= total || arpIdx_ + arpDir_ < 0) arpDir_ = -arpDir_;
                arpIdx_ += arpDir_;
            }
            trigger(srt[arpIdx_ % n] + 12 * (arpIdx_ / n), sv[arpIdx_ % n], gate_);
        }
        gateRemain_ = gateFrac;
        armed_ = gateFrac < 0.995f;                                   // Gate 100 = tied notes (and glide, with Auto)
    }

    // ------------------------------------------------------------------------------------------ control step
    static float taper(float knob) { const float a = knob * 0.01f; return a * a; }
    static float bip(float knob) { const float a = knob * 0.01f; return a * std::fabs(a); }
    static float walk(float& d, float dt, Rng& r)
    {
        d = d * (1.0f - dt * 0.5f) + r.bi() * std::sqrt(dt);
        return d;
    }

    void control(int m)
    {
        const float dt = (float)m / fs_;
        const float* p = p_;

        // hold / run-mode edges
        const bool hold = p[p_hold] >= 0.5f;
        if (wasHold_ && !hold) {
            for (int i = nKeys_ - 1; i >= 0; --i) if (!phys_[keys_[i]] && !sust_[keys_[i]]) dropKey(keys_[i]);
        }
        wasHold_ = hold;
        const bool run = runMode();
        if (run != wasRun_) {
            wasRun_ = run;
            if (run) { if (nKeys_ > 0) startRun(); }
            else if (nKeys_ == 0) release();
            else trigger(pick(), velOf(pick()), true);
        }

        // clock
        const float beats = clockBeats();
        const float dphase = dt * bpm_ / 60.0f / beats;
        clockPos_ += (double)dphase;
        if (run) {
            const long long idx = (long long)std::floor(clockPos_);
            if (armed_ && gate_) {
                gateRemain_ -= dphase;
                if (gateRemain_ <= 0.0f) {
                    armed_ = false;
                    bool tieNext = false;
                    if (p[p_seq_on] >= 0.5f) {
                        const int len = (int)clampf(p[p_seq_len] + 0.5f, 1.0f, 16.0f);
                        tieNext = stepValue((step_ + 1) % len) == kStepTie;
                    }
                    if (!tieNext) release();
                }
            }
            if (idx != lastStep_) { lastStep_ = idx; onStep(); }
        }

        // drone: the gate is held open
        if (p[p_drone] >= 0.5f) {
            if (!gate_ && !droneGate_) { fe_.gateOn(); ae_.gateOn(); meT_ = 0.0f; droneGate_ = true; havePitch_ = true; }
        } else if (droneGate_) {
            droneGate_ = false;
            if (!gate_) { fe_.gateOff(); ae_.gateOff(); }
        }
        if (gate_) droneGate_ = false;

        // controllers, smoothed
        const float cs = 1.0f - std::exp(-dt / 0.006f);
        wheelZ_ += (wheel_ - wheelZ_) * cs;
        pressZ_ += (press_ - pressZ_) * cs;
        bendZ_ += (bend_ - bendZ_) * cs;

        // LFO 1 (shapes add up)
        const float lrate = p[p_lfo_sync] >= 0.5f ? bpm_ / 60.0f / (beats * 4.0f) : lfoHz(p[p_lfo_rate]);
        lfoPh_ += lrate * dt;
        if (lfoPh_ >= 1.0f) {
            lfoPh_ -= std::floor(lfoPh_);
            if (p[p_repeat] >= 0.5f && gate_ && !run) { fe_.gateOn(); ae_.gateOn(); meT_ = 0.0f; }
        }
        float lfo = 0.0f;
        int nsh = 0;
        if (p[p_lfo_saw] >= 0.5f) { lfo += (p[p_g_lfoinv] >= 0.5f ? 1.0f - 2.0f * lfoPh_ : 2.0f * lfoPh_ - 1.0f); ++nsh; }
        if (p[p_lfo_tri] >= 0.5f) { lfo += 1.0f - 4.0f * std::fabs(lfoPh_ - 0.5f); ++nsh; }
        if (p[p_lfo_sq] >= 0.5f) { lfo += lfoPh_ < 0.5f ? 1.0f : -1.0f; ++nsh; }
        if (nsh > 1) lfo *= nsh == 2 ? 0.7071f : 0.5774f;

        // LFO 2
        lfo2Ph_ += lfo2Hz(p[p_lfo2_rate]) * dt;
        if (lfo2Ph_ >= 1.0f) { lfo2Ph_ -= std::floor(lfo2Ph_); lfo2Rnd_ = rng_.bi(); }
        float lfo2;
        switch ((int)(p[p_lfo2_shape] + 0.5f)) {
            case 1: lfo2 = 1.0f - 2.0f * lfo2Ph_; break;
            case 2: lfo2 = 2.0f * lfo2Ph_ - 1.0f; break;
            case 3: lfo2 = lfo2Ph_ < 0.5f ? 1.0f : -1.0f; break;
            case 4: lfo2 = lfo2Rnd_; break;
            default: lfo2 = 1.0f - 4.0f * std::fabs(lfo2Ph_ - 0.5f); break;
        }

        // envelopes
        fe_.model = (int)(p[p_g_fenv] + 0.5f);
        ae_.model = (int)(p[p_g_aenv] + 0.5f);
        const float fenv = fe_.tick(dt, envSec(p[p_fe_a]), envSec(p[p_fe_d]), p[p_fe_s] * 0.01f, envSec(p[p_fe_r]));
        const float aenv = ae_.tick(dt, envSec(p[p_ae_a]), envSec(p[p_ae_d]), p[p_ae_s] * 0.01f, envSec(p[p_ae_r]));

        // mod envelope: delay, straight attack, exponential decay
        {
            const float dl = taper(p[p_me_dly]) * 2.0f, at = envSec(p[p_me_a]), dc = envSec(p[p_me_d]);
            if (meT_ < 1.0e8f) meT_ += dt;
            const float t = meT_ - dl;
            if (t < 0.0f) meV_ = 0.0f;
            else if (t < at) meV_ = t / at;
            else {
                meV_ = std::exp(-(t - at) / std::max(dc * (1.0f / 3.0f), 1.0e-4f));
                if (meV_ < 0.01f) {
                    if (p[p_me_rep] >= 0.5f && (gate_ || droneGate_)) meT_ = 0.0f;
                    else if (meV_ < 1.0e-4f) meV_ = 0.0f;
                }
            }
        }

        // the two single-destination sources
        float dest[kDestCount] = {};
        dest[(int)clampf(p[p_me_dest] + 0.5f, 0.0f, (float)(kDestCount - 1))] += bip(p[p_me_amt]) * meV_;
        dest[(int)clampf(p[p_lfo2_dest] + 0.5f, 0.0f, (float)(kDestCount - 1))] += bip(p[p_lfo2_amt]) * lfo2;

        // the classic bus
        const float aF = taper(p[p_m_fenv]), aL = taper(p[p_m_lfo]), aB = taper(p[p_m_oscb]);
        const bool fW = p[p_m_fenv_wh] >= 0.5f, lW = p[p_m_lfo_wh] >= 0.5f, bW = p[p_m_oscb_wh] >= 0.5f;
        const float slow[3] = { 0.0f, (fW ? 0.0f : aF * fenv) + (lW ? 0.0f : aL * lfo),
                                wheelZ_ * ((fW ? aF * fenv : 0.0f) + (lW ? aL * lfo : 0.0f)) };
        const float aud[3] = { 0.0f, bW ? 0.0f : aB, bW ? aB * wheelZ_ : 0.0f };
        const int sAF = (int)(p[p_d_afreq] + 0.5f), sAP = (int)(p[p_d_apw] + 0.5f), sBF = (int)(p[p_d_bfreq] + 0.5f),
                  sBP = (int)(p[p_d_bpw] + 0.5f), sFI = (int)(p[p_d_filt] + 0.5f);

        // pitch
        if (p[p_glide] < 0.5f) pitch_ = target_;
        else {
            const float tau = 0.004f * std::pow(400.0f, p[p_glide] * 0.01f);
            pitch_ += (target_ - pitch_) * (1.0f - std::exp(-dt / tau));
        }
        const float slop = p[p_g_slop] * 2.5f * 0.01f;               // semitones per unit of drift
        const float dA = walk(driftA_, dt, rng_) * slop, dB = walk(driftB_, dt, rng_) * slop;
        const float dFo = walk(driftF_, dt, rng_) * slop * 0.25f;
        const float keyNote = pitch_ + bendZ_ * p[p_bend];
        const float noteA = keyNote + 12.0f * p[p_a_oct] + p[p_a_tune] + p[p_a_fine] * 0.01f + dA
                          + slow[sAF] * 48.0f + dest[kDestPitch] * 24.0f;
        float noteB = (p[p_b_kbd] >= 0.5f ? keyNote : 60.0f) + 12.0f * p[p_b_oct] + p[p_b_fine] * 0.01f + dB
                    + slow[sBF] * 48.0f + (dest[kDestPitch] + dest[kDestPitchB]) * 24.0f;
        if (p[p_b_lo] >= 0.5f) noteB += -84.0f + 4.0f * p[p_b_tune]; else noteB += p[p_b_tune];
        incA_ = 440.0f * std::exp2((clampf(noteA, -60.0f, 140.0f) - 69.0f) * (1.0f / 12.0f)) / fs2_;
        incB_ = 440.0f * std::exp2((clampf(noteB, -120.0f, 140.0f) - 69.0f) * (1.0f / 12.0f)) / fs2_;
        aFm_ = aud[sAF] * 4.0f;
        pwA_ = clampf(p[p_a_pw] * 0.01f - slow[sAP] * 0.48f + dest[kDestPw] * 0.45f, 0.03f, 0.97f);
        pwB_ = clampf(p[p_b_pw] * 0.01f - slow[sBP] * 0.48f + dest[kDestPw] * 0.45f, 0.03f, 0.97f);
        aPwAud_ = -aud[sAP] * 0.48f;

        // oscillator models
        const int mA = (int)(p[p_g_osca] + 0.5f), mB = (int)(p[p_g_oscb] + 0.5f);
        aSaw_ = p[p_a_saw] >= 0.5f ? 1.0f : 0.0f;
        aPulse_ = p[p_a_pulse] >= 0.5f ? (mA == 2 ? -1.0f : 1.0f) : 0.0f;      // "Five" turns the pulse over
        bSaw_ = p[p_b_saw] >= 0.5f ? (mB == 3 ? 0.8f : 1.0f) : 0.0f;
        bPulse_ = p[p_b_pulse] >= 0.5f ? (mB == 2 ? -1.0f : 1.0f) : 0.0f;
        bTri_ = p[p_b_tri] >= 0.5f ? (mB == 3 ? 1.7f : 1.0f) : 0.0f;
        static const float kBow[4] = { 0.0f, 0.10f, 0.05f, 0.06f };
        bowA_ = kBow[mA < 0 ? 0 : (mA > 2 ? 2 : mA)];
        bowB_ = kBow[mB < 0 ? 0 : (mB > 3 ? 3 : mB)];
        aSync_ = p[p_a_sync] >= 0.5f;

        // mixer
        lvA_ = std::pow(p[p_mix_a] * 0.01f, 1.5f);
        lvB_ = std::pow(p[p_mix_b] * 0.01f, 1.5f);
        lvSA_ = std::pow(p[p_mix_suba] * 0.01f, 1.5f) * 0.9f;
        lvSB_ = std::pow(p[p_mix_subb] * 0.01f, 1.5f) * 0.9f;
        lvN_ = std::pow(p[p_mix_noise] * 0.01f, 1.5f) * 0.8f;
        lvFb_ = std::pow(clampf(p[p_mix_fb] * 0.01f + dest[kDestFb], 0.0f, 1.0f), 1.3f) * 2.4f;

        // filters
        f1_.setModel((int)(p[p_g_f1] + 0.5f));
        f2_.setModel((int)(p[p_g_f2] + 0.5f));
        const bool over = p[p_g_over] >= 0.5f, scream = p[p_g_scream] >= 0.5f;
        f1_.r.set(over, scream, p[p_g_starve] * 0.01f);
        f2_.r.set(over, scream, p[p_g_starve] * 0.01f);
        const float keyOct = (keyNote - 60.0f) * (1.0f / 12.0f);
        const float velE = 1.0f - p[p_f1_vel] * 0.01f * (1.0f - vel_);
        const float common = slow[sFI] * 8.0f + pressZ_ * p[p_at_cut] * 0.05f + dFo;
        const float c1 = p[p_f1_cut] * 0.1f + p[p_f1_env] * 0.08f * velE * fenv + keyOct * p[p_f1_key] * 0.01f
                       + common + dest[kDestCut1] * 5.0f + f1_.tuneOct();
        const float c2 = p[p_f2_cut] * 0.1f + p[p_f2_env] * 0.08f * velE * fenv + keyOct * p[p_f2_key] * 0.01f
                       + common + dest[kDestCut2] * 5.0f + f2_.tuneOct();
        const float top = 0.42f * fs2_;
        g1T_ = std::tan(3.14159265f * clampf(20.0f * std::exp2(clampf(c1, -2.0f, 12.0f)), 12.0f, top) / fs2_);
        g2T_ = std::tan(3.14159265f * clampf(20.0f * std::exp2(clampf(c2, -2.0f, 12.0f)), 12.0f, top) / fs2_);
        r1_ = f1_.resonance(clampf(p[p_f1_res] * 0.01f + dest[kDestReso], 0.0f, 1.0f));
        r2_ = f2_.resonance(clampf(p[p_f2_res] * 0.01f + dest[kDestReso], 0.0f, 1.0f));
        fAud_ = aud[sFI] * 6.0f;
        aMod_ = taper(p[p_f1_amod]) * 5.0f;
        route_ = (int)(p[p_f_route] + 0.5f);
        bal_ = p[p_f_bal] * 0.01f;

        // colour
        const int ct = (int)(p[p_col_type] + 0.5f);
        const float camt = clampf(p[p_col_amt] * 0.01f + dest[kDestColor], 0.0f, 1.0f);
        const float ckey = (float)ct * 1000.0f + camt * 100.0f + p[p_col_tone];
        if (ckey != colKey_) { colKey_ = ckey; col_.set(ct, camt, p[p_col_tone] * 0.01f, fs2_); }
        colPos_ = ct == kColOff ? -1 : (int)(p[p_col_pos] + 0.5f);
        if (colPos_ == 1 && (route_ == 0 || route_ == 3)) colPos_ = 2;      // no "between" without a chain

        // amp: Punch bends the envelope toward a square law (shorter, harder notes)
        const float punch = p[p_g_punch] * 0.007f;
        const float shaped = aenv * (1.0f - punch) + aenv * aenv * punch;
        ampT_ = shaped * (1.0f - p[p_amp_vel] * 0.01f * (1.0f - vel_)) * clampf(1.0f + dest[kDestLevel], 0.0f, 2.0f);

        // effects
        dlyTime_ = p[p_dly_sync] >= 0.5f ? std::min(2.0f, beats * 60.0f / bpm_) : delaySec(p[p_dly_time]);
        dlyFb_ = p[p_dly_fb] * 0.0105f;
        dlyMod_ = p[p_dly_mod] * 0.01f;
        dlyTone_ = p[p_dly_tone] * 0.01f;
        dlyMix_ = taper(p[p_dly_mix]) * 1.2f;
        revMix_ = taper(p[p_rev_mix]) * 1.1f;
        const float rkey = p[p_rev_decay] * 200.0f + p[p_rev_tone];
        if (rkey != revKey_) { revKey_ = rkey; rev_.set(reverbSec(p[p_rev_decay]), p[p_rev_tone] * 0.01f); }
        eqLoG_ = std::pow(10.0f, p[p_eq_low] * 0.05f) - 1.0f;
        eqHiG_ = std::pow(10.0f, p[p_eq_high] * 0.05f) - 1.0f;
        drive_ = p[p_drive] * 0.01f;
        width_ = p[p_width] * 0.016f;
        levelT_ = p[p_level] * p[p_level] * 0.0001f * 3.2f;
        if (levelZ_ < 0.0f) levelZ_ = levelT_;

        active_ = !(ae_.idle() && amp_ < 1.0e-6f && ampT_ <= 0.0f);
    }

    // ------------------------------------------------------------------------------------------ audio
    static inline float softLimit(float x)
    {
        const float a = std::fabs(x);
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.19f * fastTanh((a - 0.8f) * (1.0f / 0.19f));
        return x < 0.0f ? -y : y;
    }

    void render(float* outL, float* outR, int m)
    {
        float mono[kCtl];
        const int m2 = m * 2;
        if (active_) {
            const float inv = 1.0f / (float)m2;
            const float dg1 = (g1T_ - g1_) * inv, dg2 = (g2T_ - g2_) * inv, dAmp = (ampT_ - amp_) * inv;
            const float hpC = 1.0f - 2.0f * 3.14159265f * 12.0f / fs2_;      // coupling capacitors
            const bool fm1 = fAud_ != 0.0f || aMod_ != 0.0f;
            float os[kCtl * 2];
            for (int i = 0; i < m2; ++i) {
                g1_ += dg1; g2_ += dg2; amp_ += dAmp;
                float bM, bS, aM, aS;
                b_.tick(incB_, pwB_, bSaw_, bPulse_, bTri_, true, false, 0.0f, bM, bS);
                const float incA = aFm_ != 0.0f ? incA_ * fastExp2(aFm_ * bM) : incA_;
                const float pwA = aPwAud_ != 0.0f ? clampf(pwA_ + aPwAud_ * bM, 0.03f, 0.97f) : pwA_;
                a_.tick(incA, pwA, aSaw_, aPulse_, 0.0f, false, aSync_ && b_.wrapped, b_.wrapFrac, aM, aS);
                // the discrete oscillators are not perfect: a bowed ramp and a coupling capacitor
                if (bowA_ != 0.0f) {
                    const float t = aM + bowA_ * (aM * aM - 0.33f);
                    const float o = t - hpAx_ + hpC * hpAy_; hpAx_ = t; hpAy_ = o; aM = o;
                }
                if (bowB_ != 0.0f) {
                    const float t = bM + bowB_ * (bM * bM - 0.33f);
                    const float o = t - hpBx_ + hpC * hpBy_; hpBx_ = t; hpBy_ = o; bM = o;
                }
                float x = aM * lvA_ + bM * lvB_ + aS * lvSA_ + bS * lvSB_ + rng_.bi() * (lvN_ + 2.0e-5f) + fbZ_ * lvFb_;
                {   // mixer output capacitor
                    const float o = x - mixDcX_ + hpC * mixDcY_; mixDcX_ = x; mixDcY_ = o; x = o;
                }
                if (colPos_ == 0) x = col_.tick(x);
                const float g1 = fm1 ? clampf(g1_ * fastExp2(fAud_ * bM + aMod_ * aM), 1.0e-5f, 8.0f) : g1_;
                float y;
                switch (route_) {
                    case 1:
                        y = f1_.tick(x, g1, r1_);
                        if (colPos_ == 1) y = col_.tick(y);
                        y = f2_.tick(y, g2_, r2_);
                        break;
                    case 2:
                        y = f2_.tick(x, g2_, r2_);
                        if (colPos_ == 1) y = col_.tick(y);
                        y = f1_.tick(y, g1, r1_);
                        break;
                    case 3:
                        y = (1.0f - bal_) * f1_.tick(x, g1, r1_) + bal_ * f2_.tick(x, g2_, r2_);
                        y *= 1.4f;
                        break;
                    default:
                        y = f1_.tick(x, g1, r1_);
                        break;
                }
                if (colPos_ == 2) y = col_.tick(y);
                {   // capacitor into the amp: no thump from a filter's offset
                    const float o = y - outDcX_ + hpC * outDcY_; outDcX_ = y; outDcY_ = o; y = o;
                }
                const float v = y * amp_;
                {   // feedback: the output, through a capacitor and a clipping stage, back into the mixer
                    const float o = v - fbDcX_ + hpC * fbDcY_; fbDcX_ = v; fbDcY_ = o;
                    fbZ_ = fastTanh(o * 1.5f);
                }
                os[i] = v;
            }
            for (int i = 0; i < m; ++i) mono[i] = hb_.process(os[2 * i], os[2 * i + 1]) * 0.5f;
            f1_.flush(); f2_.flush(); col_.flush(); hb_.flush();
        } else {
            for (int i = 0; i < m; ++i) mono[i] = hb_.process(0.0f, 0.0f) * 0.5f;
            hb_.flush();
            g1_ = g1T_; g2_ = g2T_; amp_ = 0.0f; fbZ_ = 0.0f;
        }

        const float loC = 1.0f - std::exp(-2.0f * 3.14159265f * 110.0f / fs_);
        const float hiC = 1.0f - std::exp(-2.0f * 3.14159265f * 4500.0f / fs_);
        const float dg = 1.0f + 5.0f * drive_, dmk = 1.0f / (1.0f + 1.6f * drive_);
        const float lvC = 1.0f - std::exp(-1.0f / (0.01f * fs_));
        for (int i = 0; i < m; ++i) {
            float x = mono[i];
            eqLo_ += loC * (x - eqLo_);
            x += eqLoG_ * eqLo_;
            eqHi_ += hiC * (x - eqHi_);
            x += eqHiG_ * (x - eqHi_);
            if (drive_ > 0.0f) x = fastTanh(x * dg) * dmk * (1.0f + 0.8f * drive_);
            float dl = 0.0f, dr = 0.0f, rl = 0.0f, rr = 0.0f;
            dly_.process(x, dlyTime_, dlyFb_, dlyMod_, dlyTone_, dl, dr);
            dl *= dlyMix_; dr *= dlyMix_;
            rev_.process(x + 0.5f * (dl + dr), rl, rr);
            rl *= revMix_; rr *= revMix_;
            const float wm = 0.5f * (dl + dr + rl + rr), ws = 0.5f * (dl - dr + rl - rr) * width_;
            levelZ_ += lvC * (levelT_ - levelZ_);
            outL[i] = softLimit((x + wm + ws) * levelZ_);
            outR[i] = softLimit((x + wm - ws) * levelZ_);
        }
        if (std::fabs(eqLo_) < 1.0e-18f) eqLo_ = 0.0f;
        if (std::fabs(eqHi_) < 1.0e-18f) eqHi_ = 0.0f;
    }

    float p_[kParams];
    float fs_ = 48000.0f, fs2_ = 96000.0f;
    Osc a_, b_;
    FilterSlot f1_, f2_;
    Color col_;
    Env fe_, ae_;
    Halfband hb_;
    BbdDelay dly_;
    Plate rev_;
    Rng rng_;

    // keys
    uint8_t keys_[kMaxKeys] = {}, kvel_[kMaxKeys] = {};
    int nKeys_ = 0, physCount_ = 0;
    bool phys_[128] = {}, sust_[128] = {};
    bool gate_ = false, droneGate_ = false, havePitch_ = false, pedal_ = false, wasRun_ = false, wasHold_ = false;
    int curKey_ = 60;
    float pitch_ = 60.0f, target_ = 60.0f, vel_ = 0.8f;
    float bend_ = 0.0f, wheel_ = 0.0f, press_ = 0.0f, bendZ_ = 0.0f, wheelZ_ = 0.0f, pressZ_ = 0.0f;

    // clock
    float bpm_ = 120.0f;
    bool hostPlaying_ = false;
    double clockPos_ = 0.0;
    long long lastStep_ = -1;
    int step_ = -1, arpIdx_ = -1, arpDir_ = 1;
    float gateRemain_ = 0.0f;
    bool armed_ = false;

    // modulators
    float lfoPh_ = 0.0f, lfo2Ph_ = 0.0f, lfo2Rnd_ = 0.0f, meT_ = 1.0e9f, meV_ = 0.0f;
    float driftA_ = 0.0f, driftB_ = 0.0f, driftF_ = 0.0f;

    // per control step
    float incA_ = 0.001f, incB_ = 0.001f, pwA_ = 0.5f, pwB_ = 0.5f, aFm_ = 0.0f, aPwAud_ = 0.0f;
    float aSaw_ = 1.0f, aPulse_ = 0.0f, bSaw_ = 1.0f, bPulse_ = 0.0f, bTri_ = 0.0f, bowA_ = 0.0f, bowB_ = 0.0f;
    bool aSync_ = false, active_ = false;
    float lvA_ = 0.0f, lvB_ = 0.0f, lvSA_ = 0.0f, lvSB_ = 0.0f, lvN_ = 0.0f, lvFb_ = 0.0f;
    float g1_ = 0.05f, g2_ = 0.05f, g1T_ = 0.05f, g2T_ = 0.05f, r1_ = 0.0f, r2_ = 0.0f, fAud_ = 0.0f, aMod_ = 0.0f, bal_ = 0.5f;
    int route_ = 0, colPos_ = -1;
    float colKey_ = -1.0f, revKey_ = -1.0f;
    float amp_ = 0.0f, ampT_ = 0.0f, fbZ_ = 0.0f;
    float hpAx_ = 0.0f, hpAy_ = 0.0f, hpBx_ = 0.0f, hpBy_ = 0.0f, mixDcX_ = 0.0f, mixDcY_ = 0.0f;
    float outDcX_ = 0.0f, outDcY_ = 0.0f, fbDcX_ = 0.0f, fbDcY_ = 0.0f;

    // effects
    float dlyTime_ = 0.3f, dlyFb_ = 0.3f, dlyMod_ = 0.2f, dlyTone_ = 0.5f, dlyMix_ = 0.0f, revMix_ = 0.0f;
    float eqLo_ = 0.0f, eqHi_ = 0.0f, eqLoG_ = 0.0f, eqHiG_ = 0.0f, drive_ = 0.0f, width_ = 1.0f;
    float levelT_ = 0.8f, levelZ_ = -1.0f;
};

} // namespace mz

#endif // MONOZ_ENGINE_H
