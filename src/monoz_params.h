// monoz_params.h - the one parameter table of Monoz (ids, names, ranges, defaults), shared by the engine,
// the host file, the tests and (through build/params.json) the skin.
//
// SPDX-License-Identifier: MIT
//
// ORDER IS IDENTITY. Once Monoz is released, never insert, remove or reorder a line: append at the end.
// Parameter 0 is Level (the MPC nudges parameter 0 on every load, so it is only a volume).
//
// Kinds: I = whole number, B = switch, C = choice (names separated by '|').
#ifndef MONOZ_PARAMS_H
#define MONOZ_PARAMS_H

namespace mz {

#define MZ_FILTERS "Crisp 24|Round 24|Driven 24|Cascade 12|Cascade 24|Russian LP|Russian BP"
#define MZ_DESTS   "Off|Pitch|Pitch B|PW|Cutoff 1|Cutoff 2|Reso|Feedback|Color|Level"
#define MZ_BUS     "Off|Direct|Wheel"
#define MZ_ENVS    "Normal|Snappy|One Shot|Piano"

#define MONOZ_PARAMS(X) \
    X(level,     "Level",      I,   0, 100,  65, "") \
    /* OSC A: saw and pulse can both be on; Sync locks A to B */ \
    X(a_oct,     "A Octave",   I,  -2,   2,   0, "") \
    X(a_tune,    "A Tune",     I, -12,  12,   0, "") \
    X(a_fine,    "A Fine",     I, -50,  50,   0, "") \
    X(a_saw,     "A Saw",      B,   0,   1,   1, "") \
    X(a_pulse,   "A Pulse",    B,   0,   1,   0, "") \
    X(a_pw,      "A PW",       I,   0, 100,  50, "") \
    X(a_sync,    "A Sync",     B,   0,   1,   0, "") \
    /* OSC B: also a triangle; Lo Freq makes it a second LFO; Kbd off = fixed pitch */ \
    X(b_oct,     "B Octave",   I,  -2,   2,   0, "") \
    X(b_tune,    "B Tune",     I, -12,  12,   0, "") \
    X(b_fine,    "B Fine",     I, -50,  50,   7, "") \
    X(b_saw,     "B Saw",      B,   0,   1,   1, "") \
    X(b_tri,     "B Tri",      B,   0,   1,   0, "") \
    X(b_pulse,   "B Pulse",    B,   0,   1,   0, "") \
    X(b_pw,      "B PW",       I,   0, 100,  50, "") \
    X(b_lo,      "B Lo Freq",  B,   0,   1,   0, "") \
    X(b_kbd,     "B Kbd",      B,   0,   1,   1, "") \
    /* MIXER: the two oscillators, a square one octave under A, one two octaves under B, noise, */ \
    /* and Feedback (the output fed back into the mixer: more bass, then growl) */ \
    X(mix_a,     "Osc A",      I,   0, 100,  80, "") \
    X(mix_b,     "Osc B",      I,   0, 100,   0, "") \
    X(mix_suba,  "Sub A",      I,   0, 100,   0, "") \
    X(mix_subb,  "Sub B",      I,   0, 100,   0, "") \
    X(mix_noise, "Noise",      I,   0, 100,   0, "") \
    X(mix_fb,    "Feedback",   I,   0, 100,   0, "") \
    /* FILTER 1 */ \
    X(f1_cut,    "Cutoff",     I,   0, 100,  55, "") \
    X(f1_res,    "Reso",       I,   0, 100,  20, "") \
    X(f1_env,    "Env Amt",    I,-100, 100,  45, "") \
    X(f1_key,    "Key Amt",    I,   0, 100,  50, "") \
    X(f1_amod,   "Audio Mod",  I,   0, 100,   0, "") \
    X(f1_vel,    "Env Vel",    I,   0, 100,  30, "") \
    /* FILTER 2 */ \
    X(f2_cut,    "Cutoff 2",   I,   0, 100,  80, "") \
    X(f2_res,    "Reso 2",     I,   0, 100,  15, "") \
    X(f2_env,    "Env Amt 2",  I,-100, 100,   0, "") \
    X(f2_key,    "Key Amt 2",  I,   0, 100,  50, "") \
    X(f_route,   "Routing",    C,   0,   3,   0, "F1|F1 > F2|F2 > F1|Parallel") \
    X(f_bal,     "Balance",    I,   0, 100,  50, "") \
    /* COLOR: one grit stage, before the filters, between them, or after */ \
    X(col_type,  "Color",      C,   0,   6,   0, "Off|Tape|Tube|Diode|Fold|Fuzz|Crush") \
    X(col_pos,   "Color Pos",  C,   0,   2,   2, "Pre|Mid|Post") \
    X(col_amt,   "Color Amt",  I,   0, 100,  30, "") \
    X(col_tone,  "Color Tone", I,   0, 100,  50, "") \
    /* ENVELOPES */ \
    X(fe_a,      "F Attack",   I,   0, 100,   0, "") \
    X(fe_d,      "F Decay",    I,   0, 100,  45, "") \
    X(fe_s,      "F Sustain",  I,   0, 100,  20, "") \
    X(fe_r,      "F Release",  I,   0, 100,  30, "") \
    X(ae_a,      "A Attack",   I,   0, 100,   0, "") \
    X(ae_d,      "A Decay",    I,   0, 100,  50, "") \
    X(ae_s,      "A Sustain",  I,   0, 100,  80, "") \
    X(ae_r,      "A Release",  I,   0, 100,  25, "") \
    X(amp_vel,   "Amp Vel",    I,   0, 100,  40, "") \
    /* MOD ENV: delay, attack, decay to one destination; Repeat loops it */ \
    X(me_dly,    "M Delay",    I,   0, 100,   0, "") \
    X(me_a,      "M Attack",   I,   0, 100,   0, "") \
    X(me_d,      "M Decay",    I,   0, 100,  40, "") \
    X(me_amt,    "M Amount",   I,-100, 100,   0, "") \
    X(me_dest,   "M Dest",     C,   0,   9,   0, MZ_DESTS) \
    X(me_rep,    "M Repeat",   B,   0,   1,   0, "") \
    /* LFO 1: shapes add up, as on the original */ \
    X(lfo_rate,  "LFO Rate",   I,   0, 100,  55, "") \
    X(lfo_saw,   "LFO Saw",    B,   0,   1,   0, "") \
    X(lfo_tri,   "LFO Tri",    B,   0,   1,   1, "") \
    X(lfo_sq,    "LFO Square", B,   0,   1,   0, "") \
    X(lfo_sync,  "LFO Sync",   B,   0,   1,   0, "") \
    X(lfo_key,   "LFO Key",    B,   0,   1,   0, "") \
    /* LFO 2: one shape, one destination */ \
    X(lfo2_rate, "LFO2 Rate",  I,   0, 100,  40, "") \
    X(lfo2_shape,"LFO2 Shape", C,   0,   4,   0, "Tri|Saw|Ramp|Square|Random") \
    X(lfo2_amt,  "LFO2 Amt",   I,-100, 100,   0, "") \
    X(lfo2_dest, "LFO2 Dest",  C,   0,   9,   0, MZ_DESTS) \
    /* MOD: three sources, each sent Direct or through the mod Wheel; five destinations pick a bus */ \
    X(m_fenv,    "Mod F.Env",  I,   0, 100,   0, "") \
    X(m_fenv_wh, "F.Env Wheel",B,   0,   1,   0, "") \
    X(m_oscb,    "Mod Osc B",  I,   0, 100,   0, "") \
    X(m_oscb_wh, "Osc B Wheel",B,   0,   1,   0, "") \
    X(m_lfo,     "Mod LFO",    I,   0, 100,  25, "") \
    X(m_lfo_wh,  "LFO Wheel",  B,   0,   1,   1, "") \
    X(d_afreq,   "To A Freq",  C,   0,   2,   2, MZ_BUS) \
    X(d_apw,     "To A PW",    C,   0,   2,   0, MZ_BUS) \
    X(d_bfreq,   "To B Freq",  C,   0,   2,   2, MZ_BUS) \
    X(d_bpw,     "To B PW",    C,   0,   2,   0, MZ_BUS) \
    X(d_filt,    "To Filter",  C,   0,   2,   0, MZ_BUS) \
    /* PLAY */ \
    X(glide,     "Glide",      I,   0, 100,   0, "") \
    X(glide_auto,"Glide Auto", B,   0,   1,   1, "") \
    X(retrig,    "Retrig",     B,   0,   1,   0, "") \
    X(repeat,    "Repeat",     B,   0,   1,   0, "") \
    X(drone,     "Drone",      B,   0,   1,   0, "") \
    X(bend,      "Bend Range", I,   0,  24,   2, "") \
    X(at_cut,    "Press Cut",  I,-100, 100,   0, "") \
    /* CLOCK, ARP, SEQUENCER */ \
    X(clk_div,   "Clock",      C,   0,   8,   2, "1/32|1/16T|1/16|1/8T|1/8|1/4T|1/4|1/2|1/1") \
    X(arp_mode,  "Arp",        C,   0,   3,   0, "Off|Up|Down|Up/Down") \
    X(arp_oct,   "Arp Octaves",I,   1,   3,   1, "") \
    X(arp_gate,  "Gate",       I,  10, 100,  60, "") \
    X(hold,      "Hold",       B,   0,   1,   0, "") \
    X(seq_on,    "Seq",        B,   0,   1,   0, "") \
    X(seq_len,   "Seq Length", I,   1,  16,  16, "") \
    X(s01,       "Step 1",     I, -26,  24,   0, "") \
    X(s02,       "Step 2",     I, -26,  24,   0, "") \
    X(s03,       "Step 3",     I, -26,  24,  12, "") \
    X(s04,       "Step 4",     I, -26,  24,   0, "") \
    X(s05,       "Step 5",     I, -26,  24, -26, "") \
    X(s06,       "Step 6",     I, -26,  24,   0, "") \
    X(s07,       "Step 7",     I, -26,  24,   7, "") \
    X(s08,       "Step 8",     I, -26,  24,   0, "") \
    X(s09,       "Step 9",     I, -26,  24,   0, "") \
    X(s10,       "Step 10",    I, -26,  24, -25, "") \
    X(s11,       "Step 11",    I, -26,  24,  12, "") \
    X(s12,       "Step 12",    I, -26,  24,   0, "") \
    X(s13,       "Step 13",    I, -26,  24,   3, "") \
    X(s14,       "Step 14",    I, -26,  24,   0, "") \
    X(s15,       "Step 15",    I, -26,  24,  10, "") \
    X(s16,       "Step 16",    I, -26,  24,  -2, "") \
    /* FX: bucket-brigade style delay, plate reverb, two-band tone, output drive */ \
    X(dly_time,  "Dly Time",   I,   0, 100,  45, "") \
    X(dly_sync,  "Dly Sync",   B,   0,   1,   0, "") \
    X(dly_fb,    "Dly Regen",  I,   0, 100,  35, "") \
    X(dly_mod,   "Dly Mod",    I,   0, 100,  20, "") \
    X(dly_tone,  "Dly Tone",   I,   0, 100,  45, "") \
    X(dly_mix,   "Dly Mix",    I,   0, 100,   0, "") \
    X(rev_decay, "Rev Decay",  I,   0, 100,  40, "") \
    X(rev_tone,  "Rev Tone",   I,   0, 100,  50, "") \
    X(rev_mix,   "Rev Mix",    I,   0, 100,   0, "") \
    X(eq_low,    "Low",        I, -12,  12,   0, "") \
    X(eq_high,   "High",       I, -12,  12,   0, "") \
    X(drive,     "Drive",      I,   0, 100,   0, "") \
    X(width,     "Width",      I,   0, 100,  60, "") \
    /* GUTS: which circuit sits in each socket */ \
    X(g_osca,    "Osc A Model",C,   0,   2,   1, "Ideal|Solo|Five") \
    X(g_oscb,    "Osc B Model",C,   0,   3,   1, "Ideal|Solo|Five|Bottom") \
    X(g_f1,      "Filter 1",   C,   0,   6,   0, MZ_FILTERS) \
    X(g_f2,      "Filter 2",   C,   0,   6,   5, MZ_FILTERS) \
    X(g_fenv,    "F Env Model",C,   0,   3,   0, MZ_ENVS) \
    X(g_aenv,    "A Env Model",C,   0,   3,   0, MZ_ENVS) \
    X(g_prio,    "Priority",   C,   0,   2,   2, "Low|High|Last") \
    X(g_slop,    "Slop",       I,   0,   5,   1, "") \
    X(g_over,    "Overload",   B,   0,   1,   0, "") \
    X(g_scream,  "Scream",     B,   0,   1,   0, "") \
    X(g_starve,  "Starve",     I,   0, 100,   0, "") \
    X(g_punch,   "Punch",      I,   0, 100,  30, "") \
    X(g_lfoinv,  "LFO Invert", B,   0,   1,   0, "")

enum ParamIndex {
#define X(id, name, kind, mn, mx, def, ch) p_##id,
    MONOZ_PARAMS(X)
#undef X
    kParams
};

struct ParamDef { const char* id; const char* name; char kind; float mn, mx, def; const char* choices; };

inline const ParamDef& paramDef(int i)
{
    static const ParamDef k[] = {
#define X(id, name, kind, mn, mx, def, ch) { #id, name, #kind[0], (float)(mn), (float)(mx), (float)(def), ch },
        MONOZ_PARAMS(X)
#undef X
    };
    return k[i < 0 ? 0 : (i >= kParams ? kParams - 1 : i)];
}

inline void defaults(float* v) { for (int i = 0; i < kParams; ++i) v[i] = paramDef(i).def; }

// Step values: -26 = rest, -25 = tie (hold the note before), -24..+24 = semitones from the key you hold.
constexpr int kStepRest = -26, kStepTie = -25;

constexpr float kClockBeats[9] = { 0.125f, 0.16667f, 0.25f, 0.33333f, 0.5f, 0.66667f, 1.0f, 2.0f, 4.0f };

// Knob laws shared with the value texts.
float cutoffHz(float knob);      // 0..100 -> 20 Hz .. 20.5 kHz (ten octaves)
float envSec(float knob);        // 0..100 -> 2 ms .. 7 s
float lfoHz(float knob);         // 0..100 -> 0.05 .. 30 Hz
float lfo2Hz(float knob);        // 0..100 -> 0.02 .. 50 Hz
float delaySec(float knob);      // 0..100 -> 20 ms .. 1 s
float reverbSec(float knob);     // 0..100 -> 0.3 .. 9 s

} // namespace mz

#endif // MONOZ_PARAMS_H
