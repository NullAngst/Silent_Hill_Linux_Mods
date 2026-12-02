#!/usr/bin/env python3
"""Draws sh3_linux's pad button icons: thin white outlines on transparent,
64 x 64 cells in a 512 x 512 atlas. Our own art, made from shapes and the
DejaVu Sans Bold font (free license), with no console makers' logos.

Rows 0 to 2 hold the Xbox-style set, rows 4 to 6 the PlayStation-style set,
each in this order (the same as LayoutButton in the code):
A B X Y LB RB Back Start | LS RS LT RT Up Down Left Right | LeftStick RightStick

Writes button_icons.png (to look at) and button_icons.a8 (512 * 512 alpha
bytes, what the plugin embeds). Needs Pillow:  python3 make_button_icons.py
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

CELL = 64
SCALE = 4                       # draw at 4x, then shrink for smooth edges
C = CELL * SCALE
LINE = 3 * SCALE
HERE = os.path.dirname(os.path.abspath(__file__))
FONT_PATHS = [
    '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',
    '/usr/share/fonts/TTF/DejaVuSans-Bold.ttf',
    '/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf',
]


def font(size):
    for p in FONT_PATHS:
        if os.path.exists(p):
            return ImageFont.truetype(p, size * SCALE)
    sys.exit('DejaVu Sans Bold not found; install fonts-dejavu (or whichever package has it)')


def cell():
    return Image.new('L', (C, C), 0)


def text(d, s, size, cx=C / 2, cy=C / 2):
    f = font(size)
    d.text((cx, cy), s, fill=255, font=f, anchor='mm')


def circle_button(label, size=26, inner=None):
    im = cell(); d = ImageDraw.Draw(im)
    m = 5 * SCALE
    d.ellipse([m, m, C - m, C - m], outline=255, width=LINE)
    if inner:
        inner(d)
    else:
        text(d, label, size)
    return im


def shoulder(label, trigger=False):
    im = cell(); d = ImageDraw.Draw(im)
    if trigger:
        # a trigger: rounded top, square bottom
        d.rounded_rectangle([6 * SCALE, 10 * SCALE, C - 6 * SCALE, C - 10 * SCALE], radius=14 * SCALE, outline=255, width=LINE)
    else:
        d.rounded_rectangle([4 * SCALE, 16 * SCALE, C - 4 * SCALE, C - 16 * SCALE], radius=8 * SCALE, outline=255, width=LINE)
    text(d, label, 20 if len(label) > 1 else 24)
    return im


def pill(inner):
    im = cell(); d = ImageDraw.Draw(im)
    d.rounded_rectangle([5 * SCALE, 18 * SCALE, C - 5 * SCALE, C - 18 * SCALE], radius=14 * SCALE, outline=255, width=LINE)
    inner(d)
    return im


def stick(label):
    im = cell(); d = ImageDraw.Draw(im)
    m = 5 * SCALE
    d.ellipse([m, m, C - m, C - m], outline=255, width=LINE)
    m2 = 13 * SCALE
    d.ellipse([m2, m2, C - m2, C - m2], outline=255, width=LINE)
    if label:
        text(d, label, 15)
    return im


def dpad(direction):
    im = cell(); d = ImageDraw.Draw(im)
    a, b = 22 * SCALE, 42 * SCALE      # arm width edges
    e = 6 * SCALE                       # outer edge
    pts = [(a, e), (b, e), (b, a), (C - e, a), (C - e, b), (b, b), (b, C - e), (a, C - e), (a, b), (e, b), (e, a), (a, a)]
    d.line(pts + [pts[0]], fill=255, width=LINE, joint='curve')
    # fill the pressed arm
    arms = {
        'up': [a, e, b, a], 'down': [a, b, b, C - e],
        'left': [e, a, a, b], 'right': [b, a, C - e, b],
    }
    x0, y0, x1, y1 = arms[direction]
    d.rectangle([x0, y0, x1, y1], fill=255)
    return im


def lines_icon(d):          # Start / Menu: three lines
    for i in (-1, 0, 1):
        y = C / 2 + i * 6 * SCALE
        d.line([C / 2 - 9 * SCALE, y, C / 2 + 9 * SCALE, y], fill=255, width=2 * SCALE)


def view_icon(d):           # Back / View: two overlapping squares
    s = 9 * SCALE
    d.rectangle([C / 2 - s, C / 2 - s + 3 * SCALE, C / 2 + 2 * SCALE, C / 2 + s - 3 * SCALE + 2 * SCALE], outline=255, width=2 * SCALE)
    d.rectangle([C / 2 - 2 * SCALE, C / 2 - s, C / 2 + s, C / 2 + s - 6 * SCALE], outline=255, width=2 * SCALE)


def select_icon(d):         # Select: a small filled bar
    d.rounded_rectangle([C / 2 - 8 * SCALE, C / 2 - 3 * SCALE, C / 2 + 8 * SCALE, C / 2 + 3 * SCALE], radius=3 * SCALE, fill=255)


def start_icon(d):          # Start: a small triangle
    s = 7 * SCALE
    d.polygon([(C / 2 - s * 0.7, C / 2 - s), (C / 2 + s, C / 2), (C / 2 - s * 0.7, C / 2 + s)], fill=255)


def cross(d):
    s = 11 * SCALE
    d.line([C / 2 - s, C / 2 - s, C / 2 + s, C / 2 + s], fill=255, width=LINE)
    d.line([C / 2 - s, C / 2 + s, C / 2 + s, C / 2 - s], fill=255, width=LINE)


def ring(d):
    s = 11 * SCALE
    d.ellipse([C / 2 - s, C / 2 - s, C / 2 + s, C / 2 + s], outline=255, width=LINE)


def square(d):
    s = 10 * SCALE
    d.rectangle([C / 2 - s, C / 2 - s, C / 2 + s, C / 2 + s], outline=255, width=LINE)


def triangle(d):
    s = 12 * SCALE
    h = s * math.sqrt(3) / 2
    pts = [(C / 2, C / 2 - h * 0.9), (C / 2 + s, C / 2 + h * 0.75), (C / 2 - s, C / 2 + h * 0.75)]
    d.line(pts + [pts[0]], fill=255, width=LINE, joint='curve')


def xbox():
    return [
        circle_button('A'), circle_button('B'), circle_button('X'), circle_button('Y'),
        shoulder('LB'), shoulder('RB'), pill(view_icon), pill(lines_icon),
        stick('LS'), stick('RS'), shoulder('LT', True), shoulder('RT', True),
        dpad('up'), dpad('down'), dpad('left'), dpad('right'),
        stick(''), stick(''),
    ]


def playstation():
    return [
        circle_button('', inner=cross), circle_button('', inner=ring), circle_button('', inner=square), circle_button('', inner=triangle),
        shoulder('L1'), shoulder('R1'), pill(select_icon), pill(start_icon),
        stick('L3'), stick('R3'), shoulder('L2', True), shoulder('R2', True),
        dpad('up'), dpad('down'), dpad('left'), dpad('right'),
        stick(''), stick(''),
    ]


def main():
    atlas = Image.new('L', (512, 512), 0)
    for family, icons in ((0, xbox()), (1, playstation())):
        for i, icon in enumerate(icons):
            small = icon.resize((CELL, CELL), Image.LANCZOS)
            x, y = (i % 8) * CELL, (family * 4 + i // 8) * CELL
            atlas.paste(small, (x, y))
    rgba = Image.merge('RGBA', (Image.new('L', atlas.size, 255),) * 3 + (atlas,))
    rgba.save(os.path.join(HERE, 'button_icons.png'))
    with open(os.path.join(HERE, 'button_icons.a8'), 'wb') as f:
        f.write(atlas.tobytes())
    print('wrote button_icons.png and button_icons.a8')


if __name__ == '__main__':
    main()
