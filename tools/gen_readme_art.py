#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Render the README and site captures from the firmware host renderer.
# Build and run tools/readme_shots.c as documented in DEVELOPING.md.
import pathlib
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "readme"
FONT = ROOT / "assets/fonts/InterTight[wght].ttf"
FRAME = (235, 232, 221)
INK = (34, 37, 34)
SHOTS = [("splash", "Splash"), ("osc", "OSC"), ("mix", "MIX"), ("filter", "Filter"),
         ("fx", "FX"), ("preset", "Preset 00"), ("arp", "ARP"), ("seq", "SEQ")]


def spaced(draw, cx, y, text, f, fill, track):
    """text with letter spacing, centred on cx, baseline y"""
    widths = [draw.textlength(ch, font=f) for ch in text]
    x = cx - (sum(widths) + track * (len(text) - 1)) / 2
    for ch, w in zip(text, widths):
        draw.text((x, y), ch, font=f, fill=fill, anchor="ls")
        x += w + track


def screen(src, name, label, scale=2):
    """one screen in its own picture: an ivory rounded frame (transparent corners) with the name under the screen"""
    pad, cap = 12, 58
    sw = 240 * scale
    im = Image.new("RGBA", (sw + 2 * pad, sw + pad + cap), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, im.width - 1, im.height - 1), 16, fill=FRAME + (255,))
    im.paste(Image.open(src / f"shot_{name}.ppm").convert("RGB").resize((sw, sw), Image.NEAREST), (pad, pad))
    label_font = ImageFont.truetype(FONT, 28)
    label_font.set_variation_by_name("Bold")
    spaced(d, im.width / 2, pad + sw + 42, label.upper(), label_font, INK, 4)
    return im


def main(src):
    OUT.mkdir(parents=True, exist_ok=True)
    for name, label in SHOTS:
        screen(pathlib.Path(src), name, label).save(OUT / f"screen-{name}.png", optimize=True)
    site = ROOT / "assets/site"
    manual = ROOT / "docs/manual/img"
    for source in sorted(pathlib.Path(src).glob("shot_*.ppm")):
        name = source.stem.removeprefix("shot_")
        screenshot = Image.open(source).resize((960, 960), Image.Resampling.NEAREST)
        site_image = site / f"{'filt' if name == 'filter' else name}.webp"
        manual_image = manual / f"fm1-{name}.webp"
        for path in (site_image, manual_image):
            if path.exists():
                screenshot.save(path, format="WEBP", lossless=True)
    print("wrote", ", ".join(sorted(p.name for p in OUT.iterdir())))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
