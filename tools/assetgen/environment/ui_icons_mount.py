"""2.157: icons of a ridden creature (ui/icons_mount.png 224x32), in the badge style of the power icons
(ui_icons.py): its attacks by kind, then its way of moving. The cells (game/gameplay/Hud.cpp, kMountIcon*):
  0 bite (Morsure)  1 charge  2 stomp (Piétinement)  3 breath (Souffle)  4 flight (Vol)  5 climb (Escalade)  6 swim (Nage)
Run alone: python3 tools/assetgen/environment/ui_icons_mount.py (writes only this sheet)."""
import numpy as np

from helpers import new, poly_mask, put, save_png, thick_path_mask
from ui_icons import badge, glow_halo, grid, paint_symbol

ROSE = ["#7a1a3a", "#e83a6a", "#ff9ab4", "#fff0f4"]
BONE = ["#8a8070", "#d8d0bc", "#f4eedc", "#ffffff"]
AMBER = ["#8a4a0a", "#f0a020", "#ffd27a", "#fff4d8"]
EARTH = ["#5a3a1a", "#b07a3a", "#e0b070", "#fff0d0"]
EMBER = ["#9a3a12", "#ff7a2a", "#ffb47a", "#fff0dc"]
SKY = ["#1a4a8a", "#4aa0f0", "#a8dcff", "#f0faff"]
LEAF = ["#1a5a2a", "#3ac060", "#9af0a8", "#effff0"]
SEA = ["#0a3a6a", "#2a80d0", "#7ac8ff", "#e8f8ff"]
STEEL = ["#4a5a7a", "#8ca0c8", "#c8d6f0", "#f4f8ff"]


def _poly(pts, step=0.4):
    out = []
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        n = max(1, int(np.hypot(x1 - x0, y1 - y0) / step))
        for i in range(n):
            t = i / n
            out.append((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t))
    out.append(pts[-1])
    return out


def _inside(m):
    x, y = grid(32)
    return m & (np.hypot(x - 16, y - 16) <= 12.4)


def icon_bite():
    img = badge("#4a0a1e", "#ff4a7a")
    upper = poly_mask(32, 32, [(7, 9), (25, 9), (24, 13), (8, 13)])
    lower = poly_mask(32, 32, [(8, 19), (24, 19), (25, 23), (7, 23)])
    fangs = np.zeros((32, 32), bool)
    for cx in (10, 14, 18, 22):
        fangs |= poly_mask(32, 32, [(cx - 1.6, 13), (cx + 1.6, 13), (cx, 17.2)])
        fangs |= poly_mask(32, 32, [(cx - 1.6 + 2, 19), (cx + 1.6 + 2, 19), (cx + 2, 15.4)])
    sym = _inside(upper | lower | fangs)
    glow_halo(img, sym, "#2a0614")
    paint_symbol(img, _inside(upper | lower), ROSE)
    paint_symbol(img, _inside(fangs), BONE)
    return img


def icon_charge():
    img = badge("#4a2a04", "#ffb020")
    head = poly_mask(32, 32, [(12, 11), (19, 11), (23, 16), (19, 21), (12, 21)])
    horn = poly_mask(32, 32, [(19, 12), (26, 9.5), (22, 15)])
    trail = np.zeros((32, 32), bool)
    for (x0, x1, yy) in [(5, 10, 12), (4, 10, 16), (5, 10, 20)]:
        trail[yy, x0:x1] = True
    sym = _inside(head | horn | trail)
    glow_halo(img, sym, "#2a1802")
    paint_symbol(img, _inside(head), AMBER)
    paint_symbol(img, _inside(horn), BONE)
    for (x0, x1, yy) in [(5, 10, 12), (4, 10, 16), (5, 10, 20)]:
        for x in range(x0, x1):
            put(img, x, yy, AMBER[2] if x > x0 + 1 else AMBER[1])
    put(img, 15, 14, AMBER[3])
    return img


def icon_stomp():
    img = badge("#3a2410", "#d0903a")
    x, y = grid(32)
    pad = np.hypot((x - 16) / 5.2, (y - 15) / 4.2) <= 1.0
    claws = np.zeros((32, 32), bool)
    for (cx, tip) in [(10.5, (9, 8)), (16, (16, 6)), (21.5, (23, 8))]:
        claws |= thick_path_mask(32, 32, _poly([(cx, 13), tip]), 1.3)
    ground = np.zeros((32, 32), bool)
    ground[22:24, 7:26] = True
    cracks = thick_path_mask(32, 32, _poly([(10, 22), (8, 26)]), 0.6) | thick_path_mask(32, 32, _poly([(22, 22), (24, 26)]), 0.6)
    sym = _inside(pad | claws | ground | cracks)
    glow_halo(img, sym, "#22140a")
    paint_symbol(img, _inside(pad), EARTH)
    paint_symbol(img, _inside(claws), BONE)
    paint_symbol(img, _inside(ground | cracks), EARTH)
    for (px, py) in [(12, 19), (16, 20), (20, 19)]:
        put(img, px, py, EARTH[3])
    return img


def icon_breath():
    img = badge("#4a1a06", "#ff7a2a")
    x, y = grid(32)
    t = np.clip((x - 7) / 19.0, 0, 1)
    cone = (x >= 7) & (x <= 26) & (np.abs(y - 16 + 1.5 * np.sin(x * 0.9)) <= 1.2 + 6.0 * t)
    core = (x >= 8) & (x <= 22) & (np.abs(y - 16 + 1.2 * np.sin(x * 0.9)) <= 0.6 + 2.8 * t)
    sym = _inside(cone)
    glow_halo(img, sym, "#2a0e04")
    paint_symbol(img, _inside(cone & ~core), EMBER)
    paint_symbol(img, _inside(core), ["#ffb47a", "#ffd2a0", "#fff0dc", "#ffffff"])
    for (px, py) in [(24, 9), (25, 22), (21, 7)]:
        put(img, px, py, EMBER[2])
    return img


def icon_flight():
    img = badge("#0e2a5a", "#5ab0ff")
    wing = poly_mask(32, 32, [(8, 20), (13, 10), (19, 7), (26, 8), (22, 11), (25, 13), (20, 15), (23, 18), (16, 19)])
    ribs = thick_path_mask(32, 32, _poly([(9, 19), (19, 8)]), 0.5)
    sym = _inside(wing)
    glow_halo(img, sym, "#081a3a")
    paint_symbol(img, _inside(wing), SKY)
    for (px, py) in _poly([(10, 18), (18, 9)], 1.0):
        put(img, int(px), int(py), SKY[0])
    up = [(16, 26), (14, 24), (18, 24), (16, 23)]
    for (px, py) in up:
        put(img, px, py, SKY[3])
    del ribs
    return img


def icon_climb():
    img = badge("#0e3a1a", "#4ad070")
    wall = np.zeros((32, 32), bool)
    wall[5:28, 6:10] = True
    marks = np.zeros((32, 32), bool)
    for dy in (0, 4, 8):
        marks |= thick_path_mask(32, 32, _poly([(13, 19 + dy - 4), (17, 14 + dy - 4)]), 0.8)
    arrow = poly_mask(32, 32, [(22, 7), (26.5, 13), (23.8, 13), (23.8, 24), (20.2, 24), (20.2, 13), (17.5, 13)])
    sym = _inside(wall | marks | arrow)
    glow_halo(img, sym, "#082a12")
    paint_symbol(img, _inside(wall), STEEL)
    paint_symbol(img, _inside(marks), BONE)
    paint_symbol(img, _inside(arrow), LEAF)
    return img


def icon_swim():
    img = badge("#062a4a", "#3a9af0")
    x, y = grid(32)
    fin = poly_mask(32, 32, [(11, 17), (17, 7), (22, 17)])
    waves = np.zeros((32, 32), bool)
    for base in (18.5, 23.0):
        waves |= np.abs(y - base - 1.4 * np.sin(x * 0.75)) <= 1.0
    sym = _inside(fin | waves)
    glow_halo(img, sym, "#041a30")
    paint_symbol(img, _inside(fin & ~waves), SKY)
    paint_symbol(img, _inside(waves), SEA)
    return img


ICONS = [icon_bite, icon_charge, icon_stomp, icon_breath, icon_flight, icon_climb, icon_swim]


def generate():
    sheet = new(32 * len(ICONS), 32)
    for i, fn in enumerate(ICONS):
        sheet[:, i * 32:(i + 1) * 32] = fn()
    return [save_png(sheet, "ui/icons_mount.png")]


if __name__ == "__main__":
    print(generate())
