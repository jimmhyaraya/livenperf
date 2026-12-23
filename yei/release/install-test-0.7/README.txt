Staging for https://livenperf.jimmhy.band/yei/install-test/ (branch livenperf, docs/yei/install-test/): Yei 0.7-test
c02e4249. Not uploaded without Jim's OK. Over the live 0.6.8-test folder these change:
  packages.json (from here); editor/app.js as for 0.6.9-test (the list order: the original's programs first)
  firmware: CI run 51449149206 artifact "packages" yei/build/yei-smk37-{pro,elite}-0.7-test.fwsc
            -> firmware/livenperf-yei-smk37-{pro,elite}-0.7-test.fwsc
Remove from the live folder: firmware/livenperf-yei-smk37-{pro,elite}-0.6.8-test.fwsc
Every file must match SHA256-site.txt (paths relative to docs/yei/install-test/).
