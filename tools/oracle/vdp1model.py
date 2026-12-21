"""Reference model of the VDP1's drawing of distorted sprites and polygons, fitted to the oracle (D0002).

Every rule here was measured on the oracle's framebuffer with probe lists (tools/oracle/vdp1probe.py, runs
local/oracle/probe_vdp1_b, _c and _d): the model draws every probe set with no differing word. The
renderer (src/gfx/vdp1.hlsl, src/gfx/vdp1_list.cpp) implements the same rules; this is the readable spec and the
check (`--compare` with the port's framebuffer finds shader bugs word by word).

Rules (A, B, C, D the command's vertices; the VDP1 draws lines from the left edge A->D to the right edge B->C):
- Lines: steps = the longer edge's length (max |dx|, |dy| of A->D and B->C); steps + 1 lines.
- Edges: each edge is its own line of dots, rasterised with its major axis increasing (from the far end when the
  major delta is negative) and ties of the minor axis rounded toward that start. Line k uses edge dot
  round(k * m / steps) (m the edge's length), ties rounded down for an edge walked forward, up for one walked from
  its far end.
- Each line from left dot L to right dot R: n = max(|dx|, |dy|) steps, n + 1 dots; minor axis by Bresenham from L
  with ties toward L. When the minor axis moves, an extra dot is drawn before the step's dot (no holes): at
  (new x, old y) when x and y move the same way, else (old x, new y); it takes the step's texel.
- Texels along a line (count = n + 1 dots, size = texture width) and down the lines (count = steps + 1, size =
  height): count >= size: round(i * (size - 1) / (count - 1)), ties down; count < size: ((2i + 1) * size) //
  (2 * count). High-speed shrink (PMOD bit 12) when a line has fewer dots than the texture is wide: the
  stepping runs over the even texels only (size = width / 2, texel = 2t + EOS). Not vertical.
- Flip: the stepping runs from the other end (texel of dot i = the unflipped texel of dot n - i; rows likewise).
- Per dot: system clip, user clip (PMOD bit 10, bit 9 outside), mesh ((x ^ y) & 1 skipped), transparent dot.

Not measured (the game draws only commands 2 and 4 with colour calculation "replace", ECD = 1, SPD = 0): normal and
scaled sprites, line and polyline commands, end codes, gouraud, half-luminance, half-transparency, shadow, EOS = 1.

    py -I tools/oracle/vdp1model.py <vdp1.bin> <out.bin>            draw a VDP1 RAM dump (512 x 256 words, BE)
"""
import sys

import numpy as np

W, H = 512, 256


def be16(v, a):
    a &= 0x7fffe
    return (v[a] << 8) | v[a + 1]


def s13(v):
    v &= 0x1fff
    return v - 0x2000 if v & 0x1000 else v


def walk(v):
    """Yields the command words of every command drawn (skips, jumps, calls and returns followed)."""
    addr = 0
    ret = None
    for _ in range(20000):
        ctrl = be16(v, addr)
        if ctrl & 0x8000:
            break
        if not (ctrl & 0x4000):
            yield [be16(v, addr + 2 * i) for i in range(16)]
        j = (ctrl >> 12) & 3
        link = be16(v, addr + 2)
        if j == 0:
            addr += 0x20
        elif j == 1:
            addr = link * 8
        elif j == 2:
            ret = addr + 0x20
            addr = link * 8
        else:
            addr = ret if ret is not None else addr + 0x20
            ret = None
        addr &= 0x7ffe0


def line_dots(x0, y0, x1, y1, aa):
    """(x, y, step, n) of a line from (x0, y0); extra (anti-alias) dots carry the step they precede."""
    dx, dy = x1 - x0, y1 - y0
    ax, ay = abs(dx), abs(dy)
    sx, sy = (1 if dx >= 0 else -1), (1 if dy >= 0 else -1)
    x, y = x0, y0
    major_x = ax >= ay
    n = ax if major_x else ay
    a, b = (ax, ay) if major_x else (ay, ax)
    err = -a - 1
    for i in range(n + 1):
        yield x, y, i, n
        if i == n:
            break
        ox, oy = x, y
        if major_x:
            x += sx
        else:
            y += sy
        err += 2 * b
        if err >= 0:
            err -= 2 * a
            if major_x:
                y += sy
            else:
                x += sx
            if aa:
                yield (x, oy, i + 1, n) if sx == sy else (ox, y, i + 1, n)


def edge_dots(x0, y0, x1, y1, steps):
    """The edge's dot for each of the steps + 1 lines."""
    dx, dy = x1 - x0, y1 - y0
    reverse = (dx if abs(dx) >= abs(dy) else dy) < 0
    if reverse:
        pts = [(x, y) for x, y, _, _ in line_dots(x1, y1, x0, y0, False)][::-1]
    else:
        pts = [(x, y) for x, y, _, _ in line_dots(x0, y0, x1, y1, False)]
    m = len(pts) - 1
    if steps == 0:
        return [pts[0]]
    down = 0 if reverse else 1
    return [pts[(2 * i * m + steps - down) // (2 * steps)] for i in range(steps + 1)]


def texels(count, size):
    if count >= size:
        n = count - 1
        return [0 if n == 0 else (2 * i * (size - 1) + n - 1) // (2 * n) for i in range(count)]
    return [((2 * i + 1) * size) // (2 * count) for i in range(count)]


def draw(vram, eos=0):
    fb = np.zeros((H, W), dtype=np.uint32)
    sysclip = [0, 0, 511, 255]
    uclip = [0, 0, 511, 255]
    lx = ly = 0
    for w in walk(vram):
        c = w[0] & 15
        if c == 8:
            uclip = [s13(w[6]), s13(w[7]), s13(w[10]), s13(w[11])]
            continue
        if c == 9:
            sysclip = [0, 0, s13(w[10]), s13(w[11])]
            continue
        if c == 10:
            lx, ly = s13(w[6]), s13(w[7])
            continue
        if c not in (2, 4):
            continue  # (the game draws no other kind)
        pmod, colr, srca, size = w[2], w[3], w[4] * 8, w[5]
        tw, th = ((size >> 8) & 0x3f) * 8, size & 0xff
        xs = [s13(w[6 + 2 * k]) + lx for k in range(4)]
        ys = [s13(w[7 + 2 * k]) + ly for k in range(4)]
        flipx, flipy = (w[0] >> 4) & 1, (w[0] >> 5) & 1
        mode = (pmod >> 3) & 7
        steps = max(abs(xs[3] - xs[0]), abs(ys[3] - ys[0]), abs(xs[2] - xs[1]), abs(ys[2] - ys[1]))
        left = edge_dots(xs[0], ys[0], xs[3], ys[3], steps)
        right = edge_dots(xs[1], ys[1], xs[2], ys[2], steps)
        vs = texels(steps + 1, th) if c == 2 else None
        for li in range(steps + 1):
            (x0, y0), (x1, y1) = left[li], right[li]
            dots = list(line_dots(x0, y0, x1, y1, True))
            n = dots[-1][3]
            if c == 2:
                half = bool(pmod & 0x1000) and n + 1 < tw
                us = [2 * t + eos for t in texels(n + 1, tw // 2)] if half else texels(n + 1, tw)
                ty = vs[steps - li] if flipy else vs[li]
            for x, y, i, _ in dots:
                if not (sysclip[0] <= x <= sysclip[2] and sysclip[1] <= y <= sysclip[3]):
                    continue
                if x < 0 or y < 0 or x >= W or y >= H:
                    continue
                if pmod & 0x400 and bool(pmod & 0x200) == (uclip[0] <= x <= uclip[2] and uclip[1] <= y <= uclip[3]):
                    continue
                if pmod & 0x100 and (x ^ y) & 1:
                    continue
                if c == 4:
                    fb[y, x] = colr
                    continue
                tx = us[n - i] if flipx else us[i]
                k = ty * tw + tx
                if mode == 5:
                    word = be16(vram, srca + 2 * k)
                    if not (pmod & 0x40) and not (word & 0x8000):
                        continue
                elif mode in (0, 1):
                    b = vram[(srca + k // 2) & 0x7ffff]
                    dot = (b & 15) if (k & 1) else (b >> 4)
                    if dot == 0 and not (pmod & 0x40):
                        continue
                    word = (colr & 0xfff0) | dot if mode == 0 else be16(vram, colr * 8 + dot * 2)
                else:
                    dot = vram[(srca + k) & 0x7ffff]
                    if dot == 0 and not (pmod & 0x40):
                        continue
                    mask = {2: 0x3f, 3: 0x7f, 4: 0xff}.get(mode, 0xff)
                    word = (colr & ~mask & 0xffff) | (dot & mask)
                fb[y, x] = word
    return fb


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    fb = draw(open(argv[0], "rb").read())
    open(argv[1], "wb").write(fb.astype(">u2").tobytes())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
