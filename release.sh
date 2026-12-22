#!/bin/bash
#
# frank-micro — BBC Micro for RP2350
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# https://github.com/rh1tech/frank-micro
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build every release firmware into release/: ./release.sh [VERSION]
#   release/<board>_frank-micro_<output>_<MHz>_<A_BB>.uf2
# HDMI on every frank-sdk board with a picture, VGA on M1, M2, PB and OP, each at
# 252 and 504 MHz; composite on M2 at 504 MHz. 378 MHz is a setting (F12),
# not an image. Release builds take USB as the keyboard/gamepad host (no USB
# console; build.sh's "hid").
#
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$root"

read -r last_major last_minor < version.txt || { last_major=1; last_minor=0; }
next_minor=$((10#$last_minor + 1)); next_major=$last_major
if ((next_minor >= 100)); then next_major=$((next_major + 1)); next_minor=0; fi
default="${next_major}.$(printf '%02d' $next_minor)"
if [[ -n "${1:-}" ]]; then
    version="$1"
else
    read -p "Version [default: $default]: " version
    version=${version:-$default}
fi
[[ "$version" =~ ^[0-9]+\.[0-9]+$ ]] || { echo "version: MAJOR.MINOR" >&2; exit 1; }
major=$((10#${version%%.*})); minor=$((10#${version##*.}))
printf '%d %02d\n' "$major" "$minor" > version.txt
tag="${major}_$(printf '%02d' $minor)"

configs=()
for mhz in 252 504; do
    for board in M1 M2 PB NA NB FZ FN Z0 OP AF OL; do configs+=("$board hdmi $mhz"); done
    configs+=("M1 vga $mhz" "M2 vga $mhz" "PB vga $mhz" "OP vga $mhz")
done
configs+=("M2 composite 504" "PB cvbs 501")

mkdir -p release
failed=()
for config in "${configs[@]}"; do
    read -r board video mhz <<< "$config"
    b=$(echo "$board" | tr A-Z a-z)
    echo "=== $board $video $mhz"
    if log=$(CLEAN=1 ./build.sh "$board" hid -DFRANK_VIDEO_OUT="$video" -DMICRO_MHZ="$mhz" 2>&1); then
        uf2=$(printf '%s\n' "$log" | sed -n 's/^\(build\/.*\.uf2\): text.*/\1/p' | tail -1)
        out="release/${b}_frank-micro_${video}_${mhz}_${tag}.uf2"
        cp "$uf2" "$out"
        echo "    $out"
    else
        printf '%s\n' "$log" | tail -20
        failed+=("$config")
    fi
done
ls -l release/*_"${tag}".uf2
if ((${#failed[@]})); then
    echo "Failed: ${failed[*]}" >&2
    exit 1
fi
