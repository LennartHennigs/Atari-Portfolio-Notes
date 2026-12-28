#!/bin/sh
# Assemble BIOSVER.COM from BIOSVER.A86; --check: the committed BIOSVER.COM must equal a fresh build. Settings (A86_DIR, DOSBOX): ../a86-build.sh.
d=$(dirname "$0"); exec "$d/../a86-build.sh" "$d/BIOSVER.A86" "$@"
