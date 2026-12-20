// monoz_bank.h - the factory programs. Each one is the default patch (monoz_params.h) plus the values listed.
//
// SPDX-License-Identifier: MIT
#ifndef MONOZ_BANK_H
#define MONOZ_BANK_H

#include "monoz_params.h"

#include <vector>

namespace mz {

struct Over { int index; float value; };
struct ProgDef { const char* name; std::vector<Over> over; };

// Filter models and friends, by name, so the list below reads like a patch sheet.
enum { CRISP = 0, ROUND, DRIVEN, CASCADE12, CASCADE24, RUS_LP, RUS_BP };
enum { R_F1 = 0, R_F1F2, R_F2F1, R_PAR };
enum { C_OFF = 0, C_TAPE, C_TUBE, C_DIODE, C_FOLD, C_FUZZ, C_CRUSH };
enum { POS_PRE = 0, POS_MID, POS_POST };
enum { BUS_OFF = 0, BUS_DIR, BUS_WH };
enum { D_OFF = 0, D_PITCH, D_PITCHB, D_PW, D_CUT1, D_CUT2, D_RESO, D_FB, D_COLOR, D_LEVEL };
enum { E_NORMAL = 0, E_SNAPPY, E_ONESHOT, E_PIANO };

inline const std::vector<ProgDef>& bank()
{
    static const std::vector<ProgDef> k = {
        { "Greasy Bass", {
            {p_a_pulse,1},{p_a_pw,42},{p_mix_a,78},{p_mix_suba,62},{p_b_oct,-1},{p_mix_b,40},
            {p_f1_cut,36},{p_f1_res,32},{p_f1_env,52},{p_fe_d,40},{p_fe_s,8},{p_fe_r,22},
            {p_f_route,R_F1F2},{p_g_f2,RUS_LP},{p_f2_cut,74},{p_f2_res,22},
            {p_col_type,C_TAPE},{p_col_pos,POS_POST},{p_col_amt,38},
            {p_ae_d,55},{p_ae_s,70},{p_ae_r,18},{p_g_punch,55},{p_g_fenv,E_SNAPPY},{p_eq_low,3},{p_level,67} } },
        { "Round Mound", {
            {p_g_f1,ROUND},{p_a_saw,0},{p_a_pulse,1},{p_a_pw,50},{p_b_saw,0},{p_b_tri,1},{p_b_oct,-1},{p_mix_b,85},
            {p_mix_a,55},{p_mix_subb,35},{p_f1_cut,30},{p_f1_res,10},{p_f1_env,38},{p_fe_d,48},{p_fe_s,25},
            {p_ae_s,90},{p_ae_r,24},{p_g_oscb,3},{p_eq_low,4},{p_g_punch,20},{p_level,45} } },
        { "Soviet Scream", {
            {p_g_f1,RUS_LP},{p_g_over,1},{p_g_scream,1},{p_a_pulse,1},{p_mix_a,90},{p_mix_b,70},{p_b_fine,14},
            {p_f1_cut,48},{p_f1_res,82},{p_f1_env,60},{p_fe_a,8},{p_fe_d,55},{p_fe_s,35},{p_f1_key,70},
            {p_glide,38},{p_ae_s,85},{p_ae_r,30},{p_dly_mix,28},{p_dly_time,52},{p_rev_mix,18},{p_level,61} } },
        { "Cascade Growl", {
            {p_g_f1,CASCADE24},{p_mix_a,85},{p_mix_suba,70},{p_mix_subb,45},{p_b_oct,-1},{p_mix_b,50},{p_mix_fb,58},
            {p_f1_cut,40},{p_f1_res,38},{p_f1_env,48},{p_fe_d,42},{p_fe_s,18},{p_f1_amod,22},
            {p_ae_s,75},{p_g_punch,45},{p_g_slop,2},{p_level,54} } },
        { "Acid Tape", {
            {p_seq_on,1},{p_arp_gate,55},{p_a_saw,1},{p_mix_a,90},{p_f1_cut,34},{p_f1_res,74},{p_f1_env,62},
            {p_fe_d,30},{p_fe_s,0},{p_f1_vel,60},{p_glide,30},{p_ae_d,40},{p_ae_s,60},{p_ae_r,12},
            {p_col_type,C_TAPE},{p_col_amt,55},{p_col_pos,POS_POST},{p_dly_sync,1},{p_dly_mix,30},{p_dly_fb,45},
            {p_s05,0},{p_s10,-25},{p_g_fenv,E_SNAPPY},{p_level,80} } },
        { "Wobble Works", {
            {p_g_f1,DRIVEN},{p_a_pulse,1},{p_mix_suba,75},{p_mix_a,85},{p_b_oct,-1},{p_mix_b,60},
            {p_f1_cut,32},{p_f1_res,45},{p_f1_env,10},{p_lfo_sync,1},{p_clk_div,4},{p_m_lfo,62},{p_m_lfo_wh,0},
            {p_d_filt,BUS_DIR},{p_d_afreq,BUS_OFF},{p_d_bfreq,BUS_OFF},{p_ae_s,95},{p_ae_r,15},{p_level,69} } },
        { "Rubber Sync", {
            {p_a_sync,1},{p_a_oct,1},{p_a_tune,5},{p_mix_a,90},{p_mix_b,0},{p_m_fenv,55},{p_d_afreq,BUS_DIR},
            {p_m_lfo,0},{p_fe_a,0},{p_fe_d,58},{p_fe_s,15},{p_f1_cut,72},{p_f1_res,18},{p_f1_env,20},
            {p_glide,25},{p_ae_s,85},{p_dly_mix,32},{p_dly_time,48},{p_rev_mix,20},{p_col_type,C_TUBE},{p_col_amt,30},{p_level,68} } },
        { "Fifth Avenue", {
            {p_b_tune,7},{p_mix_b,75},{p_mix_a,80},{p_a_pulse,1},{p_a_saw,0},{p_a_pw,35},{p_f1_cut,58},{p_f1_res,28},
            {p_f1_env,35},{p_fe_d,52},{p_fe_s,40},{p_glide,35},{p_glide_auto,0},{p_ae_s,90},{p_ae_r,35},
            {p_dly_mix,38},{p_dly_time,58},{p_dly_fb,45},{p_rev_mix,25},{p_level,72} } },
        { "Sub Zero", {
            {p_a_saw,0},{p_mix_a,0},{p_b_saw,0},{p_b_tri,1},{p_mix_b,95},{p_mix_subb,55},{p_b_oct,0},{p_b_fine,0},
            {p_g_oscb,3},{p_g_f1,ROUND},{p_f1_cut,28},{p_f1_res,5},{p_f1_env,25},{p_fe_d,35},{p_fe_s,30},
            {p_ae_s,100},{p_ae_r,20},{p_g_punch,10},{p_eq_low,5},{p_g_slop,0},{p_level,53} } },
        { "Parallel Lines", {
            {p_f_route,R_PAR},{p_g_f1,CRISP},{p_g_f2,RUS_BP},{p_f_bal,45},{p_a_pulse,1},{p_mix_a,85},{p_mix_b,65},
            {p_f1_cut,30},{p_f1_res,20},{p_f1_env,30},{p_f2_cut,66},{p_f2_res,70},{p_f2_env,45},{p_fe_d,55},{p_fe_s,20},
            {p_lfo2_dest,D_CUT2},{p_lfo2_amt,35},{p_lfo2_rate,30},{p_ae_s,85},{p_rev_mix,22},{p_level,81} } },
        { "Tube Tenor", {
            {p_g_f1,CASCADE12},{p_a_pulse,1},{p_a_saw,0},{p_a_pw,30},{p_mix_a,90},{p_mix_b,45},{p_b_tri,1},{p_b_saw,0},
            {p_f1_cut,60},{p_f1_res,35},{p_f1_env,25},{p_fe_a,20},{p_fe_d,60},{p_fe_s,55},{p_at_cut,40},
            {p_col_type,C_TUBE},{p_col_pos,POS_PRE},{p_col_amt,45},{p_glide,30},{p_ae_a,8},{p_ae_s,90},{p_ae_r,35},
            {p_m_lfo,22},{p_dly_mix,30},{p_rev_mix,28},{p_level,67} } },
        { "Fuzz Hornet", {
            {p_col_type,C_FUZZ},{p_col_pos,POS_PRE},{p_col_amt,35},{p_col_tone,40},{p_a_saw,1},{p_a_pulse,1},
            {p_mix_a,90},{p_mix_b,80},{p_b_fine,18},{p_g_f1,DRIVEN},{p_f1_cut,50},{p_f1_res,40},{p_f1_env,45},
            {p_fe_d,50},{p_fe_s,30},{p_ae_s,85},{p_dly_mix,24},{p_level,71} } },
        { "Wow Bass", {
            {p_f_route,R_F2F1},{p_g_f2,RUS_LP},{p_g_f1,CASCADE24},{p_col_type,C_DIODE},{p_col_pos,POS_MID},{p_col_amt,45},
            {p_a_pulse,1},{p_mix_suba,60},{p_f2_cut,44},{p_f2_res,62},{p_f2_env,55},{p_f1_cut,62},{p_f1_res,10},
            {p_f1_env,20},{p_fe_a,12},{p_fe_d,45},{p_fe_s,15},{p_ae_s,80},{p_ae_r,18},{p_level,79} } },
        { "Fold Bell", {
            {p_a_saw,0},{p_a_pulse,0},{p_mix_a,0},{p_b_saw,0},{p_b_tri,1},{p_mix_b,90},{p_b_oct,1},
            {p_col_type,C_FOLD},{p_col_pos,POS_PRE},{p_col_amt,42},{p_me_dest,D_COLOR},{p_me_amt,60},{p_me_d,55},
            {p_f1_cut,74},{p_f1_res,12},{p_f1_env,15},{p_g_aenv,E_PIANO},{p_ae_d,62},{p_ae_s,40},{p_ae_r,45},
            {p_dly_mix,35},{p_dly_time,55},{p_rev_mix,38},{p_rev_decay,55},{p_level,75} } },
        { "Clang Mod", {
            {p_m_oscb,48},{p_m_oscb_wh,0},{p_d_afreq,BUS_DIR},{p_d_filt,BUS_DIR},{p_m_lfo,0},{p_b_tune,7},{p_b_oct,1},
            {p_mix_a,90},{p_mix_b,0},{p_a_pulse,1},{p_a_saw,0},{p_f1_cut,55},{p_f1_res,30},{p_f1_env,40},
            {p_fe_d,48},{p_fe_s,10},{p_g_aenv,E_PIANO},{p_ae_d,58},{p_ae_s,50},{p_ae_r,40},{p_rev_mix,30},{p_mix_suba,50},{p_col_type,C_TAPE},{p_col_pos,POS_POST},{p_col_amt,40},{p_level,73} } },
        { "Arp Glass", {
            {p_arp_mode,1},{p_arp_oct,2},{p_arp_gate,45},{p_clk_div,2},{p_a_saw,0},{p_a_pulse,1},{p_a_pw,25},
            {p_mix_a,85},{p_mix_b,50},{p_b_oct,1},{p_b_tri,1},{p_b_saw,0},{p_g_f1,CASCADE12},{p_f1_cut,56},{p_f1_res,42},
            {p_f1_env,42},{p_fe_d,34},{p_fe_s,0},{p_ae_d,42},{p_ae_s,30},{p_ae_r,30},{p_dly_sync,1},{p_dly_mix,40},
            {p_dly_fb,50},{p_rev_mix,28},{p_level,63} } },
        { "Crushed Velvet", {
            {p_col_type,C_CRUSH},{p_col_pos,POS_MID},{p_col_amt,48},{p_f_route,R_F1F2},{p_g_f1,ROUND},{p_g_f2,CASCADE12},
            {p_a_pulse,1},{p_mix_b,70},{p_b_oct,-1},{p_f1_cut,52},{p_f1_res,25},{p_f1_env,35},{p_f2_cut,70},{p_f2_res,30},
            {p_fe_d,50},{p_fe_s,30},{p_ae_s,85},{p_ae_r,30},{p_rev_mix,20},{p_level,84} } },
        { "PWM Solo", {
            {p_a_saw,0},{p_a_pulse,1},{p_b_saw,0},{p_b_pulse,1},{p_mix_a,80},{p_mix_b,80},{p_b_fine,9},
            {p_m_lfo,38},{p_m_lfo_wh,0},{p_d_apw,BUS_DIR},{p_d_bpw,BUS_DIR},{p_d_afreq,BUS_OFF},{p_d_bfreq,BUS_OFF},
            {p_lfo_rate,38},{p_f1_cut,62},{p_f1_res,15},{p_f1_env,20},{p_fe_a,35},{p_fe_d,60},{p_fe_s,60},
            {p_ae_a,30},{p_ae_s,95},{p_ae_r,48},{p_rev_mix,40},{p_rev_decay,58},{p_dly_mix,20},{p_level,47} } },
        { "Thump Kick", {
            {p_g_aenv,E_ONESHOT},{p_g_fenv,E_ONESHOT},{p_a_saw,0},{p_mix_a,0},{p_b_saw,0},{p_b_tri,1},{p_mix_b,100},
            {p_b_oct,0},{p_me_dest,D_PITCH},{p_me_amt,70},{p_me_d,22},{p_f1_cut,46},{p_f1_res,0},{p_f1_env,40},
            {p_fe_d,25},{p_fe_s,0},{p_fe_r,20},{p_ae_d,48},{p_ae_s,0},{p_ae_r,30},{p_col_type,C_TAPE},{p_col_amt,50},
            {p_g_punch,80},{p_amp_vel,60},{p_g_slop,0},{p_level,99} } },
        { "Repeat Offender", {
            {p_repeat,1},{p_lfo_rate,68},{p_m_lfo,0},{p_a_pulse,1},{p_mix_suba,50},{p_g_f1,DRIVEN},{p_f1_cut,44},
            {p_f1_res,50},{p_f1_env,50},{p_fe_d,40},{p_fe_s,0},{p_ae_d,46},{p_ae_s,10},{p_ae_r,15},{p_dly_mix,30},
            {p_dly_time,50},{p_level,100} } },
        { "Drone Reactor", {
            {p_drone,1},{p_b_lo,1},{p_b_kbd,0},{p_b_tune,5},{p_b_tri,1},{p_b_saw,0},{p_m_oscb,45},{p_d_filt,BUS_DIR},
            {p_d_afreq,BUS_OFF},{p_m_lfo,0},{p_a_pulse,1},{p_a_oct,-1},{p_mix_suba,70},{p_mix_fb,45},
            {p_f_route,R_F1F2},{p_g_f1,CASCADE24},{p_g_f2,RUS_BP},{p_f1_cut,46},{p_f1_res,55},{p_f2_cut,60},{p_f2_res,60},
            {p_lfo2_dest,D_CUT2},{p_lfo2_amt,45},{p_lfo2_rate,12},{p_rev_mix,45},{p_rev_decay,70},{p_dly_mix,30},
            {p_dly_fb,60},{p_level,59} } },
        { "Starved Lead", {
            {p_g_f1,RUS_LP},{p_g_starve,60},{p_g_over,1},{p_a_saw,1},{p_mix_a,90},{p_mix_b,70},{p_b_oct,1},{p_b_fine,-8},
            {p_f1_cut,62},{p_f1_res,55},{p_f1_env,30},{p_f1_key,80},{p_fe_d,55},{p_fe_s,45},{p_glide,32},
            {p_ae_s,90},{p_ae_r,30},{p_dly_mix,34},{p_dly_time,54},{p_rev_mix,22},{p_level,58} } },
        { "Noise Tide", {
            {p_mix_a,0},{p_mix_noise,100},{p_g_f1,RUS_BP},{p_f1_cut,50},{p_f1_res,45},{p_f1_env,0},{p_lfo2_dest,D_CUT1},
            {p_lfo2_amt,60},{p_lfo2_rate,10},{p_f1_key,100},{p_ae_a,55},{p_ae_s,100},{p_ae_r,60},{p_rev_mix,50},
            {p_rev_decay,75},{p_dly_mix,30},{p_col_type,C_TUBE},{p_col_pos,POS_POST},{p_col_amt,60},{p_drive,35},{p_level,66} } },
        { "Init Saw", {
            {p_m_lfo,0},{p_f1_cut,80},{p_f1_res,0},{p_f1_env,0},{p_f1_vel,0},{p_amp_vel,0},{p_ae_s,100},{p_ae_r,10},
            {p_g_osca,0},{p_g_oscb,0},{p_g_slop,0},{p_g_punch,0},{p_b_fine,0},{p_level,60} } },
    };
    return k;
}

inline int numPrograms() { return (int)bank().size(); }
inline const char* programName(int i) { return bank()[(size_t)(i < 0 ? 0 : (i >= numPrograms() ? numPrograms() - 1 : i))].name; }
inline void programValues(int i, float* v)
{
    defaults(v);
    if (i < 0 || i >= numPrograms()) return;
    for (const Over& o : bank()[(size_t)i].over)
        if (o.index >= 0 && o.index < kParams) v[o.index] = o.value;
}

} // namespace mz

#endif // MONOZ_BANK_H
