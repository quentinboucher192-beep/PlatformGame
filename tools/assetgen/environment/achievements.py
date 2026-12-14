"""The star system of SUCCÈS (2.153, ui/screens/AchievementsScene.cpp):

  ui/achievements/<category>.png  128x128: a planet per category of data/achievements/achievements.json,
                                  in its colour, each with its own world (oceans, gas bands, craters, ice,
                                  lava, gems, mist, a terraformed grid, a patchwork)
  ui/achievements/sun.png         128x128: the sun's disc (the game draws its glow)
  ui/achievements/moon.png        128x128: a cratered moon, grey (the game tints it: obtained, open, locked)

Transparent around the disc, the disc unlit: the game lights each sphere from the sun as the camera
turns. Smooth, without a palette (a planet looked at is drawn large), edges by coverage.

    python3 achievements.py                       # writes the pictures into assets/
    python3 achievements.py --scale 4 --out DIR   # the same pictures 4 times finer (the ×4 versions)
"""
import argparse
import json
import math
import os

import numpy as np
from PIL import Image

from helpers import ASSETS, REPO, Noise3, hex_arr, save_png, smoothstep

S = 128
SS = 3  # sub-samples per pixel and axis


def disc(K):
    """Sphere coordinates of every sub-sample of the picture at scale K (the disc leaves a pixel free)."""
    n = S * K * SS
    c = (np.arange(n, dtype=np.float32) + 0.5) / n * 2 - 1
    yy, xx = np.meshgrid(c, c, indexing="ij")
    r = (S / 2 - 1) / (S / 2)
    dx, dy = xx / r, yy / r
    d2 = dx * dx + dy * dy
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    return dx, dy, nz, d2 <= 1


def rotate(x, y, z, tilt, spin):
    c, s = math.cos(spin), math.sin(spin)
    x, z = x * c + z * s, -x * s + z * c
    c, s = math.cos(tilt), math.sin(tilt)
    return x * c - y * s, x * s + y * c, z


def reduce(rgb, inside, K):
    """Box average of the sub-samples: colour over the disc, alpha = its coverage."""
    n = S * K
    w = inside.astype(np.float32).reshape(n, SS, n, SS)
    cov = w.sum(axis=(1, 3))
    c = (rgb * inside[..., None]).reshape(n, SS, n, SS, 3).sum(axis=(1, 3)) / np.maximum(cov, 1)[..., None]
    img = np.zeros((n, n, 4), np.uint8)
    img[..., :3] = np.clip(np.round(c), 0, 255)
    img[..., 3] = np.round(cov / (SS * SS) * 255)
    return img


def ramp(t, stops):
    """Colours along t in [0, 1] (stops: evenly spaced colours)."""
    t = np.clip(t, 0, 1)
    pos = np.linspace(0, 1, len(stops))
    out = np.empty(t.shape + (3,), np.float32)
    for i in range(3):
        out[..., i] = np.interp(t, pos, [s[i] for s in stops])
    return out


def mix(a, b, t):
    t = np.asarray(t, np.float32)
    if t.ndim:
        t = t[..., None]
    return a + (b - a) * t


def shades(c):
    c = np.asarray(c, np.float32)
    white = np.array([255, 255, 255], np.float32)
    return c * 0.18, c * 0.42, c * 0.78, c + (white - c) * 0.45


def ridged(n):
    return 1 - np.abs(n * 2 - 1)


def craters(x, y, z, seed, count, rmin, rmax):
    """Floor (-) and rim (+) of craters scattered on the sphere."""
    g = np.random.default_rng(seed)
    out = np.zeros_like(x)
    for _ in range(count):
        v = g.normal(size=3)
        v /= np.linalg.norm(v)
        r = g.uniform(rmin, rmax)
        d = np.arccos(np.clip(x * v[0] + y * v[1] + z * v[2], -1, 1)) / r
        out += -0.55 * (d < 1) * (1 - d * d) + 0.35 * np.exp(-((d - 1) / 0.18) ** 2)
    return out


# ------------------------------------------------------------------ the worlds


def ocean(x, y, z, c, seed, land=0.53):
    dark, deep, mid, light = shades(c)
    h = Noise3(seed).fbm(x * 1.8 + 4, y * 1.8, z * 1.8, 6)
    sea = mix(dark, mid, smoothstep(0.25, land, h))
    shore = hex_arr(["#c8b67a"])[0]
    green, hill = hex_arr(["#3f7a3c"])[0], hex_arr(["#8a7448"])[0]
    ground = mix(green, hill, smoothstep(land + 0.06, land + 0.2, h))
    ground = mix(shore, ground, smoothstep(land, land + 0.03, h))
    rgb = mix(sea, ground, smoothstep(land - 0.005, land + 0.005, h))
    ice = smoothstep(0.78, 0.9, np.abs(y) + (Noise3(seed + 1).fbm(x * 4, y * 4, z * 4, 3) - 0.5) * 0.3)
    rgb = mix(rgb, np.array([236, 244, 250], np.float32), ice)
    w = Noise3(seed + 2).fbm(x * 2.2, y * 2.2, z * 2.2, 3)
    cl = Noise3(seed + 3).fbm(x * 3 + w * 2.5, y * 6 + w * 1.5, z * 3, 5)
    return mix(rgb, np.array([245, 248, 255], np.float32), smoothstep(0.55, 0.72, cl) * 0.9)


def bands(x, y, z, c, seed, storm=False):
    dark, deep, mid, light = shades(c)
    warp = Noise3(seed).fbm(x * 2.5, y * 2.5, z * 2.5, 4)
    t = y * 3.4 + (warp - 0.5) * 1.6
    v = 0.5 + 0.5 * np.sin(t * math.pi * 1.7) * 0.7 + 0.15 * np.sin(t * math.pi * 5.3)
    rgb = ramp(v, [deep, mid, light, mid, light])
    fine = Noise3(seed + 1).fbm(x * 12, y * 40, z * 12, 3)
    rgb = rgb * (0.9 + 0.2 * fine[..., None])
    # a great spot
    sx, sy, sz = 0.35, 0.32, 0.88
    d = np.sqrt(((x - sx) / 0.32) ** 2 + ((y - sy) / 0.17) ** 2 + ((z - sz) / 0.32) ** 2)
    spot = np.clip(1 - d, 0, 1)
    rgb = mix(rgb, light * 0.6 + dark * 0.4, smoothstep(0.0, 0.35, spot))
    rgb = mix(rgb, light, smoothstep(0.55, 0.9, spot) * 0.8)
    if storm:  # lightning veins
        r = ridged(Noise3(seed + 2).fbm(x * 3.5, y * 3.5, z * 3.5, 5))
        rgb = mix(rgb, np.array([235, 250, 255], np.float32), smoothstep(0.93, 0.985, r))
    return rgb


def rock(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    grey = np.array([128, 120, 118], np.float32)
    h = Noise3(seed).fbm(x * 2.5, y * 2.5, z * 2.5, 6)
    cr = craters(x, y, z, seed, 22, 0.08, 0.32)
    t = np.clip(h + cr * 0.35, 0, 1)
    return ramp(t, [dark * 0.7 + grey * 0.1, mix(deep, grey, 0.35), mix(mid, grey, 0.25), light])


def ice(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    white = np.array([240, 246, 255], np.float32)
    h = Noise3(seed).fbm(x * 2, y * 2, z * 2, 5)
    rgb = mix(mix(light, white, 0.55), mix(mid, white, 0.2), smoothstep(0.35, 0.7, h))
    r = ridged(Noise3(seed + 1).fbm(x * 3.2, y * 3.2, z * 3.2, 5))
    rgb = mix(rgb, deep, smoothstep(0.9, 0.97, r) * 0.85)
    facets = Noise3(seed + 2)(x * 9, y * 9, z * 9)
    return rgb * (0.92 + 0.12 * facets[..., None])


def lava(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    crust = np.array([34, 22, 24], np.float32)
    h = Noise3(seed).fbm(x * 2.6, y * 2.6, z * 2.6, 5)
    rgb = mix(crust, crust * 1.9, h)
    r = ridged(Noise3(seed + 1).fbm(x * 2.8, y * 2.8, z * 2.8, 5))
    hot = mix(mid, np.array([255, 236, 170], np.float32), smoothstep(0.96, 0.995, r))
    glow = smoothstep(0.86, 0.95, r)
    rgb = mix(rgb, deep, smoothstep(0.78, 0.88, r) * 0.6)
    return mix(rgb, hot, glow)


def gems(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    h = Noise3(seed).fbm(x * 2.2, y * 2.2, z * 2.2, 5)
    rgb = ramp(h, [deep, mid, light, mid])
    sp = Noise3(seed + 1)(x * 22, y * 22, z * 22)
    gem = smoothstep(0.82, 0.9, sp)
    hues = ramp(Noise3(seed + 2)(x * 6, y * 6, z * 6), [hex_arr(["#ff6a8a"])[0], hex_arr(["#7ae0ff"])[0], hex_arr(["#9cff8a"])[0]])
    rgb = mix(rgb, hues, gem)
    return mix(rgb, np.array([255, 255, 245], np.float32), smoothstep(0.93, 0.97, sp))


def mist(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    white = np.array([238, 246, 255], np.float32)
    w = Noise3(seed).fbm(x * 2, y * 2, z * 2, 4)
    m = Noise3(seed + 1).fbm(x * 3 + w * 3, y * 3 - w * 2, z * 3, 5)
    rgb = ramp(m, [mix(deep, mid, 0.5), mid, mix(light, white, 0.5), white])
    return mix(rgb, light, smoothstep(0.62, 0.75, Noise3(seed + 2).fbm(x * 5, y * 5, z * 5, 3)) * 0.35)


def grid(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    h = Noise3(seed).fbm(x * 2, y * 2, z * 2, 5)
    rgb = ramp(h, [dark, deep, mid, deep])
    lat, lon = np.arcsin(np.clip(y, -1, 1)), np.arctan2(x, z)
    lines = np.maximum(smoothstep(0.92, 0.985, np.abs(np.cos(lat * 9))), smoothstep(0.92, 0.985, np.abs(np.cos(lon * 9))))
    plates = smoothstep(0.5, 0.52, Noise3(seed + 1)(x * 4, y * 4, z * 4))
    rgb = mix(rgb, mix(mid, light, 0.5), plates * 0.35)
    return mix(rgb, light, lines * 0.8)


def patch(x, y, z, c, seed):
    dark, deep, mid, light = shades(c)
    g = np.random.default_rng(seed)
    pts = g.normal(size=(26, 3))
    pts /= np.linalg.norm(pts, axis=1, keepdims=True)
    cols = [mix(mid, hex_arr([h])[0], 0.45) for h in ("#ff8ab0", "#8ad0ff", "#ffe07a", "#a8ff9a", "#c8a0ff", "#ffffff")]
    best = np.full(x.shape, -2.0, np.float32)
    second = np.full(x.shape, -2.0, np.float32)
    rgb = np.zeros(x.shape + (3,), np.float32)
    for i, p in enumerate(pts):
        d = x * p[0] + y * p[1] + z * p[2]
        better = d > best
        second = np.where(better, best, np.maximum(second, d))
        best = np.where(better, d, best)
        rgb = np.where(better[..., None], cols[i % len(cols)], rgb)
    edge = smoothstep(0.0, 0.035, best - second)
    rgb = rgb * (0.85 + 0.15 * Noise3(seed + 1).fbm(x * 6, y * 6, z * 6, 3)[..., None])
    return mix(dark, rgb, edge)


WORLDS = {
    "voyage": lambda *a: ocean(*a),
    "chrono": lambda *a: bands(*a),
    "combat": lambda *a: rock(*a),
    "gardiens": lambda *a: lava(*a),
    "maitrise": lambda *a: ice(*a),
    "pouvoirs": lambda *a: bands(*a, storm=True),
    "tresors": lambda *a: gems(*a),
    "endurance": lambda *a: ocean(*a, land=0.42),
    "fantomes": lambda *a: mist(*a),
    "extreme": lambda *a: lava(*a),
    "createur": lambda *a: grid(*a),
    "communaute": lambda *a: bands(*a),
    "collection": lambda *a: patch(*a),
}


def planet(world, colour, seed, K):
    dx, dy, nz, inside = disc(K)
    x, y, z = rotate(dx, dy, nz, 0.3 + 0.07 * (seed % 5), 0.5 + 0.9 * (seed % 7))
    return reduce(world(x, y, z, colour, seed), inside, K)


def sun(K):
    dx, dy, nz, inside = disc(K)
    gran = Noise3(2401).fbm(dx * 9, dy * 9, nz * 3, 5)
    t = 0.3 + 0.7 * nz ** 0.45 + (gran - 0.5) * 0.4
    stops = [hex_arr([h])[0] for h in ("#c8741f", "#ffb347", "#ffd98a", "#fff6d0")]
    return reduce(ramp(t, stops), inside, K)


def moon(K):
    dx, dy, nz, inside = disc(K)
    x, y, z = rotate(dx, dy, nz, 0.4, 1.1)
    h = Noise3(77).fbm(x * 3, y * 3, z * 3, 5)
    t = np.clip(0.62 + (h - 0.5) * 0.5 + craters(x, y, z, 78, 26, 0.07, 0.3) * 0.22, 0, 1)
    return reduce(ramp(t, [np.array([120, 120, 128], np.float32), np.array([200, 200, 206], np.float32), np.array([245, 245, 250], np.float32)]), inside, K)


def generate(K=1, out=None):
    cats = json.load(open(os.path.join(REPO, "data", "achievements", "achievements.json"), encoding="utf-8"))["categories"]
    pics = {}
    for i, k in enumerate(cats):
        world = WORLDS.get(k["id"], WORLDS["voyage"])
        pics[k["id"]] = planet(world, hex_arr([k["color"]])[0], 3100 + 17 * i, K)
    pics["sun"] = sun(K)
    pics["moon"] = moon(K)
    written = []
    for name, img in pics.items():
        assert img.shape == (S * K, S * K, 4)
        if out:
            os.makedirs(out, exist_ok=True)
            path = os.path.join(out, name + ".png")
            Image.fromarray(img, "RGBA").save(path, optimize=True)
            written.append(path)
        else:
            written.append(save_png(img, f"ui/achievements/{name}.png"))
    return written


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--out")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    for p in generate(a.scale, a.out):
        print(p)
