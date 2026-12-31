/* Runs single test cases through interp.c: reads cases on stdin, writes the
 * resulting state to stdout (format: see cpu_fuzz.py). */
#include <stdarg.h>
#include <stdlib.h>
#include <setjmp.h>
#include <sys/mman.h>
#include "rt.h"
#include "interp.h"

CPU cpu; u8 *MEM; u8 rt_parity_tab[256]; u32 rt_tail_ret;
Image img_nhc, img_smk;
static jmp_buf stop;
static int fault;
void rt_fatal(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); fputc('\n', stderr); fault = 2; longjmp(stop, 1); }
void rt_log(const char *f, ...) { (void)f; }
void rt_divide_error(u32 at) { (void)at; fault = 1; longjmp(stop, 1); }
void rt_int(u32 n, u32 at) { (void)n; (void)at; fault = 3; longjmp(stop, 1); }
void rt_load_seg(int i, u16 s) { cpu.sreg[i] = s; }
void rt_call(u32 t, u32 at) { rt_fatal("call %x from %x", t, at); }
#include "x87_helpers.inc"

#define CODE 0x01000000u
#define DATA 0x02000000u
#define DSIZE 0x4000u

int main(void)
{
    MEM = mmap(NULL, 0x100010000ull, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (MEM == MAP_FAILED) return 1;
    for (int i = 0; i < 256; i++) rt_parity_tab[i] = !__builtin_parity(i);
    struct { u32 ncode, ninsn, r[8], fl; u8 code[64]; } in;
    u8 *init = malloc(DSIZE);
    if (fread(init, 1, DSIZE, stdin) != DSIZE) return 1;
    while (fread(&in, sizeof in, 1, stdin) == 1) {
        struct { u32 fault, eip, r[8], fl; } o;
        memcpy(MEM + DATA, init, DSIZE);
        memset(MEM + CODE, 0x90, 128);
        memcpy(MEM + CODE, in.code, 64);
        memcpy(cpu.r, in.r, 32);
        cpu.cf = in.fl & 1; cpu.pf = in.fl >> 2 & 1; cpu.af = in.fl >> 4 & 1; cpu.zf = in.fl >> 6 & 1;
        cpu.sf = in.fl >> 7 & 1; cpu.df = in.fl >> 10 & 1; cpu.of = in.fl >> 11 & 1;
        FPU_INIT();
        memset(cpu.fst, 0, sizeof cpu.fst);
        fault = 0;
        o.eip = 0;
        if (!setjmp(stop)) o.eip = interp_run(CODE, 0xffffffff, in.ninsn + 1);
        o.fault = fault;
        memcpy(o.r, cpu.r, 32);
        o.fl = cpu.cf | cpu.pf << 2 | cpu.af << 4 | cpu.zf << 6 | cpu.sf << 7 | cpu.df << 10 | cpu.of << 11;
        fwrite(&o, sizeof o, 1, stdout);
        fwrite(MEM + DATA, 1, DSIZE, stdout);
    }
    return 0;
}
