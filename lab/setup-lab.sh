#!/usr/bin/env bash
# Recreates the gitignored lab (lab/portfoliator/) at the Portfoliator commit our rig was tested against (the same pin as the
# Portfolio WiFi Bridge repository's tools/pofo-lab/setup-lab.sh: bump both together).
# That commit is on the mcp-server branch of our fork (the MCP server + plugin hook, PR to delysio/portfoliator); once it is merged,
# point PORTFOLIATOR_REPO back to delysio and bump PIN.
#   lab/setup-lab.sh [pofo.zip [hd61830.bin]]     (ROM sources default to <repo>/roms/, which is gitignored)
# PORTFOLIATOR_REPO may also be a local clone (a path) while the commit is not pushed yet.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
LAB="$ROOT/lab/portfoliator"
REPO="${PORTFOLIATOR_REPO:-https://github.com/LennartHennigs/portfoliator.git}"
PIN=713684ed441ab37181fca5a8dc56d8c6112c426c   # also tagged pofo-lab-pin-3 on the fork, so a rebase of mcp-server cannot orphan it
[ -d "$LAB/.git" ] || git clone -q "$REPO" "$LAB"
git -C "$LAB" fetch -q "$REPO" "$PIN"
# an old lab may hold our own untracked CLAUDE.md, which the checkout would refuse to overwrite (lab notes: CLAUDE.md)
[ -f "$LAB/CLAUDE.md" ] && ! git -C "$LAB" ls-files --error-unmatch CLAUDE.md >/dev/null 2>&1 && mv "$LAB/CLAUDE.md" "$LAB/CLAUDE.old.md"
git -C "$LAB" checkout -q "$PIN"
[ -d "$LAB/tools/mcp/node_modules" ] || (cd "$LAB/tools/mcp" && npm install --silent)   # the MCP server's SDK
mkdir -p "$LAB/rom"
ZIP="${1:-$ROOT/roms/pofo.zip}"; BIN="${2:-$ROOT/roms/hd61830.bin}"
if [ -f "$ZIP" ] && [ -f "$BIN" ]; then
  unzip -o -q "$ZIP" c101781-007.u3 c101782-007.u4 c101783-001a-01.u3 -d "$LAB/rom"
  cp "$BIN" "$LAB/rom/hd61830.bin"
else echo "ROM files not found ($ZIP, $BIN): copy the four ROM files into $LAB/rom yourself"; fi
echo "Portfoliator at $(git -C "$LAB" rev-parse --short HEAD); ROMs: $(ls "$LAB/rom" | tr '\n' ' ')"
