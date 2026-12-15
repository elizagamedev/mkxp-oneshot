#!/usr/bin/env python3
"""Generate the Vita LiveArea images for the OneShot port.

Plain, original placeholder art (no game artwork): a dark night sky with
a warm glowing light and the title. The Vita requires 8-bit indexed PNGs.

Usage: make-livearea.py <output sce_sys directory>
"""

import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"
SKY_TOP = (14, 10, 26)
SKY_BOTTOM = (46, 30, 70)
GLOW = (255, 214, 120)


def sky(w, h):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(SKY_TOP[i] + (SKY_BOTTOM[i] - SKY_TOP[i]) * t) for i in range(3))
        for x in range(w):
            px[x, y] = c
    return img


def glow(img, cx, cy, r):
    """A warm light with a soft halo, added onto img"""
    halo = Image.new("RGB", img.size, (0, 0, 0))
    ImageDraw.Draw(halo).ellipse((cx - r * 2, cy - r * 2, cx + r * 2, cy + r * 2),
                                 fill=(90, 60, 20))
    out = ImageChops.add(img, halo.filter(ImageFilter.GaussianBlur(r)))
    ImageDraw.Draw(out).ellipse((cx - r, cy - r, cx + r, cy + r), fill=GLOW)
    return out


def title(img, text, size, cy, cx=None):
    """Draw text horizontally centred on cx (default: image centre)"""
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype(FONT, size)
    box = d.textbbox((0, 0), text, font=font)
    w = box[2] - box[0]
    if cx is None:
        cx = img.size[0] // 2
    d.text((cx - w // 2 - box[0], cy), text, font=font, fill=(240, 232, 250))
    return img


def save_indexed(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.convert("P", palette=Image.ADAPTIVE, colors=256).save(path, optimize=True)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = sys.argv[1]

    icon = glow(sky(128, 128), 64, 52, 16)
    icon = title(icon, "OneShot", 22, 88)
    save_indexed(icon, os.path.join(out, "icon0.png"))

    bg = glow(sky(840, 500), 420, 210, 46)
    save_indexed(bg, os.path.join(out, "livearea/contents/bg.png"))

    startup = glow(sky(280, 158), 46, 79, 18)
    startup = title(startup, "OneShot", 32, 58, cx=172)
    save_indexed(startup, os.path.join(out, "livearea/contents/startup.png"))


if __name__ == "__main__":
    main()
