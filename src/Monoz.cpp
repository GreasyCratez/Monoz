// Monoz.cpp - a monophonic bass and lead synthesizer for standalone MPCs.
//
// SPDX-License-Identifier: MIT
//
// Two oscillators with sub-oscillators, noise and feedback into two filter sockets that take any of seven
// filter circuits (three voicings of a 24 dB chip low-pass, a 2-pole / 4-pole chip, and the unstable
// "Russian" 12 dB filter as low-pass or band-pass), a colour stage that can sit before, between or after
// the filters, the classic three-source modulation bus, an arpeggiator, a 16-step sequencer, a delay and a
// plate reverb. The signal flow is drawn at the top of src/monoz_engine.h; every parameter and what it does
// is in src/monoz_params.h; the factory programs are in src/monoz_bank.h. This file is only the host side:
// parameters, programs, value texts and MIDI.
//
// Parameter 0 is Level. The MPC nudges parameter 0 on every load, so it is only a volume.
//
// Threads: no worker, no host calls from process() (the preset report in gc_preset_report.h is the house
// exception). prepare() and reset() only raise a flag; the engine resets at the start of the next block.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "mpc_cc_map.h"
#include "monoz_bank.h"
#include "monoz_engine.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::vector<std::string> splitChoices(const char* s)
{
    std::vector<std::string> out;
    std::string cur;
    for (const char* c = s; *c; ++c) {
        if (*c == '|') { out.push_back(cur); cur.clear(); }
        else cur.push_back(*c);
    }
    out.push_back(cur);
    return out;
}

void timeText(float sec, std::string& out)
{
    char buf[32];
    if (sec < 1.0f) std::snprintf(buf, sizeof buf, "%.0f ms", (double)sec * 1000.0);
    else std::snprintf(buf, sizeof buf, "%.2f s", (double)sec);
    out = buf;
}

void hzText(float hz, std::string& out)
{
    char buf[32];
    if (hz < 10.0f) std::snprintf(buf, sizeof buf, "%.2f Hz", (double)hz);
    else if (hz < 1000.0f) std::snprintf(buf, sizeof buf, "%.0f Hz", (double)hz);
    else std::snprintf(buf, sizeof buf, "%.1f kHz", (double)hz / 1000.0);
    out = buf;
}

} // namespace

class Monoz : public mpc::Plugin
{
public:
    Monoz() : mpc::Plugin(makeInfo())
    {
        for (int i = 0; i < mz::kParams; ++i) {
            const mz::ParamDef& d = mz::paramDef(i);
            if (d.kind == 'B') addParam(mpc::boolParam(d.id, d.name, d.def >= 0.5f));
            else if (d.kind == 'C') addParam(mpc::choiceParam(d.id, d.name, splitChoices(d.choices), (int)std::lround(d.def)));
            else addParam(mpc::intParam(d.id, d.name, (int)d.mn, (int)d.mx, (int)std::lround(d.def)));
        }
        for (int p = 0; p < mz::numPrograms(); ++p) {
            std::vector<float> v((size_t)mz::kParams);
            mz::programValues(p, v.data());
            addProgram(mz::programName(p), std::move(v));
        }
        engine_.prepare(48000.0);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        if (!ctx.outputs || ctx.numOutputs < 1 || ctx.numFrames <= 0) return;
        mpc::ScopedDenormalsOff noDenormals;
        // engine_.prepare() does not allocate: the delay and reverb memory was taken in the constructor.
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (newFs > 0.0 && newFs != sr_) { sr_ = newFs; engine_.prepare(sr_); }
        const bool doReset = resetPending_.exchange(false, std::memory_order_acq_rel);

        float v[mz::kParams];
        for (int i = 0; i < mz::kParams; ++i) v[i] = get(i);
        engine_.setParams(v);
        if (doReset) engine_.reset();
        const mpc::Transport& t = ctx.transport;
        engine_.setTransport(t.valid && t.playing, t.ppqValid, t.ppqPos, t.tempoValid ? t.bpm : 0.0);

        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;
        int ev = 0;
        for (int done = 0; done < n; ) {
            while (ev < ctx.numMidiEvents && ctx.midi[ev].sampleOffset <= done)
                handleMidi(ctx.midi[ev++]);
            int next = n;
            if (ev < ctx.numMidiEvents && ctx.midi[ev].sampleOffset < n)
                next = ctx.midi[ev].sampleOffset;
            if (next <= done) next = done + 1;
            if (next > n) next = n;
            engine_.process(outL + done, outR + done, next - done);
            done = next;
        }
        ccMap_.flush(*this);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        using namespace mz;
        char buf[40];
        const int iv = (int)std::lround(plain);
        switch (index) {
            case p_f1_cut: case p_f2_cut: hzText(cutoffHz(plain), out); return true;
            case p_fe_a: case p_fe_d: case p_fe_r: case p_ae_a: case p_ae_d: case p_ae_r: case p_me_a: case p_me_d:
                timeText(envSec(plain), out); return true;
            case p_me_dly: timeText(plain * plain * 0.0002f, out); return true;
            case p_lfo_rate: hzText(lfoHz(plain), out); return true;
            case p_lfo2_rate: hzText(lfo2Hz(plain), out); return true;
            case p_dly_time: timeText(delaySec(plain), out); return true;
            case p_rev_decay: timeText(reverbSec(plain), out); return true;
            case p_a_tune: case p_b_tune: case p_bend:
                std::snprintf(buf, sizeof buf, index == p_bend ? "%d st" : "%+d st", iv); out = buf; return true;
            case p_a_fine: case p_b_fine:
                if (iv == 0) out = "0 ct"; else { std::snprintf(buf, sizeof buf, "%+d ct", iv); out = buf; }
                return true;
            case p_a_oct: case p_b_oct: {
                static const char* k[5] = { "32'", "16'", "8'", "4'", "2'" };
                out = k[iv < -2 ? 0 : (iv > 2 ? 4 : iv + 2)]; return true;
            }
            case p_a_pw: case p_b_pw: case p_arp_gate: case p_f_bal:
                std::snprintf(buf, sizeof buf, "%d %%", iv); out = buf; return true;
            case p_f1_env: case p_f2_env: case p_me_amt: case p_lfo2_amt: case p_at_cut:
                if (iv == 0) out = "0"; else { std::snprintf(buf, sizeof buf, "%+d", iv); out = buf; }
                return true;
            case p_eq_low: case p_eq_high:
                std::snprintf(buf, sizeof buf, "%+d dB", iv); out = buf; return true;
            case p_glide:
                if (iv == 0) out = "Off"; else timeText(0.004f * std::pow(400.0f, plain * 0.01f) * 3.0f, out);
                return true;
            default: break;
        }
        if (index >= p_s01 && index <= p_s16) {
            if (iv <= kStepRest) out = "Rest";
            else if (iv == kStepTie) out = "Tie";
            else if (iv == 0) out = "Root";
            else { std::snprintf(buf, sizeof buf, "%+d", iv); out = buf; }
            return true;
        }
        return false;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Monoz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('M', 'n', 'o', 'z');
        i.version = 1000;          // 0.1.0 = X*10000 + Y*1000 + Z*10
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.tailSamples = 192000;    // the delay and the plate ring on after the note
        return i;
    }

    void handleMidi(const mpc::MidiEvent& e)
    {
        if (ccMap_.handle(*this, e)) return;
        if (e.isNoteOn()) engine_.noteOn(e.note(), e.velocity());
        else if (e.isNoteOff()) engine_.noteOff(e.note());
        else if (e.isPitchBend()) engine_.setBend((float)e.pitchBend() / 8192.0f);
        else if (e.isAftertouch()) engine_.setPressure((float)e.data[1] / 127.0f);
        else if (e.isController()) {
            const int cc = e.controller();
            const int val = e.controllerValue();
            if (cc == 1) engine_.setWheel((float)val / 127.0f);
            else if (cc == 64) engine_.setPedal(val >= 64);
            else if (e.isAllNotesOff()) engine_.allOff();
        } else if (e.isProgramChange()) {
            setProgram((int)e.data[1]);
        }
    }

    mz::Engine engine_;
    mpc::CcMap ccMap_;
    double sr_ = 48000.0;
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ true };
};

GC_PLUGIN_ENTRY(Monoz)
