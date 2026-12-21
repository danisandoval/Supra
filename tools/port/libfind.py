"""Finds the functions of this game that are the same code as functions an earlier port already ported or replaced:
above all Sega's SDK library (GFS file system, CD block, peripherals, ...), whose stand-ins in that port's
src/game/lib_*.cpp can then be brought over instead of found and written again.

Usage: py -I tools/port/libfind.py --ref ..\\Stratos [--ref ..\\Hornet ...] [--file NAME --base 0xADDR]
                                   [--top 3] [--all] [--out FILE]
  --ref   an earlier port's checkout: its own disc extraction and Ghidra export in its local/ (never copied), and its
          src/game/*.cpp for what it ported. Several --ref are searched in order.
  --all   exact matches against all the reference's functions (default: only what it ported or stood in for)
  --top   candidates listed per library stand-in (default 3)
  --out   write the report there too (it names the game's functions: keep it in local/)
  SPE_ROOT  run against another checkout (read-only) as the target.

Two parts:
  1. exact: functions whose bytes equal a reference's ported function once the parts that move when code is relinked
     are masked (bsr/bra displacements, PC-relative literals: addresses and constants from the pool). Its port can
     be brought over as it is (the C runtime's memmove and strncpy, the same SDK build).
  2. per library stand-in of the reference (lib_*.cpp): the closest functions of this game, scored 0-1 by aligning
     instruction shapes (opcodes and immediates, register numbers dropped), so another SDK build with other
     registers and a few instructions more or fewer still ranks its counterpart first. Calibrated on Stratos ->
     Hornet (Sega Rally's SDK against Daytona's): GFS_Init 0.59 (next 0.43), GFS_NameToId 0.74 (next 0.51), CDC
     status 0.59 (next 0.41), CD play 0.97; CD seek's twin, play, scores 0.74 against it. A candidate is a lead to
     read against the stand-in, not a proof.
Nothing is stored: both programs are read from the checkouts' local/ at run time, so no byte of either game enters the
kit. Not covered: code the game reaches only through the BIOS (the backup library, BUP: Stratos's lib_bup.cpp is a
vector-table stand-in).
"""
import argparse
import difflib
import hashlib
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import draft  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import disc_info  # noqa: E402

DEF_RE = re.compile(r"^[A-Za-z_][\w<>:, \*]*?\bf_([0-9a-f]{8})\s*\([^;{)]*\)\s*\{", re.M)


class Program:
    def __init__(self, root, name=None, base=None):
        self.root = root
        first, first_base = disc_info.boot_program(root)
        self.name = name or first
        self.base = base if base is not None else first_base
        if self.name is None or self.base is None:
            sys.exit("%s: no extracted disc (tools/extract_disc.py --tracks 1)" % root)
        stem = os.path.splitext(self.name)[0]
        image = os.path.join(root, "local", "disc", "files", self.name)
        tsv = os.path.join(root, "local", "ghidra", "out", stem, "functions.tsv")
        for p in (image, tsv):
            if not os.path.isfile(p):
                sys.exit("missing %s" % p)
        self.image = open(image, "rb").read()
        self.funcs = {}
        with open(tsv, encoding="utf-8") as f:
            next(f)
            for line in f:
                p = line.rstrip("\n").split("\t")
                if int(p[2]) >= 8:  # shorter ones (a return, a jump) match everywhere
                    self.funcs[int(p[0], 16)] = int(p[2])
        self.ported = {}  # address -> src/game file
        game = os.path.join(root, "src", "game")
        for fname in sorted(os.listdir(game)) if os.path.isdir(game) else []:
            if fname.endswith(".cpp") and fname != "unported.cpp":
                with open(os.path.join(game, fname), encoding="utf-8") as f:
                    for m in DEF_RE.finditer(f.read()):
                        self.ported[int(m.group(1), 16)] = fname
        self._masked = {}

    def masked(self, a):
        """The function's bytes with relocation-dependent fields zeroed."""
        if a in self._masked:
            return self._masked[a]
        size, off = self.funcs[a], a - self.base
        if off < 0 or off + size > len(self.image):
            return b""
        b = bytearray(self.image[off:off + size])
        pool = set()
        for i in range(0, size - 1, 2):
            if i in pool:
                continue
            w = struct.unpack_from(">H", b, i)[0]
            top = w >> 12
            if top in (0xA, 0xB):  # bra / bsr: the displacement moves with the layout
                struct.pack_into(">H", b, i, w & 0xF000)
            elif top in (0x9, 0xD):  # mov.w / mov.l @(disp,PC): the literal is an address or a constant
                n = 2 if top == 0x9 else 4
                t = (i + 4 + (w & 0xFF) * 2) if top == 0x9 else (((a + i + 4) & ~3) + (w & 0xFF) * 4 - a)
                for k in range(t, t + n):
                    pool.add(k - (k & 1))
                    if 0 <= k < size:
                        b[k] = 0
        self._masked[a] = bytes(b)
        return self._masked[a]


    def shapes(self, a):
        """The masked instructions with their register fields dropped: what survives another register allocation."""
        m = self.masked(a)
        return tuple(w & KEEP[w >> 12] for w in (struct.unpack_from(">H", m, i)[0] for i in range(0, len(m) - 1, 2)))


# Per SH-2 instruction group, the bits kept in a shape: opcode and immediates, not the register numbers.
KEEP = {0x0: 0xF00F, 0x1: 0xF00F, 0x2: 0xF00F, 0x3: 0xF00F, 0x4: 0xF0FF, 0x5: 0xF00F, 0x6: 0xF00F, 0x7: 0xF0FF,
        0x8: 0xFF00, 0x9: 0xF000, 0xA: 0xF000, 0xB: 0xF000, 0xC: 0xFF00, 0xD: 0xF000, 0xE: 0xF0FF, 0xF: 0xF00F}


def score(x, y):
    """Alignment similarity of two shape sequences, the better of both directions (difflib's is not symmetric)."""
    if not 0.6 <= len(x) / len(y) <= 1.6:
        return 0.0
    best = 0.0
    for a, b in ((x, y), (y, x)):
        sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
        if sm.quick_ratio() > best:
            best = max(best, sm.ratio())
    return best


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", action="append", required=True)
    ap.add_argument("--file")
    ap.add_argument("--base")
    ap.add_argument("--top", type=int, default=3)
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--out")
    args = ap.parse_args(argv)

    target = Program(draft.ROOT, args.file, int(args.base, 16) if args.base else None)
    out = []
    w = out.append
    t_shapes = {t: target.shapes(t) for t in target.funcs}
    t_shapes = {t: v for t, v in t_shapes.items() if len(v) >= 6}
    for ref_root in args.ref:
        ref = Program(os.path.abspath(ref_root))
        # 1. Exact: the same masked bytes as something the reference ported (any of its code, not only the library).
        by_hash = {}
        for a in ref.funcs:
            if args.all or a in ref.ported:
                by_hash.setdefault(hashlib.sha1(ref.masked(a)).digest(), a)
        w("## Same code as %s ported (exact, relocation masked)" % ref_root)
        w("address\tbytes\tref_address\tref_file\tthis_port")
        exact = 0
        for t in sorted(target.funcs):
            a = by_hash.get(hashlib.sha1(target.masked(t)).digest())
            if a is not None and target.masked(t):
                exact += 1
                w("%08x\t%d\t%08x\t%s\t%s" % (t, target.funcs[t], a, ref.ported.get(a, "-"), target.ported.get(t, "-")))
        # 2. Each library stand-in of the reference: the closest functions here (another SDK build differs in
        #    registers and a few instructions; read the candidates before reusing a stand-in).
        w("")
        w("## Where %s's library stand-ins (lib_*.cpp) are here: best %d candidates, score 0-1" % (ref_root, args.top))
        w("ref_address\tref_file\tcandidates")
        stand_ins = sorted(a for a, f in ref.ported.items() if f.startswith("lib_") and a in ref.funcs)
        for a in stand_ins:
            sa = ref.shapes(a)
            sc = sorted(((score(sa, v), t) for t, v in t_shapes.items()), reverse=True)[:args.top]
            w("%08x\t%s\t%s" % (a, ref.ported[a], ", ".join("%08x %.2f%s" % (t, x, " (ported here: %s)" %
              target.ported[t] if t in target.ported else "") for x, t in sc if x > 0)))
        w("")
        print("%s: %d exact, %d stand-ins placed" % (ref_root, exact, len(stand_ins)), file=sys.stderr)
    text = "\n".join(out) + "\n"
    sys.stdout.write(text)
    if args.out:
        with open(args.out, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
