# SPDX-License-Identifier: GPL-2.0-or-later
"""The Palm launcher's icons, made from Season of the Sakura's own Windows icon
(src/palm/app/art/SAKU.ICO: Reiko, JAST's; see CREDITS.md).

    python tools/palm/palm_icon.py [ICON.ICO]     -> build/palm/res/icon_*.bmp and icon.rcp

The icon's 32 x 32 image (its 48 x 48 one is the same picture, smaller, in a white border) is
drawn square as it is, its white background and all, scaled smoothly to the launcher's sizes:
large 22 high in a 32 x 22 icon (44 in 64 x 44 at double density, the TX's), small 9 in 15 x 9
(18 in 30 x 18).  Each in 1-bit, 8-bit (web-safe colours, all in the Palm's palette) and 16-bit.
The square is opaque; only the sides of the icon are transparent, marked in magenta, a colour
the picture doesn't use.  (White was the mark at first: the 16-bit bitmaps are 5-6-5, where the
picture's near-white became white, so the launcher's wallpaper showed through Reiko.)
tools/palm/palm_build.sh runs this; the Makefile adds icon.rcp.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = ROOT / "build" / "palm" / "res"
SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "src" / "palm" / "app" / "art" / "SAKU.ICO"
SIZES = (("lg", 32, 22), ("lg2", 64, 44), ("sm", 15, 9), ("sm2", 30, 18))   # name, width, height
KEY = (255, 0, 255)                     # the transparent colour
KEY_IDX = 5 * 36 + 0 * 6 + 5            # (it in the web-safe cube)


def source():
    im = Image.open(SRC)
    sizes = im.ico.sizes()
    want = (32, 32) if (32, 32) in sizes else max(sizes)
    return im.ico.getimage(want).convert("RGB")


def icon(src, w, h):
    """-> RGB [h, w, 3] (0-1) and mask [h, w]: the picture h x h in the middle."""
    pic = np.asarray(src.resize((h, h), Image.LANCZOS if h > src.height else Image.BOX), float) / 255
    img = np.ones((h, w, 3))
    mask = np.zeros((h, w), bool)
    x = (w - h) // 2
    img[:, x:x + h] = np.clip(pic, 0, 1)
    mask[:, x:x + h] = True
    return img, mask


def websafe(img, mask):
    """-> palette indices into the 6x6x6 cube (ordered dither); KEY_IDX only outside the picture."""
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - 0.5
    h, w, _ = img.shape
    th = np.tile(bayer, (h // 4 + 1, w // 4 + 1))[:h, :w]
    q = np.clip(np.floor(img * 5 + 0.5 + th[..., None] * 0.9), 0, 5).astype(int)
    idx = q[..., 0] * 36 + q[..., 1] * 6 + q[..., 2]
    idx[mask & (idx == KEY_IDX)] = KEY_IDX - 1
    idx[~mask] = KEY_IDX
    return idx


def save_all(name, img, mask):
    pal = [(r * 51, g * 51, b * 51) for r in range(6) for g in range(6) for b in range(6)]
    flat = sum((list(c) for c in pal), []) + [0] * (768 - 3 * len(pal))
    p8 = Image.fromarray(websafe(img, mask).astype(np.uint8), "P")
    p8.putpalette(flat)
    p8.save(OUT / f"icon_{name}_8.bmp")
    lum = img @ np.array([0.3, 0.59, 0.11])
    one = np.where(mask & (lum < 0.55), 0, 255).astype(np.uint8)
    Image.fromarray(one).convert("1").save(OUT / f"icon_{name}_1.bmp")
    rgb = (img * 255 + 0.5).astype(np.uint8)
    rgb[mask & (rgb[..., 0] >= 248) & (rgb[..., 1] < 4) & (rgb[..., 2] >= 248)] = (240, 0, 240)   # (none: safe)
    rgb[~mask] = KEY
    Image.fromarray(rgb, "RGB").save(OUT / f"icon_{name}_16.bmp")


def family(kind, a, b):
    t = "TRANSPARENT %d %d %d" % KEY
    lines = [kind, "BEGIN"]
    for n, dens in ((a, ""), (b, " DENSITY 2")):
        lines += [f'\tBITMAP "icon_{n}_1.bmp" BPP 1{dens}',
                  f'\tBITMAP "icon_{n}_8.bmp" BPP 8 {t}{dens}',
                  f'\tBITMAP "icon_{n}_16.bmp" BPP 16 {t}{dens}']
    return lines + ["END", ""]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    rcp = OUT / "icon.rcp"
    for f in OUT.glob("icon_*.bmp"):
        f.unlink()
    if not SRC.is_file():
        sys.exit("icon: %s not found" % SRC)
    src = source()
    for name, w, h in SIZES:
        save_all(name, *icon(src, w, h))
    rcp.write_text("\n".join(["// The launcher's icons (tools/palm/palm_icon.py, from %s)" % SRC.name]
                             + family("ICONFAMILYEX", "lg", "lg2")
                             + family("SMALLICONFAMILYEX", "sm", "sm2")))
    print("icon: build/palm/res/icon_*.bmp from %s" % SRC.name)


if __name__ == "__main__":
    main()
