#!/usr/bin/env python3
"""Checks fpu_prem in ../native/interp.c (fprem, fprem1) against exact fractions.

cpu_fuzz.py cannot do it: its reference computes these with rounding errors.
Usage: fprem_test.py <work dir> [compiler] [runner, e.g. qemu-aarch64]
"""
import os, random, re, struct, subprocess, sys
from fractions import Fraction

here = os.path.dirname(os.path.abspath(__file__))
work, cc, run = sys.argv[1], (sys.argv[2:] or ['cc'])[0], sys.argv[3:]
body = re.search(r'^static void fpu_prem\(int ieee\)\n\{.*?^\}\n', open(here + '/../native/interp.c').read(), re.M | re.S).group(0)
src, exe = work + '/fprem_test.c', work + '/fprem_test-' + os.path.basename(cc)
open(src, 'w').write('''#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static double s[2]; static struct { unsigned short fsw; } cpu;
#define ST(i) s[i]
''' + body + '''
int main(void) {
    while (fread(s, sizeof s, 1, stdin) == 1) {
        double a = s[0];
        for (int k = 0; k < 2; k++) {
            s[0] = a; cpu.fsw = 0x4700; fpu_prem(k);
            double o[2] = { s[0], cpu.fsw }; fwrite(o, sizeof o, 1, stdout);
        }
    }
    return 0;
}
''')
subprocess.check_call([cc, '-O2', '-static', '-o', exe, src, '-lm'])

rnd = random.Random(5)
def value():
    k = rnd.randrange(4)
    if k == 0: return float(rnd.randint(-40, 40))
    if k == 1: return rnd.randint(-10**6, 10**6) / 1000
    if k == 2: return rnd.uniform(-1, 1) * 2.0 ** rnd.randint(-60, 60)
    return rnd.uniform(-7, 7)
cases = []
while len(cases) < 200000:
    b = value()
    # half of them at or next to a multiple of the divisor, where rounding would show
    a = value() if rnd.random() < .5 else b * rnd.randint(-2000, 2000) * rnd.choice((1, .5, 1 + 2**-52, 1 - 2**-53))
    if b: cases.append((a, b))
out = subprocess.run(run + [exe], input=b''.join(struct.pack('<2d', *c) for c in cases), stdout=subprocess.PIPE, check=True).stdout
got = list(struct.iter_unpack('<2d', out))
assert len(got) == 2 * len(cases)
bad = 0
for i, (a, b) in enumerate(cases):
    x, y = Fraction(a), Fraction(b)
    for k in (0, 1):
        q = round(x / y) if k else int(x / y)      # to nearest even / towards zero
        want = float(x - q * y), abs(q) & 7
        r, sw = got[2 * i + k]; sw = int(sw)
        have = r, (sw >> 9 & 1) | (sw >> 14 & 1) << 1 | (sw >> 8 & 1) << 2
        if want != have or sw & 0x400:
            bad += 1
            if bad <= 10: print(('fprem', 'fprem1')[k], a.hex(), b.hex(), 'want', want, 'got', have)
print('%d remainders compared, %d wrong' % (len(got), bad))
sys.exit(bad != 0)
