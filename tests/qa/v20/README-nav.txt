run_nav_stage.sh  (QA navegación, 2026-12-17) the FM-1 on the host (the real firmware, tests/editor_host.c, LNP_VIEW 1);
                  reuses tests/qa/nav_fm1_test.c's walk (its actions, replay, node table, known-list format).
  1. walk   every screen reached from STAGE, parts hidden and shown, SHOW's screens too; every text drawn (read where
            gfx.c draws it, as show_test.c) and every message: none may name "T1" "T2" "T3" (as a word) nor
            "TRACK 1..3" ("SELECT T1, T2 OR T3" included). Check T123, signature "screen|text" (a sound's name in the
            text written *). The inventory: $OUT/{hidden,parts}/t123.txt (times drawn, screen|text, the way there).
            Today's are in nav_stage_known.txt with id V20-T123: take a line out when Core drops that text (A4-A8),
            so it becomes required.
  2. stage  STAGE (rehearsal) and SHOW, FM-1 and SMK-37 (the SMK: its HAL's inputs fm1_in.pressed / released /
            enc_steps through panel.btn / panel.enc, K3 SELECT, K4 ALGORITHM; its first power-on guide closed first).
            Always: the pick at the top left (STAGE, SHOW), SAVE a level down x4 and HOME a level up back to STAGE,
            SHOW writes nothing to flash (34 SHOW actions, FM-1; the settings' autosave allowed), LATCH shown while on.
            With the contract (firmware/src defines lnp_play_place and lnp_place_of: -DQA_V20_CONTRACT=1, detected by
            the script; contract v2, Core 44b6ac3: lnp_place is a PLACE 0..15, lnp_play_place takes a place):
              C_LIST/C_VSOUNDS  lnp_nsounds / lnp_place_of / lnp_list_pos coherent, never the drums; lnp_view_sounds the
                                same list, sel, first = clamp(sel - 1, 0, n - 4), muted
              C_SELECT/C_SELEND SELECT +1 walks 1..N and stops on N, -1 mirrored stops on 1; STAGE kept
              C_PLAYER          the chosen place's player (lnp_place_trk) = song.sel, lnp_tsnd = the place
              C_SOUNDNN/C_SNDNAME/C_LIST4  STAGE draws "SOUND n/N" (n = list position + 1), the chosen one's name, the 4
                                visible rows (design A)
              C_ALGOBPM/C_ALGOSND  ALGORITHM +-1 = the tempo, the sound and STAGE kept
              C_DRUMSTRIP/C_DRUMMUTE/C_DRUMREAL  the drums' strip (DRUM + groove or kit, not a hint), MUTED drawn iff
                                lnp_drums_muted (messages gone), = the drum track's P_MUTE, and playing a groove muted no
                                drum voice sounds (unmuted they do); SHOW: by SEQ, rehearsal: lnp_drums_mute_toggle
              C_KEY             a key plays the chosen sound's place (4 first sounds)
              C_SEQREH          rehearsal SEQ opens GROOVE(S), the mute untouched
              C_SHOWMUTE        SHOW: SEQ mutes, the next song: back to its saved state (momentary)
              C_REHMUTE         rehearsal: the mute saved with the song (SAVE held, song reloaded)
              C_EDITBTN/C_ALGOPAGE  (FM-1) EDIT ENV LFO FX SEL ARP from STAGE: the chosen sound's page (song.sel its
                                player, no "SELECT T1, T2 OR T3"); ALGORITHM there: the next sound, the page kept
              SHOWFLASH         SHOW's sound walk, tempo, mute write nothing
              (51d61cb) the names compared without spaces (lnp_view_sounds fits them to 8 letters, STAGE draws 12);
                                the strip's box reads MUTED when muted (core1-st_show.png)
              C_MIXGO           (FM-1) MIX reached the user's way: STAGE, SAVE x2 (SONG), SELECT +1 to the level's end
                                ("TRACKS"); if not, the failure and MIX opened directly for the rest
              C_MIXROWS/C_MIXMUTE  MIX: a row per sound in list order (5 visible, LNP_MX_ROWS), then DRUMS; no MUTE drawn (but
                                MUTED beside DRUMS, muted), no knob mutes a player
              C_MIXK1..C_MIXK4  K1 the row: each sound chosen in order (song.sel its player), then DRUMS (the sound
                                kept), then stays; K1 -1 on DRUMS: the last sound. K2 LEVEL (sound: its player's; DRUMS:
                                G_DRLVL, the sound's untouched), K3 SWING, K4 PAN (DRUMS: the drum track's)
              C_MIXOWN          a place with its own level / pan, loaded on a player that held 50 / L20: 104 / C, and
                                MIX shows them (lnp_mix_val, "C" drawn)
              C_FOOTNUM/C_FOOTAMB/C_FOOTDR/C_FOOTT  (FM-1) a sound's page (EDIT): the footer's badge the place's
                                number (1..16), amber (lnp_ui.c lnp_foot_badge, px at (3, Y_FOOT + 19)); the drums' pages
                                GRID / KIT / DRUM: "DR"; no T1-T3 text on those screens
              (e6db836, FM-1, the user's way: buttons and knobs only)
              QF51              MIX by SELECT: SAVE x2, SELECT +1 to "MIX n/n" (TRACKS), on the song's level; +1 there
                                stays, -1 back to the LAYER page, +1 MIX again; K1 the row = the sound chosen (its
                                player the keys'), K2 its level; HOME a level up. QE6-01: the pick drawn there
              QF53              LAYER made on the panel: SONG's LAYER page (parts hidden), K2 +1: the pair mutual,
                                "+ LAYER" drawn on the page and on STAGE's partner row; a key: both places sound on 2
                                players, neither marked ringing (QF-41); key up: no gate left; STOP > (lnp_ring_stop):
                                nothing ringing, both kept on their players; SAVE held + song reloaded: kept
              QF54              the tempo drawn (a text holding the BPM as a word) at 92, 106, 140 BPM, STAGE and SHOW
                                (ALGORITHM a detent at a time; entering SHOW with the tempo changed: EDIT discards)
              QF56              SOUNDS, K1 +1 x3: the footer's badge (the last black number drawn) = the place heard
              QF57/QF55         GLO > PEDAL MAP (a pedal channel set): "DR MUTE" and "ALL MUTE" drawn, no bare
                                "MUTE" / "DRUMS" action (decided, 17-dic; not in the firmware yet: known QF-57);
                                GLO > PLAYER CH, K1..K4 -1 / +1: no "TRACK" in its message or texts
              QF60              GROOVE, GRID, KIT, DRUM (SEQ, SELECT +1..3): each drawn, the pick's level the same, SELECT
                                +1 on DRUM stays, -1 x4 back on GROOVE; HOME from each: the same screen
            QA_CASES=substring runs only the cases whose name holds it (e.g. QA_CASES=QF).
            Without it each prints "PENDIENTE CONTRATO: ..." and passes. The contract's names are only in
            nav_stage_test.c's "contract adapter" block.
  QUICK=1 (~2 min: hidden depth 3, shown depth 2, the stage checks) for CI; default DEPTH=10 PDEPTH=8 NODES=1200 (~26 min:
  1200 + 1082 screens). CONTRACT=0|1 forces the detection. Exit 0 when every failure is in nav_stage_known.txt.
  The walk (1) is FM-1 only (nav_fm1_test's inputs). SMK=0: the SMK's stage checks not run. Known: one list for both
  boards (same signatures).
