#!/usr/bin/env bash
# Builds lab/build/tools.rom: an empty 128 KB Portfolio card (FAT12 template from FollyMaddy/create_atari-portfolio_roms) with the
# programs from TOOLS/ in the root, their readmes in \TXT and the lab's boot files (lab/boot/: the MCP plugin copies CONFIG.SYS and
# AUTOEXEC.BAT to C: and warm-boots). Also lab/build/tools.img, a 1.44 MB disk image with the same files. Needs mtools (brew install mtools).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
OUT="$HERE/build"; mkdir -p "$OUT"
export MTOOLS_SKIP_CHECK=1
TEMPLATE="$OUT/128kb-fat12.rom"
[ -f "$TEMPLATE" ] || curl -sL -o "$TEMPLATE" https://raw.githubusercontent.com/FollyMaddy/create_atari-portfolio_roms/main/128kb-fat12.rom
cp "$TEMPLATE" "$OUT/tools.rom"
rm -f "$OUT/tools.img"; mformat -C -f 1440 -i "$OUT/tools.img" ::
for img in "$OUT/tools.rom" "$OUT/tools.img"; do
  mmd -i "$img" ::TXT
  for com in "$ROOT"/TOOLS/*/*.COM; do
    mcopy -o -i "$img" "$com" "::$(basename "$com")"
    txt="${com%.*}.TXT"; [ -f "$txt" ] && mcopy -o -i "$img" "$txt" "::TXT/$(basename "$txt")"
  done
  for b in "$HERE"/boot/*; do mcopy -o -i "$img" "$b" "::$(basename "$b")"; done
done
mdir -i "$OUT/tools.rom" ::
