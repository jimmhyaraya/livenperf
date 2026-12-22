#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.0-A A6: one firmware, every board. Builds the FM-1's and the SMK-37's app here and at a base commit and
says, per board, whether build/felucca.bin is the same byte for byte, else by how much it grew. For the CI (release.yml,
a branch's build) and by hand; it never fails a build: a board's .bin may change on purpose (a change agreed for it).

  python3 tools/lnp_board_cmp.py [BASE]     BASE: a commit or branch (default: the CI's, else origin/livenperf)

The base, in the CI: a pull request's target branch; a push's previous commit; else livenperf. Needs what ./build.sh
needs (the JieLi toolchain and SDK). Leaves build/ as the FM-1's development build (./build.sh), as the CI expects.
Lines "lnp_board: ..." on stdout; a table in $GITHUB_STEP_SUMMARY when there is one."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BOARDS = [("fm1", {}, 548796), ("smk37", {"BOARD": "smk37"}, 586752)]   # (name, env, the app slot's size)
BASE_DIR = Path(os.environ.get("RUNNER_TEMP", "/tmp")) / "lnp_board_base"


def sh(cmd, cwd, env=None, check=True):
    e = dict(os.environ)
    e.update(env or {})
    for k in ("LNP_TEST", "BOARD", "MODEL"):          # (each build says its own)
        if k not in (env or {}):
            e.pop(k, None)
    return subprocess.run(cmd, cwd=cwd, env=e, shell=isinstance(cmd, str), check=check, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


def base_ref():
    if len(sys.argv) > 1:
        return sys.argv[1], sys.argv[1]
    ev, repo = os.environ.get("GITHUB_EVENT_NAME", ""), os.environ.get("GITHUB_REPOSITORY", "jimmhyaraya/livenperf")
    url = f"https://github.com/{repo}"
    want, label = "livenperf", "livenperf"
    if ev == "pull_request" and os.environ.get("GITHUB_BASE_REF"):
        want = label = os.environ["GITHUB_BASE_REF"]
    elif ev == "push" and os.environ.get("GITHUB_EVENT_PATH"):
        before = json.load(open(os.environ["GITHUB_EVENT_PATH"])).get("before", "")
        if before and before.strip("0"):
            want, label = before, before[:7]
    if os.environ.get("GITHUB_ACTIONS"):                # (a shallow checkout without credentials: the public repo)
        sh(["git", "fetch", "-q", "--depth", "1", url, want], ROOT)
        return "FETCH_HEAD", label
    return (want if want != "livenperf" else "origin/livenperf"), label


def build(tree, env):
    r = sh(os.environ.get("LNP_BOARD_BUILD", "sh ./build.sh"), tree, env, check=False)   # (another: the script's test)
    b = tree / "build" / "felucca.bin"
    if r.returncode or not b.exists():
        return None, r.stdout[-1500:]
    return b.read_bytes(), ""


def main():
    ref, label = base_ref()
    if BASE_DIR.exists():
        sh(["git", "worktree", "remove", "--force", str(BASE_DIR)], ROOT, check=False)
        shutil.rmtree(BASE_DIR, ignore_errors=True)
    sh(["git", "worktree", "add", "-q", "--detach", str(BASE_DIR), ref], ROOT)
    rows, out = [], []
    try:
        for name, env, slot in BOARDS:
            new, err_n = build(ROOT, env)
            old, err_o = build(BASE_DIR, env)
            if new is None or old is None:
                msg = f"lnp_board: {name} could not be compared (the build {'here' if new is None else 'at ' + label} failed)"
                out.append(msg)
                print((err_n or err_o).strip())
                rows.append((name, "?", "?", "build failed"))
                continue
            d = len(new) - len(old)
            same = new == old
            what = "the same" if same else f"CHANGED ({'+' if d >= 0 else ''}{d} B)"
            out.append(f"lnp_board: {name} {what} against {label}: {len(new)} B of {slot}, "
                       f"sha256 {hashlib.sha256(new).hexdigest()[:16]}")
            rows.append((name, f"{len(new):,}", f"{len(old):,}", what))
    finally:
        sh(["git", "worktree", "remove", "--force", str(BASE_DIR)], ROOT, check=False)
        build(ROOT, {})                                 # (build/ as the CI left it: the FM-1's development build)
    for ln in out:
        print(ln)
        if "CHANGED" in ln and os.environ.get("GITHUB_ACTIONS"):
            print(f"::notice title=board .bin changed::{ln[len('lnp_board: '):]}")
    summ = os.environ.get("GITHUB_STEP_SUMMARY")
    if summ:
        with open(summ, "a") as f:
            f.write(f"### Boards against {label}\n\n| board | app here (B) | app at base (B) | .bin |\n|---|---|---|---|\n")
            for r in rows:
                f.write("| " + " | ".join(r) + " |\n")
            f.write("\n")


if __name__ == "__main__":
    main()
