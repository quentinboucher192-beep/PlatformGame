"""Illustrations of the events' introductions (assets/ui/events/*.png, ui/screens/EventIntroScene.cpp, 2.170.1):
textures the scene moves, scales and fades (never shapes drawn by the code). Painted large then reduced (smooth edges).

    star.png          a glowing four-branch star (« Pluie d'étoiles »)
    shooting_star.png a shooting star, head on the right, its trail to the left
    firework.png      one firework burst, white (tinted by the scene: « Fête », « Week-end bonus »)
    coin.png          a gold star coin (« Week-end bonus »)
    moon.png          the dark moon with its lit rim (« Éclipse », over ui/planets/sun.png)
    corona.png        the corona left around the hidden sun
    comet.png         a comet, head on the right, its double tail to the left
    boss.png          a horned shadow with burning eyes (« Boss errant »)
    shockwave.png     a ring of energy, white (tinted red by the scene)

    python3 tools/assetgen/event_intro.py
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "ui", "events")
S = 2  # supersampling
rng = np.random.default_rng(0xE7E27)


def grid(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return x, y


def rgba(r, g, b, a):
    return np.dstack([np.clip(c, 0, 255) for c in (r, g, b, a)]).astype(np.uint8)


def save(img, name, size):
    img = img.resize(size, Image.LANCZOS)
    img.save(os.path.join(OUT, name), optimize=True)
    print("assets/ui/events/" + name, img.size)


def over(dst, src):
    return Image.alpha_composite(dst, src)


def glow_layer(w, h, cx, cy, radius, color, power=2.0, strength=1.0):
    x, y = grid(w, h)
    d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2) / radius
    a = np.clip(1.0 - d, 0, 1) ** power * 255 * strength
    return Image.fromarray(rgba(np.full_like(a, color[0]), np.full_like(a, color[1]), np.full_like(a, color[2]), a), "RGBA")


def star():
    n = 512 * S
    c = n / 2
    x, y = grid(n, n)
    dx, dy = np.abs(x - c) / c, np.abs(y - c) / c
    # Four long branches and four short diagonal ones, a soft core.
    branch = np.maximum(np.clip(1 - dx * 9 - dy * 1.05, 0, 1), np.clip(1 - dy * 9 - dx * 1.05, 0, 1))
    u, v = (dx + dy) / 1.414, np.abs(dx - dy) / 1.414
    diag = np.clip(1 - v * 9 - u * 1.9, 0, 1) * 0.7
    d = np.sqrt(dx ** 2 + dy ** 2)
    core = np.clip(1 - d * 3.2, 0, 1) ** 1.5
    halo = np.clip(1 - d * 1.4, 0, 1) ** 3 * 0.55
    a = np.clip(np.maximum.reduce([branch ** 1.3, diag ** 1.3, core]) + halo, 0, 1)
    white = np.clip(core * 1.6 + branch ** 3, 0, 1)
    r = 255 * (0.98 * white + 1.0 * (1 - white))
    g = 255 * (0.98 * white + 0.84 * (1 - white))
    b = 255 * (1.0 * white + 0.42 * (1 - white))
    img = Image.fromarray(rgba(r, g, b, a * 255), "RGBA").filter(ImageFilter.GaussianBlur(S * 1.2))
    save(img, "star.png", (256, 256))


def shooting_star():
    w, h = 512 * S, 96 * S
    x, y = grid(w, h)
    hx, cy = w * 0.9, h / 2
    t = np.clip((x / hx), 0, 1)  # 0 at the end of the trail, 1 at the head
    width = h * (0.04 + 0.16 * t ** 2)
    a = np.clip(1 - np.abs(y - cy) / np.maximum(width, 1), 0, 1) * t ** 1.6 * (x <= hx)
    head = np.clip(1 - np.sqrt((x - hx) ** 2 + (y - cy) ** 2) / (h * 0.32), 0, 1) ** 1.4
    a = np.clip(a + head, 0, 1)
    r, g, b = 200 + 55 * t, 225 + 30 * t, np.full_like(t, 255)
    img = Image.fromarray(rgba(r, g, b, a * 255), "RGBA").filter(ImageFilter.GaussianBlur(S * 1.5))
    save(img, "shooting_star.png", (256, 48))


def firework():
    n = 512 * S
    c = n / 2
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for i in range(36):
        ang = i * 2 * math.pi / 36 + rng.uniform(-0.05, 0.05)
        far = c * rng.uniform(0.78, 0.95)
        steps = 14
        for k in range(steps):  # a trail of sparks, bigger and brighter outside
            f = (k + 1) / steps
            px, py = c + math.cos(ang) * far * f, c + math.sin(ang) * far * f
            rad = S * (1.5 + 6 * f ** 2)
            al = int(255 * (0.25 + 0.75 * f ** 1.5))
            d.ellipse([px - rad, py - rad, px + rad, py + rad], fill=(255, 255, 255, al))
    for i in range(60):  # the glitter between the branches
        ang, far = rng.uniform(0, 2 * math.pi), c * rng.uniform(0.3, 0.9)
        px, py, rad = c + math.cos(ang) * far, c + math.sin(ang) * far, S * rng.uniform(1.5, 3.5)
        d.ellipse([px - rad, py - rad, px + rad, py + rad], fill=(255, 255, 255, 200))
    img = img.filter(ImageFilter.GaussianBlur(S * 0.8))
    img = over(glow_layer(n, n, c, c, c * 0.5, (255, 255, 255), 2.5, 0.55), img)
    save(img, "firework.png", (256, 256))


def coin():
    n = 512 * S
    c = n / 2
    x, y = grid(n, n)
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2) / (c * 0.9)
    inside = d <= 1
    rim = (d > 0.82) & inside
    shade = np.clip(1.15 - (y - c * 0.35) / (c * 1.9), 0.55, 1.15)  # lit from the top
    r = np.where(rim, 255 * shade * 0.95, 250 * shade)
    g = np.where(rim, 190 * shade * 0.9, 200 * shade)
    b = np.where(rim, 60 * shade, 80 * shade)
    a = inside * 255.0
    img = Image.fromarray(rgba(r, g, b, a), "RGBA")
    dr = ImageDraw.Draw(img)
    pts = []
    for i in range(10):  # the embossed star
        ang = -math.pi / 2 + i * math.pi / 5
        rad = c * (0.55 if i % 2 == 0 else 0.23)
        pts.append((c + math.cos(ang) * rad, c + math.sin(ang) * rad * 1.0 + S * 4))
    dr.polygon([(px + S * 6, py + S * 8) for px, py in pts], fill=(150, 95, 20, 255))
    dr.polygon(pts, fill=(255, 238, 150, 255))
    shine = glow_layer(n, n, c * 0.7, c * 0.55, c * 0.45, (255, 255, 240), 2.0, 0.5)
    img = over(img, Image.composite(shine, Image.new("RGBA", (n, n)), Image.fromarray((inside * 255).astype(np.uint8))))
    img = img.filter(ImageFilter.GaussianBlur(S * 0.6))
    save(img, "coin.png", (256, 256))


def moon():
    n = 512 * S
    c = n / 2
    x, y = grid(n, n)
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2) / (c * 0.92)
    inside = np.clip((1 - d) * 60, 0, 1)
    noise = Image.fromarray((rng.random((n // 16, n // 16)) * 255).astype(np.uint8)).resize((n, n), Image.BICUBIC)
    nz = np.asarray(noise, dtype=np.float32) / 255
    base = 14 + 14 * nz  # dusty craters, almost black
    rim = np.clip(1 - np.abs(d - 0.97) * 28, 0, 1) * np.clip((x - y) / n + 0.4, 0, 1)  # a thin lit edge
    r, g, b = base + 200 * rim, base + 170 * rim, base * 1.4 + 120 * rim
    img = Image.fromarray(rgba(r, g, b, inside * 255), "RGBA")
    save(img, "moon.png", (256, 256))


def corona():
    n = 512 * S
    c = n / 2
    x, y = grid(n, n)
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2) / c
    ang = np.arctan2(y - c, x - c)
    rays = 0.65 + 0.35 * np.cos(ang * 14) * np.cos(ang * 5 + 1.3)
    ring = np.clip(1 - np.abs(d - 0.46) * 9, 0, 1) ** 1.5
    outer = np.clip(1 - (d - 0.46) * 2.2, 0, 1) ** 2.4 * (d > 0.46) * rays
    a = np.clip(ring + outer * 0.85, 0, 1) * (d > 0.44)
    r, g, b = 255 + 0 * d, 236 - 50 * np.clip(d - 0.46, 0, 1), 190 - 120 * np.clip(d - 0.46, 0, 1)
    img = Image.fromarray(rgba(r, g, b, a * 255), "RGBA").filter(ImageFilter.GaussianBlur(S * 2))
    save(img, "corona.png", (256, 256))


def comet():
    w, h = 768 * S, 256 * S
    x, y = grid(w, h)
    hx, cy = w * 0.84, h * 0.5
    t = np.clip(x / hx, 0, 1)
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for spread, tint, strength in ((0.42, (120, 200, 255), 0.75), (0.22, (220, 245, 255), 0.95), (0.6, (180, 140, 255), 0.35)):
        width = h * spread * (0.08 + 0.92 * (1 - t))
        bend = (1 - t) ** 2 * h * 0.12 * (1 if tint[2] > 250 and tint[0] < 200 else -1)
        a = np.clip(1 - np.abs(y - cy - bend) / np.maximum(width, 1), 0, 1) ** 1.3 * t ** 1.2 * (x <= hx) * strength
        layer = Image.fromarray(rgba(np.full_like(a, tint[0]), np.full_like(a, tint[1]), np.full_like(a, tint[2]), a * 255), "RGBA")
        img = over(img, layer)
    img = over(img, glow_layer(w, h, hx, cy, h * 0.42, (150, 215, 255), 2.2, 0.8))
    img = over(img, glow_layer(w, h, hx, cy, h * 0.14, (255, 255, 255), 1.2, 1.0))
    img = img.filter(ImageFilter.GaussianBlur(S * 1.5))
    dust = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dr = ImageDraw.Draw(dust)
    for i in range(70):  # dust shed along the tail
        px = rng.uniform(0.05, 0.8) * w
        py = cy + rng.normal(0, h * 0.12 * (1 - px / w))
        rad = S * rng.uniform(1, 3)
        dr.ellipse([px - rad, py - rad, px + rad, py + rad], fill=(230, 245, 255, int(255 * rng.uniform(0.3, 0.9) * px / w)))
    save(over(img, dust), "comet.png", (384, 128))


def boss():
    n = 512 * S
    c = n / 2
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    img = over(img, glow_layer(n, n, c, c * 1.05, c * 0.95, (255, 40, 30), 1.8, 0.75))
    sil = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(sil)
    dark = (24, 6, 14, 255)
    d.ellipse([c - c * 0.46, c - c * 0.3, c + c * 0.46, c + c * 0.62], fill=dark)  # the head
    d.ellipse([c - c * 0.95, c + c * 0.42, c + c * 0.95, c + c * 1.6], fill=dark)  # the shoulders
    for side in (-1, 1):  # the horns: thick at the head, curved up and out, then in at the tip
        path = []
        for k in range(31):
            f = k / 30
            px = c + side * (c * 0.22 + c * 0.5 * math.sin(f * math.pi * 0.7))
            py = c - c * 0.1 - c * 0.78 * f
            path.append((px, py, c * (0.2 * (1 - f) + 0.012)))
        left, right = [], []
        for k, (px, py, th) in enumerate(path):
            qx, qy, _ = path[min(k + 1, 30)] if k < 30 else path[29]
            tx, ty = (qx - px, qy - py) if k < 30 else (px - qx, py - qy)
            ln = math.hypot(tx, ty) or 1
            nx, ny = -ty / ln, tx / ln
            left.append((px + nx * th / 2, py + ny * th / 2))
            right.append((px - nx * th / 2, py - ny * th / 2))
        d.polygon(left + right[::-1], fill=dark)
    img = over(img, sil.filter(ImageFilter.GaussianBlur(S * 0.8)))
    for side in (-1, 1):  # the burning eyes
        ex, ey = c + side * c * 0.2, c + c * 0.08
        img = over(img, glow_layer(n, n, ex, ey, c * 0.22, (255, 80, 40), 1.6, 0.9))
        img = over(img, glow_layer(n, n, ex, ey, c * 0.07, (255, 240, 180), 1.0, 1.0))
    save(img, "boss.png", (256, 256))


def shockwave():
    n = 512 * S
    c = n / 2
    x, y = grid(n, n)
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2) / c
    a = np.clip(1 - np.abs(d - 0.9) * 14, 0, 1) ** 1.2 + np.clip(1 - (0.9 - d) * 4, 0, 1) ** 3 * 0.35 * (d < 0.9)
    img = Image.fromarray(rgba(np.full_like(d, 255), np.full_like(d, 255), np.full_like(d, 255), np.clip(a, 0, 1) * 255), "RGBA")
    save(img.filter(ImageFilter.GaussianBlur(S * 1.2)), "shockwave.png", (256, 256))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for f in (star, shooting_star, firework, coin, moon, corona, comet, boss, shockwave):
        f()
