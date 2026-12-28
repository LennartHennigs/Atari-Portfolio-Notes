#!/bin/sh
# nasm-com.sh <dir/NAME.ASM> [--check]: assemble NAME.COM next to its source with NASM (brew install nasm). For boot/, 4dip/ and tsrs/build.sh.
# --check: the committed NAME.COM must equal a fresh build.
set -e
cd "$(dirname "$1")"
n=$(basename "$1" .ASM)
command -v nasm >/dev/null || { echo "nasm not found (brew install nasm)"; exit 1; }
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
nasm -f bin -o "$tmp/$n.COM" "$n.ASM"
if [ "$2" = "--check" ]; then
  cmp -s "$tmp/$n.COM" "$n.COM" || { echo "$n.COM differs from $n.ASM: run its build.sh"; exit 1; }
  echo "$n.COM is up to date"
else
  cp "$tmp/$n.COM" "$n.COM"; echo "$n.COM: $(wc -c < "$n.COM") bytes"
fi
