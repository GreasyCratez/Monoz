#!/usr/bin/env python3
"""Monoz's Sounds mode tile (270 x 110) and Track Edit icon (64 x 64), in the panel's own colours.

    python tools/make_tile.py        writes browser_images/soundsmode.png and trackedit.png

The tile is a slice of the SYNTH page (docs/skin-preview, so run make_skin.py first), dimmed, with the name big,
bold and centred. The icon is a circle in the same olive with a white arrow pointing right, like the MPC's own.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
sys.path.insert(0, os.path.join(SDK, "tools"))
import skin_art  # noqa: E402
S = 4
OLIVE, DEEP, CREAM, RED = (0x3b, 0x41, 0x30), (0x1e, 0x22, 0x18), (0xf3, 0xee, 0xdc), (0xff, 0x52, 0x36)


def main():
    out = os.path.join(PROJ, "browser_images")
    os.makedirs(out, exist_ok=True)
    W, H = 270 * S, 110 * S
    page = Image.open(os.path.join(PROJ, "docs", "skin-preview", "1 SYNTH.png")).convert("RGB")
    x, y, w = 660, 196, 560                     # mixer + filter knobs
    tile = page.crop((x, y, x + w, y + int(w * 110 / 270))).resize((W, H), Image.LANCZOS)
    tile = tile.filter(ImageFilter.GaussianBlur(1.2 * S))
    tile = Image.blend(tile, Image.new("RGB", (W, H), DEEP), 0.42)
    f = ImageFont.truetype(os.path.join(HERE, "fonts", "TitilliumWeb-Bold.ttf"), 58 * S)
    text = "MONOZ"
    track = 0.14 * f.size
    tw = sum(f.getlength(c) for c in text) + track * (len(text) - 1)
    def letters(d, dx, dy, fill):
        cx = (W - tw) / 2 + dx
        for c in text:
            d.text((cx, H / 2 - 5 * S + dy), c, font=f, fill=fill, anchor="lm")
            cx += f.getlength(c) + track
    sh = Image.new("L", (W, H), 0)
    letters(ImageDraw.Draw(sh), 0, 3 * S, 230)
    sh = sh.filter(ImageFilter.GaussianBlur(4 * S))
    tile.paste((0, 0, 0), (0, 0), sh)
    d = ImageDraw.Draw(tile)
    letters(d, 0, 0, CREAM)
    d.line(((W - tw) / 2, H / 2 + 31 * S, (W + tw) / 2, H / 2 + 31 * S), fill=RED, width=3 * S)
    tile.resize((270, 110), Image.LANCZOS).save(os.path.join(out, "soundsmode.png"), optimize=True)

    n = 64 * S
    icon = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(icon)
    d.ellipse((S, S, n - S, n - S), fill=OLIVE, outline=CREAM, width=2 * S)
    d.arc((5 * S, 5 * S, n - 5 * S, n - 5 * S), 200, 320, fill=(0x6a, 0x72, 0x58), width=2 * S)
    icon = icon.resize((64, 64), Image.LANCZOS)
    icon.paste((255, 255, 255, 255), (0, 0), skin_art.arrow_mask(64))      # the SDK's own arrow shape
    icon.save(os.path.join(out, "trackedit.png"), optimize=True)
    print("tile: browser_images/soundsmode.png, trackedit.png")


if __name__ == "__main__":
    main()
