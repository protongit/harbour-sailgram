#!/usr/bin/env python3
"""Generate the Sailfish-style launcher icons from icon-source.png.

The source is the white Telegram paper plane on a transparent canvas. The
result is a rounded-square Sailfish tile with a blue gradient, a soft gloss,
an inner rim and a subtle shadow under the glyph.
"""
from PIL import Image, ImageDraw, ImageFilter
import numpy as np
import os

S = 1024
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "icon-source.png")

top = np.array([54, 190, 245], dtype=float)
bottom = np.array([10, 73, 112], dtype=float)
x = np.linspace(0, 1, S)[None, :]
y = np.linspace(0, 1, S)[:, None]
t = np.clip(x * 0.45 + y * 0.55, 0, 1)
grad = (top[None, None, :] * (1 - t[..., None])
        + bottom[None, None, :] * t[..., None]).astype(np.uint8)
img = Image.fromarray(grad, "RGB").convert("RGBA")

radius = 240
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle([0, 0, S - 1, S - 1], radius=radius, fill=255)

highlight = Image.new("RGBA", (S, S), (0, 0, 0, 0))
hp = highlight.load()
cx, cy, rr = S * 0.28, S * 0.18, S * 0.78
for yy in range(S):
    for xx in range(S):
        d = ((xx - cx) ** 2 + (yy - cy) ** 2) ** 0.5
        a = max(0.0, 1.0 - d / rr)
        if a > 0:
            hp[xx, yy] = (255, 255, 255, int(70 * a * a))
img = Image.alpha_composite(img, highlight)

shade = Image.new("RGBA", (S, S), (0, 0, 0, 0))
sp = shade.load()
for yy in range(int(S * 0.55), S):
    a = int(45 * ((yy - S * 0.55) / (S * 0.45)))
    for xx in range(S):
        sp[xx, yy] = (0, 0, 0, a)
img = Image.alpha_composite(img, shade)
img.putalpha(mask)

rim = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(rim).rounded_rectangle([1, 1, S - 2, S - 2], radius=radius,
                                      outline=(255, 255, 255, 55), width=3)
img = Image.alpha_composite(img, Image.composite(rim, Image.new("RGBA", (S, S)), mask))

src = Image.open(SOURCE).convert("RGBA")
src = src.crop(src.getchannel("A").getbbox())
target = int(S * 0.54)
scale = target / max(src.size)
src = src.resize((max(1, int(src.width * scale)), max(1, int(src.height * scale))),
                 Image.LANCZOS)

shadow = Image.new("RGBA", src.size, (0, 0, 0, 0))
shadow.putalpha(src.getchannel("A").point(lambda v: int(v * 0.35)))
shadow = shadow.filter(ImageFilter.GaussianBlur(16))
px = (S - src.width) // 2
py = (S - src.height) // 2
img.alpha_composite(shadow, (px + 10, py + 18))
img.alpha_composite(src, (px, py))

for size, folder in [(86, "86x86"), (108, "108x108"), (128, "128x128"),
                     (172, "172x172"), (256, "256x256")]:
    out = os.path.join(ROOT, "icons", folder)
    os.makedirs(out, exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(os.path.join(out, "harbour-sailgram.png"))
print("Sailfish icons generated")
