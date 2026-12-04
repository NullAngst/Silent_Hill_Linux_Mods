#!/usr/bin/env python3
"""Draws the README banners: one per game and one for the repo. Our own art: the fonts are Anton
and Cardo (both SIL Open Font License, from Google Fonts) and the wear, the
scratches and the web are drawn here with random noise. No logo is copied.

Writes banner.png in Silent_Hill_2_EE/art, Silent_Hill_3/art, Silent_Hill_4/art
and art/ (the repo's own), and SHLM-Manager's icon, gui/shlm-manager.png.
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


def chain(size, rng, y0, y1, link=46):
    """A door chain: oval links, alternately face-on and edge-on, from (0, y0) to (w, y1)."""
    w, h = size
    im = Image.new('L', size, 0)
    d = ImageDraw.Draw(im)
    length = ((w ** 2) + (y1 - y0) ** 2) ** 0.5
    n = int(length / (link * 0.78)) + 2
    for i in range(n):
        t = i / (n - 1)
        x = t * w
        y = y0 + (y1 - y0) * t + 10 * np.sin(t * np.pi)    # a slight sag
        if i % 2 == 0:
            box = (x - link / 2, y - link * 0.32, x + link / 2, y + link * 0.32)
            d.ellipse(box, outline=255, width=7)
        else:
            d.line([(x - link / 2, y), (x + link / 2, y)], fill=255, width=9)
    return im


def stains(size, rng, count=16):
    """Rust and old blood seeping down a wall from the top edge, in thin uneven runs."""
    w, h = size
    im = Image.new('L', size, 0)
    d = ImageDraw.Draw(im)
    for _ in range(count):
        cx = rng.integers(0, w)
        r = rng.integers(40, 120)
        d.ellipse((cx - r, -r * 0.5, cx + r, r * 0.35), fill=int(rng.integers(70, 140)))
        for _ in range(rng.integers(3, 8)):
            x = cx + rng.integers(-r, r)
            y1 = rng.integers(int(h * 0.2), h)
            d.line([(x, 0), (x + rng.integers(-4, 5), y1)], fill=int(rng.integers(60, 150)), width=int(rng.integers(2, 7)))
            d.ellipse((x - 4, y1 - 4, x + 4, y1 + 6), fill=int(rng.integers(60, 150)))
    noise = Image.fromarray((rng.random((h, w)) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3))
    return ImageChops.multiply(im.filter(ImageFilter.GaussianBlur(5)), noise.point(lambda v: min(255, v * 2)))


def banner_sh4():
    rng = np.random.default_rng(4)
    canvas = Image.new('RGB', (W, H), (8, 6, 6))
    # the wall: rust stains behind everything
    rust = stains((W, H), rng)
    canvas.paste(Image.new('RGB', (W, H), (104, 32, 18)), (0, 0), rust)
    # a door chain hanging low across the wall, between the title and the line below it
    links = chain((W, H), rng, int(H * 0.64), int(H * 0.60), link=54)
    links = wear(links, rng, 0.35)
    canvas.paste(Image.new('RGB', (W, H), (58, 56, 52)), (0, 0), links)
    title = text_mask('SILENT HILL 4', font('Anton-Regular.ttf', 170), spacing=18)
    title = wear(title, rng, 0.5)
    place(canvas, title, (222, 218, 208), W / 2, H * 0.40)
    sub = text_mask('LINUX FRIENDLY', font('Anton-Regular.ttf', 72), spacing=14)
    sub = wear(sub, rng, 0.15)
    place(canvas, sub, (168, 44, 30), W / 2, H * 0.80)
    return canvas


def fog(size, rng):
    """Silent Hill's fog: layered soft noise, lighter in the middle, dark at the edges."""
    w, h = size
    out = np.zeros((h, w), np.float32)
    for scale, weight in ((24, 0.5), (8, 0.3), (3, 0.2)):
        small = rng.random((h // scale + 2, w // scale + 2)).astype(np.float32)
        layer = Image.fromarray((small * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
        out += np.asarray(layer.filter(ImageFilter.GaussianBlur(scale)), np.float32) / 255 * weight
    yy, xx = np.mgrid[0:h, 0:w]
    vignette = 1 - (((xx - w / 2) / (w / 2)) ** 2 * 0.55 + ((yy - h / 2) / (h / 2)) ** 2 * 0.45)
    out = np.clip(out * 0.55 + vignette * 0.55, 0, 1)
    return Image.fromarray((out * 200 + 20).astype(np.uint8))


def banner_repo():
    rng = np.random.default_rng(1)
    grey = fog((W, H), rng)
    canvas = Image.merge('RGB', (grey, grey, grey.point(lambda v: min(255, v + 6))))
    title = text_mask('SILENT HILL', font('Anton-Regular.ttf', 190), spacing=22)
    title = wear(title, rng, 0.5)
    place(canvas, title, (24, 22, 22), W / 2, H * 0.40)
    sub = text_mask('LINUX FRIENDLY MODS FOR 2, 3 AND 4', font('Anton-Regular.ttf', 58), spacing=10)
    sub = wear(sub, rng, 0.12)
    place(canvas, sub, (120, 18, 16), W / 2, H * 0.82)
    # a thin veil of fog over the letters, so they sit in it
    veil = fog((W, H), np.random.default_rng(11)).point(lambda v: int(max(0, v - 120) * 0.6))
    canvas.paste(Image.new('RGB', (W, H), (210, 210, 214)), (0, 0), veil)
    return canvas


def icon_manager(size=256):
    """SHLM-Manager's icon: "SH" in rust on wet concrete, worn like the banners."""
    rng = np.random.default_rng(7)
    grey = fog((size, size), rng).point(lambda v: int(v * 0.32))
    canvas = Image.merge('RGB', (grey, grey, grey))
    letters = text_mask('SH', font('Anton-Regular.ttf', int(size * 0.62)), spacing=int(size * 0.03))
    letters = wear(letters, rng, 0.25)
    place(canvas, letters, (168, 44, 30), size / 2, size * 0.46)
    small = text_mask('LINUX MODS', font('Anton-Regular.ttf', int(size * 0.12)), spacing=int(size * 0.012))
    place(canvas, small, (200, 196, 188), size / 2, size * 0.84)
    # a rust frame
    d = ImageDraw.Draw(canvas)
    edge = max(2, size // 40)
    d.rectangle([edge // 2, edge // 2, size - 1 - edge // 2, size - 1 - edge // 2], outline=(120, 30, 22), width=edge)
    return canvas


def main():
    root = os.path.dirname(HERE)
    icon_manager().save(os.path.join(root, 'gui', 'shlm-manager.png'), optimize=True)
    print('wrote', os.path.join('gui', 'shlm-manager.png'))
    for folder, make in (('Silent_Hill_3', banner_sh3), ('Silent_Hill_2_EE', banner_sh2), ('Silent_Hill_4', banner_sh4),
                         ('', banner_repo)):
        out = os.path.join(root, folder, 'art')
        os.makedirs(out, exist_ok=True)
        make().save(os.path.join(out, 'banner.png'), optimize=True)
        print('wrote', os.path.join(folder, 'art', 'banner.png'))


if __name__ == '__main__':
    random.seed(0)
    main()
