#!/usr/bin/env python3
"""Render the JSON from scene_dump into PNGs (one per scene) at the real pixel size.

    python3 tools/render_scene.py scene.json out_prefix

Rectangles and sprite fallbacks are drawn filled; sprites that would be game textures are outlined in cyan and
labelled; text is drawn with PIL's default font (the game's font will differ) inside its estimated bounding box,
which is outlined in yellow, so overflow shows up as text or boxes crossing the panel edge or the screen edge.
"""
import json
import sys
from PIL import Image, ImageDraw, ImageFont

data = json.load(open(sys.argv[1]))
W, H = data["screen"]
k = H / 1080.0  # design px -> real px (the layout is height-based)
prefix = sys.argv[2]

try:
    font_for = lambda px: ImageFont.load_default(size=max(8, int(px)))
except TypeError:  # old Pillow
    font_for = lambda px: ImageFont.load_default()

for name in ("main", "settings"):
    img = Image.new("RGBA", (W, H), (70, 90, 70, 255))  # stand-in for the game picture
    d = ImageDraw.Draw(img, "RGBA")
    for p in data[name] + data["notice"]:
        l, t, w, h = p["l"] * k, p["t"] * k, p["w"] * k, p["h"] * k
        if p["kind"] == "rect":
            d.rectangle([l, t, l + w, t + h], fill=tuple(p["rgba"]))
        elif p["kind"] == "sprite":
            fb = p["fallback"]
            if fb[3] > 0:
                d.rectangle([l, t, l + w, t + h], fill=tuple(fb))
            d.rectangle([l, t, l + w, t + h], outline=(0, 255, 255, 160), width=1)
        else:
            px = p["scale"] * 64 * k * 0.62  # glyph em size guess; the estimate box below is the conservative one
            d.text((l, t), p["text"], fill=tuple(p["rgba"]), font=font_for(px))
            d.rectangle([l, t, l + w, t + h], outline=(255, 255, 0, 200), width=1)
    d.rectangle([0, 0, W - 1, H - 1], outline=(255, 0, 0, 255), width=3)  # screen edge
    out = f"{prefix}-{name}.png"
    img.convert("RGB").save(out)
    print("wrote", out, f"{W}x{H}")
