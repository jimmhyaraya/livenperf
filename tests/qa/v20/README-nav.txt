run_nav_stage.sh  (QA navegación, 2026-12-17) the FM-1 on the host (the real firmware, tests/editor_host.c, LNP_VIEW 1);
                  reuses tests/qa/nav_fm1_test.c's walk (its actions, replay, node table, known-list format).
  1. walk   every screen reached from STAGE, parts hidden and shown, SHOW's screens too; every text drawn (read where
            gfx.c draws it, as show_test.c) and every message: none may name "T1" "T2" "T3" (as a word) nor
            "TRACK 1..3" ("SELECT T1, T2 OR T3" included). Check T123, signature "screen|text" (a sound's name in the
            text written *). The inventory: $OUT/{hidden,parts}/t123.txt (times drawn, screen|text, the way there).
            Today's are in nav_stage_known.txt with id V20-T123: take a line out when Core drops that text (A4-A8),
            so it becomes required.
  2. stage  STAGE (rehearsal) and SHOW. Always: the pick at the top left (STAGE, SHOW), SAVE a level down x4 and
            HOME a level up back to STAGE, SHOW writes nothing to flash (34 SHOW actions; the settings' autosave
            allowed), LATCH shown while on (the header's latch and a LAT / LATCH text). With the contract
            (lnp_play_place, lnp_place_of defined in firmware/src: -DQA_V20_CONTRACT=1, detected by the script):
            SELECT walks 1..N (no drums, a coherent end, -1 mirrored), "SOUND n/N" = the sound chosen, ALGORITHM
            changes BPM and not the sound, the drums' strip drawn and no list row is the drums, MUTED = the drums'
            mute, a key plays the chosen sound (lnp_tsnd of the track it starts = lnp_place_of(n-1)), SHOW's walk
            writes nothing. Without it each prints "PENDIENTE CONTRATO: ..." and passes.
            The contract's names are only in nav_stage_test.c's "contract adapter" block (QA_PLACE_OF, QA_PLAY_PLACE,
            QA_CHOSEN = lnp_vhead_t.place assumed, QA_DRUM_*): adjust there when Core lands it.
  QUICK=1 (~2 min: hidden depth 3, shown depth 2, the stage checks) for CI; default DEPTH=10 PDEPTH=8 NODES=1200 (~26 min:
  1200 + 1082 screens). CONTRACT=0|1 forces the detection. Exit 0 when every failure is in nav_stage_known.txt.
  FM-1 only: built with -DBOARD_SMK37=1 it compiles, but nav_fm1_test's inputs (edges_btn, encs) do not reach the SMK
  (SHOW is never entered), so it is not run there.
