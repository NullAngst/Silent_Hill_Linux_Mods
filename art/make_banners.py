#!/usr/bin/env python3
"""Draws the README banners for both mods. Our own art: the fonts are Anton
and Cardo (both SIL Open Font License, from Google Fonts) and the wear, the
scratches and the web are drawn here with random noise. No logo is copied.

Writes ../Silent_Hill_3/art/banner.png and ../Silent_Hill_2_EE/art/banner.png.
Needs Pillow and numpy, and the two fonts; pass their folder if they are not
where Debian/Ubuntu's fonts-google packages put them:
    python3 make_banners.py [font folder]
"""
import os
import random
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = sys.argv[1] if len(sys.argv) > 1 else '/usr/share/fonts/truetype/google-fonts/ofl'
W, H = 1600, 420


def font(name, size):
    for root, _, files in os.walk(FONTS):
        if name in files:
            return ImageFont.truetype(os.path.join(root, name), size)
    sys.exit(f'{name} not found under {FONTS}; get it from fonts.google.com or pass its folder')


def text_mask(s, f, spacing=0):
    """White text on black, letter by letter so the spacing can be widened."""
    widths = [f.getbbox(c)[2] - f.getbbox(c)[0] if c != ' ' else f.size * 0.3 for c in s]
    total = int(sum(widths) + spacing * (len(s) - 1)) + 20
    asc, desc = f.getmetrics()
    im = Image.new('L', (total, asc + desc + 20), 0)
    d = ImageDraw.Draw(im)
    x = 10
    for c, w in zip(s, widths):
        if c != ' ':
            d.text((x - f.getbbox(c)[0], 10), c, font=f, fill=255)
        x += w + spacing
    return im.crop(im.getbbox())


def wear(mask, rng, amount=0.5):
    """Eats into the letters: vertical scratches, speckle and torn horizontal streaks."""
    a = np.asarray(mask).astype(np.float32) / 255
    h, w = a.shape
    # worn patches: blurred noise, thresholded into soft-edged holes
    noise = Image.fromarray((rng.random((h, w)) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.2))
    n = np.asarray(noise).astype(np.float32) / 255
    cut = np.quantile(n, 0.18 * amount)
    a *= np.clip((n - cut) * 80, 0, 1)
    # fine grit
    a *= (rng.random((h, w)) > 0.06 * amount).astype(np.float32)
    # vertical scratches
    for _ in range(int(w * 0.05 * amount)):
        x = rng.integers(0, w)
        y0 = rng.integers(0, h)
        a[y0:y0 + rng.integers(h // 6, h), x:x + rng.integers(1, 3)] *= 0.0
    # torn streaks: a few rows shifted sideways, the way a damaged film frame tears
    for _ in range(int(6 * amount) + 2):
        y = rng.integers(0, h - 4)
        t = rng.integers(2, 6)
        a[y:y + t] = np.roll(a[y:y + t], rng.integers(-14, 15), axis=1)
    out = Image.fromarray((a * 255).astype(np.uint8))
    return out.filter(ImageFilter.GaussianBlur(0.6))


def streaks(size, rng, rows, colour_mask=None):
    """Thin horizontal lines poking out at both ends of a line of text."""
    im = Image.new('L', size, 0)
    d = ImageDraw.Draw(im)
    w, h = size
    for _ in range(rows):
        y = rng.integers(int(h * 0.15), int(h * 0.85))
        x0 = rng.integers(-40, 60)
        x1 = rng.integers(w - 60, w + 40)
        d.line([(x0, y), (x1, y)], fill=int(rng.integers(120, 220)), width=int(rng.integers(1, 3)))
    return im


def place(canvas, mask, colour, cx, cy):
    layer = Image.new('RGB', mask.size, colour)
    canvas.paste(layer, (int(cx - mask.size[0] / 2), int(cy - mask.size[1] / 2)), mask)


def banner_sh3():
    rng = np.random.default_rng(3)
    canvas = Image.new('RGB', (W, H), (0, 0, 0))
    title = text_mask('SILENT HILL 3', font('Anton-Regular.ttf', 170), spacing=18)
    title = wear(title, rng, 0.55)
    sub = text_mask('LINUX FRIENDLY', font('Anton-Regular.ttf', 72), spacing=14)
    sub = wear(sub, rng, 0.15)
    # streaks only where they cross the letters' line, kept faint
    st = streaks((title.size[0] + 120, title.size[1]), rng, 5)
    title_full = Image.new('L', st.size, 0)
    title_full.paste(title, (60, 0))
    title_full = ImageChops.lighter(title_full, st.point(lambda v: v // 3))
    place(canvas, title_full, (236, 232, 224), W / 2, H * 0.40)
    place(canvas, sub, (236, 232, 224), W / 2, H * 0.80)
    return canvas


def web(size, rng, strands=34):
    """A loose web of thin sagging strands between nearby points."""
    w, h = size
    im = Image.new('L', size, 0)
    d = ImageDraw.Draw(im)
    # strands hang between points along the tops of the letters and a few lower down
    anchors = [(int(x), int(rng.integers(int(h * 0.12), int(h * 0.3)))) for x in np.linspace(40, w - 40, 14)]
    anchors += [(int(x), int(rng.integers(int(h * 0.55), int(h * 0.85)))) for x in np.linspace(80, w - 80, 8)]
    for _ in range(strands):
        a = anchors[rng.integers(0, len(anchors))]
        near = sorted(anchors, key=lambda p: (p[0] - a[0]) ** 2 + (p[1] - a[1]) ** 2)[1:4]
        b = near[rng.integers(0, len(near))]
        sag = 0.12 * abs(b[0] - a[0]) + rng.integers(2, 12)
        mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2 + sag)
        pts = []
        for t in np.linspace(0, 1, 20):
            x = (1 - t) ** 2 * a[0] + 2 * (1 - t) * t * mid[0] + t ** 2 * b[0]
            y = (1 - t) ** 2 * a[1] + 2 * (1 - t) * t * mid[1] + t ** 2 * b[1]
            pts.append((x, y))
        d.line(pts, fill=int(rng.integers(140, 255)), width=1)
    return im


def banner_sh2():
    rng = np.random.default_rng(2)
    canvas = Image.new('RGB', (W, H), (0, 0, 0))
    title = text_mask('SILENT HILL 2', font('Anton-Regular.ttf', 170), spacing=16)
    title = wear(title, rng, 0.45)
    full = Image.new('L', (title.size[0] + 80, title.size[1] + 40), 0)
    full.paste(title, (40, 20))
    strands = web(full.size, rng)
    full = ImageChops.lighter(full, strands.point(lambda v: int(v * 0.8)))
    place(canvas, full, (178, 12, 16), W / 2, H * 0.40)
    sub = text_mask('LINUX FRIENDLY', font('Cardo-Bold.ttf', 70), spacing=6)
    place(canvas, sub, (240, 236, 230), W / 2, H * 0.82)
    return canvas


def main():
    root = os.path.dirname(HERE)
    for folder, make in (('Silent_Hill_3', banner_sh3), ('Silent_Hill_2_EE', banner_sh2)):
        out = os.path.join(root, folder, 'art')
        os.makedirs(out, exist_ok=True)
        make().save(os.path.join(out, 'banner.png'), optimize=True)
        print('wrote', os.path.join(folder, 'art', 'banner.png'))


if __name__ == '__main__':
    random.seed(0)
    main()
