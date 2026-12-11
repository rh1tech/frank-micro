#!/bin/bash
# frank-micro — flash a board with nobody at it: ./flash.sh [BOARD] [image.uf2]
# e.g. ./flash.sh PGA build/m2/m2_frank-micro_hdmi_252.uf2
# ~BOOT~ over the board's USB CDC console, picotool load -v -x by serial, verify;
# SWD only when the console never answers. Boards and serials: ~/.config/frank/bench.yaml
# (frank-sdk/docs/bench.md). Without an entry there, picotool with the board in BOOTSEL.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# https://github.com/rh1tech/frank-micro
# SPDX-License-Identifier: GPL-3.0-or-later
set -e
cd "$(dirname "$0")"
BOARD=$(echo "${1:-M2}" | tr a-z A-Z)
b=$(echo "$BOARD" | tr A-Z a-z)
# BOARD is a bench name (bench.yaml: M2, PGA, MINI...); the image the newest
# built for it, or the newest built at all (PGA and MINI run M2 images)
IMG=${2:-$(ls -t build/$b*/*_frank-micro*.uf2 2>/dev/null | head -1)}
IMG=${IMG:-$(ls -t build/*/*_frank-micro*.uf2 2>/dev/null | head -1)}
[ -f "$IMG" ] || { echo "no image: ./build.sh $BOARD" >&2; exit 1; }
# the bench tool: in FRANK_SDK, the submodule, or the frank-sdk checkout beside this repo
FRANK=
for d in ${FRANK_SDK:+"$FRANK_SDK"} frank-sdk ../frank-sdk; do
    [ -x "$d/mcp/.venv/bin/frank" ] && { FRANK="$d/mcp/.venv/bin/frank"; break; }
done
if [ -x "$FRANK" ] && "$FRANK" status 2>/dev/null | grep -q "\"$BOARD\""; then
    exec "$FRANK" flash "$BOARD" "$IMG"
fi
echo "Flashing: $IMG"
picotool load -v -x -f "$IMG"
