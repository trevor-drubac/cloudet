#!/bin/sh
# Fuzz the interpreter: cpu_test.sh <prepared folder> <work folder> [cases] [seed]
# Also runs the arm64 build when aarch64-linux-gnu-gcc and qemu-aarch64 exist.
set -e
cd "$(dirname "$0")"
PRE=$1; W=$2; N=${3:-20000}; SEED=${4:-1}
mkdir -p "$W"
sed -n '/---- x87 helpers/,/---- code lookup and dispatch/p' "$PRE/rt/main.c" | sed '$d' > "$W/x87_helpers.inc"
F="-std=gnu11 -O2 -Wall -Wno-unused-function -fwrapv -fno-strict-aliasing -fno-math-errno -ffp-contract=off -DINTERP_TEST -I$W -I$PRE/rt -I../native"
S="cpu_harness.c ../native/interp.c ../native/fpu80.c"
gcc $F $S -o "$W/harness" -lm
python3 cpu_fuzz.py "$N" "$SEED" "$W/harness"
python3 fprem_test.py "$W"
if command -v aarch64-linux-gnu-gcc qemu-aarch64 >/dev/null; then
  aarch64-linux-gnu-gcc -static $F $S -o "$W/harness-arm64" -lm
  python3 cpu_fuzz.py "$N" "$SEED" qemu-aarch64 "$W/harness-arm64"
  python3 fprem_test.py "$W" aarch64-linux-gnu-gcc qemu-aarch64
fi
