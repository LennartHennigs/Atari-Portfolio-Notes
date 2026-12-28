#!/bin/sh
# Assemble BOOT.COM from BOOT.ASM; --check: the committed BOOT.COM must equal a fresh build.
d=$(dirname "$0"); exec "$d/../nasm-com.sh" "$d/BOOT.ASM" "$@"
