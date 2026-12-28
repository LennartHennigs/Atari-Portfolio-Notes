#!/bin/sh
# Assemble ISFRAGD.COM from ISFRAGD.ASM with NASM (brew install nasm).
# --check: the committed .COM must equal a fresh build.
set -e
cd "$(dirname "$0")"
command -v nasm >/dev/null || { echo "nasm not found (brew install nasm)"; exit 1; }
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
nasm -f bin -o "$tmp/ISFRAGD.COM" ISFRAGD.ASM
if [ "$1" = "--check" ]; then
  cmp -s "$tmp/ISFRAGD.COM" ISFRAGD.COM || { echo "ISFRAGD.COM differs from ISFRAGD.ASM: run TOOLS/isfragd/build.sh"; exit 1; }
  echo "ISFRAGD.COM is up to date"
else
  cp "$tmp/ISFRAGD.COM" ISFRAGD.COM; echo "ISFRAGD.COM: $(wc -c < ISFRAGD.COM) bytes"
fi
