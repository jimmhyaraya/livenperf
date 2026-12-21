Staging for https://livenperf.jimmhy.band/yei/install-test/ (branch livenperf, docs/yei/install-test/): Yei 0.5-test
37a8bca2 + test editor + J-TAPE tapes page. Copy over the live folder:
  index.html, packages.json                      -> docs/yei/install-test/
  js/installer.js (2026-12-21: J-TAPE tapes loaded in the same install, after the firmware) -> docs/yei/install-test/js/
  firmware: CI run 50695481111 artifact "packages" yei/build/yei-smk37-{pro,elite}-0.5-test.fwsc
            -> docs/yei/install-test/firmware/livenperf-yei-smk37-{pro,elite}-0.5-test.fwsc
  editor:   yei/web/yei-editor/{app.js,index.html,names.js,yei-proto.js} at 1644ab0b -> docs/yei/install-test/editor/
            (index.html with <meta name="robots" content="noindex"> after the viewport line)
  tapes:    tapes/index.html, tapes/TAPES-LICENSE.txt -> docs/yei/install-test/tapes/
            {FLUTE,STRINGS,CHOIR}.yeitape: NOT kept in this branch (not GPL); built by
            python3 yei/tools/gen_tapes.py <mellodron d735089>/firmware/gen/mel_tapes.h OUT (needs numpy)
Every file must match SHA256-site.txt (paths relative to docs/yei/install-test/).
