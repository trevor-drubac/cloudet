/* x86-32 user-mode interpreter.
 *
 * Runs nhc.exe / smackw32.dll from the images the PE loader mapped into guest
 * memory, so the app needs no code generated from the game at build time.  It
 * works on the same register file (cpu) and is entered like a recompiled
 * function: rt_lookup() returns interp_entry for an address nothing else
 * provides, and the run ends when that function returns to its caller.
 *
 * Operands are host pointers (into the register file or MEM), which relies on
 * a little-endian host: true for every Android device. */
#include <stdlib.h>
#include <time.h>
#include "rt.h"
#include "interp.h"

typedef s16 __attribute__((aligned(1), may_alias)) s16u;
typedef s32 __attribute__((aligned(1), may_alias)) s32u;
typedef u8 __attribute__((may_alias)) u8a;

static u32 entry_addr;

/* flags: zero/sign/parity kept as the results they derive from; carry as 0/1;
   overflow and adjust as words tested at bit 31 / bit 4 */
typedef struct { u32 z, s, p, c, o, a; } Fl;

#define ZF (f.z == 0)
#define SF (f.s >> 31)
#define PF (rt_parity_tab[(u8)f.p])
#define CF (f.c)
#define OF (f.o >> 31)
#define AF ((f.a >> 4) & 1)

static inline u32 fl_pack(Fl f)
{
    return 0x202u | CF | (u32)PF << 2 | AF << 4 | (u32)ZF << 6 | SF << 7 | (cpu.df & 1) << 10 | OF << 11;
}
static inline Fl fl_unpack(u32 v)
{
    Fl f;
    f.c = v & 1;
    f.p = (v >> 2) & 1 ? 0 : 1;      /* parity of 0 is even, of 1 odd */
    f.a = v & 0x10;
    f.z = !((v >> 6) & 1);
    f.s = (v >> 7) << 31;
    f.o = (v >> 11) << 31;
    return f;
}

static inline u32 sx(u32 v, int sz) { return sz == 4 ? v : sz == 2 ? (u32)(s32)(s16)v : (u32)(s32)(s8)v; }
static inline u32 zx(u32 v, int sz) { return sz == 4 ? v : sz == 2 ? (u16)v : (u8)v; }
static inline u32 ld(const void *p, int sz) { return sz == 4 ? *(const u32u *)p : sz == 2 ? *(const u16u *)p : *(const u8a *)p; }
static inline void st(void *p, u32 v, int sz)
{
    if (sz == 4) *(u32u *)p = v;
    else if (sz == 2) *(u16u *)p = (u16)v;
    else *(u8a *)p = (u8)v;
}

#define SETSZP(r) (f.z = f.s = f.p = (r))

/* op: 0 add 1 or 2 adc 3 sbb 4 and 5 sub 6 xor 7 cmp; returns the result */
static inline __attribute__((always_inline)) u32 alu(Fl *fp, int op, u32 a, u32 b, int sz)
{
    Fl f;
    u32 r, sh = 32 - 8 * sz;
    a = zx(a, sz); b = zx(b, sz);
    switch (op) {
    case 0: case 2: {
        u64 t = (u64)a + b + (op == 2 ? fp->c : 0);
        r = (u32)t;
        f.c = (t >> (8 * sz)) & 1;
        f.o = ((a ^ r) & (b ^ r)) << sh;
        f.a = a ^ b ^ r;
        break;
    }
    case 3: case 5: case 7: {
        u64 t = (u64)a - b - (op == 3 ? fp->c : 0);
        r = (u32)t;
        f.c = (u32)(t >> 63);
        f.o = ((a ^ b) & (a ^ r)) << sh;
        f.a = a ^ b ^ r;
        break;
    }
    default:
        r = op == 1 ? (a | b) : op == 4 ? (a & b) : (a ^ b);
        f.c = 0; f.o = 0; f.a = 0;
    }
    f.z = f.s = f.p = sx(r, sz);
    *fp = f;
    return r;
}

static inline u32 cond(const Fl *fp, int cc)
{
    Fl f = *fp;
    u32 v;
    switch (cc >> 1) {
    case 0: v = OF; break;
    case 1: v = CF; break;
    case 2: v = ZF; break;
    case 3: v = CF | ZF; break;
    case 4: v = SF; break;
    case 5: v = PF; break;
    case 6: v = SF ^ OF; break;
    default: v = (SF ^ OF) | ZF; break;
    }
    return v ^ (cc & 1);
}

/* op: 0 rol 1 ror 2 rcl 3 rcr 4 shl 5 shr 6 shl 7 sar */
static u32 shift(Fl *fp, int op, u32 a, u32 c, int sz)
{
    Fl f = *fp;
    int bits = 8 * sz;
    u32 msb = 1u << (bits - 1), r;
    c &= 31;
    a = zx(a, sz);
    if (!c) return a;
    switch (op) {
    case 0: {
        u32 k = c % bits;
        r = k ? zx((a << k) | (a >> (bits - k)), sz) : a;
        f.c = r & 1;
        f.o = (u32)(((r & msb) != 0) ^ f.c) << 31;
        break;
    }
    case 1: {
        u32 k = c % bits;
        r = k ? zx((a >> k) | (a << (bits - k)), sz) : a;
        f.c = (r & msb) != 0;
        f.o = (u32)(((r ^ (r << 1)) & msb) != 0) << 31;
        break;
    }
    case 2: case 3: {
        u32 k = c % (bits + 1), cc = f.c;
        r = a;
        while (k--) {
            u32 n;
            if (op == 2) { n = (r & msb) != 0; r = zx((r << 1) | cc, sz); }
            else { n = r & 1; r = (r >> 1) | (cc ? msb : 0); }
            cc = n;
        }
        f.c = cc;
        f.o = (op == 2 ? (u32)(((r & msb) != 0) ^ cc) : (u32)(((r ^ (r << 1)) & msb) != 0)) << 31;
        break;
    }
    case 5:
        r = c < (u32)bits ? a >> c : 0;
        f.c = c <= (u32)bits ? (a >> (c - 1)) & 1 : 0;
        f.o = (u32)((a & msb) != 0) << 31;
        f.a = 0;
        SETSZP(sx(r, sz));
        break;
    case 7: {
        s32 s = (s32)sx(a, sz);
        r = zx((u32)(s >> c), sz);
        f.c = (u32)(s >> (c - 1)) & 1;
        f.o = 0; f.a = 0;
        SETSZP(sx(r, sz));
        break;
    }
    default: {
        u64 t = (u64)a << c;
        r = zx((u32)t, sz);
        f.c = (t >> bits) & 1;
        f.o = (u32)(((r & msb) != 0) ^ f.c) << 31;
        f.a = 0;
        SETSZP(sx(r, sz));
    }
    }
    *fp = f;
    return r;
}

/* ---- x87 ---- */
#define FTOP cpu.ftop
static void fpu_const(int i)
{
    static const double k[7] = { 1.0, 3.32192809488736234787, 1.44269504088896340736, 3.14159265358979323846,
                                 0.30102999566398119521, 0.69314718055994530942, 0.0 };
    FPUSH(k[i]);
}

static void fpu_prem(int ieee)
{
    /* complete in one step: C2 cleared, C0/C3/C1 = low quotient bits */
    double a = ST(0), b = ST(1);
    int q = 0;
    double r;
    if (ieee) { r = remquo(a, b, &q); q = abs(q); }
    else {
        r = fmod(a, b);
        double m = fmod(fabs(a), 8.0 * fabs(b));   /* quotient modulo 8 without overflow */
        q = isfinite(m) ? (int)(m / fabs(b)) & 7 : 0;
        if (isfinite(r) && q * fabs(b) + fabs(r) > m + fabs(b) / 2) q = (q - 1) & 7;
    }
    ST(0) = r;
    cpu.fsw = (cpu.fsw & ~0x4700) | ((q & 1) ? 0x200 : 0) | ((q & 2) ? 0x4000 : 0) | ((q & 4) ? 0x100 : 0);
}

static void fpu_xam(void)
{
    double v = ST(0);
    u32 c;
    switch (fpclassify(v)) {
    case FP_NAN: c = 0x0100; break;
    case FP_INFINITE: c = 0x0500; break;
    case FP_ZERO: c = 0x4000; break;
    default: c = 0x0400;                /* denormal doubles are normal in 80 bits */
    }
    cpu.fsw = (cpu.fsw & ~0x4700) | c | (signbit(v) ? 0x200 : 0);
}

static double fpu_arith(int op, double a, double b)
{
    switch (op) {
    case 0: return a + b;
    case 1: return a * b;
    case 4: return a - b;
    case 5: return b - a;
    case 6: return a / b;
    default: return b / a;
    }
}

static void fpu_compare(double a, double b)
{
    cpu.fsw &= ~0x0200;
    FCOM(a, b);
}

/* returns 0 for an encoding it does not know */
static int fpu_op(Fl *fp, u32 *eax, u8 op, u8 modrm, u8a *m, u32 ea)
{
    int reg = (modrm >> 3) & 7, i = modrm & 7;
    (void)fp;
    if (modrm < 0xc0) {
        switch (op) {
        case 0xd8: case 0xdc: case 0xda: case 0xde: {
            double v = op == 0xd8 ? *(f32u *)m : op == 0xdc ? *(f64u *)m : op == 0xda ? (double)*(s32u *)m : (double)*(s16u *)m;
            if (reg == 2 || reg == 3) { fpu_compare(ST(0), v); if (reg == 3) FPOP(); }
            else ST(0) = fpu_arith(reg, ST(0), v);
            return 1;
        }
        case 0xd9:
            switch (reg) {
            case 0: FPUSH(*(f32u *)m); return 1;
            case 2: *(f32u *)m = (float)ST(0); return 1;
            case 3: *(f32u *)m = (float)ST(0); FPOP(); return 1;
            case 4:
                cpu.fcw = *(u16u *)m;
                cpu.fsw = *(u16u *)(m + 4) & ~0x3800;
                FTOP = (*(u16u *)(m + 4) >> 11) & 7;
                return 1;
            case 5: cpu.fcw = *(u16u *)m; return 1;
            case 6:
                memset((void *)m, 0, 28);
                *(u32u *)m = 0xffff0000u | cpu.fcw;
                *(u32u *)(m + 4) = 0xffff0000u | FPU_SW();
                *(u32u *)(m + 8) = 0xffff0000u;
                return 1;
            case 7: *(u16u *)m = cpu.fcw; return 1;
            }
            return 0;
        case 0xdb:
            switch (reg) {
            case 0: FPUSH(*(s32u *)m); return 1;
            case 2: *(s32u *)m = FIST32(ST(0)); return 1;
            case 3: *(s32u *)m = FIST32(ST(0)); FPOP(); return 1;
            case 5: FPUSH(RDF80(ea)); return 1;
            case 7: WRF80(ea, ST(0)); FPOP(); return 1;
            }
            return 0;
        case 0xdd:
            switch (reg) {
            case 0: FPUSH(*(f64u *)m); return 1;
            case 2: *(f64u *)m = ST(0); return 1;
            case 3: *(f64u *)m = ST(0); FPOP(); return 1;
            case 4: FPU_RESTORE(ea); return 1;
            case 6: FPU_SAVE(ea); return 1;
            case 7: *(u16u *)m = FPU_SW(); return 1;
            }
            return 0;
        case 0xdf:
            switch (reg) {
            case 0: FPUSH(*(s16u *)m); return 1;
            case 2: *(s16u *)m = FIST16(ST(0)); return 1;
            case 3: *(s16u *)m = FIST16(ST(0)); FPOP(); return 1;
            case 5: FPUSH((double)(s64)*(u64u *)m); return 1;
            case 7: *(u64u *)m = (u64)FIST64(ST(0)); FPOP(); return 1;
            }
            return 0;
        }
        return 0;
    }
    switch (op) {
    case 0xd8:
        if (reg == 2 || reg == 3) { fpu_compare(ST(0), ST(i)); if (reg == 3) FPOP(); }
        else ST(0) = fpu_arith(reg, ST(0), ST(i));
        return 1;
    case 0xdc: case 0xde:
        if (reg == 2 || reg == 3) {
            if (op == 0xde && modrm != 0xd9) return 0;
            fpu_compare(ST(0), ST(i));
            if (op == 0xde) { FPOP(); FPOP(); } else if (reg == 3) FPOP();
            return 1;
        }
        /* the subtract / divide pairs are swapped in the register forms:
           DC E8+i is fsub st(i),st = st(i) - st(0) */
        ST(i) = fpu_arith(reg < 4 ? reg : reg ^ 1, ST(i), ST(0));
        if (op == 0xde) FPOP();
        return 1;
    case 0xd9:
        if (reg == 0) { double v = ST(i); FPUSH(v); return 1; }
        if (reg == 1) { double t = ST(0); ST(0) = ST(i); ST(i) = t; return 1; }
        if (modrm >= 0xe8 && modrm <= 0xee) { fpu_const(i); return 1; }
        switch (modrm) {
        case 0xd0: return 1;
        case 0xe0: ST(0) = -ST(0); return 1;
        case 0xe1: ST(0) = fabs(ST(0)); return 1;
        case 0xe4: fpu_compare(ST(0), 0.0); return 1;
        case 0xe5: fpu_xam(); return 1;
        case 0xf0: ST(0) = expm1(ST(0) * M_LN2); return 1;
        case 0xf1: ST(1) = ST(1) * log2(ST(0)); FPOP(); return 1;
        case 0xf2: ST(0) = tan(ST(0)); FPUSH(1.0); cpu.fsw &= ~0x400; return 1;
        case 0xf3: ST(1) = atan2(ST(1), ST(0)); FPOP(); return 1;
        case 0xf4: {
            double v = ST(0);
            if (v == 0) { ST(0) = -INFINITY; FPUSH(v); return 1; }
            int e;
            double q = frexp(v, &e);
            ST(0) = e - 1; FPUSH(q * 2);
            return 1;
        }
        case 0xf5: fpu_prem(1); return 1;
        case 0xf6: FTOP = (FTOP - 1) & 7; return 1;
        case 0xf7: FTOP = (FTOP + 1) & 7; return 1;
        case 0xf8: fpu_prem(0); return 1;
        case 0xf9: ST(1) = ST(1) * log1p(ST(0)) / M_LN2; FPOP(); return 1;
        case 0xfa: ST(0) = sqrt(ST(0)); return 1;
        case 0xfb: { double v = ST(0); ST(0) = sin(v); FPUSH(cos(v)); cpu.fsw &= ~0x400; return 1; }
        case 0xfc: ST(0) = FROUND(ST(0)); return 1;
        case 0xfd: {
            double e = trunc(ST(1));
            ST(0) = ldexp(ST(0), e > 9999 ? 9999 : e < -9999 ? -9999 : (int)e);
            return 1;
        }
        case 0xfe: ST(0) = sin(ST(0)); cpu.fsw &= ~0x400; return 1;
        case 0xff: ST(0) = cos(ST(0)); cpu.fsw &= ~0x400; return 1;
        }
        return 0;
    case 0xda:
        if (modrm == 0xe9) { fpu_compare(ST(0), ST(1)); FPOP(); FPOP(); return 1; }
        return 0;
    case 0xdb:
        if (modrm == 0xe2) { cpu.fsw &= 0x7f00; return 1; }
        if (modrm == 0xe3) { FPU_INIT(); return 1; }
        if (modrm == 0xe0 || modrm == 0xe1 || modrm == 0xe4) return 1;
        return 0;
    case 0xdd:
        if (reg == 0) return 1;     /* ffree */
        if (reg == 2 || reg == 3) { ST(i) = ST(0); if (reg == 3) FPOP(); return 1; }
        if (reg == 4 || reg == 5) { fpu_compare(ST(0), ST(i)); if (reg == 5) FPOP(); return 1; }
        return 0;
    case 0xdf:
        if (modrm == 0xe0) { *eax = (*eax & 0xffff0000u) | FPU_SW(); return 1; }
        return 0;
    }
    return 0;
}

static void bad(u32 at, const char *what)
{
    char b[64];
    int n = 0;
    for (int i = 0; i < 12; i++) n += snprintf(b + n, sizeof b - n, "%02x ", RD8(at + i));
    rt_fatal("%s at %08x: %s", what, at, b);
}

static u32 ea16(u8 modrm, u32 *eip, const u32 *r, int *ss)
{
    int mod = modrm >> 6, rm = modrm & 7;
    u32 a;
    switch (rm) {
    case 0: a = r[R_EBX] + r[R_ESI]; break;
    case 1: a = r[R_EBX] + r[R_EDI]; break;
    case 2: a = r[R_EBP] + r[R_ESI]; *ss = 1; break;
    case 3: a = r[R_EBP] + r[R_EDI]; *ss = 1; break;
    case 4: a = r[R_ESI]; break;
    case 5: a = r[R_EDI]; break;
    case 6: if (mod == 0) { a = RD16(*eip); *eip += 2; return a; } a = r[R_EBP]; *ss = 1; break;
    default: a = r[R_EBX];
    }
    if (mod == 1) { a += (u32)(s32)(s8)RD8(*eip); *eip += 1; }
    if (mod == 2) { a += RD16(*eip); *eip += 2; }
    return a & 0xffff;
}

#define IS_THUNK(a) ((u32)((a) - THUNK_BASE) < THUNK_END - THUNK_BASE)
#define F8()  (RD8(eip++))
#define F32() (eip += 4, RD32(eip - 4))
#define FZ()  (osz == 4 ? F32() : (eip += 2, (u32)RD16(eip - 2)))
#define FS8() ((u32)(s32)(s8)F8())
#define PUSH(v) do { u32 _v = (v); esp -= 4; WR32(esp, _v); } while (0)
#define POP()   (esp += 4, RD32(esp - 4))
#define R8P(i)  ((u8a *)&r[(i) & 3] + (((i) >> 2) & 1))
#define RP(i, sz) ((sz) == 1 ? (void *)R8P(i) : (void *)&r[i])
#define esp r[R_ESP]

/* decode mod r/m: modrm, reg, ea (memory form) and p = host pointer */
#define MODRM(sz) do { \
    modrm = F8(); reg = (modrm >> 3) & 7; \
    if (modrm >= 0xc0) p = RP(modrm & 7, sz); \
    else { DECODE_EA(); p = MEM + ea; } } while (0)

#define DECODE_EA() do { \
    if (__builtin_expect(a16, 0)) { int ss_ = 0; ea = ea16(modrm, &eip, r, &ss_) + segb; } \
    else { \
        int rm_ = modrm & 7, mod_ = modrm >> 6; \
        if (rm_ == 4) { \
            u8 sib = F8(); \
            int b_ = sib & 7, x_ = (sib >> 3) & 7; \
            ea = (b_ == 5 && mod_ == 0) ? F32() : r[b_]; \
            if (x_ != 4) ea += r[x_] << (sib >> 6); \
        } else if (rm_ == 5 && mod_ == 0) ea = F32(); \
        else ea = r[rm_]; \
        if (mod_ == 1) ea += FS8(); \
        else if (mod_ == 2) ea += F32(); \
        ea += segb; \
    } } while (0)

static void string_op(Fl *fp, int op, int sz, int rep, u32 segb)
{
    u32 *r = cpu.r;
    u32 step = cpu.df ? (u32)-sz : (u32)sz;
#define ESI r[R_ESI]
#define EDI r[R_EDI]
#define ECX r[R_ECX]
    if (rep && !ECX) return;
    switch (op & 0xfe) {
    case 0xa4:
        if (rep && !cpu.df) {
            u32 n = ECX * sz, s = ESI + segb, d = EDI;
            if (n / sz == ECX && (u32)(d - s) >= n && (u64)s + n <= 0x100000000ull && (u64)d + n <= 0x100000000ull) {
                memmove(MEM + d, MEM + s, n);
                ESI += n; EDI += n; ECX = 0;
                return;
            }
        }
        do { st(MEM + EDI, ld(MEM + (u32)(ESI + segb), sz), sz); ESI += step; EDI += step; } while (rep && --ECX);
        return;
    case 0xaa:
        if (rep && !cpu.df && sz == 1 && (u64)EDI + ECX <= 0x100000000ull) {
            memset(MEM + EDI, (u8)r[0], ECX);
            EDI += ECX; ECX = 0;
            return;
        }
        do { st(MEM + EDI, r[0], sz); EDI += step; } while (rep && --ECX);
        return;
    case 0xac:
        do { st(&r[0], ld(MEM + (u32)(ESI + segb), sz), sz); ESI += step; } while (rep && --ECX);
        return;
    case 0xa6:
        do {
            alu(fp, 7, ld(MEM + (u32)(ESI + segb), sz), ld(MEM + EDI, sz), sz);
            ESI += step; EDI += step;
            if (!rep) return;
            ECX--;
        } while (ECX && (fp->z == 0) == (rep == 0xf3));
        return;
    default:
        do {
            alu(fp, 7, r[0], ld(MEM + EDI, sz), sz);
            EDI += step;
            if (!rep) return;
            ECX--;
        } while (ECX && (fp->z == 0) == (rep == 0xf3));
    }
}

/* run guest code at eip until it returns to stop_ret with esp above its entry
   value (max_insns > 0: or until that many instructions ran, for the tests) */
u32 interp_run(u32 eip, u32 stop_ret, long max_insns)
{
    u32 *const r = cpu.r;
    const u32 entry_esp = esp;
    Fl f = fl_unpack(cpu.cf | cpu.pf << 2 | cpu.af << 4 | cpu.zf << 6 | cpu.sf << 7 | cpu.of << 11);
    u32 at, ea = 0, segb = 0, a, b, v;
    int osz, a16, rep, sz, reg;
    u8 op, modrm;
    void *p;

    for (;;) {
#ifdef INTERP_TEST
        if (max_insns && max_insns-- == 1) goto out;
#endif
        at = eip;
        osz = 4; a16 = 0; rep = 0; segb = 0;
again:
        op = F8();
        switch (op) {
#define ALU_CASES(base, n) \
        case base + 0: MODRM(1); v = alu(&f, n, ld(p, 1), ld(R8P(reg), 1), 1); if (n != 7) st(p, v, 1); break; \
        case base + 1: MODRM(4); \
            if (__builtin_expect(osz == 4, 1)) { v = alu(&f, n, *(u32u *)p, r[reg], 4); if (n != 7) *(u32u *)p = v; } \
            else { v = alu(&f, n, ld(p, 2), r[reg], 2); if (n != 7) st(p, v, 2); } break; \
        case base + 2: MODRM(1); v = alu(&f, n, ld(R8P(reg), 1), ld(p, 1), 1); if (n != 7) st(R8P(reg), v, 1); break; \
        case base + 3: MODRM(4); \
            if (__builtin_expect(osz == 4, 1)) { v = alu(&f, n, r[reg], *(u32u *)p, 4); if (n != 7) r[reg] = v; } \
            else { v = alu(&f, n, r[reg], ld(p, 2), 2); if (n != 7) st(&r[reg], v, 2); } break; \
        case base + 4: b = F8(); v = alu(&f, n, r[0], b, 1); if (n != 7) st(&r[0], v, 1); break; \
        case base + 5: b = FZ(); v = alu(&f, n, r[0], b, osz); if (n != 7) st(&r[0], v, osz); break;
        ALU_CASES(0x00, 0) ALU_CASES(0x08, 1) ALU_CASES(0x10, 2) ALU_CASES(0x18, 3)
        ALU_CASES(0x20, 4) ALU_CASES(0x28, 5) ALU_CASES(0x30, 6) ALU_CASES(0x38, 7)

        case 0x06: case 0x0e: case 0x16: case 0x1e: PUSH(cpu.sreg[(op >> 3) & 3]); break;
        case 0x07: case 0x17: case 0x1f: v = POP(); rt_load_seg((op >> 3) & 3, (u16)v); break;

        case 0x26: case 0x2e: case 0x36: case 0x3e: segb = 0; goto again;     /* flat */
        case 0x64: segb = cpu.sbase[S_FS]; goto again;
        case 0x65: segb = cpu.sbase[S_GS]; goto again;
        case 0x66: osz = 2; goto again;
        case 0x67: a16 = 1; goto again;
        case 0xf0: goto again;
        case 0xf2: case 0xf3: rep = op; goto again;

        case 0x27: case 0x2f: {      /* daa, das */
            u32 al = (u8)r[0], c = CF, adj = 0, nc = 0;
            if ((al & 15) > 9 || AF) { adj = 6; nc = 1; }
            if (al > 0x99 || c) { adj += 0x60; c = 1; }
            al = op == 0x27 ? al + adj : al - adj;
            if (op == 0x2f && nc && !c && (u8)r[0] < 6) c = 1;
            st(&r[0], al, 1);
            SETSZP(sx(al, 1)); f.c = c; f.a = nc << 4;
            break;
        }
        case 0x37: case 0x3f: {      /* aaa, aas */
            u32 t = (r[0] & 15) > 9 || AF;
            if (t) st(&r[0], op == 0x37 ? r[0] + 0x106 : r[0] - 0x106, 2);
            st(&r[0], r[0] & 15, 1);
            f.c = t; f.a = t << 4;
            break;
        }
        case 0xd4: b = F8(); if (!b) rt_divide_error(at); a = (u8)r[0]; st(&r[0], (a / b) << 8 | a % b, 2);
            SETSZP(sx(r[0], 1)); f.c = 0; f.o = 0; f.a = 0; break;
        case 0xd5: b = F8(); st(&r[0], (u8)(r[0] + ((r[0] >> 8) & 0xff) * b), 2);
            SETSZP(sx(r[0], 1)); f.c = 0; f.o = 0; f.a = 0; break;

        case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f:
            p = &r[op & 7]; sz = osz; reg = op >> 3 & 1;
incdec:     a = f.c; v = alu(&f, reg ? 5 : 0, ld(p, sz), 1, sz); f.c = a; st(p, v, sz);
            break;
        case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
            if (osz == 2) { v = r[op & 7]; esp -= 2; WR16(esp, v); break; }
            PUSH(r[op & 7]); break;
        case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f:
            if (osz == 2) { v = RD16(esp); esp += 2; st(&r[op & 7], v, 2); break; }
            v = POP(); r[op & 7] = v; break;
        case 0x60: v = esp; if (osz == 2) bad(at, "pusha16"); for (int i = 0; i < 8; i++) PUSH(i == 4 ? v : r[i]); break;
        case 0x61: if (osz == 2) bad(at, "popa16"); for (int i = 7; i >= 0; i--) { v = POP(); if (i != 4) r[i] = v; } break;
        case 0x68: v = FZ(); if (osz == 2) { esp -= 2; WR16(esp, v); } else PUSH(v); break;
        case 0x6a: v = FS8(); if (osz == 2) { esp -= 2; WR16(esp, v); } else PUSH(v); break;
        case 0x69: case 0x6b: {
            MODRM(4);
            s64 t = (s64)(s32)sx(ld(p, osz), osz) * (s64)(s32)(op == 0x6b ? FS8() : sx(FZ(), osz));
            st(&r[reg], (u32)t, osz);
            f.c = t != (s64)(s32)sx((u32)t, osz); f.o = f.c << 31;
            break;
        }
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
        case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f:
            v = FS8(); if (cond(&f, op & 15)) eip += v; break;
        case 0x80: case 0x82: MODRM(1); b = F8(); v = alu(&f, reg, ld(p, 1), b, 1); if (reg != 7) st(p, v, 1); break;
        case 0x81: MODRM(4); b = FZ(); v = alu(&f, reg, ld(p, osz), b, osz); if (reg != 7) st(p, v, osz); break;
        case 0x83: MODRM(4); b = FS8(); v = alu(&f, reg, ld(p, osz), b, osz); if (reg != 7) st(p, v, osz); break;
        case 0x84: MODRM(1); alu(&f, 4, ld(p, 1), ld(R8P(reg), 1), 1); break;
        case 0x85: MODRM(4); alu(&f, 4, ld(p, osz), r[reg], osz); break;
        case 0x86: MODRM(1); v = ld(p, 1); st(p, ld(R8P(reg), 1), 1); st(R8P(reg), v, 1); break;
        case 0x87: MODRM(4); v = ld(p, osz); st(p, r[reg], osz); st(&r[reg], v, osz); break;
        case 0x88: MODRM(1); *(u8a *)p = *R8P(reg); break;
        case 0x89: MODRM(4); st(p, r[reg], osz); break;
        case 0x8a: MODRM(1); *R8P(reg) = *(u8a *)p; break;
        case 0x8b: MODRM(4); st(&r[reg], ld(p, osz), osz); break;
        case 0x8c: MODRM(4); if (reg > 5) bad(at, "bad segment register"); else st(p, cpu.sreg[reg], modrm >= 0xc0 ? osz : 2); break;
        case 0x8d: MODRM(4); st(&r[reg], ea - segb, osz); break;
        case 0x8e: MODRM(4); if (reg > 5) bad(at, "bad segment register"); rt_load_seg(reg, *(u16u *)p); break;
        case 0x8f:                   /* esp is popped before the address is formed */
            if (osz == 2) { v = RD16(esp); esp += 2; } else v = POP();
            MODRM(4); st(p, v, osz); break;
        case 0x90: break;
        case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
            v = r[0]; st(&r[0], r[op & 7], osz); st(&r[op & 7], v, osz); break;
        case 0x98: if (osz == 4) r[0] = sx(r[0], 2); else st(&r[0], sx(r[0], 1), 2); break;
        case 0x99: if (osz == 4) r[R_EDX] = (u32)((s32)r[0] >> 31); else st(&r[R_EDX], (s16)r[0] < 0 ? 0xffff : 0, 2); break;
        case 0x9b: break;
        case 0x9c: if (osz == 2) { esp -= 2; WR16(esp, fl_pack(f)); } else PUSH(fl_pack(f)); break;
        case 0x9d: if (osz == 2) { v = RD16(esp); esp += 2; } else v = POP(); f = fl_unpack(v); cpu.df = (v >> 10) & 1; break;
        case 0x9e: v = (r[0] >> 8) & 0xd5; a = f.o; f = fl_unpack(v); f.o = a; break;
        case 0x9f: *R8P(4) = (u8)((fl_pack(f) & 0xd5) | 2); break;
        case 0xa0: case 0xa1: case 0xa2: case 0xa3:
            if (a16) { ea = RD16(eip); eip += 2; } else ea = F32();
            ea += segb;
            sz = op & 1 ? osz : 1;
            if (op & 2) st(MEM + ea, r[0], sz); else st(&r[0], ld(MEM + ea, sz), sz);
            break;
        case 0xa4: case 0xa5: case 0xa6: case 0xa7: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf:
            string_op(&f, op, op & 1 ? osz : 1, rep, segb); break;
        case 0xa8: b = F8(); alu(&f, 4, r[0], b, 1); break;
        case 0xa9: b = FZ(); alu(&f, 4, r[0], b, osz); break;
        case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7: *R8P(op & 7) = F8(); break;
        case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf:
            v = FZ(); st(&r[op & 7], v, osz); break;
        case 0xc0: MODRM(1); b = F8(); if (b & 31) st(p, shift(&f, reg, ld(p, 1), b, 1), 1); break;
        case 0xc1: MODRM(4); b = F8(); if (b & 31) st(p, shift(&f, reg, ld(p, osz), b, osz), osz); break;
        case 0xd0: MODRM(1); st(p, shift(&f, reg, ld(p, 1), 1, 1), 1); break;
        case 0xd1: MODRM(4); st(p, shift(&f, reg, ld(p, osz), 1, osz), osz); break;
        case 0xd2: MODRM(1); b = r[R_ECX] & 31; if (b) st(p, shift(&f, reg, ld(p, 1), b, 1), 1); break;
        case 0xd3: MODRM(4); b = r[R_ECX] & 31; if (b) st(p, shift(&f, reg, ld(p, osz), b, osz), osz); break;
        case 0xc2: v = RD16(eip); eip = POP(); esp += v; goto returned;
        case 0xc3: eip = POP(); goto returned;
        case 0xc6: MODRM(1); st(p, F8(), 1); break;
        case 0xc7: MODRM(4); v = FZ(); st(p, v, osz); break;
        case 0xc8: {
            u32 n = RD16(eip); eip += 2;
            if (F8() & 31) bad(at, "nested enter");
            PUSH(r[R_EBP]); r[R_EBP] = esp; esp -= n;
            break;
        }
        case 0xc9: esp = r[R_EBP]; r[R_EBP] = POP(); break;
        case 0xcc: rt_int(3, at); break;
        case 0xcd: v = F8(); rt_int(v, at); break;
        case 0xd6: st(&r[0], CF ? 0xff : 0, 1); break;
        case 0xd7: st(&r[0], RD8(r[R_EBX] + (u8)r[0] + segb), 1); break;
        case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf:
            MODRM(4);
            if (!fpu_op(&f, &r[0], op, modrm, p, ea)) bad(at, "unknown x87 instruction");
            break;
        case 0xe0: case 0xe1: case 0xe2:
            v = FS8();
            sz = a16 ? 2 : 4;            /* counts in cx with an address size prefix */
            b = zx(r[R_ECX] - 1, sz);
            st(&r[R_ECX], b, sz);
            if (b && (op == 0xe2 || ZF == (op & 1))) eip += v;
            break;
        case 0xe3: v = FS8(); if (!(a16 ? (u16)r[R_ECX] : r[R_ECX])) eip += v; break;
        case 0xe8: v = F32(); PUSH(eip); eip += v; break;
        case 0xe9: v = F32(); eip += v; break;
        case 0xeb: v = FS8(); eip += v; break;
        case 0xf5: f.c ^= 1; break;
        case 0xf8: f.c = 0; break;
        case 0xf9: f.c = 1; break;
        case 0xfa: case 0xfb: break;
        case 0xfc: cpu.df = 0; break;
        case 0xfd: cpu.df = 1; break;
        case 0xf6: case 0xf7:
            sz = op & 1 ? osz : 1;
            MODRM(sz);
            a = ld(p, sz);
            switch (reg) {
            case 0: case 1: b = sz == 1 ? F8() : FZ(); alu(&f, 4, a, b, sz); break;
            case 2: st(p, ~a, sz); break;
            case 3: v = alu(&f, 5, 0, a, sz); st(p, v, sz); break;
            case 4: case 5: {
                u64 t = reg == 4 ? (u64)zx(r[0], sz) * a : (u64)((s64)(s32)sx(r[0], sz) * (s32)sx(a, sz));
                if (sz == 1) st(&r[0], (u32)t, 2);
                else { st(&r[0], (u32)t, sz); st(&r[R_EDX], (u32)(t >> (8 * sz)), sz); }
                f.c = reg == 4 ? (t >> (8 * sz)) != 0 : (s64)t != (s64)(s32)sx((u32)t, sz);
                f.o = f.c << 31;
                break;
            }
            case 6: {
                u64 n = sz == 1 ? (u16)r[0] : sz == 2 ? (u32)(u16)r[R_EDX] << 16 | (u16)r[0] : (u64)r[R_EDX] << 32 | r[0];
                if (!a || (n / a) >> (8 * sz)) { rt_divide_error(at); break; }
                if (sz == 1) st(&r[0], (u32)(n % a) << 8 | (u32)(n / a), 2);
                else { st(&r[0], (u32)(n / a), sz); st(&r[R_EDX], (u32)(n % a), sz); }
                break;
            }
            default: {
                s64 n = sz == 1 ? (s16)r[0] : sz == 2 ? (s32)((u32)(u16)r[R_EDX] << 16 | (u16)r[0]) : (s64)((u64)r[R_EDX] << 32 | r[0]);
                s64 d = (s32)sx(a, sz);
                if (!d || (n == INT64_MIN && d == -1)) { rt_divide_error(at); break; }
                s64 q = n / d, m = n % d;
                if (q != (s64)(s32)sx((u32)q, sz)) { rt_divide_error(at); break; }
                if (sz == 1) st(&r[0], (u32)(u8)m << 8 | (u8)q, 2);
                else { st(&r[0], (u32)q, sz); st(&r[R_EDX], (u32)m, sz); }
            }
            }
            break;
        case 0xfe:
            MODRM(1); sz = 1;
            if (reg > 1) bad(at, "unknown instruction");
            goto incdec;
        case 0xff:
            MODRM(4); sz = osz;
            switch (reg) {
            case 0: case 1: goto incdec;
            case 2: v = *(u32u *)p; PUSH(eip); eip = v; goto transferred;
            case 4: eip = *(u32u *)p; goto transferred;
            case 6: v = ld(p, osz); if (osz == 2) { esp -= 2; WR16(esp, v); } else PUSH(v); break;
            default: bad(at, "far call or jump");
            }
            break;

        case 0x0f:
            op = F8();
            switch (op) {
            case 0x1f: MODRM(4); break;
            case 0x31: {
                struct timespec ts;
                clock_gettime(CLOCK_MONOTONIC, &ts);
                u64 t = ((u64)ts.tv_sec * 1000000000u + (u64)ts.tv_nsec) / 5;    /* a 200 MHz Pentium */
                r[0] = (u32)t; r[R_EDX] = (u32)(t >> 32);
                break;
            }
            case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
            case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f:
                MODRM(4); v = ld(p, osz); if (cond(&f, op & 15)) st(&r[reg], v, osz); break;
            case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87:
            case 0x88: case 0x89: case 0x8a: case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f:
                v = F32(); if (cond(&f, op & 15)) eip += v; break;
            case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
            case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f:
                MODRM(1); st(p, cond(&f, op & 15), 1); break;
            case 0xa0: PUSH(cpu.sreg[S_FS]); break;
            case 0xa8: PUSH(cpu.sreg[S_GS]); break;
            case 0xa1: v = POP(); rt_load_seg(S_FS, (u16)v); break;
            case 0xa9: v = POP(); rt_load_seg(S_GS, (u16)v); break;
            case 0xa2:               /* cpuid: a plain Pentium, no MMX */
                if (r[0] == 0) { r[0] = 1; r[R_EBX] = 0x756e6547; r[R_EDX] = 0x49656e69; r[R_ECX] = 0x6c65746e; }
                else { r[0] = 0x52b; r[R_EBX] = 0; r[R_ECX] = 0; r[R_EDX] = 0x11; }
                break;
            case 0xa3: case 0xab: case 0xb3: case 0xbb: {
                int bits = osz * 8;
                MODRM(4);
                b = r[reg];
                if (modrm < 0xc0) p = MEM + (u32)(ea + ((s32)sx(b, osz) >> (osz == 4 ? 5 : 4)) * osz);
                b &= bits - 1;
                reg = (op >> 3) & 3;
                goto bittest;
            }
            case 0xba:
                MODRM(4); b = F8() & (osz * 8 - 1);
                if (reg < 4) bad(at, "unknown instruction");
                reg &= 3;
bittest:        v = ld(p, osz);
                f.c = (v >> b) & 1;
                if (reg == 1) st(p, v | 1u << b, osz);
                if (reg == 2) st(p, v & ~(1u << b), osz);
                if (reg == 3) st(p, v ^ 1u << b, osz);
                break;
            case 0xa4: case 0xa5: case 0xac: case 0xad: {
                MODRM(4);
                u32 c = (op & 1 ? r[R_ECX] : F8()) & 31;
                int bits = osz * 8;
                if (!c) break;
                a = ld(p, osz); b = zx(r[reg], osz);
                if (osz == 2 && c > 16) c = 16;      /* undefined on x86 */
                if (op < 0xa8) {
                    v = zx((u32)((((u64)a << bits | b) << c) >> bits), osz);
                    f.c = (a >> (bits - c)) & 1;
                } else {
                    v = zx((u32)(((u64)b << bits | a) >> c), osz);
                    f.c = (a >> (c - 1)) & 1;
                }
                f.o = (a ^ v) << (32 - bits); f.a = 0;
                SETSZP(sx(v, osz));
                st(p, v, osz);
                break;
            }
            case 0xaf: {
                MODRM(4);
                s64 t = (s64)(s32)sx(r[reg], osz) * (s64)(s32)sx(ld(p, osz), osz);
                st(&r[reg], (u32)t, osz);
                f.c = t != (s64)(s32)sx((u32)t, osz); f.o = f.c << 31;
                break;
            }
            case 0xb0: case 0xb1:
                sz = op & 1 ? osz : 1;
                MODRM(sz);
                v = ld(p, sz);
                alu(&f, 7, r[0], v, sz);
                if (ZF) st(p, ld(RP(reg, sz), sz), sz); else st(&r[0], v, sz);
                break;
            case 0xb6: MODRM(1); st(&r[reg], ld(p, 1), osz); break;
            case 0xb7: MODRM(4); st(&r[reg], ld(p, 2), osz); break;
            case 0xbe: MODRM(1); st(&r[reg], sx(ld(p, 1), 1), osz); break;
            case 0xbf: MODRM(4); st(&r[reg], sx(ld(p, 2), 2), osz); break;
            case 0xbc: case 0xbd:
                MODRM(4); v = ld(p, osz);
                f.z = v;
                if (v) st(&r[reg], op == 0xbc ? (u32)__builtin_ctz(v) : 31u - (u32)__builtin_clz(v), osz);
                break;
            case 0xc0: case 0xc1:
                sz = op & 1 ? osz : 1;
                MODRM(sz);
                a = ld(p, sz); b = ld(RP(reg, sz), sz);
                v = alu(&f, 0, a, b, sz);
                st(RP(reg, sz), a, sz); st(p, v, sz);
                break;
            case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf:
                r[op & 7] = __builtin_bswap32(r[op & 7]); break;
            default: bad(at, "unknown instruction");
            }
            break;
        default: bad(at, "unknown instruction");
        }
        continue;

transferred:
        while (__builtin_expect(IS_THUNK(eip), 0)) {
            /* a native: it takes its arguments from the guest stack and pops them */
            u32 ra = RD32(esp);
            rt_call(eip, at);
            eip = ra;
returned:
            if (eip == stop_ret && (s32)(esp - entry_esp) > 0) goto out;
        }
    }
out:
    cpu.cf = CF; cpu.zf = ZF; cpu.sf = SF; cpu.of = OF; cpu.pf = PF; cpu.af = AF;
    return eip;
}

static void interp_entry(void)
{
    u32 a = entry_addr;
    u32 ret = rt_tail_ret ? rt_tail_ret : RD32(cpu.r[R_ESP]);
    rt_tail_ret = 0;
    interp_run(a, ret, 0);
}

void (*interp_lookup(u32 addr))(void)
{
    /* only addresses inside the two loaded images are code */
    if (!((addr >= img_nhc.base && addr < img_nhc.base + img_nhc.size) ||
          (addr >= img_smk.base && addr < img_smk.base + img_smk.size))) return NULL;
    entry_addr = addr;
    return interp_entry;
}
