"""Compares two VDP1 command lists (VDP1 RAM images: a port dump vdp1_F.bin and an oracle dump vdp1_O.bin) command
by command: the comparison point for 3D work the slave SH-2 does (M2E_STCF's projection and clipping), whose scratch
RAM cannot be compared byte for byte (D0002, "Comparing the 3D work").

Each list is walked from command 0 as the VDP1 walks it (CMDCTRL: end bit 15, skip bit 14, jump next / assign /
call / return in bits 12-13, CMDLINK in 8-byte units). A command is its drawing content, not its slot: the command
type and the zoom and direction bits of CMDCTRL, CMDPMOD, CMDCOLR, the vertices (only the ones the type uses) and
CMDGRDA when gouraud is on; CMDSRCA and CMDSIZE only for the textured types 0-2 (in a polygon or line they are the
slot's stale words, Stratos B0004). Reported: commands per list, how many are equal in list order, how many of the
port's have an equal command anywhere in the oracle's list (as a multiset), and the first commands that differ.

    py -I tools/oracle/vdp1list.py <port vdp1.bin> <oracle vdp1.bin> [--show 12] [--all] [--unmatched]
Exit code 0 when the two lists hold the same commands in the same order.
"""
import argparse
import collections
import struct
import sys

NAMES = {0: "normal", 1: "scaled", 2: "distorted", 4: "polygon", 5: "polyline", 6: "line", 8: "user clip",
         9: "system clip", 10: "local", 12: "end"}


def walk(ram, limit=4096):
    """The list's commands in drawing order: (address, the command's 16 words)."""
    out, addr, ret, seen = [], 0, None, set()
    while len(out) < limit and addr + 32 <= len(ram):
        w = struct.unpack_from(">16H", ram, addr)
        ctrl = w[0]
        if ctrl & 0x8000:
            break
        if addr in seen and ret is None:
            break  # a loop the VDP1 would draw forever
        seen.add(addr)
        jump = (ctrl >> 12) & 3
        if not ctrl & 0x4000:
            out.append((addr, w))
        link = w[1] * 8
        if jump == 0:      # next
            addr += 32
        elif jump == 1:    # assign
            addr = link
        elif jump == 2:    # call
            ret = addr + 32
            addr = link
        else:              # return
            addr, ret = (ret, None) if ret is not None else (addr + 32, None)
    return out


def content(w):
    """The command as drawn (see the module's docstring)."""
    ctrl, pmod = w[0], w[2]
    comm = ctrl & 0xF
    key = [comm, ctrl & 0x0F30, pmod, w[3]]  # direction (bits 4-5) and zoom point (8-11); PMOD; COLR
    if comm in (0, 1, 2):
        key += [w[4], w[5]]
    if comm == 0:
        key += w[6:8]
    elif comm == 1:
        key += w[6:8] + w[8:10] if (ctrl >> 8) & 0xF == 0 else w[6:10]
    elif comm in (2, 4, 5):
        key += w[6:14]
    elif comm == 6:
        key += w[6:10]
    elif comm in (8, 10):
        key += w[6:8]
    elif comm == 9:
        key += w[10:12]
    if comm in (0, 1, 2, 4, 5, 6) and (pmod & 7) == 4:
        key.append(w[14])  # gouraud table
    return tuple(key)


def describe(addr, w):
    comm = w[0] & 0xF
    verts = " ".join("(%d,%d)" % (s16(w[6 + 2 * i]), s16(w[7 + 2 * i])) for i in range(4))
    return "%05x %-9s ctrl %04x pmod %04x colr %04x srca %04x size %04x %s grda %04x" % (
        addr, NAMES.get(comm, "?%d" % comm), w[0], w[2], w[3], w[4], w[5], verts, w[14])


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("port")
    ap.add_argument("oracle")
    ap.add_argument("--show", type=int, default=12, help="differing commands shown (in list order)")
    ap.add_argument("--all", action="store_true", help="every command of both lists, side by side")
    ap.add_argument("--unmatched", action="store_true", help="the commands only one list holds (as multisets)")
    a = ap.parse_args(argv)
    port = walk(open(a.port, "rb").read())
    oracle = walk(open(a.oracle, "rb").read())
    pk = [content(w) for _, w in port]
    ok = [content(w) for _, w in oracle]
    in_order = sum(1 for p, o in zip(pk, ok) if p == o)
    have = collections.Counter(ok)
    common = 0
    for k in pk:
        if have[k] > 0:
            have[k] -= 1
            common += 1
    print("commands: port %d, oracle %d; equal in list order %d; in both lists (multiset) %d" %
          (len(pk), len(ok), in_order, common))
    by_type = lambda lst: collections.Counter(NAMES.get(k[0], "?") for k in lst)
    print("port by type:  ", dict(by_type(pk)))
    print("oracle by type:", dict(by_type(ok)))
    if a.unmatched:
        # The commands of each list with no equal command in the other (as multisets), in list order.
        for name, mine, theirs, cmds in (("port", pk, ok, port), ("oracle", ok, pk, oracle)):
            left = collections.Counter(theirs)
            for k, (addr, w) in zip(mine, cmds):
                if left[k] > 0:
                    left[k] -= 1
                else:
                    print("only %-6s %s" % (name, describe(addr, w)))
        return 0 if pk == ok else 1
    shown = 0
    for i in range(max(len(pk), len(ok))):
        p = port[i] if i < len(port) else None
        o = oracle[i] if i < len(oracle) else None
        same = p is not None and o is not None and pk[i] == ok[i]
        if a.all or (not same and shown < a.show):
            print("%4d %s" % (i, "=" if same else "!"))
            print("     port   " + (describe(*p) if p else "-"))
            print("     oracle " + (describe(*o) if o else "-"))
            shown += 0 if same else 1
    return 0 if pk == ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
