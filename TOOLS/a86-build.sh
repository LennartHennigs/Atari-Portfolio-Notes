#!/usr/bin/env bash
# a86-build.sh <dir/NAME.A86> [--check]: assemble NAME.COM next to its source with A86 under DOSBox-X. For biosver/build.sh.
# --check: assemble to a temp dir and fail if the result differs from the committed NAME.COM.
# A86 (A86.COM) is not in the repo: set A86_DIR (default ~/Documents/DOS/DEV/A86). DOSBox-X: DOSBOX (default dosbox-x on PATH, else /opt/homebrew/bin/dosbox-x).
set -euo pipefail
DIR="$(cd "$(dirname "$1")" && pwd)"; N="$(basename "$1" .A86)"
A86_DIR="${A86_DIR:-$HOME/Documents/DOS/DEV/A86}"
DOSBOX="${DOSBOX:-$(command -v dosbox-x || echo /opt/homebrew/bin/dosbox-x)}"
[ -f "$A86_DIR/A86.COM" ] || { echo "A86.COM not found in $A86_DIR (set A86_DIR)"; exit 2; }
[ -x "$DOSBOX" ] || { echo "dosbox-x not found (set DOSBOX)"; exit 2; }
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
cp "$A86_DIR/A86.COM" "$DIR/$N.A86" "$W/"
(cd "$W" && timeout 60 "$DOSBOX" -nogui -noconsole -nolog -defaultconf -c "mount c $W" -c "c:" -c "a86 $N.A86 > ASM.LOG" -c "exit" >/dev/null 2>&1) || true
if [ ! -f "$W/$N.COM" ]; then echo "assembly failed:"; cat "$W/ASM.LOG" 2>/dev/null; exit 1; fi
if [ "${2:-}" = "--check" ]; then
  cmp "$W/$N.COM" "$DIR/$N.COM" && echo "$N.COM matches $N.A86 ($(wc -c < "$DIR/$N.COM") bytes)"
else
  cp "$W/$N.COM" "$DIR/$N.COM" && echo "$N.COM rebuilt ($(wc -c < "$DIR/$N.COM") bytes)"
fi
