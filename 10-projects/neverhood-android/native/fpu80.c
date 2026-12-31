/* 80-bit extended <-> double, for fld / fstp tbyte and fsave / frstor */
#include "cpu.h"

double rt_rdf80(u32 a)
{
    u64 m = RD64(a);
    int se = RD16(a + 8), e = se & 0x7fff;
    double v;
    if (e == 0x7fff) v = (m << 1) ? NAN : INFINITY;
    else v = ldexp((double)m, e - 16383 - 63);
    return se & 0x8000 ? -v : v;
}

void rt_wrf80(u32 a, double v)
{
    u32 s = signbit(v) ? 0x8000 : 0;
    u64 m;
    int e;
    if (isnan(v)) { m = 0xc000000000000000ull; e = 0x7fff; }
    else if (isinf(v)) { m = 0x8000000000000000ull; e = 0x7fff; }
    else if (v == 0) { m = 0; e = 0; }
    else {
        double f = frexp(fabs(v), &e);              /* 0.5 <= f < 1 */
        m = (u64)ldexp(f, 53) << 11;
        e += 16382;
    }
    WR64(a, m);
    WR16(a + 8, s | (u32)e);
}
