#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The Yei Edition as a tree of its own: this folder's committed files in DEST, and the engines shared with LIVEnPERF
# (shared/engines at the repository's root) in DEST/firmware/shared_engines, where firmware/src/je.h finds them.
#   tools/yei_standalone.sh DEST [commit, HEAD]
set -e
dest=$1; c=${2:-HEAD}; mkdir -p "$dest"; dest=$(cd "$dest" && pwd)
root=$(cd "$(dirname "$0")" && git rev-parse --show-toplevel)
git -C "$root" archive "$c:yei" | tar -x -C "$dest"
rm -rf "$dest/firmware/shared_engines"; mkdir "$dest/firmware/shared_engines"
git -C "$root" archive "$c:shared/engines" | tar -x -C "$dest/firmware/shared_engines"
