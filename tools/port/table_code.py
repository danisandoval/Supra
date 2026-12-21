"""Code reached only through tables: words in each program that point at code Ghidra made no function of.

Ghidra starts no function at an address that only a table or a literal pool names (a shot script's entries, a handler
stored into a hook word, the C library's memset reached through a pool), so remaining.py never lists it and the port
stops on it at run time ("call to unported code"). This lists, for each exported program, every aligned 32-bit word
whose value lies in the program's code span (its first exported function to the end of its last), is even, falls
outside every exported function's bytes, and is not a port function f_XXXXXXXX (overlay tags of src/game/remaining.tsv
dropped). A `bra X` with `mov #n,r4/r5` in its delay slot is decoded as a stub of X.

Usage: py -I tools/port/table_code.py            (prints: program, target, count, first referencing word, words, note)
Most remaining lines are data (strings, SDK literal pools, LIVE's tables): check each with tools/port/sh2dis.py.
Reads the extracted disc files and the Ghidra export under local/ (derived from the game); prints only to the terminal.
"""
import bisect
import glob
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PROGS = ["1", "TITLEUSA", "GAMEOVER", "LIVE", "M2E_STCF", "SRCRSLTU", "SRCSCARU", "SRCSCAVU", "SRPBRAIN"]


def ported_addresses():
    found = set()
    for path in glob.glob(os.path.join(ROOT, "src", "game", "*.cpp")):
        text = open(path, encoding="utf-8").read()
        for m in re.finditer(r"^[A-Za-z][^\n(]*?\bf_([0-9a-f]{8})\(", text, re.M):
            a = int(m.group(1), 16)
            found.add(a & 0x0FFFFFFF if a >> 28 else a)
    return found


def main():
    ported = ported_addresses()
    for name in PROGS:
        out = os.path.join(ROOT, "local", "ghidra", "out", "0STC", name, "functions.tsv")
        if not os.path.exists(out):
            continue
        data = open(os.path.join(ROOT, "local", "disc", "files", "0STC", name + ".BIN"), "rb").read()
        rows = [line.split("\t") for line in open(out)][1:]
        funcs = sorted((int(r[0], 16), int(r[2])) for r in rows)
        base = funcs[0][0]
        lo = funcs[1][0] if len(funcs) > 1 else base
        hi = max(a + n for a, n in funcs)
        starts = [a for a, _ in funcs]

        def inside(t):
            i = bisect.bisect_right(starts, t) - 1
            return i >= 0 and funcs[i][0] <= t < funcs[i][0] + max(funcs[i][1], 1)

        hits = {}
        for off in range(0, len(data) - 3, 4):
            v = struct.unpack_from(">I", data, off)[0]
            if lo <= v < hi and v % 2 == 0 and not inside(v) and v not in ported:
                hits.setdefault(v, []).append(base + off)
        for t in sorted(hits):
            o = t - base
            w = data[o:o + 4].hex() if 0 <= o < len(data) - 3 else "?"
            note = ""
            if len(w) == 8 and w[0] == "a" and w[4:6] in ("e4", "e5"):
                disp = int(w[1:4], 16)
                disp = disp - 0x1000 if disp & 0x800 else disp
                x = t + 4 + 2 * disp
                note = "stub of %08x (%s = %d), %s" % (x, "r4" if w[4:6] == "e4" else "r5", int(w[6:8], 16),
                                                   "ported" if x in ported else "MISSING")
            print("%s\t%08x\t%d\t%08x\t%s\t%s" % (name, t, len(hits[t]), hits[t][0], w, note))


if __name__ == "__main__":
    main()
