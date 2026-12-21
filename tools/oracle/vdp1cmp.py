"""Compares a VDP1 framebuffer drawn by the port (`spe vdp1`) with the oracle's framebuffer dump.

The oracle dump (trace.lua, domain "VDP1 Framebuffer") holds both 512 x 256 framebuffers of 16-bit words,
big-endian; the port file holds one. Reports, for each oracle buffer, how many words differ inside the given
area (default 352 x 240) and the first differing rows, so the buffer the command list was drawn into is the one
with fewer differences.

    py -I tools/oracle/vdp1cmp.py <port.bin> <oracle vdp1fb_N.bin> [--width 352] [--height 240]
"""
import argparse
import sys

W, H = 512, 256


def words(data, base):
    return [(data[base + 2 * i] << 8) | data[base + 2 * i + 1] for i in range(W * H)]


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("port")
    ap.add_argument("oracle")
    ap.add_argument("--width", type=int, default=352)
    ap.add_argument("--height", type=int, default=240)
    a = ap.parse_args(argv)
    port = open(a.port, "rb").read()
    oracle = open(a.oracle, "rb").read()
    p = words(port, 0)
    nbuf = len(oracle) // (W * H * 2)
    area = a.width * a.height
    for b in range(nbuf):
        o = words(oracle, b * W * H * 2)
        diff_rows = {}
        n = 0
        for y in range(a.height):
            for x in range(a.width):
                i = y * W + x
                if p[i] != o[i]:
                    n += 1
                    diff_rows.setdefault(y, []).append(x)
        print("oracle buffer %d: %d of %d words differ (%.2f%%)" % (b, n, area, 100.0 * n / area))
        for y in sorted(diff_rows)[:5]:
            xs = diff_rows[y]
            x = xs[0]
            print("  row %3d: %d differ, first x=%d port %04x oracle %04x" % (y, len(xs), x, p[y * W + x], o[y * W + x]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
