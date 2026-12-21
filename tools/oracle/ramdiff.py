"""Compares the port's work RAM with the oracle's at one point and reports where they differ, first difference first.

Usage: py -I tools/oracle/ramdiff.py <port dir> <field> <oracle dir> <frame> [--masks FILE] [--ranges N] [--all]
  Reads <dir>/wramh_<n>.bin and wraml_<n>.bin from both (spe run --dump-at / --dump-at-event, and
  tools/oracle/run_trace.ps1 -Dumps). Ranges in tools/oracle/ram_masks.tsv are left out (--all keeps them).
  Prints the differing byte count per region and the first N differing ranges (default 40), each labelled with
  what lives there: the program image section (with the nearest function below the address), a file's load
  chunk (local/disc/load_map.tsv) or plain work RAM. Exit code 0 when equal outside the masks, 1 otherwise.
"""
import argparse
import bisect
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BASES = {"wramh": 0x06000000, "wraml": 0x00200000}
sys.path.insert(0, os.path.join(ROOT, "tools"))
import disc_info  # noqa: E402

PROGRAM_FILE, _base = disc_info.boot_program()


def program_range():
    """The first program as the BIOS loads it (tools/disc_info.py), its size from the extracted disc's manifest."""
    if PROGRAM_FILE is None:
        return (0, 0)
    size = disc_info.program_size(PROGRAM_FILE) or 0
    return (_base, _base + size)


PROGRAM = program_range()


def load_masks(path):
    masks = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = line.split("\t")
            masks.append((int(parts[0], 16), int(parts[1], 16), parts[2] if len(parts) > 2 else ""))
    return masks


def load_functions():
    stem = os.path.splitext(PROGRAM_FILE or "")[0]
    path = os.path.join(ROOT, "local", "ghidra", "out", stem, "functions.tsv")
    if not os.path.isfile(path):
        return [], []
    starts, names = [], []
    with open(path, encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.split("\t")
            starts.append(int(p[0], 16))
            names.append(p[1])
    order = sorted(range(len(starts)), key=lambda i: starts[i])
    return [starts[i] for i in order], [names[i] for i in order]


def load_chunks():
    path = os.path.join(ROOT, "local", "disc", "load_map.tsv")
    chunks = []
    if not os.path.isfile(path):
        return chunks
    with open(path, encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.split("\t")
            dest, size = int(p[2], 16), int(p[3], 16)
            if dest < 0x00100000:
                continue
            chunks.append((dest, dest + size, p[0]))
    return chunks


class Labeller:
    def __init__(self):
        self.starts, self.names = load_functions()
        self.chunks = load_chunks()

    def region(self, a):
        if PROGRAM[0] <= a < PROGRAM[1]:
            return PROGRAM_FILE
        files = sorted({name for lo, hi, name in self.chunks if lo <= a < hi})
        if files:
            return "load " + ("%s" % files[0] if len(files) == 1 else "%s (+%d)" % (files[0], len(files) - 1))
        return "WRAM-H" if a >= 0x06000000 else "WRAM-L"

    def detail(self, a):
        if PROGRAM[0] <= a < PROGRAM[1] and self.starts:
            i = bisect.bisect_right(self.starts, a) - 1
            if i >= 0:
                return "after %s+0x%x" % (self.names[i], a - self.starts[i])
        return ""


def diff_ranges(port, oracle, base, masks, gap=16):
    """Differing [start, end) address ranges outside the masks; ranges closer than `gap` bytes are merged."""
    out = []
    n = min(len(port), len(oracle))
    i = 0
    while i < n:
        if port[i] == oracle[i]:
            # Skip equal 4 KiB blocks whole.
            if i % 4096 == 0 and i + 4096 <= n and port[i:i + 4096] == oracle[i:i + 4096]:
                i += 4096
            else:
                i += 1
            continue
        a = base + i
        if any(lo <= a < hi for lo, hi, _ in masks):
            i += 1
            continue
        if out and a - out[-1][1] < gap:
            out[-1][1] = a + 1
        else:
            out.append([a, a + 1])
        i += 1
    return out


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("port_dir")
    ap.add_argument("field", type=int)
    ap.add_argument("oracle_dir")
    ap.add_argument("frame", type=int)
    ap.add_argument("--masks", default=os.path.join(ROOT, "tools", "oracle", "ram_masks.tsv"))
    ap.add_argument("--ranges", type=int, default=40)
    ap.add_argument("--all", action="store_true", help="compare masked ranges too")
    args = ap.parse_args(argv)
    masks = [] if args.all else load_masks(args.masks)
    lab = Labeller()
    total = 0
    all_ranges = []
    for name, base in BASES.items():
        with open(os.path.join(args.port_dir, "%s_%d.bin" % (name, args.field)), "rb") as f:
            port = f.read()
        with open(os.path.join(args.oracle_dir, "%s_%d.bin" % (name, args.frame)), "rb") as f:
            oracle = f.read()
        ranges = diff_ranges(port, oracle, base, masks)
        for r in ranges:
            r.append(port[r[0] - base:r[1] - base])
            r.append(oracle[r[0] - base:r[1] - base])
        all_ranges += ranges
    by_region = {}
    for lo, hi, p, o in all_ranges:
        n = sum(1 for x, y in zip(p, o) if x != y)
        total += n
        reg = lab.region(lo)
        by_region[reg] = by_region.get(reg, 0) + n
    print("port field %d vs oracle frame %d: %d differing bytes in %d ranges (masks: %s)"
          % (args.field, args.frame, total, len(all_ranges), "off" if args.all else os.path.basename(args.masks)))
    for reg, n in sorted(by_region.items(), key=lambda kv: -kv[1]):
        print("  %-28s %8d" % (reg, n))
    for lo, hi, p, o in all_ranges[:args.ranges]:
        shown = min(hi - lo, 16)
        print("%08x-%08x %-24s %s" % (lo, hi, lab.region(lo), lab.detail(lo)))
        print("    port   %s%s" % (p[:shown].hex(" "), " ..." if hi - lo > shown else ""))
        print("    oracle %s%s" % (o[:shown].hex(" "), " ..." if hi - lo > shown else ""))
    if len(all_ranges) > args.ranges:
        print("... %d more ranges" % (len(all_ranges) - args.ranges))
    return 0 if total == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
