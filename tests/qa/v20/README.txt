tests/qa/v20: QA regression of LIVEnPERF 2.0 "the main screen shows sounds" (contract:
v20-sonidos/contrato-2.0-sonidos.txt). Four scripts, each green on known findings only (its *_known.txt);
on a tree without the 2.0 contract each one says PENDIENTE CONTRATO and passes.
  run_nav_stage.sh  FM-1 walk (no T1/T2/T3 on any screen), STAGE/SHOW sound list, drums strip, MIX, footer,
                    SELECT/ALGORITHM, SEQ, LAYER, BPM; STAGE cases also on the SMK-37      README-nav.txt
  run_smk_v20.sh    SMK-37 pads SOUNDS/STAGE, K3/K4, faders, LATCH, controller STATE 28 B    README-smk.txt
  run_asig.sh       player assignment (lnp_play_place) + 2.0 fuzz, FM-1 and SMK, ASan/UBSan  README-asig.txt
  run_datos.sh      each song's drums, song format v4/v5, backups FM-1<->SMK and 1.4.4       README-datos.txt
QUICK=1 for CI; OUT=dir for a private output folder.
