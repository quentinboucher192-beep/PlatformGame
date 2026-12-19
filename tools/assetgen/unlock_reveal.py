"""Textures of the openings of worlds and levels (ui/screens/UnlockRevealScene.cpp, 2.174) and of the
hidden world's portal, seen only as a shadow in its dust on the campaign map (ui/screens/PlanetMapScene.cpp): sprites the scenes turn, scale and fade (never shapes
drawn by the code). Painted large then reduced (smooth edges). With assets/ui/events/{shooting_star,star,shockwave}.png.

    reveal/rays.png      sixteen soft beams around an empty centre, white (tinted by the world's colour)
    reveal/frame.png     the level's window: a bevelled frame, gems at its corners (9-slice, border 40)
    reveal/plate.png     the name's plate under the picture (9-slice, border 36)
    map/portal_ring.png  the portal: a ring of stone, eight spikes (drawn as a dark silhouette by the map)
    map/portal_dust.png  a puff of its dust cloud, turned around it

    python3 tools/assetgen/unlock_reveal.py
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
S = 2  # supersampling
rng = np.random.default_rng(0x5EA1)


def grid(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return x, y


def rgba(r, g, b, a):
    return np.dstack([np.clip(c, 0, 255) for c in (r, g, b, a)]).astype(np.uint8)


def save(img, rel, size):
    path = os.path.join(ROOT, "assets", "ui", rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img = img.resize(size, Image.LANCZOS)
    img.save(path, optimize=True)
    print("assets/ui/" + rel, img.size)


def rays():
    n = 512 * S
    c = n / 2
    x, y = grid(n, n)
    ang = np.arctan2(y - c, x - c)
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2) / c
    a = np.zeros_like(d)
    for i in range(16):
        mid = i * math.pi / 8
        width = 0.11 if i % 2 == 0 else 0.055
        da = np.abs((ang - mid + math.pi) % (2 * math.pi) - math.pi)
        a = np.maximum(a, np.clip(1 - da / width, 0, 1) ** 1.6 * (1.0 if i % 2 == 0 else 0.6))
    a *= np.clip((d - 0.12) / 0.25, 0, 1) * np.clip(1 - d, 0, 1) ** 1.2  # empty centre, soft end
    img = Image.fromarray(rgba(255 + 0 * a, 255 + 0 * a, 255 + 0 * a, a * 255), "RGBA").filter(ImageFilter.GaussianBlur(S * 2))
    save(img, "reveal/rays.png", (512, 512))


def bevel_box(w, h, border, rim, face, gems):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = border * 0.7
    d.rounded_rectangle([0, 0, w - 1, h - 1], radius=r, fill=rim[0])
    d.rounded_rectangle([S * 4, S * 4, w - 1 - S * 4, h - 1 - S * 4], radius=r * 0.85, fill=rim[1])
    d.rounded_rectangle([S * 9, S * 9, w - 1 - S * 9, h - 1 - S * 9], radius=r * 0.7, fill=rim[2])
    d.rounded_rectangle([border * 0.55, border * 0.55, w - 1 - border * 0.55, h - 1 - border * 0.55], radius=r * 0.5, fill=face)
    if gems:
        for cx, cy in ((border * 0.45, border * 0.45), (w - border * 0.45, border * 0.45), (border * 0.45, h - border * 0.45),
                       (w - border * 0.45, h - border * 0.45)):
            g = border * 0.32
            d.polygon([(cx, cy - g), (cx + g, cy), (cx, cy + g), (cx - g, cy)], fill=(255, 220, 120, 255))
            d.polygon([(cx, cy - g * 0.55), (cx + g * 0.55, cy), (cx, cy)], fill=(255, 250, 220, 255))
    return img.filter(ImageFilter.GaussianBlur(S * 0.5))


def frame():
    n, b = 160 * S, 40 * S
    img = bevel_box(n, n, b, [(40, 52, 92, 255), (150, 190, 255, 255), (30, 40, 74, 255)], (0, 0, 0, 0), True)
    save(img, "reveal/frame.png", (160, 160))


def plate():
    w, h, b = 240 * S, 96 * S, 36 * S
    img = bevel_box(w, h, b, [(30, 36, 64, 240), (255, 214, 120, 255), (24, 30, 56, 245)], (14, 18, 40, 235), False)
    save(img, "reveal/plate.png", (240, 96))


def portal_ring():
    n = 640 * S
    c = n / 2
    x, y = grid(n, n)
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2) / c
    ang = np.arctan2(y - c, x - c)
    ring = (d > 0.66) & (d < 0.86)
    # Stone blocks: twenty-four voussoirs with dark joints, lit from the top.
    block = (np.floor((ang + math.pi) / (2 * math.pi) * 24) % 2)
    joint = np.abs(((ang + math.pi) / (2 * math.pi) * 24) % 1 - 0.5) > 0.46
    light = np.clip(0.75 - (y - c) / n * 0.9, 0.35, 1.1)
    base = 70 + 14 * block
    r = np.where(joint, 22, base * light * 0.95)
    g = np.where(joint, 24, base * light * 0.92)
    b = np.where(joint, 40, (base + 26) * light)
    edge = (np.abs(d - 0.66) < 0.012) | (np.abs(d - 0.86) < 0.012)
    r, g, b = np.where(edge, 150, r), np.where(edge, 140, g), np.where(edge, 190, b)
    a = ring * 255.0
    img = Image.fromarray(rgba(r, g, b, a), "RGBA")
    dr = ImageDraw.Draw(img)
    # Rune slits glowing in the middle of each block.
    for i in range(24):
        t = (i + 0.5) / 24 * 2 * math.pi - math.pi
        px, py = c + math.cos(t) * c * 0.76, c + math.sin(t) * c * 0.76
        k = S * 7
        shape = i % 3
        if shape == 0:
            pts = [(px, py - k), (px + k * 0.6, py), (px, py + k), (px - k * 0.6, py)]
        elif shape == 1:
            pts = [(px - k * 0.7, py - k * 0.7), (px + k * 0.7, py - k * 0.7), (px, py + k)]
        else:
            pts = [(px - k * 0.2, py - k), (px + k * 0.2, py - k), (px + k * 0.2, py + k), (px - k * 0.2, py + k)]
        dr.polygon(pts, fill=(120, 240, 255, 255))
    # Eight crystal spikes pointing outward.
    for i in range(8):
        t = i * math.pi / 4 - math.pi / 2
        ux, uy = math.cos(t), math.sin(t)
        vx, vy = -uy, ux
        base_r, tip_r, wdt = c * 0.84, c * (0.99 if i % 2 == 0 else 0.95), c * 0.06
        bx, by = c + ux * base_r, c + uy * base_r
        tx, ty = c + ux * tip_r, c + uy * tip_r
        dr.polygon([(bx + vx * wdt, by + vy * wdt), (tx, ty), (bx - vx * wdt, by - vy * wdt)], fill=(150, 110, 255, 255))
        dr.polygon([(bx, by), (tx, ty), (bx - vx * wdt, by - vy * wdt)], fill=(210, 190, 255, 255))
    img = img.filter(ImageFilter.GaussianBlur(S * 0.6))
    # The runes' light spilling a little.
    glow = Image.fromarray(rgba(np.full_like(d, 90), np.full_like(d, 210), np.full_like(d, 255),
                                np.clip(1 - np.abs(d - 0.76) / 0.16, 0, 1) ** 3 * 70), "RGBA")
    img = Image.alpha_composite(glow, img)
    save(img, "map/portal_ring.png", (640, 640))


def portal_dust():
    """A soft puff of dust, grey-white (the map tints it, turns it, swells and fades it around the portal)."""
    n = 512
    y, x = np.mgrid[0:n, 0:n] / n - 0.5
    a = np.zeros((n, n))
    for _ in range(26):  # blurred balls overlapping
        cx, cy = rng.normal(0, 0.11, 2)
        r = rng.uniform(0.07, 0.17)
        a = np.maximum(a, np.clip(1 - ((x - cx) ** 2 + (y - cy) ** 2) / r ** 2, 0, 1) ** 1.5 * rng.uniform(0.5, 1))
    noise = np.array(Image.fromarray((rng.random((64, 64)) * 255).astype("uint8")).resize((n, n), Image.BICUBIC)) / 255
    a = np.clip(a * (0.65 + 0.5 * noise), 0, 1) * np.clip(1 - np.hypot(x, y) / 0.5, 0, 1)
    lum = 200 + 55 * (1 - noise)
    img = Image.fromarray(np.dstack([lum, lum * 0.97, lum * 0.93, a * 255]).astype("uint8"), "RGBA")
    save(img.filter(ImageFilter.GaussianBlur(6)), "map/portal_dust.png", (256, 256))


if __name__ == "__main__":
    rays()
    frame()
    plate()
    portal_ring()
    portal_dust()
