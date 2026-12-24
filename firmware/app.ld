/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca memory map.
 * Code + constants execute in place from XIP (app.bin offset 0 = 0x02000120).
 * 0x01C00000..0x01C07F00 holds .ram_text (code that must run while the flash
 * is busy: the flash driver), .c1_text (the second core's waiting loop, fm1_cpu1.h) and, after them, .lowram
 * (sloop-lab: the reverb lines, the second core's stacks and the render split's scratch; before this patch that
 * SRAM sat unused: Felucca kept 0x01C06000..0x01C08000 for RAM-run debug, which SLOOP has no build for). crt0.S
 * writes the SPL's state at 0x01C07F20: the region stops at 0x01C07F00. main.c proves and zeroes .lowram at boot.
 * RAM  : .data/.bss (96 KiB)
 * POOL : big zero-initialised buffers (FX lines, canvases), section .pool
 * STACKS with 256-byte guard bands; NOINIT survives resets and UBOOT entry.
 * 0x01C7FD50.. is reserved: boot_info, boot-state mailbox, vector table. */
MEMORY
{
    XIP    (rx)  : ORIGIN = 0x02000120, LENGTH = 0x85FBC
    RAMTEXT (rwx): ORIGIN = 0x01C00000, LENGTH = 0x7F00
    RAM    (rwx) : ORIGIN = 0x01C08000, LENGTH = 96K
    POOL   (rw)  : ORIGIN = 0x01C20000, LENGTH = 0x54000
    NOINIT (rw)  : ORIGIN = 0x01C7C000, LENGTH = 0x3D50
}
SECTIONS
{
    /* LIVEnPERF 2.7: after crt0, the code every block of audio runs, in a fixed order: no screen made larger moves it.
     * The groups are named in engines.c and felucca.c (#pragma clang section); JieLi's clang 4.0.1 does not know the
     * pragma (QA) and leaves each function in .text.<name>, so they are listed here by name, tools/lnp_order.py
     * (a compiler that knows it: the four .text.lnp_ sections after the list, the same order) */
    .text : { KEEP(*(.text.crt0))
        /* lnp_order: begin (tools/lnp_order.py) */
        /* a */ *(.text.fm1_alnk0_irq) *(.text.shed_voice) *(.text.audio_block) *(.text.audio_gate)
          *(.text.cpu1_load_half) *(.text.voice_kill) *(.text.lowest_held) *(.text.mix_block) *(.text.events_block)
          *(.text.duck_block) *(.text.cpu1_on) *(.text.units_split) *(.text.cpu1_run) *(.text.cpu1_units_job)
          *(.text.mix_units) *(.text.cpu1_ticks) *(.text.cpu1_wait) *(.text.punch_freeze_feed) *(.text.fx_buses)
          *(.text.clamp) *(.text.dust_process) *(.text.punch_process) *(.text.djf_process) *(.text.out_fade)
          *(.text.master_pre) *(.text.out_mix) *(.text.knee) *(.text.master_pre_usb) *(.text.lim_block)
          *(.text.seq_out_all_off) *(.text.lnp_bg_block) *(.text.mclk_on) *(.text.click_on) *(.text.seq_start)
          *(.text.seq_stop) *(.text.lnp_count_in) *(.text.lnp_grid_block) *(.text.mclk_adv) *(.text.clkout_block)
          *(.text.ft_block) *(.text.live_block) *(.text.kh_release) *(.text.strum_cancel) *(.text.trk_all_off)
          *(.text.arp_remove) *(.text.engine_block) *(.text.arp_end) *(.text.kh_any) *(.text.kh_on)
          *(.text.keyboard_block) *(.text.drum_audition_poll) *(.text.strum_block) *(.text.mclk_event)
          *(.text.midi_track) *(.text.lnp_midi_panic) *(.text.lnp_midi_rac) *(.text.lnp_on_show_msg)
          *(.text.lnp_on_rmt_msg) *(.text.lnp_on_at_msg) *(.text.midi_pedal) *(.text.midi_cc) *(.text.midi_bend)
          *(.text.midi_sel_again) *(.text.midi_sel_set) *(.text.midi_sel_get) *(.text.midi_learned) *(.text.trk_index)
          *(.text.midi_route) *(.text.drum_input) *(.text.midi_drum_lane) *(.text.vel_lvl) *(.text.step_in_push)
          *(.text.input_on) *(.text.input_off) *(.text.lnp_on_ui_req) *(.text.seq_tick) *(.text.click_tick)
          *(.text.roll_block) *(.text.arp_tick) *(.text.seq_out_track_off) *(.text.midi_out_note) *(.text.lnp_inbar)
          *(.text.seq_reset_tracks) *(.text.lnp_pled_blk) *(.text.slicer_start) *(.text.srec_stop)
          *(.text.seq_release) *(.text.locks_restore) *(.text.live_has) *(.text.trk_note_off) *(.text.seq_out_off)
          *(.text.kh_has) *(.text.mono_remove) *(.text.trk_nvoice) *(.text.mono_pick) *(.text.mono_play)
          *(.text.pe_moved) *(.text.pe_rmp) *(.text.pe_was) *(.text.tsvf_coef) *(.text.pe_rmp_next) *(.text.osc_pulse)
          *(.text.osc_tri) *(.text.osc_sine) *(.text.blep) *(.text.osc_saw) *(.text.mulq15) *(.text.noise32)
          *(.text.softclip) *(.text.tsvf_lp) *(.text.amp_at) *(.text.sine_i) *(.text.voice_amp) *(.text.uni_turns)
          *(.text.soft_knee) *(.text.mulq16) *(.text.lad_gk) *(.text.lad_k) *(.text.lfo_wave) *(.text.lad4)
          *(.text.lad_tpt) *(.text.swell_again) *(.text.swell_fall) *(.text.bbd_ensemble) *(.text.bbd_feed)
          *(.text.bbd_tri) *(.text.bbd_read) *(.text.mulq15l) *(.text.lnp_vel_played) *(.text.voice_room)
          *(.text.voice_start) *(.text.unison_spread) *(.text.glide_set) *(.text.voices_busy) *(.text.voice_victim)
          *(.text.eng_sampled) *(.text.glide_ticks) *(.text.lock_write) *(.text.lock_desc) *(.text.p_lockable)
          *(.text.lnp_six) *(.text.trk_note_on) *(.text.drum_on) *(.text.voice_alloc) *(.text.drum_kit)
          *(.text.lane_of_note) *(.text.lnp_ukt_at) *(.text.drum_synth_on) *(.text.dsu_kit) *(.text.drum_usr_zone)
          *(.text.drum_pick) *(.text.drum_zone_of) *(.text.dbt_of) *(.text.ds_lane) *(.text.dv_choke) *(.text.dbt_on)
          *(.text.ds_lg) *(.text.ds_on) *(.text.dv_trigger) *(.text.ds_k32) *(.text.ds_inc) *(.text.ds_blocks)
          *(.text.ds_onepole) *(.text.ds_filter) *(.text.dsu_valid) *(.text.dsu_defaults) *(.text.dsu_from_factory)
          *(.text.rec_release) *(.text.live_set) *(.text.trk_len) *(.text.xf_tail) *(.text.audition_block)
          *(.text.ext_keys_block) *(.text.layer_buttons) *(.text.roll_end) *(.text.key_up) *(.text.key_down)
          *(.text.lvl_vel) *(.text.trk_midi_ch) *(.text.layer_now) *(.text.smk_vel_lvl) *(.text.scale_up)
          *(.text.scale_mask) *(.text.key_lvl) *(.text.lnp_ly_mask) *(.text.lk_push) *(.text.chord_revoice)
          *(.text.lnp_on_key_up) *(.text.chord_mods) *(.text.chord_play_notes) *(.text.input_off_now)
          *(.text.chord_mod_of_key) *(.text.chord_notes) *(.text.sort_notes) *(.text.seq_has) *(.text.punch_fx_of_key)
          *(.text.lane_of_key) *(.text.key_lvl_of) *(.text.roll_start) *(.text.kb_map) *(.text.key_vel)
          *(.text.lnp_on_key_down) *(.text.punch_key) *(.text.roll_den) *(.text.grid_den) *(.text.roll_hit)
          *(.text.grid_swing) *(.text.rec_target) *(.text.seq_out_on) *(.text.arm_start) *(.text.rec_note)
          *(.text.trk_grid) *(.text.trk_div) *(.text.grid_at) *(.text.swings) *(.text.swing_units) *(.text.undo_mark)
          *(.text.chain_notes) *(.text.rh_has) *(.text.rh_held) *(.text.chain_end) *(.text.step_add)
          *(.text.cont_notes) *(.text.rec_micro_set) *(.text.drum_set) *(.text.kb_pitch) *(.text.mclk_tempo)
          *(.text.midi_own) *(.text.sus_set) *(.text.lnp_ctlh_msg) *(.text.lnp_ctlh_pad) *(.text.lnp_rmt_btn)
          *(.text.lnp_rmt_steps) *(.text.lnp_bounce) *(.text.remote_cc) *(.text.lnp_rmt_msg0) *(.text.lnp_rmt_mus_off)
          *(.text.punch_key_of_fx) *(.text.cc74_slot) *(.text.lnp_on_cc_mix) *(.text.ml_free_cc) *(.text.ml_id)
          *(.text.midi_cc_set) *(.text.rec_hit) *(.text.dstep_set) *(.text.lnp_on_input) *(.text.arp_add)
          *(.text.trk_note_chord) *(.text.arp_psteps) *(.text.pat_dur) *(.text.kb_scaled) *(.text.lnp_tap_apply)
          *(.text.lnp_clk_add) *(.text.lnp_resync_trk) *(.text.micro_units) *(.text.step_plays) *(.text.lock_step)
          *(.text.rec_hold) *(.text.drum_step) *(.text.lnp_on_mel_tick) *(.text.seq_ratchets) *(.text.step_fill)
          *(.text.dstep_mask) *(.text.roll_lanes) *(.text.lnp_dmask) *(.text.dstep_lvl) *(.text.dstep_rat)
          *(.text.roll_has) *(.text.step_vel) *(.text.lnp_on_arp_new) *(.text.lnp_on_arp_tick) *(.text.arp_step)
          *(.text.arp_pat_step) *(.text.lnp_pch_tot) *(.text.lnp_pat_ev) *(.text.arp_play) *(.text.arp_list)
          *(.text.arp_pick) *(.text.lnp_on_arp_list) *(.text.lfo_sync_inc) *(.text.mix_part) *(.text.mix_drums)
          *(.text.mix_part_run) *(.text.gain_next) *(.text.track_render) *(.text.slicer_busy) *(.text.slicer_track)
          *(.text.ins_rest) *(.text.lnp_side_rest) *(.text.tflt_snap) *(.text.track_dist) *(.text.track_insert)
          *(.text.djf_block) *(.text.tflt_reso) *(.text.tflt_run) *(.text.lnp_side_of) *(.text.mix_glide)
          *(.text.lnp_side_mix) *(.text.track_lfo_tick) *(.text.esync_coef) *(.text.lnp_at_glide) *(.text.env_tick)
          *(.text.lnp_no_voice) *(.text.esync_one) *(.text.sl_enter) *(.text.sl_seg) *(.text.sl_pattern)
          *(.text.ins_run) *(.text.ins_mixq) *(.text.ins_swept) *(.text.ins_drive) *(.text.ins_rmp) *(.text.ins_tri)
          *(.text.ins_mix) *(.text.ins_bits_sh) *(.text.ins_lpk) *(.text.ins_shape) *(.text.ins_adaa)
          *(.text.ins_aint) *(.text.ins_lnc) *(.text.djf_fine) *(.text.djf_run) *(.text.djf_lp) *(.text.drw_side)
          *(.text.bbd_side_of) *(.text.slicer_drums) *(.text.drum_insert) *(.text.click_render) *(.text.drums_render)
          *(.text.drums_render_mono) *(.text.drums_mix) *(.text.dr_ramps) *(.text.dbt_render) *(.text.ds_render)
          *(.text.beat_run) *(.text.beat_tail) *(.text.dv_setup) *(.text.dv_uses_metal) *(.text.dv_metal_tune)
          *(.text.dv_metal_run) *(.text.dv_run) *(.text.beat_gain) *(.text.dv_knee) *(.text.dv_setup_kit)
          *(.text.dv_tau_of) *(.text.dv_at) *(.text.dv_k) *(.text.dv_kb) *(.text.dv_drive) *(.text.dv_svf)
          *(.text.dv_cut) *(.text.dv_pole) *(.text.dv_hp1) *(.text.dv_exp2) *(.text.dv_strike) *(.text.dv_metal_mix)
          *(.text.dv_kick_run) *(.text.dv_snare_run) *(.text.dv_clap_run) *(.text.dv_hat_run) *(.text.dv_tom_run)
          *(.text.dv_rim_run) *(.text.dv_bell_run) *(.text.dv_out) *(.text.dv_init) *(.text.dv_slow) *(.text.dv_bp)
          *(.text.ds_control) *(.text.ds_alive) *(.text.delay_samples) *(.text.crush_bits) *(.text.punch_rec)
          *(.text.punch_start) *(.text.punch_past) *(.text.beat_samples) *(.text.clk_samples) *(.text.px_kill_run)
          *(.text.punch_owns) *(.text.ring_raw_q16) *(.text.ring_raw) *(.text.punch_fb) *(.text.punch_ring_fx)
          *(.text.px_loop) *(.text.px_replay) *(.text.ring_at) *(.text.ring_q16) *(.text.dc_block) *(.text.lowcut1)
          *(.text.cpu1_boot) *(.text.audio_init) *(.text.audio_voice_look) *(.text.lnp_ukt_take) *(.text.dsu_fix_kit)
          *(.text.lnp_ukt_ok) *(.text.lnp_ukt_fix) *(.text.dsu_fix_sound) *(.text.sound_change) *(.text.steps_clear)
          *(.text.locks_clear) *(.text.rec_follow) *(.text.cpu1_selftest) *(.text.cpu1_lcg) *(.text.lnp_ukt_any)
          *(.text.lnp_ukt_part) *(.text.lnp_ui_midi) *(.text.cpu1_stack_free) *(.text.ft_owns_press)
          *(.text.lnp_kit_nm) *(.text.lnp_syn_mod) *(.text.dstep_has) *(.text.span_notes) *(.text.span_set)
          *(.text.span_len) *(.text.span_chain) *(.text.span_drop) *(.text.step_pure_cont) *(.text.span_in)
          *(.text.sp_on) *(.text.span_cont_all) *(.text.dstep_clr) *(.text.lock_del) *(.text.step_fill_set)
          *(.text.audition_lane) *(.text.audition_req) *(.text.step_locked) *(.text.rec_begin) *(.text.lnp_on_enc)
          *(.text.audition_step) *(.text.lock_find) *(.text.arp_pat_ev) *(.text.key_of_lane) *(.text.drum_tweaked)
          *(.text.audio_out_quiet) *(.text.uac_tap) *(.text.uac_tap48) *(.text.uac_render_start) *(.text.eng_live)
          *(.text.vel_map_e) *(.text.vel_map_t)
        /* b */ *(.text.phys_poly) *(.text.analog_note_on) *(.text.analog_render) *(.text.analog_desc)
          *(.text.analog_render_f) *(.text.analog_tap) *(.text.sample_note_on) *(.text.sample_render) *(.text.smp_res)
          *(.text.smp_zone) *(.text.pow2_q16) *(.text.sample_next) *(.text.formant_note_on) *(.text.formant_render)
          *(.text.formant_block) *(.text.vowel_at) *(.text.fmt_ratio) *(.text.fres_coef) *(.text.noise_note_on)
          *(.text.noise_render) *(.text.noise_desc) *(.text.noise_lvl) *(.text.noise_inc64) *(.text.noise_inc)
          *(.text.isqrt32) *(.text.je_cut_glide) *(.text.cents_inc) *(.text.je_key16) *(.text.acid_note_on)
          *(.text.acid_render) *(.text.strings_note_on) *(.text.strings_render) *(.text.strings_amp)
          *(.text.strings_spread) *(.text.strings_post) *(.text.tine_note_on) *(.text.tine_render)
          *(.text.tine_spread) *(.text.tine_post) *(.text.clav_note_on) *(.text.clav_render) *(.text.slice_note_on)
          *(.text.slice_render) *(.text.slice_amp) *(.text.slice_spread) *(.text.slc_get) *(.text.slc_count)
          *(.text.slc_bounds) *(.text.slc_rb) *(.text.slc_gpos) *(.text.slc_rev) *(.text.slc_fwd)
          *(.text.slc_bounds_v) *(.text.slc_fill) *(.text.slc_dec_at) *(.text.slc_dec_next) *(.text.wave_note_on)
          *(.text.wave_render) *(.text.wave_spread) *(.text.wt_at) *(.text.wt_read) *(.text.supersaw_note_on)
          *(.text.supersaw_render) *(.text.supersaw_spread) *(.text.ssw_of) *(.text.la_note_on) *(.text.la_render)
          *(.text.la_spread) *(.text.la_step) *(.text.la_osc) *(.text.la_isqrt) *(.text.reed_note_on)
          *(.text.reed_render) *(.text.reed_spread) *(.text.reed_of) *(.text.phys_note_on) *(.text.phys_render)
          *(.text.phys_desc) *(.text.phys_slot_of) *(.text.phys_reset) *(.text.px_modal_block) *(.text.px_memb_block)
          *(.text.px_modal_run) *(.text.px_string_block) *(.text.px_string_excite) *(.text.px_string_run)
          *(.text.phys_symp_pitches) *(.text.px_symp_block) *(.text.px_symp_run) *(.text.px_m) *(.text.px_stiff)
          *(.text.px_modal_exciter) *(.text.px_modal_q) *(.text.px_sin) *(.text.px_svf_coef) *(.text.px_clamp)
          *(.text.px_exp2) *(.text.px_fasttan) *(.text.px_rand) *(.text.px_csvf_coef) *(.text.px_period)
          *(.text.px_atan2t) *(.text.px_isqrt64) *(.text.px_atan) *(.text.px_csvf_pass) *(.text.px_hermite)
          *(.text.analog_spread) *(.text.noise_spread) *(.text.sample_spread) *(.text.smp_user_scan)
          *(.text.smp_user_xip) *(.text.slc_user_scan) *(.text.smp_zone_ok) *(.text.slc_scan) *(.text.slc_dec_st)
        /* c */ *(.text.cz_note_on) *(.text.cz_render) *(.text.cz_amp) *(.text.phase_spread) *(.text.phase_from25)
          *(.text.phase_cdesc) *(.text.phase_xshow) *(.text.phase_touch) *(.text.cz_sig) *(.text.cz_lim)
          *(.text.cz_levels) *(.text.cz_cfg) *(.text.cz_lines) *(.text.cz_path) *(.text.cz_fold_gain) *(.text.cz_exp)
          *(.text.cz_tf) *(.text.cz_win) *(.text.cz_line) *(.text.cz_segs) *(.text.cz_cos) *(.text.cz_amp1)
          *(.text.cz_kfa) *(.text.cz_lin) *(.text.cz_step) *(.text.organ_note_on) *(.text.organ_render)
          *(.text.organ_block) *(.text.organ_cdesc) *(.text.tone_map) *(.text.tone_join) *(.text.tone_fold)
          *(.text.tone_rob) *(.text.fm6_note_on) *(.text.fm6_render) *(.text.fm6_desc) *(.text.fm6_block)
          *(.text.fm6_done) *(.text.fm6_from25) *(.text.fm6_cdesc) *(.text.fm6_note_of) *(.text.fm6_sync)
          *(.text.fm6_note_init) *(.text.fm6_vel) *(.text.fm6_lfo_key) *(.text.fm6_carriers) *(.text.fm6_yei_eg)
          *(.text.fm6_lfo_reset) *(.text.fm6_scaleout) *(.text.fm6_scale_level) *(.text.fm6_scale_vel)
          *(.text.fm6_env_init) *(.text.fm6_scale_rate) *(.text.fm6_osc_base) *(.text.fm6_penv_init)
          *(.text.fm6_scale_curve) *(.text.fm6_env_advance) *(.text.fm6_penv_advance) *(.text.fm6_note_key)
          *(.text.fm6_note_logfreq) *(.text.fm6_note_compute) *(.text.fm6_env_key) *(.text.fm6_penv_key)
          *(.text.fm6_penv_get) *(.text.fm6_env_get) *(.text.fm6_freq) *(.text.fm6_mant) *(.text.fm6_core_render)
          *(.text.fm6_exp2) *(.text.fm6_op_fb) *(.text.fm6_op_run) *(.text.fm6_sin) *(.text.fm6_lfo_sample)
          *(.text.fm6_lfo_delay) *(.text.fm6_note_done) *(.text.fm6_relink) *(.text.fm6_slot_get)
          *(.text.mini_note_on) *(.text.mini_render) *(.text.ladder_spread) *(.text.ladder_from25) *(.text.mini_track)
          *(.text.mini_contour) *(.text.mini_wave) *(.text.mini_part) *(.text.mini_saw) *(.text.dco_note_on)
          *(.text.dco_render) *(.text.dco_amp) *(.text.dco_block) *(.text.dco_spread) *(.text.dco_post)
          *(.text.dco_fenv) *(.text.dco_from25) *(.text.dco_cdesc) *(.text.dco_of) *(.text.juno_note_on)
          *(.text.juno_lfo_rest) *(.text.juno_drain) *(.text.juno_cut_mod) *(.text.juno_render) *(.text.juno_gq)
          *(.text.juno_div24) *(.text.juno_env) *(.text.juno_amp) *(.text.juno_env_step) *(.text.jenv_atk)
          *(.text.juno_mul) *(.text.jenv_dr) *(.text.juno_vib) *(.text.juno_loop_adv) *(.text.juno_lfo_inc)
          *(.text.juno_lfo_smooth) *(.text.juno_lfo_fade) *(.text.jlfo_pass) *(.text.juno_chorus) *(.text.jch_feed)
          *(.text.jch_pre) *(.text.dco_abs) *(.text.dco_decay) *(.text.c80_note_on) *(.text.c80_render)
          *(.text.c80_block) *(.text.c80_spread) *(.text.blade_post) *(.text.blade_from25) *(.text.c80_part)
          *(.text.c80_k) *(.text.blade_accent) *(.text.c80_wave) *(.text.c80_sine) *(.text.c80_coef) *(.text.c80_mul)
          *(.text.c80_saw) *(.text.c80_g) *(.text.c80_ring) *(.text.ju8_note_on) *(.text.ju8_render) *(.text.ju8_amp)
          *(.text.ju8_desc) *(.text.ju8_block) *(.text.ju8_cdesc) *(.text.ju8_voice) *(.text.ju8_phases)
          *(.text.ju8_lead) *(.text.ju8_env1) *(.text.ju8_rand24) *(.text.ju8_inc) *(.text.ju8_mulq) *(.text.ju8_g_of)
          *(.text.ju8_xsync) *(.text.ju8_osc2) *(.text.ju8_xbell) *(.text.ju8_osc) *(.text.ju8_sync) *(.text.ju8_xosc)
          *(.text.ju8_mulh) *(.text.ju8_vcf) *(.text.ju8_inc64) *(.text.ju8_tri) *(.text.ju8_saw) *(.text.ju8_sine)
          *(.text.ju8_wave_raw) *(.text.ju8_saw_plain) *(.text.ju8_satq) *(.text.obx_note_on) *(.text.obx_render)
          *(.text.obx_soft) *(.text.obx_blk) *(.text.obx_spread) *(.text.obx_post) *(.text.obx_nofenv)
          *(.text.obx_cdesc) *(.text.obx_ph2) *(.text.obx_part) *(.text.obx_lead) *(.text.obx_voice) *(.text.obx_clip)
          *(.text.obx_pw) *(.text.obx_saws) *(.text.obx_run) *(.text.obx_sync) *(.text.obx_hi) *(.text.obx_g)
          *(.text.obx_lp4) *(.text.obx_lp2) *(.text.obx_level) *(.text.obx_saw) *(.text.obx_far) *(.text.obx_naive)
          *(.text.obx_uhi) *(.text.obx_amped) *(.text.obx_amp) *(.text.obx_block) *(.text.obx_k2) *(.text.fm6_spread)
          *(.text.org_reg_live) *(.text.org_fac_live) *(.text.fm6_track_loaded) *(.text.fm6_load_slot)
          *(.text.fm6_unpack) *(.text.fm6_set_patch) *(.text.fm6_sanitize) *(.text.fm6_max) *(.text.dco_rest)
          *(.text.fm6_eff_drop) *(.text.lnp_b3_law) *(.text.organ_side) *(.text.fm6_init) *(.text.org_fac_keep)
          *(.text.fm6_view) *(.text.fm6_pack) *(.text.fm6_own) *(.text.fm6_poll) *(.text.fm6_ops)
        /* d */ *(.text.pro_note_on) *(.text.pro_render) *(.text.pro_amp) *(.text.polymod_spread) *(.text.pro_fenv)
          *(.text.polymod_from25) *(.text.pro_render_new) *(.text.pro_exp) *(.text.pro_track) *(.text.pro_coef)
          *(.text.pro_saw) *(.text.pro_plain) *(.text.pro_osc) *(.text.lnp_pro_fak) *(.text.lnp_pro_fax)
          *(.text.polymod_swv) *(.text.lnp_pro_cutn) *(.text.pro_sw_set) *(.text.pro_sw_get) *(.text.pro_sw_new)
          *(.text.pro_sw_lfs) *(.text.pro_sw_set_wmd) *(.text.pro_sw_wmd) *(.text.pro_sw_set_wb) *(.text.pro_sw_wb)
          *(.text.pro_sw_bkbd) *(.text.pro_sw_dst) *(.text.pro_sw_wm) *(.text.pro_sw_lfo) *(.text.pro_sw_wa)
          *(.text.lnp_pro_block) *(.text.lnp_pro_pm_old)
        /* lnp_order: end */
        *(.text.lnp_a) *(.text.lnp_b) *(.text.lnp_c) *(.text.lnp_d) *(.text*) *(.rodata*) . = ALIGN(4); _etext = .; } > XIP
    .ram_text : { _rt_start = .; KEEP(*(.ram_text*)) . = ALIGN(4); } > RAMTEXT AT > XIP
    _rt_load = LOADADDR(.ram_text);
    .c1_text : { _c1_start = .; KEEP(*(.c1_text*)) . = ALIGN(4); _c1_end = .; } > RAMTEXT AT > XIP
    _c1_load = LOADADDR(.c1_text);
    _rt_end = _c1_end;                  /* the guard's RAM code window covers both (fm1_cpu1.h) */
    /* the SRAM left below the RAM region: section(".lowram") buffers and the second core's stacks (fm1_cpu1.S
     * .bss.c1stack), outside the guard's RAM code window; zeroed at boot as .pool is (main.c lowram_test) */
    .lowram (NOLOAD) : { . = ALIGN(8); _lr_start = .; *(.bss.c1stack) *(.lowram*) . = ALIGN(4); _lr_end = .; } > RAMTEXT
    .data : { . = ALIGN(4); _data_start = .; *(.data*) *(.sdata*) . = ALIGN(4); _data_end = .; } > RAM AT > XIP
    _data_load = LOADADDR(.data);
    .bss (NOLOAD) : { _bss_start = .; *(.bss*) *(.sbss*) *(COMMON) . = ALIGN(4); _bss_end = .; } > RAM
    .pool (NOLOAD) : { _pool_start = .; *(.pool*) . = ALIGN(4); _pool_end = .; } > POOL
    /* (SLOOP 2.8.3) .noinit.c1bar (fm1_cpu1.h, one core until power-off) after the others: none of them moves */
    .noinit (NOLOAD) : { *(.noinit) *(.noinit.*) } > NOINIT
    _guard0 = 0x01C74000; _ustack_lo = 0x01C74100; _ustack_top = 0x01C7A000;
    _guard1 = 0x01C7A000; _sstack_lo = 0x01C7A100; _sstack_top = 0x01C7C000;
    /DISCARD/ : { *(.comment) *(.note*) }
}
