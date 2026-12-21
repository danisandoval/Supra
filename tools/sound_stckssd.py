"""Lay out the game's sound driver image STCKSD.DAT in sound RAM, as the game's loader does (code_06038.cpp).

The file is its own block table (the game's loader f_06038e9c takes the file's start as the table base):
  word 0          count N (big-endian u32); words 1..N are offsets from the file start
  records         16-byte entries from word 1: kind (0 copy, 1 transfer/copy, 3 end), size, offset, unused.
                  Record i (i from 1) takes its source at word i+1 (f_06038d20); the destination is sound RAM
                  at the record's offset (f_06038e32), or the transfer window when the offset is -1.
Here: block A (kind 0) to sound RAM 0 holds the 68000 vectors (SSP 0x4000, reset PC 0x420); block B (kind 1)
to sound RAM 0x4000. The transfer window is not used at load (f_06038f50 clears 0x060471F4 first).

Output (derived from the disc; stays in local/):
  local/sound/STCKSD/25A00000.bin   the 512 KB sound RAM image, base 0 (sound_ghidra.py's input)
  local/sound/STCKSD/blocks.tsv     the records as read

Usage:
  python tools/sound_stckssd.py
"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "local", "disc", "files", "0STC", "STCKSD.DAT")
OUT = os.path.join(ROOT, "local", "sound", "STCKSD")
SOUND_RAM_SIZE = 0x80000


def main():
    with open(SRC, "rb") as f:
        data = f.read()
    count = struct.unpack_from(">I", data, 0)[0]
    word = lambda k: struct.unpack_from(">I", data, 4 * k)[0]
    ram = bytearray(SOUND_RAM_SIZE)
    rows = []
    # f_06038e9c: entry = table + word[1]; for i = 1, 2, ... until kind 3, the block's source is table + word[i+1]
    rec = word(1)
    for i in range(1, count + 1):
        kind, size, offset = struct.unpack_from(">Iii", data, rec)
        rows.append("%d\t%08X\t%d\t%d\t%08X" % (i, rec, kind, size, offset & 0xFFFFFFFF))
        if kind == 3:
            break
        if kind in (0, 1):
            src = word(i + 1)
            if offset < 0:
                raise SystemExit("record %d: transfer-window block not handled" % i)
            ram[offset:offset + size] = data[src:src + size]
            rows.append("\tsource %08X -> sound RAM %08X, %d bytes" % (src, offset, size))
        rec += 16
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, "25A00000.bin"), "wb") as f:
        f.write(ram)
    # The command tables Ghidra's analysis does not follow (JMP (d8,PC,Dn) over word offsets; D0005): the class
    # A0 command by byte 1 (0x1AD8, 16 entries, entered at 0x1ACA) and the system commands by byte 2 (0x2174, 28
    # entries, entered at 0x2164). Their targets go to entries.txt for tools/sound_ghidra.py.
    def table(base, n):
        out = []
        for i in range(n):
            v = (ram[base + 2 * i] << 8) | ram[base + 2 * i + 1]
            out.append(base + (v - 0x10000 if v & 0x8000 else v))
        return out
    targets = sorted(set(table(0x1AD8, 16) + table(0x2174, 28)))
    with open(os.path.join(OUT, "entries.txt"), "w", newline="\n") as f:
        f.write("".join("%08X\n" % t for t in targets))
    rows.append("entries: %d command-table targets" % len(targets))
    with open(os.path.join(OUT, "blocks.tsv"), "w", newline="\n") as f:
        f.write("index\trecord\tkind\tsize\toffset\n" + "\n".join(rows) + "\n")
    print("\n".join(rows))
    print("wrote", os.path.join(OUT, "25A00000.bin"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
