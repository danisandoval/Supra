"""Draws every oracle VDP1 dump with the port (`spe vdp1`) and compares it with the oracle's framebuffer dump.

For each local/oracle/<set>/vdp1_<frame>.bin that has a vdp1fb_<frame>.bin, runs `spe vdp1` and counts the
words equal to the oracle's in the visible area (default 352 x 224), against the oracle buffer that matches best
(the one the list was drawn into: a buffer of frame F, or of F + 1 or F + 2 when those dumps exist, since the list
in VRAM at F may be drawn only later; --same-frame turns that off, --ahead sets how far). Prints per dump set the equal-word share (all words of the set's frames
together) and the worst frame, then the total; --frames lists every frame.

    py -I tools/oracle/vdp1batch.py [--exe local/build/msvc-release/src/app/supra.exe] [--sets a,b] [--frames]
        [--width 352] [--height 224] [--keep DIR] [--tsv out.tsv]
"""
import argparse
import glob
import os
import subprocess
import sys
import tempfile

import numpy as np

W, H = 512, 256


def load_words(path, count):
    return np.frombuffer(open(path, "rb").read(), dtype=">u2")[: count * W * H].reshape(count, H, W)


def colours(words, cram_path):
    """The dots' colours: RGB words as they are, palette words through the oracle's colour RAM (colour bits 0-10,
    16-bit entries). An approximation of the VDP2's sprite decoding (it ignores SPCTL's sprite type and colour RAM
    offsets, which the oracle does not expose), so dots of different words with the same colour count as equal."""
    cram = np.frombuffer(open(cram_path, "rb").read()[:0x1000], dtype=">u2")
    w = words.astype(np.uint32)
    return np.where(w & 0x8000, w, cram[w & 0x7ff].astype(np.uint32) & 0x7fff)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--exe", default=os.path.join("local", "build", "msvc-release", "src", "app", "supra.exe"))
    ap.add_argument("--oracle", default=os.path.join("local", "oracle"))
    ap.add_argument("--sets", default="")
    ap.add_argument("--frames", action="store_true")
    ap.add_argument("--width", type=int, default=352)
    ap.add_argument("--height", type=int, default=224)
    ap.add_argument("--keep", default=None, help="folder to keep the port's framebuffers in")
    ap.add_argument("--tsv", default=None, help="write set, frame, equal words, words, buffer per frame")
    ap.add_argument("--same-frame", action="store_true", help="compare with frame F's buffers only")
    ap.add_argument("--ahead", type=int, default=2, help="later frames whose buffers also compete (default 2)")
    ap.add_argument("--reuse", action="store_true", help="compare the framebuffers already in --keep (no drawing)")
    a = ap.parse_args(argv)
    wanted = set(s for s in a.sets.split(",") if s)
    tmp = a.keep or tempfile.mkdtemp(prefix="vdp1batch")
    os.makedirs(tmp, exist_ok=True)
    rows = []
    sets = sorted(d for d in os.listdir(a.oracle) if os.path.isdir(os.path.join(a.oracle, d)))
    for s in sets:
        if (wanted and s not in wanted) or (not wanted and s.startswith("probe")):
            continue  # probe runs (vdp1probe.py) only when named
        for v in sorted(glob.glob(os.path.join(a.oracle, s, "vdp1_*.bin")),
                        key=lambda p: int(os.path.basename(p)[5:-4])):
            frame = int(os.path.basename(v)[5:-4])
            fb = os.path.join(a.oracle, s, "vdp1fb_%d.bin" % frame)
            if not os.path.exists(fb):
                continue
            out = os.path.join(tmp, "%s_%d.bin" % (s, frame))
            r = None if a.reuse else subprocess.run([a.exe, "vdp1", v, out], capture_output=True, text=True)
            if r is not None and r.returncode != 0:
                print("%s %d: spe vdp1 failed: %s" % (s, frame, r.stderr.strip()))
                return 1
            port = load_words(out, 1)[0, : a.height, : a.width]
            # The list in VRAM at frame F may be drawn only by a later frame (observed in the 30 frame/s race: the
            # list of an odd frame F is complete in a buffer of F + 1, an even frame already holds the next list,
            # complete by F + 2): the buffers of F and of the next --ahead frames dumped compete.
            eq = []
            paths = [os.path.join(a.oracle, s, "vdp1fb_%d.bin" % (frame + k)) for k in range(a.ahead + 1)]
            for k, path in enumerate(paths):
                if k and (a.same_frame or not os.path.exists(path)):
                    continue
                oracle = load_words(path, 2)[:, : a.height, : a.width]
                eq += [(int((port == oracle[b]).sum()), b + 2 * k, oracle[b]) for b in range(2)]
            best = max(eq, key=lambda e: e[:2])
            cram = os.path.join(a.oracle, s, "cram_%d.bin" % frame)
            dots = int((colours(port, cram) == colours(best[2], cram)).sum()) if os.path.exists(cram) else best[0]
            rows.append((s, frame, best[0], a.width * a.height, best[1], dots))
    if a.tsv:
        with open(a.tsv, "w") as f:
            f.write("set\tframe\tequal\twords\tbuffer\tequal_dots\n")
            for r in rows:
                f.write("%s\t%d\t%d\t%d\t%d\t%d\n" % r)
    total_eq = total_dots = total = 0
    for s in sets:
        rs = [r for r in rows if r[0] == s]
        if not rs:
            continue
        eq = sum(r[2] for r in rs)
        dots = sum(r[5] for r in rs)
        n = sum(r[3] for r in rs)
        worst = min(rs, key=lambda r: r[2])
        print("%-12s %3d dumps: %6.2f%% equal words, %6.2f%% equal dots, worst frame %d %.2f%%"
              % (s, len(rs), 100.0 * eq / n, 100.0 * dots / n, worst[1], 100.0 * worst[2] / worst[3]))
        if a.frames:
            for r in rs:
                print("    frame %6d buffer %d: %.2f%% words, %.2f%% dots" % (r[1], r[4], 100.0 * r[2] / r[3], 100.0 * r[5] / r[3]))
        total_eq += eq
        total_dots += dots
        total += n
    if total:
        print("%-12s %3d dumps: %6.2f%% equal words, %6.2f%% equal dots"
              % ("all", len(rows), 100.0 * total_eq / total, 100.0 * total_dots / total))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
