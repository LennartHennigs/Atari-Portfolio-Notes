#!/bin/sh
# Assemble TSRS.COM from TSRS.ASM; --check: the committed TSRS.COM must equal a fresh build.
d=$(dirname "$0"); exec "$d/../nasm-com.sh" "$d/TSRS.ASM" "$@"
