"""Builds VDP1 probe lists: command lists and textures written into the oracle's VDP1 RAM by trace.lua
(SPE_TRACE_INJECT), so its rasterisation can be measured on shapes chosen for it (D0002).

Each probe set is a command list (system clip, local coordinates, then up to 12 primitives in a 4 x 3 grid of
88 x 74 cells, so none overlaps another) and textures of 16-bit RGB words that are unique per texel
(0x8000 | tex << 12 | ty << 6 | tx), so every dot of the oracle's framebuffer says which texel the VDP1 chose.
The game must be in a state where it does not rebuild its list: the race scene's load (frames 5611-5763 of the
to_race input), where the list is an end code. The textures overwrite the game's at VDP1 RAM 0x10000, so the
game's own pictures after a probe are not meaningful.

Output: one inject file per set (chunks: 4-byte big-endian address, bit 31 set for Work RAM High (the game's
DMA source of the list, 0x060C0000), else VDP1 RAM; 4-byte length; bytes), named <out>/<set>.inj.

    py -I tools/oracle/vdp1probe.py <out folder>
"""
import os
import random
import struct
import sys

LIST = 0x0000          # VDP1 RAM: command list (also written to Work RAM High 0x0C0000, the DMA source)
TEX = 0x10000          # VDP1 RAM: textures (the game's race textures are overwritten: only for probe runs)
CELL_W, CELL_H = 88, 74

# Textures: index -> (width, height). Width a multiple of 8.
TEXTURES = {0: (8, 8), 1: (16, 16), 2: (32, 32), 3: (64, 64), 4: (64, 16), 5: (16, 64), 6: (24, 40), 7: (16, 32)}


def tex_word(t, tx, ty):
    return 0x8000 | (t << 12) | (ty << 6) | tx


def textures():
    """Returns ({tex: address}, bytes at TEX, 4bpp texture address, LUT address)."""
    data = bytearray()
    where = {}
    for t, (w, h) in TEXTURES.items():
        where[t] = TEX + len(data)
        for ty in range(h):
            for tx in range(w):
                data += struct.pack(">H", tex_word(t, tx, ty))
        while len(data) % 32:
            data += b"\0"
    # A 4bpp colour-lookup texture (mode 1, as the game draws): 32 x 32, dot = (tx + 3 * ty) % 15 + 1, and its
    # lookup table: dot d -> 0x0400 | d (a palette word).
    lut4 = TEX + len(data)
    for ty in range(32):
        for tx in range(0, 32, 2):
            d0 = (tx + 3 * ty) % 15 + 1
            d1 = (tx + 1 + 3 * ty) % 15 + 1
            data.append(d0 << 4 | d1)
    lut = TEX + len(data)
    for d in range(16):
        data += struct.pack(">H", 0x0400 | d)
    while len(data) % 32:
        data += b"\0"
    return where, bytes(data), lut4, lut


def command(ctrl, link=0, pmod=0, colr=0, srca=0, size=0, pts=((0, 0),) * 4, grda=0):
    words = [ctrl, link, pmod, colr, srca, size]
    for x, y in pts:
        words += [x & 0xffff, y & 0xffff]
    words += [grda, 0]
    return struct.pack(">16H", *words)


# Primitive: (kind, texture or colour, points A B C D in the cell, options)
#   kind "s" distorted sprite (16bpp RGB), "s4" distorted sprite (4bpp lookup table), "p" polygon
#   options: hss, flip (1 h, 2 v), mesh, clip ((x0, y0, x1, y1) user clip, drawn inside)
def sets():
    out = {}
    out["axis"] = [
        ("s", 0, [(0, 0), (19, 0), (19, 12), (0, 12)], {}),
        ("s", 1, [(0, 0), (29, 0), (29, 29), (0, 29)], {}),
        ("s", 2, [(0, 0), (12, 0), (12, 8), (0, 8)], {}),
        ("s", 2, [(0, 0), (12, 0), (12, 8), (0, 8)], {"hss": 1}),
        ("s", 3, [(0, 0), (40, 0), (40, 50), (0, 50)], {}),
        ("s", 3, [(0, 0), (40, 0), (40, 50), (0, 50)], {"hss": 1}),
        ("s", 1, [(0, 0), (25, 0), (25, 20), (0, 20)], {"flip": 1}),
        ("s", 1, [(25, 0), (0, 0), (0, 20), (25, 20)], {}),
        ("s", 2, [(10, 0), (40, 12), (28, 42), (-2, 30)], {}),
        ("s", 1, [(10, 0), (30, 0), (60, 40), (0, 40)], {}),
        ("p", 0x8421, [(10, 0), (30, 0), (60, 40), (0, 40)], {}),
        ("s", 1, [(0, 0), (5, 0), (60, 60), (55, 60)], {}),
    ]
    out["rot"] = []
    import math
    for k in range(12):
        a = math.radians(k * 31 + 7)
        cx, cy, rx, ry = 40, 34, 36 - k, 22 + (k % 3) * 4
        pts = []
        for j, (ux, uy) in enumerate([(-1, -1), (1, -1), (1, 1), (-1, 1)]):
            x = ux * rx * 0.8
            y = uy * ry * 0.8
            pts.append((int(round(cx + x * math.cos(a) - y * math.sin(a))), int(round(cy + x * math.sin(a) + y * math.cos(a)))))
        tex = [0, 1, 2, 3, 4, 5, 6][k % 7]
        out["rot"].append(("s", tex, pts, {"hss": k % 2, "flip": (k // 2) % 4}))
    rnd = random.Random(1)
    for name in ("rand1", "rand2", "rand3"):
        prims = []
        for k in range(12):
            pts = [(rnd.randint(0, 80), rnd.randint(0, 66)) for _ in range(4)]
            kind = ("s", "s", "s4", "p")[k % 4]
            tex = rnd.choice(list(TEXTURES)) if kind == "s" else 0x8000 | rnd.randint(1, 0x7ffe)
            opts = {"hss": rnd.randint(0, 1), "flip": rnd.randint(0, 3)}
            prims.append((kind, tex, pts, opts))
        out[name] = prims
    # The game's own case: 4bpp lookup-table sprites with high-speed shrink, mesh polygons, user clipping.
    out["game"] = [
        ("s4", 0, [(0, 0), (60, 2), (58, 30), (3, 26)], {"hss": 1}),
        ("s4", 0, [(0, 0), (20, 0), (20, 14), (0, 14)], {"hss": 1}),
        ("s4", 0, [(0, 0), (20, 0), (20, 14), (0, 14)], {"hss": 0}),
        ("s4", 0, [(5, 0), (80, 10), (70, 60), (0, 50)], {"hss": 1, "flip": 1}),
        ("p", 0x0123, [(0, 0), (60, 2), (58, 30), (3, 26)], {"mesh": 1}),
        ("p", 0x0124, [(0, 0), (60, 2), (58, 30), (3, 26)], {"clip": (10, 5, 40, 20)}),
        ("s", 2, [(0, 0), (60, 2), (58, 30), (3, 26)], {"clip": (10, 5, 40, 20), "hss": 1}),
        ("p", 0x0125, [(0, 0), (60, 0), (60, 0), (0, 40)], {}),
        ("p", 0x0126, [(0, 0), (60, 30), (0, 30), (60, 0)], {}),
        ("s", 1, [(0, 0), (0, 0), (40, 40), (40, 40)], {}),
        ("s", 1, [(0, 0), (70, 20), (70, 20), (0, 0)], {}),
        ("p", 0x0127, [(30, 0), (30, 0), (30, 0), (30, 0)], {}),
    ]
    # Single lines (A = D, B = C: one line per primitive) from the centre of 44 x 37 cells, in every direction:
    # line rasterisation and texel stepping along a line, without edges or overdraw.
    for name, r, kind in (("lines", 17, "s"), ("plines", 17, "p")):
        prims = []
        for k in range(48):
            a = math.radians(k * 7.5 + 1.3)
            x1, y1 = int(round(r * math.cos(a))), int(round(r * 0.9 * math.sin(a)))
            at = ((k % 8) * 44 + 22, (k // 8) * 37 + 18)
            prims.append((kind, 4 if kind == "s" else 0x8000 | (k + 1) * 0x21, [(0, 0), (x1, y1), (x1, y1), (0, 0)],
                          {"at": at, "flip": 0}))
        out[name] = prims
    # Edges: A = B and D = C (every line is one dot): the edge's own stepping; and pairs of edges of unequal
    # length (left edge 0 dots wide, right edge long) drawn as thin quads.
    prims = []
    for k in range(24):
        a = math.radians(k * 15 + 2.1)
        x1, y1 = int(round(17 * math.cos(a))), int(round(15 * math.sin(a)))
        at = ((k % 8) * 44 + 22, (k // 8) * 37 + 18)
        prims.append(("s", 5, [(0, 0), (0, 0), (x1, y1), (x1, y1)], {"at": at}))
    for k in range(24):
        a = math.radians(k * 15 + 2.1)
        x1, y1 = int(round(17 * math.cos(a))), int(round(15 * math.sin(a)))
        x2, y2 = int(round(9 * math.cos(a + 0.3))), int(round(8 * math.sin(a + 0.3)))
        at = ((k % 8) * 44 + 22, (k // 8 + 3) * 37 + 18)
        prims.append(("s", 5, [(0, 0), (0, 0), (x1, y1), (x2, y2)], {"at": at}))
    out["edges"] = prims
    # Gouraud shading (colour calculation 4): grey polygons (16, 16, 16), so each dot's word is the gouraud value
    # itself (colour + value - 16). R ramps along the lines (A, D = 0; B, C = 31), G along the edges (A, B = 0;
    # C, D = 31), B falls the other way (A = 31, C = 0), on rectangles of several sizes and on slanted quads; two
    # textured sprites (16bpp) shaded the same way.
    ramp = (gr(0, 0, 31), gr(31, 0, 16), gr(31, 31, 0), gr(0, 31, 16))
    out["gouraud"] = [
        ("p", 0xc210, [(0, 0), (31, 0), (31, 31), (0, 31)], {"gr": ramp}),
        ("p", 0xc210, [(0, 0), (63, 0), (63, 19), (0, 19)], {"gr": ramp}),
        ("p", 0xc210, [(0, 0), (9, 0), (9, 60), (0, 60)], {"gr": ramp}),
        ("p", 0xc210, [(0, 0), (4, 0), (4, 4), (0, 4)], {"gr": ramp}),
        ("p", 0xc210, [(5, 0), (70, 12), (60, 50), (0, 40)], {"gr": ramp}),
        ("p", 0xc210, [(40, 0), (80, 30), (40, 60), (0, 30)], {"gr": ramp}),
        ("p", 0xc210, [(0, 0), (86, 0), (86, 2), (0, 2)], {"gr": ramp}),
        ("p", 0xc210, [(0, 0), (2, 0), (2, 70), (0, 70)], {"gr": ramp}),
        ("p", 0xc210, [(0, 60), (20, 0), (80, 10), (60, 70)], {"gr": ramp}),
        ("p", 0xc210, [(0, 0), (45, 0), (45, 45), (0, 45)], {"gr": (gr(7, 3, 29), gr(25, 30, 1), gr(2, 13, 20), gr(30, 17, 9))}),
        ("s", 2, [(0, 0), (31, 0), (31, 31), (0, 31)], {"gr": ramp}),
        ("s", 3, [(3, 2), (70, 9), (66, 60), (0, 66)], {"gr": ramp}),
    ]
    # The race's banners (commands 606-615 of the oracle's list at frame 6201, local origin (176, 112)), which
    # differ from the model by a row: as drawn (pre-clipping on), and with pre-clipping off.
    banners = [((-98, -95), (-94, -74), (-79, -57), (-78, -77), 1), ((128, -96), (126, -75), (135, -59), (139, -78), 1),
               ((-99, -115), (-98, -95), (-78, -77), (-84, -96), 1), ((127, -116), (128, -96), (139, -78), (139, -97), 1),
               ((-119, -115), (-119, -93), (-94, -74), (-98, -95), 1), ((-119, -137), (-119, -115), (-98, -95), (-99, -115), 1),
               ((115, -116), (115, -94), (126, -75), (128, -96), 1), ((115, -138), (115, -116), (128, -96), (127, -116), 1)]
    for name, pre in (("banner_pc", True), ("banner", False)):
        out[name] = [("s", 7, [a, b, c, d], {"at": (176, 112), "flip": f, "hss": 1, "preclip": pre})
                     for a, b, c, d, f in banners]
    return out


def gr(r, g, b):
    return b << 10 | g << 5 | r


GOURAUD = 0x7F000      # VDP1 RAM: gouraud tables (4 words per primitive that has "gr")


def build(prims):
    where, tex_bytes, lut4, lut = textures()
    gtab = b""
    cmds = [command(0x0009, pts=((0, 0), (0, 0), (351, 223), (0, 0))),  # system clip
            command(0x0008, pts=((0, 0), (0, 0), (351, 223), (0, 0))),  # user clip
            command(0x000a, pts=((0, 0), (0, 0), (0, 0), (0, 0)))]     # local coordinates
    for i, (kind, t, pts, o) in enumerate(prims):
        ox, oy = o.get("at", ((i % 4) * CELL_W + 2, (i // 4) * CELL_H + 2))
        p = [(x + ox, y + oy) for x, y in pts]
        if "clip" in o:
            x0, y0, x1, y1 = o["clip"]
            cmds.append(command(0x0008, pts=((x0 + ox, y0 + oy), (0, 0), (x1 + ox, y1 + oy), (0, 0))))
        pmod = 0x0000 if o.get("preclip") else 0x0800  # PCLP: pre-clipping off unless asked
        if o.get("hss"):
            pmod |= 0x1000
        if o.get("mesh"):
            pmod |= 0x0100
        if "clip" in o:
            pmod |= 0x0400
        flip = o.get("flip", 0) << 4
        grda = 0
        if "gr" in o:
            pmod |= 0x0004
            grda = (GOURAUD + len(gtab)) // 8
            gtab += struct.pack(">4H", *o["gr"])
        if kind == "p":
            cmds.append(command(0x0004, pmod=pmod | 0x00c0, colr=t, pts=p, grda=grda))
        elif kind == "s":
            w, h = TEXTURES[t]
            cmds.append(command(0x0002 | flip, pmod=pmod | 0x00e8, colr=0, srca=where[t] // 8,
                                size=(w // 8) << 8 | h, pts=p, grda=grda))
        else:
            cmds.append(command(0x0002 | flip, pmod=pmod | 0x00c8, colr=lut // 8, srca=lut4 // 8,
                                size=(32 // 8) << 8 | 32, pts=p))
        if "clip" in o:
            cmds.append(command(0x0008, pts=((0, 0), (0, 0), (351, 223), (0, 0))))
    cmds.append(struct.pack(">H", 0x8000) + bytes(30))
    lst = b"".join(cmds)
    chunks = [(LIST, lst), (0x80000000 | 0x0C0000, lst), (TEX, tex_bytes)]
    if gtab:
        chunks.append((GOURAUD, gtab))
    return b"".join(struct.pack(">II", a, len(d)) + d for a, d in chunks)


def main(argv):
    if len(argv) != 1:
        print(__doc__)
        return 2
    os.makedirs(argv[0], exist_ok=True)
    for name, prims in sets().items():
        with open(os.path.join(argv[0], name + ".inj"), "wb") as f:
            f.write(build(prims))
        print(name, len(prims))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
