"""Draws Supra's own icon and writes src/app/supra.ico (original art: no game data, no sponsor or car-maker logos).

A bold slanted "S" in touring-car livery: a white body with a blue and a yellow stripe sweeping across it, on a deep
navy tile with a chequered strip along its foot. Drawn at 1024 px with Windows' Arial Black (the glyph only; the font
is not shipped) and reduced to each Windows icon size. After Stratos's tools/make_icon.py.
Usage: py -I tools/make_icon.py [--preview out.png]
"""
import argparse
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "app", "supra.ico")
FONT = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts", "ariblk.ttf")
SIZES = [256, 128, 64, 48, 32, 24, 16]
N = 1024

WHITE = (248, 248, 244, 255)
BLUE = (18, 84, 196, 255)
YELLOW = (255, 196, 0, 255)
INK = (10, 14, 30, 255)


def s_mask():
    """The S as a mask, slanted forward like a racing number."""
    font = ImageFont.truetype(FONT, 940)
    m = Image.new("L", (N, N), 0)
    d = ImageDraw.Draw(m)
    l, t, r, b = d.textbbox((0, 0), "S", font=font)
    d.text(((N - (r - l)) / 2 - l, (N - (b - t)) / 2 - t), "S", font=font, fill=255)
    k = 0.24  # x' = x + k * (y - centre): a forward slant
    m = m.transform((N, N), Image.AFFINE, (1, k, -k * N / 2, 0, 1, 0), resample=Image.BICUBIC)
    box = m.getbbox()
    out = Image.new("L", (N, N), 0)
    w, h = box[2] - box[0], box[3] - box[1]
    scale = 0.76 * N / max(w, h)
    glyph = m.crop(box).resize((round(w * scale), round(h * scale)), Image.LANCZOS)
    out.paste(glyph, ((N - glyph.width) // 2, (N - glyph.height) // 2 - int(N * 0.04)))
    return out


def livery():
    """White body with a blue and a yellow stripe falling left to right across the middle."""
    img = Image.new("RGBA", (N, N), WHITE)
    d = ImageDraw.Draw(img)

    def band(y_left, y_right, width, colour):
        d.polygon([(0, y_left), (N, y_right), (N, y_right + width), (0, y_left + width)], fill=colour)

    band(N * 0.24, N * 0.50, N * 0.12, BLUE)
    band(N * 0.385, N * 0.645, N * 0.07, YELLOW)
    return img


def tile():
    """Deep navy rounded tile with a soft top light, a chequered strip along its foot and a thin rim."""
    r = int(N * 0.19)
    mask = Image.new("L", (N, N), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, N - 1, N - 1), radius=r, fill=255)
    grad = Image.new("RGBA", (N, N))
    gd = ImageDraw.Draw(grad)
    for y in range(N):
        t = y / (N - 1)
        c = tuple(round(a + (b - a) * t) for a, b in zip((40, 58, 104), (10, 16, 40)))
        gd.line([(0, y), (N, y)], fill=c + (255,))
    sq = N // 16
    y0 = N - 2 * sq - int(N * 0.05)
    for row in range(2):
        for col in range(16):
            if (row + col) % 2 == 0:
                gd.rectangle((col * sq, y0 + row * sq, (col + 1) * sq - 1, y0 + (row + 1) * sq - 1),
                             fill=(225, 228, 236, 255))
    bg = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    bg.paste(grad, (0, 0), mask)
    rim = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle((4, 4, N - 5, N - 5), radius=r, outline=(255, 255, 255, 70),
                                          width=int(N * 0.012))
    return Image.alpha_composite(bg, rim)


def draw_master(stroke_px):
    s = s_mask()
    out = tile()
    # Drop shadow, then a dark outline (wider for the small sizes), then the livery inside the S.
    shadow = s.filter(ImageFilter.MaxFilter(stroke_px | 1)).filter(ImageFilter.GaussianBlur(N * 0.015))
    sh = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    sh.paste((0, 0, 0, 160), (int(N * 0.012), int(N * 0.02)), shadow)
    out = Image.alpha_composite(out, sh)
    outline = s.filter(ImageFilter.MaxFilter(stroke_px | 1))
    ol = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ol.paste(INK, (0, 0), outline)
    out = Image.alpha_composite(out, ol)
    body = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    body.paste(livery(), (0, 0), s)
    return Image.alpha_composite(out, body)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview")
    args = ap.parse_args()
    big = draw_master(stroke_px=int(N * 0.028))
    small = draw_master(stroke_px=int(N * 0.05))
    images = []
    for s in SIZES:
        im = (big if s >= 48 else small).resize((s, s), Image.LANCZOS)
        if s <= 32:
            im = im.filter(ImageFilter.UnsharpMask(radius=1, percent=50, threshold=2))
        images.append(im)
    images[0].save(OUT, format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[1:])
    print(f"wrote {OUT} ({os.path.getsize(OUT)} bytes, sizes {SIZES})")
    if args.preview:
        sheet = Image.new("RGBA", (sum(SIZES) + 16 * (len(SIZES) + 1), 272), (40, 40, 44, 255))
        x = 16
        for im in images:
            sheet.paste(im, (x, 8), im)
            x += im.width + 16
        sheet.save(args.preview)
        print(f"preview {args.preview}")


if __name__ == "__main__":
    main()
