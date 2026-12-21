"""What the tools need to know about the game's disc, read from local/ (never committed).

- default_chd(): the disc image, the first .chd in local/ (by name).
- boot_program(): the first program file and its load address, as the BIOS boots it: the first file of the root
  directory (the first one local/disc/manifest.txt lists) at IP.BIN's first-read address (header offset 0xF0 of
  local/disc/track01.iso). `spe boot` prints the same from the CHD.
- program_size(name): a file's size from the manifest.

Run `python tools/extract_disc.py --tracks 1` first; these read its output.
"""
import glob
import os
import struct

ROOT = os.path.abspath(os.environ.get("SPE_ROOT") or os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LOCAL = os.path.join(ROOT, "local")
MANIFEST = os.path.join(LOCAL, "disc", "manifest.txt")
ISO = os.path.join(LOCAL, "disc", "track01.iso")


def default_chd():
    found = sorted(glob.glob(os.path.join(LOCAL, "*.chd")))
    return found[0] if found else None


def manifest_files(root=None):
    """[(name, lba, size)] in the manifest's order (the root directory's record order). root: another checkout."""
    out = []
    manifest = os.path.join(root, "local", "disc", "manifest.txt") if root else MANIFEST
    if not os.path.isfile(manifest):
        return out
    in_files = False
    with open(manifest, encoding="utf-8") as f:
        for line in f:
            if "files in ISO9660:" in line:
                in_files = True
                continue
            if not in_files or not line.startswith("  "):
                continue
            parts = line.split()
            fields = dict(p.split("=", 1) for p in parts[1:] if "=" in p)
            out.append((parts[0], int(fields.get("lba", 0)), int(fields.get("size", 0))))
    return out


def boot_program(root=None):
    """(file name, load address) of the first program, or (None, None) before extraction. root: another checkout."""
    files = manifest_files(root)
    iso = os.path.join(root, "local", "disc", "track01.iso") if root else ISO
    if not files or not os.path.isfile(iso):
        return None, None
    with open(iso, "rb") as f:
        header = f.read(0x100)
    base = struct.unpack(">I", header[0xF0:0xF4])[0]
    root = [n for n, _, _ in files if "/" not in n]
    return (root[0] if root else files[0][0]), base


def program_size(name):
    for n, _, size in manifest_files():
        if n == name:
            return size
    return None


if __name__ == "__main__":
    name, base = boot_program()
    print("chd:", default_chd())
    print("first program:", name, "at", "0x%08X" % base if base is not None else None)
