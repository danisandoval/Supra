"""Map what the game puts in work RAM: file load headers joined with the program's references.

Disc files loaded by the game's loader (FUN_0600f354 in 0RALLY.DAT) start with a 2048-byte
load header: up to 128 entries of 16 bytes, big-endian:
    u32 destination, u32 size, s16 type, s16 extra, 4 bytes unused
ending at the first zero destination. Each chunk takes ceil(size / 2048) sectors after the
header, in order. Types 0 and 1 are read straight to the destination; type 2 goes through
FUN_0600f018 (VDP2 VRAM in practice; the meaning of `extra` is not known yet).
A header counts as verified only when its chunks account for every sector of the file.

Usage:
  python tools/memory_map.py headers                 # -> local/disc/load_map.tsv (+ summary)
  python tools/memory_map.py report <wram_refs.tsv>  # -> memory_map.txt next to the refs file
  (tools/ghidra_export.py runs both; RefMap.java writes wram_refs.tsv.)

Everything written is derived from the game and stays under local/.
"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = os.path.join(ROOT, "local", "disc", "files")
LOAD_MAP = os.path.join(ROOT, "local", "disc", "load_map.tsv")
SECTOR = 2048
REGIONS = [  # cache-through mirror (0x2xxxxxxx) folded before lookup
    (0x00200000, 0x002FFFFF, "WRAM_L"), (0x05A00000, 0x05AFFFFF, "SOUND_RAM"),
    (0x05C00000, 0x05C7FFFF, "VDP1_VRAM"), (0x05C80000, 0x05CBFFFF, "VDP1_FB"),
    (0x05E00000, 0x05E7FFFF, "VDP2_VRAM"), (0x05F00000, 0x05F00FFF, "VDP2_CRAM"),
    (0x06000000, 0x060FFFFF, "WRAM_H"),
]


def region(addr):
    a = addr & 0x0FFFFFFF
    for s, e, n in REGIONS:
        if s <= a <= e:
            return n
    return None


def sectors(n):
    return (n + SECTOR - 1) // SECTOR


def code_density(body):
    """sts.l pr,@-r15 and rts per KiB at even offsets: SH-2 code scores several per KiB."""
    if not body or len(body) < 256:
        return 0.0, 0.0
    ops = struct.unpack(">%dH" % (len(body) // 2), body[:len(body) // 2 * 2])
    k = len(body) / 1024
    return ops.count(0x4F22) / k, ops.count(0x000B) / k


def parse_header(data):
    """Chunks [(dest, size, type, extra, offset)] if `data` has a verified load header, else None."""
    if len(data) <= SECTOR:
        return None
    chunks, pos = [], SECTOR
    for i in range(128):
        dest, size, typ, extra = struct.unpack(">IIhh", data[16 * i:16 * i + 12])
        if dest == 0:
            break
        if region(dest) is None or size == 0 or size > 0x100000 or typ not in (0, 1, 2):
            return None
        chunks.append((dest, size, typ, extra, pos))
        pos += sectors(size) * SECTOR
    if not chunks or sum(sectors(c[1]) for c in chunks) != sectors(len(data)) - 1:
        return None
    return chunks


def disc_files():
    """Every extracted file, by its path under files/ with "/" separators (a disc may have folders: Touring Car's
    0STC/ and RESOURCE/; Sega Rally's was flat)."""
    names = []
    for dirpath, _, files in os.walk(FILES):
        rel = os.path.relpath(dirpath, FILES)
        for f in files:
            names.append(f if rel == "." else (rel.replace(os.sep, "/") + "/" + f))
    return sorted(names)


def cmd_headers():
    names = disc_files()
    rows, without = [], []
    for n in names:
        data = open(os.path.join(FILES, n), "rb").read()
        chunks = parse_header(data)
        if chunks is None:
            without.append(n)
            continue
        for i, (dest, size, typ, extra, off) in enumerate(chunks):
            body = data[off:off + size] if typ in (0, 1) else b""
            pr, rts = code_density(body)
            rows.append((n, i, dest, size, typ, extra, off, region(dest), pr, rts))
    with open(LOAD_MAP, "w", newline="\n") as f:
        f.write("file\tchunk\tdest\tsize\ttype\textra\tfile_offset\tregion\tprologues_per_kb\trts_per_kb\n")
        for r in rows:
            f.write("%s\t%d\t%08x\t%x\t%d\t%d\t%x\t%s\t%.2f\t%.2f\n" % r)
    files = sorted({r[0] for r in rows})
    print("verified load headers: %d files, %d chunks; no header: %d files" % (len(files), len(rows), len(without)))
    by_region = {}
    for r in rows:
        by_region.setdefault(r[7], set()).add(r[0])
    for reg in sorted(by_region):
        print("  %-10s %3d files" % (reg, len(by_region[reg])))
    code = [r for r in rows if r[8] > 2 and r[9] > 2]
    print("chunks that look like SH-2 code: %d" % len(code))
    print("wrote %s" % LOAD_MAP)
    return rows


def load_rows():
    rows = []
    with open(LOAD_MAP) as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            rows.append((p[0], int(p[1]), int(p[2], 16), int(p[3], 16), int(p[4]), int(p[5]), p[7]))
    return rows


def cmd_report(refs_path):
    if not os.path.exists(LOAD_MAP):
        cmd_headers()
    chunks = [(d & 0x0FFFFFFF, s, n, t) for n, i, d, s, t, x, reg in load_rows() if reg in ("WRAM_H", "WRAM_L")]
    starts = {}
    for d, s, n, t in chunks:
        starts.setdefault(d, set()).add(n)
    refs = []
    with open(refs_path) as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            refs.append((int(p[0], 16), [int(x) for x in p[1:8]], int(p[8]), p[9]))

    at_start, inside, free = [], [], []
    for addr, kinds, funcs, block in refs:
        if addr in starts:
            at_start.append((addr, kinds, funcs))
        elif any(d <= addr < d + s for d, s, n, t in chunks):
            inside.append((addr, kinds, funcs))
        else:
            free.append((addr, kinds, funcs, block))

    # cluster unexplained targets (work RAM: variables, buffers) into ranges
    clusters = []
    for addr, kinds, funcs, block in free:
        if clusters and addr - clusters[-1][1] <= 0x200 and block == clusters[-1][5]:
            c = clusters[-1]
            c[1] = addr
            c[2] += 1
            c[3] = [a + b for a, b in zip(c[3], kinds)]
            c[4] += funcs
        else:
            clusters.append([addr, addr, 1, list(kinds), funcs, block])

    out = os.path.join(os.path.dirname(os.path.abspath(refs_path)), "memory_map.txt")
    with open(out, "w", newline="\n") as w:
        w.write("Work-RAM references from the program, joined with the disc files' load headers\n")
        w.write("(%s; refs %s)\n\n" % (LOAD_MAP, refs_path))
        w.write("referenced addresses: %d; at a chunk start: %d; inside a chunk: %d; no chunk: %d\n\n"
                % (len(refs), len(at_start), len(inside), len(free)))
        w.write("== load destinations (chunk starts) in work RAM, with the files that load there\n")
        for d in sorted(starts):
            hit = next((k for a, k, f in at_start if a == d), None)
            nref = sum(hit) if hit else 0
            sizes = [s for dd, s, n, t in chunks if dd == d]
            w.write("%08x  up to %6x bytes  refs %3d  %s\n" % (d, max(sizes), nref, " ".join(sorted(starts[d]))))
        w.write("\n== addresses inside loaded chunks (hard-coded offsets into file data)\n")
        for addr, kinds, funcs in inside:
            owners = sorted({n for d, s, n, t in chunks if d <= addr < d + s})
            w.write("%08x  refs %3d  funcs %3d  in %s\n" % (addr, sum(kinds), funcs, " ".join(owners[:6])))
        w.write("\n== work-RAM clusters with no file behind them (variables, buffers); gaps <= 0x200 merged\n")
        w.write("range                 addrs  read write data param call jump  block\n")
        for s, e, n, k, funcs, block in clusters:
            w.write("%08x..%08x  %5d  %4d %5d %4d %5d %4d %4d  %s\n" % (s, e, n, k[0], k[1], k[4], k[5], k[2], k[3], block))
    print("referenced addresses: %d (at a chunk start %d, inside a chunk %d, no chunk %d in %d clusters)"
          % (len(refs), len(at_start), len(inside), len(free), len(clusters)))
    print("wrote %s" % out)


def main(argv):
    if not argv or argv[0] == "headers":
        cmd_headers()
        return 0
    if argv[0] == "report" and len(argv) == 2:
        cmd_report(argv[1])
        return 0
    print(__doc__)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
