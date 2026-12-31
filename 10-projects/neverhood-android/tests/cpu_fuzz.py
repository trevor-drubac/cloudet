#!/usr/bin/env python3
"""Compares interp.c with QEMU's x86 CPU (through Unicorn), one random
instruction at a time.  Needs: pip install unicorn capstone

usage: cpu_fuzz.py <cases> <seed> <harness command...>
"""
import collections, math, random, struct, subprocess, sys
import capstone
from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import *

CODE, DATA, DSIZE = 0x01000000, 0x02000000, 0x4000
REGS = [UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_ESI, UC_X86_REG_EDI]
CF, PF, AF, ZF, SF, DF, OF = 1, 4, 0x10, 0x40, 0x80, 0x400, 0x800
ALLF = CF | PF | AF | ZF | SF | DF | OF
n, seed, cmd = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3:]
R = random.Random(seed)
cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

def interesting():
    return R.choice([0, 1, 0x7f, 0x80, 0xff, 0x7fff, 0x8000, 0xffff, 0x7fffffff, 0x80000000, 0xffffffff,
                     R.getrandbits(32), R.getrandbits(32), R.getrandbits(16), R.getrandbits(8)])

init = bytearray(R.randbytes(DSIZE))
for k in range(0, 0x400, 8):       # doubles for the x87 cases
    v = R.choice([0.0, 1.0, -1.0, 0.5, 3.75, -2.5, 1e10, -1e-10, R.uniform(-100, 100), R.uniform(-1e6, 1e6), float(R.randint(-1000, 1000))])
    struct.pack_into('<d', init, k, v)

ONE = ([b + o for b in range(0, 0x40, 8) for o in range(6)] + [0x27, 0x2f, 0x37, 0x3f, 0xd4, 0xd5] + list(range(0x40, 0x62)) +
       [0x68, 0x69, 0x6a, 0x6b] * 2 + list(range(0x70, 0x9a)) + [0x9c, 0x9d, 0x9e, 0x9f] + list(range(0xa0, 0xb0)) +
       list(range(0xb0, 0xc0)) + [0xc0, 0xc1, 0xd0, 0xd1, 0xd2, 0xd3] * 5 + [0xc2, 0xc3, 0xc6, 0xc7, 0xc8, 0xc9, 0xd7] +
       list(range(0xe0, 0xe4)) + [0xe8, 0xe9, 0xeb, 0xf5, 0xf8, 0xf9, 0xfc, 0xfd] + [0xf6, 0xf7] * 6 + [0xfe, 0xff] * 3)
TWO = (list(range(0x40, 0x50)) + list(range(0x80, 0xa0)) + [0xa3, 0xa4, 0xa5, 0xab, 0xac, 0xad, 0xaf, 0xb0, 0xb1, 0xb3, 0xb6, 0xb7,
       0xba, 0xba, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf, 0xc0, 0xc1] + list(range(0xc8, 0xd0)))

def int_case():
    code = b''
    if R.random() < .25: code += b'\x66'
    if R.random() < .03: code += b'\x67'
    two = R.random() < .3
    op = R.choice(TWO if two else ONE)
    if not two and op in (0xa4, 0xa5, 0xa6, 0xa7, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf) and R.random() < .7:
        code += R.choice([b'\xf3', b'\xf3', b'\xf2']) if op in (0xa6, 0xa7, 0xae, 0xaf) else b'\xf3'
    if two: code += b'\x0f'
    mod = R.choice([0, 1, 1, 2, 3, 3, 3])
    rm = R.randrange(8)
    code += bytes([op])
    reg = R.randrange(8)
    if op in (0xa0, 0xa1, 0xa2, 0xa3) and not two:
        code += struct.pack('<I', DATA + 0x400 + R.randrange(0x3000))
    elif mod == 0 and rm == 5: code += bytes([reg << 3 | 5]) + struct.pack('<I', DATA + 0x400 + R.randrange(0x3000))
    elif mod == 2 and rm != 4: code += bytes([0x80 | reg << 3 | rm]) + struct.pack('<i', R.randint(-300, 300))
    else: code += bytes([mod << 6 | reg << 3 | rm])
    code += R.randbytes(12)
    r = [interesting(), R.choice([0, 1, 2, 5, 31, 32, 33, R.randrange(64), interesting()]), R.choice([0, 1, interesting()]),
         DATA + 0x800 + R.randrange(64), DATA + 0x3000 + 4 * R.randrange(16), DATA + 0x2000 + R.randrange(64),
         DATA + 0x1000 + R.randrange(64), DATA + 0x1800 + R.randrange(64)]
    if R.random() < .15:               # register operands with any value
        for i in (3, 5, 6, 7): r[i] = interesting()
    return code, 1, r, R.getrandbits(12) & ALLF | (0 if R.random() < .7 else DF)

SAVE = 0x3800
def fpu_case():
    # 53-bit precision; the core applies other rounding modes only when it converts to integers
    op, conv = R.randrange(0xd8, 0xe0), R.random() < .3
    cw = 2 * R.randrange(4) if conv else 0
    code = b'\xdb\xe3\xd9\x2d' + struct.pack('<I', DATA + 0x3f00 + cw)      # fninit; fldcw
    k = 2
    for _ in range(6):          # reading an empty register is not modelled
        code += b'\xdd\x05' + struct.pack('<I', DATA + 8 * R.randrange(0x80)); k += 1
    m = R.choice(list(range(0xc0, 0x100)) + [None] * 24)
    if m and not (op == 0xd9 and m >= 0xd0): m = m & 0xf8 | (m & 7) % 6
    if conv: op, m = R.choice([(0xdb, None), (0xdf, None), (0xd9, 0xfc)])
    if m is None: code += bytes([op, R.randrange(8) << 3 | 5]) + struct.pack('<I', DATA + 8 * R.randrange(0x70))
    else: code += bytes([op, m])
    k += 1
    code += b'\xdd\x35' + struct.pack('<I', DATA + SAVE); k += 1    # fnsave
    return code, k, [interesting(), 0, 0, 0, DATA + 0x3000, 0, 0, 0], 0

def count(ins, r):
    if bytes(ins.bytes).lstrip(b'\x66\x67')[0] in (0xd0, 0xd1): return 1
    last = ins.op_str.split(', ')[-1]
    return (r[1] if last == 'cl' else int(last, 0)) & 31

def undocumented(ins, fpu):
    """encodings no compiler emits: x87 aliases, 16-bit pusha / popa / enter / leave / near branches"""
    b = bytes(ins.bytes)
    if fpu and b[1] >= 0xc0:
        return (b[0] == 0xd9 and 0xd1 <= b[1] <= 0xdf or b[0] == 0xdf and b[1] != 0xe0 or b[0] == 0xdd and 0xc8 <= b[1] <= 0xcf or
                b[0] in (0xdc, 0xde) and 0xd0 <= b[1] <= 0xdf and b[1] != 0xd9 or b[0] == 0xdb and b[1] not in (0xe2, 0xe3))
    return b[0] == 0x66 and (ins.group(capstone.x86.X86_GRP_JUMP) or ins.group(capstone.x86.X86_GRP_CALL) or ins.group(capstone.x86.X86_GRP_RET) or
                             ins.mnemonic in ('pushaw', 'popaw', 'enter', 'leave', 'loop', 'loope', 'loopne', 'bswap'))

def undefined(ins, r):
    """flags the x86 manuals leave undefined for this instruction"""
    m, rest = ins.mnemonic.split()[-1], ins
    ops = ins.op_str
    if m in ('mul', 'imul'): return SF | ZF | AF | PF
    if m in ('div', 'idiv'): return CF | OF | SF | ZF | AF | PF
    if m in ('and', 'or', 'xor', 'test'): return AF
    if m in ('shl', 'sal', 'shr', 'sar', 'shld', 'shrd'):
        c = count(ins, r)
        w = 8 * ins.operands[0].size
        u = AF
        if c != 1: u |= OF
        if c >= w: u |= CF
        if m in ('shld', 'shrd') and c > w: u |= ALLF
        return u if c else 0
    if m in ('rol', 'ror', 'rcl', 'rcr'):
        c = count(ins, r)
        return OF if c != 1 else 0
    if m in ('bt', 'bts', 'btr', 'btc'): return OF | SF | AF | PF
    if m in ('bsf', 'bsr'): return CF | OF | SF | AF | PF
    if m in ('aaa', 'aas'): return OF | SF | ZF | PF
    if m in ('daa', 'das'): return OF
    if m in ('aam', 'aad'): return OF | AF | CF
    return 0

def f80(b):
    mant, se = struct.unpack('<QH', b)
    e = se & 0x7fff
    if e == 0x7fff: v = math.nan if (mant << 1) & (2**64 - 1) else math.inf
    else:
        try: v = math.ldexp(mant, e - 16383 - 63)
        except OverflowError: v = math.inf
    return -v if se & 0x8000 else v

struct.pack_into('<4H', init, 0x3f00, 0x27f, 0x67f, 0xa7f, 0xe7f)
cs.detail = True
cases = []
while len(cases) < n:
    fpu = R.random() < .25
    code, k, r, fl = fpu_case() if fpu else int_case()
    code = code[:60].ljust(64, b'\x90')
    dis = list(cs.disasm(code, CODE))
    if len(dis) < (k if fpu else 1): continue
    ins = dis[k - 2 if fpu else 0]
    m = ins.mnemonic
    if fpu and m in ('fldcw', 'fldenv', 'frstor', 'fbld', 'fbstp', 'fisttp', 'fnsave', 'fnstenv') or m.startswith(('fcmov', 'fcomi', 'fucomi')) : continue
    if m in ('lcall', 'ljmp', 'les', 'lds', 'rdtsc', 'ud0', 'ud2', 'pushfd', 'popfd', 'pushf', 'popf') or ' ' in m and m.startswith('lock'): continue
    if any(o.type == capstone.x86.X86_OP_REG and ins.reg_name(o.reg) in ('es', 'cs', 'ss', 'ds', 'fs', 'gs') for o in ins.operands): continue
    if undocumented(ins, fpu): continue
    if m in ('shld', 'shrd') and ins.operands[0].size == 2 and count(ins, r) > 16: continue   # result undefined
    if m == 'enter' and ins.operands[1].imm & 31: continue
    if m.startswith('rep') and r[1] > 0x100: r[1] &= 63
    cases.append((code, k, r, fl, ins, fpu))

res = subprocess.run(cmd, input=bytes(init) + b''.join(struct.pack('<II8II', len(c[0]), c[1], *c[2], c[3]) + c[0] for c in cases),
                     stdout=subprocess.PIPE, check=True).stdout
size = 44 + DSIZE
assert len(res) == size * n, (len(res), size * n)

uc = Uc(UC_ARCH_X86, UC_MODE_32)
uc.mem_map(CODE, 0x1000); uc.mem_map(DATA, DSIZE)
bad = collections.Counter(); ran = collections.Counter(); skipped = 0; shown = 0
clean = uc.context_save()
for i, (code, k, r, fl, ins, fpu) in enumerate(cases):
    o = struct.unpack_from('<11I', res, i * size)
    mem = res[i * size + 44:(i + 1) * size]
    uc.context_restore(clean)
    uc.ctl_flush_tb()
    uc.mem_write(CODE, code + b'\x90' * 64); uc.mem_write(DATA, bytes(init))
    for reg, v in zip(REGS, r): uc.reg_write(reg, v)
    uc.reg_write(UC_X86_REG_EFLAGS, fl | 2)
    try: uc.emu_start(CODE, CODE + ins.size if ins.mnemonic.startswith('rep') else 0xffffffff, count=0 if ins.mnemonic.startswith('rep') else k)
    except UcError:
        # division faults must fault here too; anything else is an address outside the test memory
        if ins.mnemonic in ('div', 'idiv', 'aam') and 'ptr' not in ins.op_str and o[0] != 1: bad[ins.mnemonic + ' (no fault)'] += 1
        skipped += 1
        continue
    ran[ins.mnemonic] += 1
    er = [uc.reg_read(x) for x in REGS]
    ef = uc.reg_read(UC_X86_REG_EFLAGS); em = bytes(uc.mem_read(DATA, DSIZE)); eip = uc.reg_read(UC_X86_REG_EIP)
    # logarithm of a negative number: this QEMU leaves the stack unpopped, a real FPU pops and gives NaN
    if ins.mnemonic in ('fyl2x', 'fyl2xp1') and math.isnan(f80(mem[SAVE + 28:][:10])): continue
    why = []
    if o[0]: why.append('fault %d' % o[0])
    for j in range(8):
        if er[j] != o[2 + j]:
            if fpu and j == 0 and (er[j] ^ o[2]) & 0xffffc500 == 0: continue
            why.append('%s want %08x got %08x' % ('eax ecx edx ebx esp ebp esi edi'.split()[j], er[j], o[2 + j]))
    if eip != o[1]: why.append('eip want %x got %x' % (eip, o[1]))
    if not fpu:
        d = (ef ^ o[10]) & ALLF & ~undefined(ins, r)
        if d: why.append('flags want %x got %x (diff %x)' % (ef & ALLF, o[10] & ALLF, d))
        if em != mem:
            a = next(q for q in range(DSIZE) if em[q] != mem[q]); why.append('memory at +%x: %02x / %02x' % (a, em[a], mem[a]))
    else:
        if em[:SAVE] != mem[:SAVE]:
            a = next(q for q in range(SAVE) if em[q] != mem[q]) & ~7
            x, y = struct.unpack_from('<d', em, a)[0], struct.unpack_from('<d', mem, a)[0]
            if not (abs(x - y) <= 1e-15 * abs(x)) and not (x != x and y != y): why.append('memory at +%x: %r / %r' % (a, x, y))
        sw, gw = struct.unpack_from('<H', em, SAVE + 4)[0], struct.unpack_from('<H', mem, SAVE + 4)[0]
        mask = 0x3800 | (0x4500 if ins.mnemonic.startswith(('fcom', 'fucom', 'ftst', 'fxam', 'ficom')) else 0x4700 if ins.mnemonic.startswith('fprem') else 0)
        # a finite 80-bit value qemu tags valid; an empty register is something this core does not track
        tw = struct.unpack_from('<H', em, SAVE + 8)[0]
        if (sw ^ gw) & mask and not (ins.mnemonic == 'fxam' and tw == 0xffff): why.append('status want %04x got %04x' % (sw & 0x7f00, gw & 0x7f00))
        top = sw >> 11 & 7
        for q in range(8):
            if tw >> 2 * ((top + q) & 7) & 3 == 3: continue
            x, y = f80(em[SAVE + 28 + 10 * q:][:10]), f80(mem[SAVE + 28 + 10 * q:][:10])
            if x == y or x != x and y != y: continue
            if abs(x - y) <= 4e-15 * abs(x) and ins.mnemonic in ('fsin', 'fcos', 'fptan', 'fpatan', 'fyl2x', 'fyl2xp1', 'f2xm1', 'fsincos', 'fldpi', 'fldl2e', 'fldl2t', 'fldlg2', 'fldln2', 'fld'): continue
            # this QEMU computes these through doubles with cancellation; the core uses remquo / expm1 / log1p
            if ins.mnemonic in ('fprem1', 'f2xm1', 'fyl2xp1') and abs(x - y) <= 1e-6 * max(1, abs(x)): continue
            why.append('st%d want %r got %r' % (q, x, y))
    if why:
        bad[ins.mnemonic] += 1
        if shown < 40 and bad[ins.mnemonic] <= 3:
            shown += 1
            print('%-28s %s %s | %s' % (ins.bytes.hex(), ins.mnemonic, ins.op_str, '; '.join(why)))
print('%d cases compared, %d skipped (address outside test memory), %d kinds of instruction, %d mismatches %s'
      % (sum(ran.values()), skipped, len(ran), sum(bad.values()), dict(bad)))
sys.exit(bool(bad))
