Staging for https://livenperf.jimmhy.band/yei/install-test/ (branch livenperf, docs/yei/install-test/): Yei 0.6-test
388ee48d + test editor, no J-TAPE. Not uploaded without Jim's OK. Copy over the live folder:
  index.html, packages.json, js/installer.js (8572184's, before the tapes), editor/*
  firmware: CI run 50977139139 artifact "packages" yei/build/yei-smk37-{pro,elite}-0.6-test.fwsc
            -> firmware/livenperf-yei-smk37-{pro,elite}-0.6-test.fwsc
Remove from the live folder: tapes/ (all of it), firmware/livenperf-yei-smk37-{pro,elite}-0.5-test.fwsc
Every file must match SHA256-site.txt (paths relative to docs/yei/install-test/).
