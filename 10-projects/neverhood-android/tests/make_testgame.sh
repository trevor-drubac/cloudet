#!/bin/sh
# Builds the stand-in game: make_testgame.sh <output folder>; makes hd/ and cd/ in it.
set -e
cd "$(dirname "$0")"
O=$1; mkdir -p "$O/hd" "$O/cd/DATA" "$O/cd/SETUP"
C="i686-w64-mingw32-gcc -O2 -march=i586 -Wall -Wno-attributes -ffreestanding -fno-builtin -nostdlib -s -Wl,--disable-dynamicbase"
$C -shared -Wl,-e,_DllEntry@12 -Wl,--image-base,0x10000000 -Wl,--enable-reloc-section \
   -Wl,--out-implib,"$O/smack.lib" testdll.c -o "$O/hd/smackw32.dll" -lkernel32
$C $(python3 testgame_expect.py) -DRUN_MS="${RUN_MS:-6000}" -Wl,-e,_start@0 -Wl,--image-base,0x400000 testgame.c -o "$O/hd/nhc.exe" \
   "$O/smack.lib" -lkernel32 -luser32 -ladvapi32 -lwinmm -lddraw -ldsound -ldxguid
cp "$O/hd/nhc.exe" "$O/cd/SETUP/NHC.EXE"; cp "$O/hd/smackw32.dll" "$O/cd/SETUP/SMACKW32.DLL"
for f in A HD T; do echo "stand-in $f" > "$O/cd/DATA/$f.BLB"; done
cp "$O/cd/DATA/HD.BLB" "$O/hd/HD.BLB"
