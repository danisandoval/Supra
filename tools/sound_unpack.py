"""Unpack the game's packed files (sound driver, sound sets) into their parts, as the loader 0x0600f354 places them.

A packed file starts with a sector of 16-byte entries (destination, size, type u16, add s16; ended by a zero
destination). Type 0/1 parts are stored raw; type 2 parts are byte-pair compressed (the decompressor at
0x0600f884, ported in src/game/code_0600f.cpp): each output word is plus `add`.

Output (derived from the game: it stays in local/, never committed):
  local/sound/<FILE>/parts.tsv           index, destination, size, type, add, output file, output size
  local/sound/<FILE>/<dest>.bin           each part as it lands in memory
  local/sound/<FILE>/soundram.bin         (with --soundram) a 512 KB sound RAM image with every part at
                                         destination - 0x25A00000 (parts outside sound RAM are skipped)

Usage:
  python tools/sound_unpack.py ESDDRVS.DAT SDDRVS.DAT [--soundram]
"""
import argparse
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = os.path.join(ROOT, "local", "disc", "files")
OUT = os.path.join(ROOT, "local", "sound")
SECTOR = 0x800
SOUND_RAM = 0x25A00000
SOUND_RAM_SIZE = 0x80000


def pair_decode(src, add):
    """Byte-pair decompression of one stream (src starts at the stream's input byte count). Returns the bytes."""
    p = 0
    count = struct.unpack_from(">I", src, p)[0] + 1
    p += 4
    out = bytearray()
    pending = None
    add &= 0xFFFF

    def get():
        nonlocal p
        v = src[p]
        p += 1
        return v

    def emit(b):
        nonlocal pending
        if pending is None:
            pending = b << 8
        else:
            w = ((pending | b) + add) & 0xFFFF
            out.extend(struct.pack(">H", w))
            pending = None

    while True:
        run = get()
        count -= 1
        if count == 0:
            break
        left = list(range(256))
        right = [0] * 256
        code = 0
        while True:
            if run > 127:
                code += run - 127
                run = 0
            if code == 0x100:
                break
            k = 0
            while k <= run:
                l = get()
                count -= 1
                left[code] = l
                if l != code:
                    right[code] = get()
                    count -= 1
                k += 1
                code += 1
            if code == 0x100:
                break
            run = get()
            count -= 1
        packed = (get() << 8) | get()
        count -= 2
        stack = []
        while True:
            if stack:
                v = stack.pop()
            else:
                if packed == 0:
                    break
                packed -= 1
                v = get()
                count -= 1
            l = left[v]
            if l == v:
                emit(l)
            else:
                stack.append(right[v])
                stack.append(l)
    if pending is not None:  # a pending high byte is flushed with a zero low byte
        out.extend(struct.pack(">H", (pending + add) & 0xFFFF))
    return bytes(out)


def unpack(name, soundram):
    with open(os.path.join(FILES, name), "rb") as f:
        data = f.read()
    folder = os.path.join(OUT, os.path.splitext(name)[0])
    os.makedirs(folder, exist_ok=True)
    ram = bytearray(SOUND_RAM_SIZE) if soundram else None
    rows = []
    offset = SECTOR  # parts follow the header sector, each starting on a sector
    for n in range(0x80):
        dest, size, kind, add = struct.unpack_from(">IIHh", data, n * 16)
        if dest == 0:
            break
        # A compressed stream ends by its own count and may read a little past `size` (into its sector's padding).
        part = pair_decode(data[offset:], add) if kind == 2 else data[offset:offset + size]
        offset += (size + SECTOR - 1) // SECTOR * SECTOR
        fname = "%08X.bin" % dest
        with open(os.path.join(folder, fname), "wb") as f:
            f.write(part)
        rows.append("%d\t%08X\t%d\t%d\t%d\t%s\t%d" % (n, dest, size, kind, add, fname, len(part)))
        a = (dest & 0x0FFFFFFF) - (SOUND_RAM & 0x0FFFFFFF)
        if ram is not None and 0 <= a < SOUND_RAM_SIZE:
            ram[a:a + len(part)] = part[:SOUND_RAM_SIZE - a]
    with open(os.path.join(folder, "parts.tsv"), "w", newline="\n") as f:
        f.write("index\tdest\tsize\ttype\tadd\tfile\tout_size\n" + "\n".join(rows) + "\n")
    if ram is not None:
        with open(os.path.join(folder, "soundram.bin"), "wb") as f:
            f.write(ram)
    print(name)
    for r in rows:
        print("  " + r)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--soundram", action="store_true")
    args = ap.parse_args(argv)
    for name in args.files:
        unpack(name, args.soundram)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
