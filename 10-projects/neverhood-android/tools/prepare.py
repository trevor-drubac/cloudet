#!/usr/bin/env python3
"""Copy the upstream runtime sources into the build folder and adapt them.

usage: prepare.py <upstream checkout> <output folder>

The changes are made here, not kept as edited copies, because upstream has no
licence that would allow its files to be republished in this repo.  Every
replacement must match exactly the expected number of times, so an upstream
change that breaks an assumption stops the build instead of passing silently.
"""
import pathlib, re, shutil, sys

up, out = map(pathlib.Path, sys.argv[1:3])
rt = out / 'rt'
if out.exists():
    shutil.rmtree(out)
rt.mkdir(parents=True)
for f in ('cpu.h', 'rt.h', 'game.h', 'main.c', 'pe.c', 'heap.c', 'registry.c', 'win32.c', 'ddraw.c', 'dsound.c', 'window.c'):
    shutil.copy(up / 'src/rt' / f, rt / f)

def edit(name, *subs):
    p = rt / name
    t = p.read_text()
    for old, new, n in subs:
        if t.count(old) != n:
            sys.exit(f'{name}: expected {n} x {old!r}, found {t.count(old)}: upstream changed, check prepare.py')
        t = t.replace(old, new)
    p.write_text(t)

def to_double(t):
    """long double is a slow 128-bit software type on arm64.  The game runs with
    the FPU set to 53-bit precision (the Win32 default), which is double."""
    t = t.replace('long double', 'double')
    t = re.sub(r'\b(nearbyint|floor|ceil|trunc|fabs|sqrt|sin|cos|tan|atan2|log2|exp2|fmod|remainder|ldexp)l\(', r'\1(', t)
    return re.sub(r'(\d\.\d+)L\b', r'\1', t)

edit('cpu.h',
     # 80-bit memory operands: convert, a double cannot hold the raw bytes
     ('static inline long double RDF80(u32 a) { long double v = 0; memcpy(&v, MEM + a, 10); return v; }',
      'double rt_rdf80(u32 a);\n#define RDF80(a) rt_rdf80(a)', 1),
     ('static inline void WRF80(u32 a, long double v) { memcpy(MEM + a, &v, 10); }',
      'void rt_wrf80(u32 a, double v);\n#define WRF80(a, v) rt_wrf80(a, v)', 1))
edit('main.c',
     # the game sends debug messages on every frame: keep the log from filling the phone
     ('if (rt_logf) { vfprintf', 'if (rt_logf && ftell(rt_logf) < 1 << 20) { vfprintf', 1),
     ('#include "rt.h"', '#include "rt.h"\n#include "interp.h"', 1),
     ('if (!f) f = lookup_in(smk_functab, smk_nfuncs, addr);\n    return f;',
      'if (!f) f = lookup_in(smk_functab, smk_nfuncs, addr);\n    return f ? f : interp_lookup(addr);', 1))
for f in ('cpu.h', 'main.c'):
    (rt / f).write_text(to_double((rt / f).read_text()))

gen = up / 'src/gen'
if gen.is_dir():
    for d in ('nhc', 'smk'):
        (out / 'gen' / d).mkdir(parents=True)
        for f in (gen / d).iterdir():
            (out / 'gen' / d / f.name).write_text(to_double(f.read_text()))
    print('with recompiled game code')
else:
    print('without recompiled game code: the interpreter runs the game')
