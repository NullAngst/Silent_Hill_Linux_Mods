#!/usr/bin/env python3
"""Draws the photo mode panel's font: printable ASCII (32 to 126) in DejaVu
Sans Mono Bold (free license), white on transparent, 16 columns of 32 x 48
cells in a 512 x 288 atlas, padded to 512 x 512. The 16 x 16 block in the
bottom right corner is solid, for drawing plain boxes and lines.

Writes photo_font.png (to look at) and photo_font.a8 (512 * 512 alpha bytes,
what the plugin embeds). Needs Pillow:  python3 make_photo_font.py
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

CW, CH = 32, 48
HERE = os.path.dirname(os.path.abspath(__file__))
PATHS = [
    '/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',
    '/usr/share/fonts/TTF/DejaVuSansMono-Bold.ttf',
    '/usr/share/fonts/dejavu/DejaVuSansMono-Bold.ttf',
]


def main():
    path = next((p for p in PATHS if os.path.exists(p)), None)
    if not path:
        sys.exit('DejaVu Sans Mono Bold not found; install fonts-dejavu (or whichever package has it)')
    font = ImageFont.truetype(path, 36)
    atlas = Image.new('L', (512, 512), 0)
    d = ImageDraw.Draw(atlas)
    for code in range(32, 127):
        i = code - 32
        x, y = (i % 16) * CW, (i // 16) * CH
        d.text((x + CW / 2, y + CH / 2), chr(code), fill=255, font=font, anchor='mm')
    d.rectangle((496, 496, 511, 511), fill=255)
    rgba = Image.merge('RGBA', (Image.new('L', atlas.size, 255),) * 3 + (atlas,))
    rgba.save(os.path.join(HERE, 'photo_font.png'))
    with open(os.path.join(HERE, 'photo_font.a8'), 'wb') as f:
        f.write(atlas.tobytes())
    print('wrote photo_font.png and photo_font.a8')


if __name__ == '__main__':
    main()
