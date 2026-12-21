"""Tiles a folder's screenshots into one labelled contact sheet (for reading a trace at a glance).

Usage: py -I tools/oracle/contact_sheet.py <folder> [--glob "shot_*.png"] [--cols 6] [--out sheet.png]
The sheet is written into the folder (local/, derived from the game).
"""
import argparse
import glob
import os

from PIL import Image, ImageDraw


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("--glob", default="shot_*.png")
    ap.add_argument("--cols", type=int, default=6)
    ap.add_argument("--out", default="sheet.png")
    ap.add_argument("--scale", type=float, default=0.5)
    a = ap.parse_args()
    paths = sorted(glob.glob(os.path.join(a.folder, a.glob)))
    if not paths:
        raise SystemExit("no images")
    first = Image.open(paths[0])
    w, h = int(first.width * a.scale), int(first.height * a.scale)
    rows = (len(paths) + a.cols - 1) // a.cols
    sheet = Image.new("RGB", (a.cols * w, rows * (h + 12)), "gray")
    draw = ImageDraw.Draw(sheet)
    for i, p in enumerate(paths):
        x, y = (i % a.cols) * w, (i // a.cols) * (h + 12)
        sheet.paste(Image.open(p).convert("RGB").resize((w, h)), (x, y + 12))
        draw.text((x + 2, y), os.path.splitext(os.path.basename(p))[0], fill="white")
    sheet.save(os.path.join(a.folder, a.out))
    print(os.path.join(a.folder, a.out), len(paths), "images")


if __name__ == "__main__":
    main()
