"""SH-2 disassembler for reading the game's program while porting (where the decompiler hides registers: in_rN,
unaff_rN, extraout_rN, values left in r0/r1 across calls, jump tables).

Usage: py -I tools/port/sh2dis.py <hex start> [<hex end> | +<count>] [--file local/disc/files/<PROGRAM>]
                                  [--base <load address>]   (defaults: the first program, tools/disc_info.py)
Prints address, word, instruction; PC-relative loads show the literal and its value. Reads the extracted disc file
(local/, derived from the game); prints only to the terminal.
"""
import argparse
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def s8(v):
    return v - 0x100 if v & 0x80 else v


def s12(v):
    return v - 0x1000 if v & 0x800 else v


def decode(w, pc, read32, read16):
    n, m = (w >> 8) & 0xF, (w >> 4) & 0xF
    i8, d4 = w & 0xFF, w & 0xF
    top = w >> 12
    R = lambda r: "r%d" % r

    def lit(size, disp):
        if size == 2:
            a = pc + 4 + disp * 2
            return "@(0x%08x) ; =0x%04x" % (a, read16(a))
        a = ((pc + 4) & ~3) + disp * 4
        return "@(0x%08x) ; =0x%08x" % (a, read32(a))

    t0 = {0x0009: "nop", 0x000B: "rts", 0x0008: "clrt", 0x0018: "sett", 0x0019: "div0u", 0x0028: "clrmac",
          0x001B: "sleep", 0x002B: "rte"}
    if w in t0:
        return t0[w]
    if top == 0x0:
        low = w & 0xF
        low8 = w & 0xFF
        if low8 == 0x02: return "stc sr,%s" % R(n)
        if low8 == 0x12: return "stc gbr,%s" % R(n)
        if low8 == 0x22: return "stc vbr,%s" % R(n)
        if low8 == 0x03: return "bsrf %s" % R(n)
        if low8 == 0x23: return "braf %s" % R(n)
        if low8 == 0x29: return "movt %s" % R(n)
        if low8 == 0x0A: return "sts mach,%s" % R(n)
        if low8 == 0x1A: return "sts macl,%s" % R(n)
        if low8 == 0x2A: return "sts pr,%s" % R(n)
        if low == 0x4: return "mov.b %s,@(r0,%s)" % (R(m), R(n))
        if low == 0x5: return "mov.w %s,@(r0,%s)" % (R(m), R(n))
        if low == 0x6: return "mov.l %s,@(r0,%s)" % (R(m), R(n))
        if low == 0x7: return "mul.l %s,%s" % (R(m), R(n))
        if low == 0xC: return "mov.b @(r0,%s),%s" % (R(m), R(n))
        if low == 0xD: return "mov.w @(r0,%s),%s" % (R(m), R(n))
        if low == 0xE: return "mov.l @(r0,%s),%s" % (R(m), R(n))
        if low == 0xF: return "mac.l @%s+,@%s+" % (R(m), R(n))
    if top == 0x1:
        return "mov.l %s,@(%d,%s)" % (R(m), d4 * 4, R(n))
    if top == 0x2:
        ops = ["mov.b %s,@%s", "mov.w %s,@%s", "mov.l %s,@%s", None, "mov.b %s,@-%s", "mov.w %s,@-%s",
               "mov.l %s,@-%s", "div0s %s,%s", "tst %s,%s", "and %s,%s", "xor %s,%s", "or %s,%s",
               "cmp/str %s,%s", "xtrct %s,%s", "mulu.w %s,%s", "muls.w %s,%s"]
        if ops[d4]: return ops[d4] % (R(m), R(n))
    if top == 0x3:
        ops = ["cmp/eq", None, "cmp/hs", "cmp/ge", "div1", "dmulu.l", "cmp/hi", "cmp/gt", "sub", None, "subc",
               "subv", "add", "dmuls.l", "addc", "addv"]
        if ops[d4]: return "%s %s,%s" % (ops[d4], R(m), R(n))
    if top == 0x4:
        low8 = w & 0xFF
        t4 = {0x00: "shll", 0x01: "shlr", 0x02: "sts.l mach,@-", 0x04: "rotl", 0x05: "rotr", 0x08: "shll2",
              0x09: "shlr2", 0x0B: "jsr @", 0x0E: "ldc %s,sr", 0x10: "dt", 0x11: "cmp/pz", 0x12: "sts.l macl,@-",
              0x13: "stc.l gbr,@-", 0x15: "cmp/pl", 0x18: "shll8", 0x19: "shlr8", 0x1B: "tas.b @", 0x1E: "ldc %s,gbr",
              0x20: "shal", 0x21: "shar", 0x22: "sts.l pr,@-", 0x24: "rotcl", 0x25: "rotcr", 0x26: "lds.l @%s+,pr",
              0x28: "shll16", 0x29: "shlr16", 0x2B: "jmp @", 0x2E: "ldc %s,vbr", 0x06: "lds.l @%s+,mach",
              0x16: "lds.l @%s+,macl", 0x07: "ldc.l @%s+,sr", 0x17: "ldc.l @%s+,gbr", 0x27: "ldc.l @%s+,vbr",
              0x0A: "lds %s,mach", 0x1A: "lds %s,macl", 0x2A: "lds %s,pr", 0x03: "stc.l sr,@-", 0x23: "stc.l vbr,@-"}
        if low8 in t4:
            t = t4[low8]
            return t % R(n) if "%s" in t else t + (R(n) if t.endswith(("@", "@-")) else " " + R(n))
        if d4 == 0xF: return "mac.w @%s+,@%s+" % (R(m), R(n))
    if top == 0x5:
        return "mov.l @(%d,%s),%s" % (d4 * 4, R(m), R(n))
    if top == 0x6:
        ops = ["mov.b @%s,%s", "mov.w @%s,%s", "mov.l @%s,%s", "mov %s,%s", "mov.b @%s+,%s", "mov.w @%s+,%s",
               "mov.l @%s+,%s", "not %s,%s", "swap.b %s,%s", "swap.w %s,%s", "negc %s,%s", "neg %s,%s",
               "extu.b %s,%s", "extu.w %s,%s", "exts.b %s,%s", "exts.w %s,%s"]
        return ops[d4] % (R(m), R(n))
    if top == 0x7:
        return "add #%d,%s" % (s8(i8), R(n))
    if top == 0x8:
        sub = (w >> 8) & 0xF
        if sub == 0x0: return "mov.b r0,@(%d,%s)" % (d4, R(m))
        if sub == 0x1: return "mov.w r0,@(%d,%s)" % (d4 * 2, R(m))
        if sub == 0x4: return "mov.b @(%d,%s),r0" % (d4, R(m))
        if sub == 0x5: return "mov.w @(%d,%s),r0" % (d4 * 2, R(m))
        if sub == 0x8: return "cmp/eq #%d,r0" % s8(i8)
        names = {0x9: "bt", 0xB: "bf", 0xD: "bt/s", 0xF: "bf/s"}
        if sub in names: return "%s 0x%08x" % (names[sub], pc + 4 + s8(i8) * 2)
    if top == 0x9:
        return "mov.w %s,%s" % (lit(2, i8), R(n))
    if top == 0xA:
        return "bra 0x%08x" % (pc + 4 + s12(w & 0xFFF) * 2)
    if top == 0xB:
        return "bsr 0x%08x" % (pc + 4 + s12(w & 0xFFF) * 2)
    if top == 0xC:
        sub = (w >> 8) & 0xF
        ops = {0x0: "mov.b r0,@(%d,gbr)" % i8, 0x1: "mov.w r0,@(%d,gbr)" % (i8 * 2),
               0x2: "mov.l r0,@(%d,gbr)" % (i8 * 4), 0x3: "trapa #%d" % i8, 0x4: "mov.b @(%d,gbr),r0" % i8,
               0x5: "mov.w @(%d,gbr),r0" % (i8 * 2), 0x6: "mov.l @(%d,gbr),r0" % (i8 * 4),
               0x7: "mova 0x%08x,r0" % (((pc + 4) & ~3) + i8 * 4), 0x8: "tst #0x%x,r0" % i8,
               0x9: "and #0x%x,r0" % i8, 0xA: "xor #0x%x,r0" % i8, 0xB: "or #0x%x,r0" % i8,
               0xC: "tst.b #0x%x,@(r0,gbr)" % i8, 0xD: "and.b #0x%x,@(r0,gbr)" % i8,
               0xE: "xor.b #0x%x,@(r0,gbr)" % i8, 0xF: "or.b #0x%x,@(r0,gbr)" % i8}
        return ops[sub]
    if top == 0xD:
        return "mov.l %s,%s" % (lit(4, i8), R(n))
    if top == 0xE:
        return "mov #%d,%s" % (s8(i8), R(n))
    return ".word 0x%04x" % w


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("start")
    ap.add_argument("end", nargs="?")
    sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    import disc_info  # the first program and its load address (tools/disc_info.py)
    boot_file, boot_base = disc_info.boot_program()
    ap.add_argument("--file", default=os.path.join(ROOT, "local", "disc", "files", boot_file or "MISSING"))
    ap.add_argument("--base", default="0x%08X" % boot_base if boot_base is not None else "0x06004000")
    a = ap.parse_args(argv)
    data = open(a.file, "rb").read()
    base = int(a.base, 16)
    start = int(a.start, 16)
    if a.end is None:
        end = start + 0x40
    elif a.end.startswith("+"):
        end = start + int(a.end[1:], 0) * 2
    else:
        end = int(a.end, 16)

    def read16(x):
        o = x - base
        return struct.unpack(">H", data[o:o + 2])[0] if 0 <= o < len(data) - 1 else 0

    def read32(x):
        o = x - base
        return struct.unpack(">I", data[o:o + 4])[0] if 0 <= o < len(data) - 3 else 0

    for pc in range(start, end, 2):
        w = read16(pc)
        print("%08x  %04x  %s" % (pc, w, decode(w, pc, read32, read16)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
