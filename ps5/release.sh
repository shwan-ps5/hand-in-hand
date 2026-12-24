#!/usr/bin/env bash
# A shareable build: no log address, no network code, zipped as HandInHand-<version>.zip with its SHA-256.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
PULSE_RELEASE=1 bash "$here/build.sh"
ver=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["contentVersion"])' "$here/param.json")
dist=$here/../build/ps5/dist
[[ ! -e $dist/PPSA99982/assets/loghost.txt ]] || { echo "release carries a log address" >&2; exit 2; }
rm -f "$dist/HandInHand-$ver.zip"
(cd "$dist" && zip -qr "HandInHand-$ver.zip" PPSA99982)
sha256sum "$dist/HandInHand-$ver.zip"
