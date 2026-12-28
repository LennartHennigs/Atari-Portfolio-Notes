#!/bin/sh
# Assemble 4DIP.COM from 4DIP.ASM; --check: the committed 4DIP.COM must equal a fresh build.
d=$(dirname "$0"); exec "$d/../nasm-com.sh" "$d/4DIP.ASM" "$@"
