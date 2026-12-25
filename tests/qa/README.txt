QA regression of the firmware on the host (FM-1 and SMK-37), 2026-12-16. Nothing here changes the firmware.
  run_nav_fm1.sh   every screen reached from STAGE (BFS, fork per action), 58 actions each; HOME / SAVE tree,
                   the pick, the footer, columns = parameters, no stray flash writes, no hanging notes. QUICK=1 ~5 min.
  run_show.sh      STAGE (rehearsal) and SHOW: state x control matrix, directed cases, fuzz (FM-1 and SMK, ASan/UBSan).
  run_smk.sh       the SMK-37's own controls: pads (4 modes, lights), faders, K1-K8, BUTTON MAP, PRESSURE. QUICK=1.
  run_rezo_fuzz.sh REZO (LNP_CUERPO=1): 16 presets x 8 knobs, health, screen = parameter; random fuzz on both boards.
Each exits 0 when only the known findings (listed in *_known.txt or in the script) appear.
Findings: /mnt/project-files/livenperf/qa/firmware-fm1-smk/consolidado-fallas-firmware-es.txt (project files).
Needs build/gen (python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()").
