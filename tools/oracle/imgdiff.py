"""Compares a port frame with an oracle screenshot of the same moment and writes a difference image.

Usage: py -I tools/oracle/imgdiff.py <port frame.ppm|png> <oracle shot.png> [--oracle-top N] [--out diff.png]
  BizHawk's Saturn screenshots carry border lines above and below the active display (352 x 240 for a
  352 x 224 mode); --oracle-top is the first active line in the screenshot (default: centred). Prints the share
  of differing pixels, the mean absolute difference per channel and the bounding box of the differences; the
  difference image shows equal pixels dimmed and differing ones in red. Exit code 0 when identical.
  Same moment (D0002 "Presentation phase"): the port's frame_<F>.ppm is the oracle's dump_/shot_<F + k + 1>.png,
  k = the race counter (or align.py event) offset frame - field that pairs the RAM dumps.
"""
import argparse
import sys

from PIL import Image, ImageChops


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("port")
    ap.add_argument("oracle")
    ap.add_argument("--oracle-top", type=int, default=None)
    ap.add_argument("--out", default=None)
    a = ap.parse_args(argv)
    port = Image.open(a.port).convert("RGB")
    oracle = Image.open(a.oracle).convert("RGB")
    w, h = port.size
    if oracle.size[0] != w:
        print("width differs: port %d, oracle %d" % (w, oracle.size[0]))
        return 2
    top = a.oracle_top if a.oracle_top is not None else (oracle.size[1] - h) // 2
    oracle = oracle.crop((0, top, w, top + h))
    diff = ImageChops.difference(port, oracle)
    px = list(diff.getdata())
    differing = sum(1 for p in px if p != (0, 0, 0))
    mean = [sum(p[c] for p in px) / len(px) for c in range(3)]
    print("%dx%d, oracle lines %d-%d: %.2f%% pixels differ, mean abs diff R %.2f G %.2f B %.2f, box %s"
          % (w, h, top, top + h - 1, 100.0 * differing / len(px), mean[0], mean[1], mean[2], diff.getbbox()))
    if a.out:
        mask = diff.convert("L").point(lambda v: 255 if v else 0)
        shown = Image.blend(oracle, Image.new("RGB", oracle.size), 0.6)
        shown.paste(Image.new("RGB", oracle.size, (255, 0, 0)), mask=mask)
        shown.save(a.out)
    return 0 if differing == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
