Staging for https://livenperf.jimmhy.band/yei/install-test/ (branch livenperf, docs/yei/install-test/): Yei 0.7-test
c02e4249. Not uploaded without Jim's OK. Over the live 0.7-test folder (87073258) these change:
  packages.json (from here)
  firmware: CI run 51449149206 artifact "packages" yei/build/yei-smk37-{pro,elite}-0.7-test.fwsc
            -> firmware/livenperf-yei-smk37-{pro,elite}-0.7-test.fwsc
The two .fwsc keep their names: upload them and packages.json in one commit, then check each sha256 from the site.
Every file must match SHA256-site.txt (paths relative to docs/yei/install-test/).
