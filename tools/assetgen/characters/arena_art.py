"""The arenas' art of the raids' gigaboss and of the campaign's giga-boss (titan 20 / Horloger 4, docs/RAIDS.md §51):

* animations/arena_entry_<gigaboss>.json (320x180, the whole screen, the game covers the screen with it): the transition from
  the lair's vestiaire into the arena of each of the raids' fifteen gigaboss (ui/screens/ArenaTransition), its clips
  « close » (8 images, 0.4 s: the screen closes over the vestiaire's last image; its last image covers everything) and
  « open » (12 images, 0.7 s: it opens on the arena; its first image covers everything, its last almost nothing):
  Skullmaw two rows of fangs, Dreadfang frost from the edges that melts, Pyroclast lava rising then falling, Heartbreaker a
  red heartbeat widening, Voidworm a ring of flesh tightening then dilating, Graviton an airlock's shutters closing in a
  cross, Titanus a portcullis falling then rising, the Cœur an iris of eight blades; the Jardinier vines growing then
  parting, the Colosse the sand of an hourglass, the Forgeron a grate falling in a spray of sparks, the Pèlerin a violet
  veil, the Bibliothécaire a page turning, the Sentinelle a needle sweeping the dial, the Innommé a watch's lid.
* animations/arena_doors.json (24x64, like the doors of the levels: 16x64 drawn at their height): the door of a vestiaire
  leading to a gigaboss (its « Prêts ») and the doors of the campaign's giga-boss arenas, in the style of their gigaboss,
  for each of the twenty-two: « <gigaboss>_closed », « _opening » (6 images, then « _open »), « _open », « _closing »
  (6 images, then « _closed »), animated by the door's state in the game (DoorEntity::setStyle): never a delay.

Pixel art (16 levels per channel), deterministic (fixed seeds, no clock): `--check` renders twice and compares with the
files on disk (tests/test_entry_films.cpp); `--review out.png` writes a labelled contact sheet.

    python3 tools/assetgen/characters/arena_art.py [--check | --review out.png]
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):
    if _d not in sys.path:
        sys.path.insert(0, _d)

import gigaboss_kit as kit  # noqa: E402

TAU = 2 * math.pi
FOLDER = "sprites/fx"
W, H = 320, 180          # a transition's image (the whole screen)
CLOSE, OPEN = 8, 12      # its images (0.4 s, 0.7 s)
DW, DH = 24, 64          # a door's image
CAP = 9                  # the height of a door's top and bottom caps
DOOR_STEPS = 6           # its opening and closing images

# The raids' fifteen (game/raid/EntryFilms.cpp's order), then the campaign's seven (game/gameplay/ArenaStyles.cpp).
RAID = ["skullmaw", "dreadfang", "pyroclast", "heartbreaker", "voidworm", "graviton", "titanus", "asterion_coeur",
        "jardinier", "colosse_givre", "forgeron_fourneau", "pelerin", "bibliothecaire", "sentinelle_cadran", "innomme"]
CAMPAIGN = ["kraken", "liche", "monolithe", "phenix", "pyrrhax", "singularis", "titan"]


# ============================================================================ helpers
def grid(w, h):
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float64)
    return xs + 0.5, ys + 0.5


XS, YS = grid(W, H)
CX, CY = W / 2.0, H / 2.0
DIAG = math.hypot(CX, CY)


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def ease(t):
    return t * t * (3.0 - 2.0 * t)


def value_noise(seed, w, h, cell):
    """Smooth noise 0..1 (a coarse random grid, bilinear)."""
    rng = np.random.RandomState(seed)
    gw, gh = w // cell + 2, h // cell + 2
    g = rng.rand(gh, gw)
    xs, ys = grid(w, h)
    fx, fy = xs / cell, ys / cell
    x0, y0 = np.floor(fx).astype(int), np.floor(fy).astype(int)
    tx, ty = fx - x0, fy - y0
    tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
    a, b = g[y0, x0], g[y0, x0 + 1]
    c, d = g[y0 + 1, x0], g[y0 + 1, x0 + 1]
    return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty


N1 = value_noise(11, W, H, 24)
N2 = value_noise(23, W, H, 9)
N3 = value_noise(37, W, H, 4)


def col(c):
    return np.array(c, np.float64) / 255.0


def paint(cover, rgb, alpha=1.0):
    """An image: `rgb` (H x W x 3 or a colour) where `cover` (0..1), times `alpha`."""
    img = np.zeros((H, W, 4), np.float64)
    rgb = np.asarray(rgb, np.float64)
    if rgb.ndim == 1:
        rgb = np.broadcast_to(rgb, (H, W, 3))
    img[..., :3] = rgb
    img[..., 3] = np.clip(cover * alpha, 0.0, 1.0)
    return img


def over(a, b):
    """b over a (straight alpha)."""
    aa, ba = a[..., 3:4], b[..., 3:4]
    oa = ba + aa * (1 - ba)
    rgb = np.where(oa > 1e-6, (b[..., :3] * ba + a[..., :3] * aa * (1 - ba)) / np.maximum(oa, 1e-6), 0.0)
    return np.concatenate([rgb, oa], axis=-1)


def mix(c0, c1, t):
    t = np.clip(t, 0.0, 1.0)[..., None]
    return col(c0) * (1 - t) + col(c1) * t


def quantize(img):
    """Pixel art: 16 levels per channel, the alpha too; no colour where nothing is drawn."""
    out = np.clip(np.round(img * 15.0) * 17.0, 0, 255).astype(np.uint8)
    out[out[..., 3] == 0] = 0
    return out


# What shows where a motif left the screen uncovered, in its last image of « close » and its first of « open ».
FILL = {"skullmaw": (70, 40, 70), "dreadfang": (220, 240, 255), "pyroclast": (120, 20, 10), "heartbreaker": (150, 10, 40),
        "voidworm": (96, 30, 54), "graviton": (110, 120, 140), "titanus": (14, 10, 10), "asterion_coeur": (160, 100, 20),
        "jardinier": (14, 60, 26), "colosse_givre": (190, 215, 235), "forgeron_fourneau": (60, 10, 4), "pelerin": (60, 20, 110),
        "bibliothecaire": (230, 220, 190), "sentinelle_cadran": (16, 12, 26), "innomme": (18, 12, 30)}


def full(img, fill):
    """Everything covered (the last image of « close », the first of « open »): the motif over its colour."""
    return over(paint(np.ones((H, W)), col(fill)), img)


# ============================================================================ the transitions
# Each motif: f(p) -> image for the closing (p 0 -> 1: 1 covers everything), g(q) -> image for the opening (q 0 -> 1: 0
# covers everything, 1 nothing).

def skull_jaws(p):
    """Two rows of fangs closing (bone, gums of violet shadow), interlocked at the middle."""
    tooth = 32.0
    length = 26.0
    base_top = -length + p * (CY + length + 2)
    base_bot = H + length - p * (H - CY + length + 2)
    ph = np.mod(XS, tooth) / tooth
    fang_top = length * (1 - np.abs(ph - 0.5) * 2) ** 1.4
    ph2 = np.mod(XS + tooth / 2, tooth) / tooth
    fang_bot = length * (1 - np.abs(ph2 - 0.5) * 2) ** 1.4
    top = YS < base_top + fang_top
    bot = YS > base_bot - fang_bot
    jaw_top = YS < base_top
    jaw_bot = YS > base_bot
    bone = mix((150, 128, 110), (238, 228, 204), 0.5 + 0.5 * N2)
    gum = mix((44, 14, 52), (96, 34, 86), N1)
    img = np.zeros((H, W, 4))
    # the jaws: gum near their edge, bone behind
    for jaw, base, sign in ((jaw_top, base_top, 1), (jaw_bot, base_bot, -1)):
        d = np.abs(YS - base)
        rgb = np.where((d < 10)[..., None], gum, mix((70, 40, 70), (120, 96, 110), N1))
        img = over(img, paint(jaw.astype(float), rgb))
    for fang, base, fangd in ((top & ~jaw_top, base_top, fang_top), (bot & ~jaw_bot, base_bot, fang_bot)):
        tip = np.clip(np.abs(YS - base) / length, 0, 1)
        rgb = bone * (0.75 + 0.25 * (1 - tip))[..., None]
        img = over(img, paint(fang.astype(float), rgb))
    # the eyes' violet light on the top jaw
    for ex in (W * 0.3, W * 0.7):
        d = np.hypot(XS - ex, (YS - (base_top - 34)) * 1.3)
        img = over(img, paint((d < 9).astype(float) * jaw_top, col((205, 160, 255))))
    return img


def frost(p, melt=0.0):
    """Frost from the edges (crystals); melting: thinner and translucent, dripping."""
    d = np.minimum(np.minimum(XS, W - XS), np.minimum(YS, H - YS)) / CY
    d = d + (N1 - 0.5) * 0.35 + (N3 - 0.5) * 0.12
    reach = p * 1.45
    cover = (d < reach).astype(float)
    rim = ((d < reach) & (d > reach - 0.07)).astype(float)
    ice = mix((120, 190, 235), (236, 250, 255), 0.4 + 0.6 * N2)
    crack = (np.abs(np.sin(XS * 0.21 + YS * 0.13 + N1 * 6)) < 0.08) | (np.abs(np.sin(XS * 0.17 - YS * 0.19 + N2 * 5)) < 0.06)
    ice = np.where(crack[..., None], col((255, 255, 255)), ice)
    img = paint(cover, ice, 1.0 - 0.75 * melt)
    img = over(img, paint(rim, col((255, 255, 255)), 0.9 * (1 - melt)))
    if melt > 0:
        drip = (np.mod(XS * 7.3, 23.0) < 2.0) & (YS < H * (0.2 + melt)) & (YS > H * melt * 0.5)
        img = over(img, paint(drip.astype(float) * cover, col((200, 235, 255)), 0.6 * (1 - melt)))
    return img


def lava(level):
    """Lava up to `level` (0: at the bottom, 1: over the top), its surface glowing, a crust floating on it."""
    surface = H - level * (H + 24) + 6 * np.sin(XS / 18.0 + level * 7) + 3 * np.sin(XS / 7.0 + level * 13)
    cover = (YS > surface).astype(float)
    depth = np.clip((YS - surface) / 70.0, 0, 1)
    rgb = mix((255, 236, 120), (255, 120, 20), depth * 1.6)
    rgb = np.where((depth > 0.6)[..., None], mix((255, 120, 20), (120, 20, 10), (depth - 0.6) * 2.5), rgb)
    crust = (N2 > 0.62) & (depth > 0.15)
    rgb = np.where(crust[..., None], mix((40, 14, 10), (90, 30, 14), N3), rgb)
    img = paint(cover, rgb)
    glow = ((YS > surface - 5) & (YS <= surface)).astype(float)
    return over(img, paint(glow, col((255, 200, 90)), 0.55))


def heart_shape(scale, cx=CX, cy=CY):
    x = (XS - cx) / scale
    y = -(YS - cy) / scale + 0.25
    return (x * x + y * y - 1) ** 3 - x * x * y ** 3 <= 0


def heartbeat(p):
    """A red heart beating, widening from the middle until it fills the screen."""
    beat = 1 + 0.12 * math.sin(p * TAU * 2.5)
    scale = (8 + p * 190) * beat
    inside = heart_shape(scale)
    inner = heart_shape(scale * 0.86)
    rgb = mix((150, 10, 40), (255, 60, 100), 0.35 + 0.65 * N1)
    img = paint(inside.astype(float), rgb)
    img = over(img, paint((inside & ~inner).astype(float), col((255, 150, 180)), 0.8))
    return img


def heart_hole(q):
    """The screen red, a heart-shaped hole beating wider on the arena."""
    beat = 1 + 0.1 * math.sin(q * TAU * 2.0)
    scale = (2 + q * 165) * beat
    hole = heart_shape(scale)
    rim = heart_shape(scale * 1.12) & ~hole
    rgb = mix((110, 6, 30), (220, 40, 80), 0.3 + 0.7 * N1)
    img = paint((~hole).astype(float), rgb)
    return over(img, paint(rim.astype(float), col((255, 140, 170)), 0.9))


def flesh_ring(radius):
    """Flesh all round a round opening of `radius` (its lips darker, folds turning around it)."""
    r = np.hypot(XS - CX, YS - CY)
    ang = np.arctan2(YS - CY, XS - CX)
    edge = radius + 4 * np.sin(ang * 9) + 3 * (N1 - 0.5) * 4
    cover = (r > edge).astype(float)
    folds = 0.5 + 0.5 * np.sin(r * 0.18 - ang * 3 + N2 * 4)
    rgb = mix((96, 30, 54), (196, 110, 120), folds * 0.7 + N3 * 0.3)
    lips = (r > edge) & (r < edge + 10)
    rgb = np.where(lips[..., None], mix((70, 16, 36), (140, 60, 80), N2), rgb)
    veins = np.abs(np.sin(ang * 14 + r * 0.05 + N1 * 3)) < 0.06
    rgb = np.where((veins & (r > edge + 10))[..., None], col((150, 230, 70)), rgb)
    return paint(cover, rgb)


def shutters(p):
    """An airlock: four shutters from the four edges, meeting in a cross along the diagonals."""
    img = np.zeros((H, W, 4))
    off = (1 - p)
    # each shutter: the triangle from its edge to the middle, pushed back toward its edge by `off`
    steel = mix((70, 82, 100), (150, 166, 186), 0.4 + 0.6 * N2)
    for side in range(4):
        if side == 0:    # top
            u, v, depth = XS - CX, YS + off * CY, CY
            inside = (v >= 0) & (v <= depth - np.abs(u) * (CY / CX))
            edge_d = depth - np.abs(u) * (CY / CX) - v
        elif side == 1:  # bottom
            u, v, depth = XS - CX, (H - YS) + off * CY, CY
            inside = (v >= 0) & (v <= depth - np.abs(u) * (CY / CX))
            edge_d = depth - np.abs(u) * (CY / CX) - v
        elif side == 2:  # left
            u, v, depth = YS - CY, XS + off * CX, CX
            inside = (v >= 0) & (v <= depth - np.abs(u) * (CX / CY))
            edge_d = depth - np.abs(u) * (CX / CY) - v
        else:            # right
            u, v, depth = YS - CY, (W - XS) + off * CX, CX
            inside = (v >= 0) & (v <= depth - np.abs(u) * (CX / CY))
            edge_d = depth - np.abs(u) * (CX / CY) - v
        hazard = (edge_d < 9) & (np.mod(XS + YS, 14) < 7)
        rgb = np.where(hazard[..., None], col((255, 200, 40)), steel * (0.8 + 0.2 * side / 3))
        rgb = np.where(((edge_d < 9) & ~hazard)[..., None], col((28, 30, 36)), rgb)
        rivet = (np.mod(XS, 20) < 2) & (np.mod(YS, 20) < 2) & (edge_d > 14)
        rgb = np.where(rivet[..., None], col((210, 226, 240)), rgb)
        img = over(img, paint(inside.astype(float), rgb))
    return img


def portcullis(bottom, sparks=False, grate=False):
    """A gate falling from the top to `bottom` (px): a dark backing, iron bars, spikes at their feet (Titanus); the
    Forgeron's grate: tighter, embers glowing behind, sparks at its foot."""
    pitch = 14.0 if grate else 22.0
    spike = 10.0 if not grate else 5.0
    lower = bottom + spike * (1 - np.abs(np.mod(XS, pitch) / pitch - 0.5) * 2) * (np.mod(XS, pitch) < pitch)
    bar = np.abs(np.mod(XS, pitch) - pitch / 2) < (3.0 if not grate else 2.0)
    cross = np.abs(np.mod(YS - bottom, 30.0 if not grate else 12.0) - 6) < (3.0 if not grate else 1.5)
    backing = YS < bottom
    on_bar = bar & (YS < lower)
    if grate:
        back = mix((60, 10, 4), (255, 110, 30), N1 * 0.8 + N3 * 0.2)
        iron = mix((30, 26, 28), (90, 80, 76), N2)
    else:
        back = mix((14, 10, 10), (40, 26, 18), N1)
        iron = mix((70, 60, 54), (150, 126, 100), 0.3 + 0.7 * N2)
    img = paint(backing.astype(float), back)
    img = over(img, paint(((cross & backing) | on_bar).astype(float), iron))
    if sparks:
        rng = np.random.RandomState(int(bottom * 7) % 9973 + 5)
        spr = np.zeros((H, W))
        for _ in range(90):
            sx, sy = rng.rand() * W, bottom + rng.randn() * 10 - 4
            ix, iy = int(sx), int(sy)
            if 0 <= ix < W and 0 <= iy < H:
                spr[iy, ix] = 1.0
                if iy + 1 < H:
                    spr[iy + 1, ix] = 0.6
        img = over(img, paint(spr, col((255, 220, 120))))
    return img


def iris(radius, turn):
    """Eight golden blades round an octagonal opening of `radius`, turned by `turn` (radians)."""
    ang = np.arctan2(YS - CY, XS - CX) - turn
    r = np.hypot(XS - CX, YS - CY)
    sector = np.mod(ang, TAU / 8)
    # an octagon's apothem: radius * cos(pi/8) / cos(sector - pi/8)
    edge = radius * math.cos(math.pi / 8) / np.cos(sector - math.pi / 8)
    cover = (r > edge).astype(float)
    blade = np.floor(np.mod(ang, TAU) / (TAU / 8)).astype(int)
    tone = 0.55 + 0.45 * (blade % 2) * 0.6 + 0.2 * (sector / (TAU / 8))
    rgb = mix((120, 70, 10), (255, 214, 120), tone * 0.8 + N2 * 0.2)
    seam = sector < 0.05
    rgb = np.where(seam[..., None], col((70, 36, 6)), rgb)
    return paint(cover, rgb)


def vines(reach):
    """Two curtains of vines from the sides to `reach` (0..1 of half the screen), leafy, their edges ragged."""
    wob = 10 * np.sin(YS / 13.0) + 6 * (N1 - 0.5) * 3
    xl = reach * (CX + 14) + wob
    xr = W - reach * (CX + 14) + 10 * np.sin(YS / 11.0 + 2) + 6 * (N2 - 0.5) * 3
    cover = ((XS < xl) | (XS > xr)).astype(float)
    rgb = mix((14, 60, 26), (60, 150, 70), N2 * 0.7 + N3 * 0.3)
    leaf = (N3 > 0.66)
    rgb = np.where(leaf[..., None], mix((90, 190, 90), (160, 232, 150), N1), rgb)
    strand = np.abs(np.sin(XS * 0.35 + np.sin(YS * 0.05) * 3)) < 0.12
    rgb = np.where(strand[..., None], col((40, 96, 40)), rgb)
    return paint(cover, rgb)


def sand(level, draining=False):
    """An hourglass's frosted sand: its heap rising (a stream falling from the top's middle) or flowing away."""
    heap = 22 * np.clip(1 - np.abs(XS - CX) / CX, 0, 1)
    if draining:
        surface = level * (H + 40) - 20 + heap * 1.0 + 4 * np.sin(XS / 9.0)
    else:
        surface = H - level * (H + 40) + 20 - heap + 2 * np.sin(XS / 9.0)
    cover = (YS > surface)
    if not draining:
        cover = cover | ((np.abs(XS - CX) < 4 + level * 6) & (YS < surface + 2))
    grains = N3 * 0.5 + N2 * 0.5
    rgb = mix((150, 186, 210), (236, 248, 255), grains)
    sparkle = (np.mod(XS * 13 + YS * 7, 37) < 1)
    rgb = np.where(sparkle[..., None], col((255, 255, 255)), rgb)
    return paint(cover.astype(float), rgb)


def veil(bottom, alpha):
    """A violet veil falling from the top to `bottom`, its folds, its golden hem."""
    hem = bottom + 6 * np.sin(XS / 16.0) + 3 * np.sin(XS / 5.0)
    cover = (YS < hem).astype(float)
    folds = 0.5 + 0.5 * np.sin(XS / 9.0 + np.sin(YS / 30.0) * 2)
    rgb = mix((60, 20, 110), (170, 110, 240), folds * 0.8 + N1 * 0.2)
    img = paint(cover, rgb, alpha)
    band = ((YS < hem) & (YS > hem - 4)).astype(float)
    return over(img, paint(band, col((240, 200, 110)), min(1.0, alpha + 0.2)))


def page(edge, leaving):
    """A page of parchment: covering what is right of `edge` (turning in from the right) or, `leaving`, what is left of it
    (turned away to the left); its curl's shadow at the edge, lines of writing."""
    curl = 10 * np.sin(np.clip(YS / H, 0, 1) * math.pi)
    e = edge - curl if not leaving else edge + curl
    cover = (XS > e) if not leaving else (XS < e)
    paper = mix((196, 176, 136), (244, 234, 206), 0.5 + 0.5 * N1)
    line = (np.mod(YS, 12) < 2) & (np.mod(YS, 12) >= 0.5) & (N3 > 0.3) & (YS > 14) & (YS < H - 14)
    margin = (XS > e + 18) if not leaving else (XS < e - 18)
    rgb = np.where((line & margin)[..., None], col((90, 70, 50)), paper)
    shade = np.clip(1 - np.abs(XS - e) / 22.0, 0, 1)
    rgb = rgb * (1 - 0.45 * shade)[..., None]
    return paint(cover.astype(float), rgb)


def dial(angle, reveal):
    """The Sentinelle's dial: a golden needle at `angle` (radians from noon, clockwise), the dial dark behind where it
    went (or, `reveal`, where it has not yet gone), its golden hours round the edge."""
    a = np.mod(np.arctan2(XS - CX, -(YS - CY)), TAU)
    swept = a <= angle
    cover = (~swept) if reveal else swept
    r = np.hypot(XS - CX, YS - CY)
    face = mix((16, 12, 26), (44, 34, 60), N1 * 0.6 + np.clip(r / DIAG, 0, 1) * 0.4)
    hour = (np.mod(a + TAU / 24, TAU / 12) < 0.05) & (r > 60) & (r < 82)
    face = np.where(hour[..., None], col((255, 214, 120)), face)
    img = paint(cover.astype(float), face)
    # the needle: a golden blade from the middle to beyond the screen
    nx, ny = math.sin(angle), -math.cos(angle)
    along = (XS - CX) * nx + (YS - CY) * ny
    across = np.abs(-(XS - CX) * ny + (YS - CY) * nx)
    blade = (along > -10) & (across < 3.0 * (1 - np.clip(along / (DIAG * 1.1), 0, 1)) + 1.0)
    img = over(img, paint(blade.astype(float), col((255, 220, 130))))
    hub = r < 6
    return over(img, paint(hub.astype(float), col((255, 236, 170))))


def watch_lid(k):
    """A pocket watch's lid closing on its hinge at the top (k 0 open … 1 shut): its edge an arc coming down, engraved."""
    reach = k * (H * 1.75)
    arc = reach * np.sqrt(np.clip(1 - ((XS - CX) / (W * 0.62)) ** 2, 0, 1))
    cover = (YS < arc).astype(float)
    r = np.hypot(XS - CX, (YS - arc * 0.5) * 1.4)
    rings = np.abs(np.mod(r, 18) - 9) < 1.2
    rgb = mix((18, 12, 30), (70, 52, 100), N1 * 0.5 + 0.5 * np.clip(YS / max(1.0, reach), 0, 1))
    rgb = np.where(rings[..., None], col((150, 110, 230)), rgb)
    img = paint(cover, rgb)
    rim = ((YS < arc) & (YS > arc - 5)).astype(float)
    return over(img, paint(rim, col((210, 180, 255)), 0.9))


def motif(boss, kind, i):
    """The image `i` of a clip (« close » / « open ») of a boss's transition."""
    n = CLOSE if kind == "close" else OPEN
    if kind == "close":
        p = ease((i + 1) / n)
    else:
        q = ease(i / n)
    if boss == "skullmaw":
        img = skull_jaws(p) if kind == "close" else skull_jaws(1 - q)
    elif boss == "dreadfang":
        img = frost(p) if kind == "close" else frost(1.0 - 0.9 * q, melt=q)
    elif boss == "pyroclast":
        img = lava(p) if kind == "close" else lava(1 - q)
    elif boss == "heartbreaker":
        img = heartbeat(p) if kind == "close" else heart_hole(q)
    elif boss == "voidworm":
        img = flesh_ring((1 - p) * (DIAG + 20) - 10) if kind == "close" else flesh_ring(q * (DIAG + 20) - 10)
    elif boss == "graviton":
        img = shutters(p) if kind == "close" else shutters(1 - q)
    elif boss == "titanus":
        img = portcullis(p * (H + 14) - 4) if kind == "close" else portcullis((1 - q) * (H + 14) - 4)
    elif boss == "asterion_coeur":
        img = iris((1 - p) * (DIAG + 30) - 8, p * math.pi / 4) if kind == "close" else iris(q * (DIAG + 30) - 8, (1 - q) * math.pi / 4)
    elif boss == "jardinier":
        img = vines(p) if kind == "close" else vines(1 - q)
    elif boss == "colosse_givre":
        img = sand(p) if kind == "close" else sand(q, draining=True)
    elif boss == "forgeron_fourneau":
        img = portcullis(p * (H + 8) - 2, sparks=True, grate=True) if kind == "close" else \
            portcullis((1 - q) * (H + 8) - 2, sparks=q < 0.9, grate=True)
    elif boss == "pelerin":
        img = veil(p * (H + 12), 0.7 + 0.3 * p) if kind == "close" else veil((1 - q) * (H + 12), 1.0 - 0.3 * q)
    elif boss == "bibliothecaire":
        img = page(W - p * (W + 24), False) if kind == "close" else page((1 - q) * (W + 24), True)
    elif boss == "sentinelle_cadran":
        img = dial(p * TAU, False) if kind == "close" else dial(q * TAU, True)
    elif boss == "innomme":
        img = watch_lid(p) if kind == "close" else watch_lid(1 - q)
    else:
        raise KeyError(boss)
    if (kind == "close" and i == n - 1) or (kind == "open" and i == 0):
        img = full(img, FILL[boss])
    return quantize(img)


# ============================================================================ the doors
PALETTES = {
    # cap (dark, light), barrier (dark, light), accent
    "skullmaw": ((70, 40, 70), (150, 120, 140), (40, 12, 46), (236, 226, 200), (205, 160, 255)),
    "dreadfang": ((40, 70, 100), (120, 170, 210), (110, 180, 230), (236, 250, 255), (127, 246, 255)),
    "pyroclast": ((50, 24, 18), (120, 60, 40), (200, 60, 10), (255, 220, 110), (255, 138, 42)),
    "heartbreaker": ((70, 10, 30), (150, 50, 80), (130, 10, 40), (255, 90, 130), (255, 93, 143)),
    "voidworm": ((50, 30, 40), (120, 80, 90), (90, 30, 54), (190, 110, 120), (157, 255, 58)),
    "graviton": ((40, 46, 58), (130, 146, 166), (60, 70, 86), (150, 166, 186), (255, 200, 40)),
    "titanus": ((50, 40, 34), (130, 110, 90), (20, 14, 12), (160, 130, 100), (255, 176, 80)),
    "asterion_coeur": ((80, 50, 10), (200, 150, 70), (120, 70, 10), (255, 214, 120), (255, 210, 122)),
    "jardinier": ((40, 50, 30), (110, 130, 80), (20, 70, 30), (90, 190, 90), (143, 232, 160)),
    "colosse_givre": ((50, 70, 90), (150, 180, 200), (150, 186, 210), (236, 248, 255), (159, 246, 255)),
    "forgeron_fourneau": ((40, 34, 32), (110, 96, 90), (90, 20, 6), (255, 120, 30), (255, 180, 106)),
    "pelerin": ((40, 20, 60), (110, 80, 150), (60, 20, 110), (170, 110, 240), (240, 200, 110)),
    "bibliothecaire": ((70, 46, 26), (150, 110, 70), (196, 176, 136), (244, 234, 206), (255, 210, 122)),
    "sentinelle_cadran": ((60, 44, 20), (170, 130, 60), (20, 16, 30), (60, 48, 80), (255, 224, 138)),
    "innomme": ((24, 16, 36), (90, 70, 120), (18, 12, 30), (80, 60, 120), (200, 160, 255)),
    "kraken": ((20, 50, 66), (70, 140, 160), (14, 80, 110), (90, 200, 230), (120, 220, 255)),
    "liche": ((40, 50, 44), (140, 150, 130), (20, 40, 30), (120, 220, 160), (190, 255, 210)),
    "monolithe": ((60, 56, 50), (150, 140, 126), (90, 84, 76), (200, 190, 170), (230, 220, 200)),
    "phenix": ((80, 40, 10), (200, 120, 40), (200, 80, 10), (255, 220, 100), (255, 200, 90)),
    "pyrrhax": ((24, 18, 22), (80, 64, 70), (40, 20, 20), (255, 120, 40), (255, 150, 70)),
    "singularis": ((30, 16, 50), (100, 70, 160), (20, 6, 40), (150, 90, 255), (200, 150, 255)),
    "titan": ((70, 50, 24), (170, 130, 70), (110, 80, 40), (220, 170, 100), (255, 210, 140)),
}


def door_barrier(boss, rng):
    """The door's barrier (DW x (DH - 2 CAP)), in its gigaboss's style."""
    bw, bh = DW - 6, DH - 2 * CAP
    _, _, b0, b1, acc = PALETTES[boss]
    im = Image.new("RGBA", (bw, bh), b0 + (255,))
    d = ImageDraw.Draw(im)
    if boss in ("skullmaw",):
        for x in range(0, bw, 6):  # fangs from the top and from the bottom
            d.polygon([(x, 0), (x + 5, 0), (x + 2.5, bh * 0.45)], fill=b1 + (255,))
            d.polygon([(x + 3, bh), (x + 8, bh), (x + 5.5, bh * 0.55)], fill=b1 + (255,))
    elif boss in ("dreadfang", "colosse_givre"):
        for k in range(10):
            x0, y0 = rng.randint(0, bw), rng.randint(0, bh)
            d.line([(x0, y0), (x0 + rng.randint(-6, 7), y0 + rng.randint(4, 12))], fill=b1 + (255,), width=1)
        d.rectangle([1, 1, bw - 2, bh - 2], outline=b1 + (255,))
    elif boss in ("pyroclast", "phenix", "forgeron_fourneau"):
        for y in range(bh):
            t = (math.sin(y * 0.5) + 1) / 2
            c = tuple(int(b0[k] + (b1[k] - b0[k]) * t) for k in range(3))
            d.line([(0, y), (bw, y)], fill=c + (255,))
        if boss == "forgeron_fourneau":
            for x in range(1, bw, 5):
                d.line([(x, 0), (x, bh)], fill=(40, 34, 32, 255), width=2)
    elif boss in ("heartbreaker",):
        cx, cy = bw / 2, bh / 2
        d.polygon([(cx, cy + 8), (cx - 7, cy - 1), (cx - 4, cy - 6), (cx, cy - 3), (cx + 4, cy - 6), (cx + 7, cy - 1)], fill=b1 + (255,))
    elif boss in ("voidworm",):
        for y in range(0, bh, 5):
            d.arc([-4, y - 3, bw + 4, y + 5], 0, 180, fill=b1 + (255,))
    elif boss in ("graviton",):
        for k in range(-bh, bw, 6):
            d.line([(k, 0), (k + bh, bh)], fill=acc + (255,), width=2)
        d.rectangle([3, 3, bw - 4, bh - 4], fill=b1 + (255,))
    elif boss in ("titanus",):
        for x in range(1, bw, 5):
            d.line([(x, 0), (x, bh)], fill=b1 + (255,), width=2)
        for y in range(3, bh, 9):
            d.line([(0, y), (bw, y)], fill=b1 + (255,), width=1)
    elif boss in ("asterion_coeur",):
        cx, cy = bw / 2, bh / 2
        for k in range(8):
            a0 = k * TAU / 8
            d.polygon([(cx, cy), (cx + 20 * math.cos(a0), cy + 20 * math.sin(a0)), (cx + 20 * math.cos(a0 + 0.6), cy + 20 * math.sin(a0 + 0.6))],
                      fill=(b1 if k % 2 else tuple(int(v * 0.8) for v in b1)) + (255,))
    elif boss in ("jardinier",):
        for x in (4, 10, 15):
            for y in range(0, bh, 2):
                xx = x + int(2 * math.sin(y * 0.4 + x))
                d.point((xx, y), fill=b1 + (255,))
            for y in range(rng.randint(0, 5), bh, 7):
                d.ellipse([x - 2, y, x + 2, y + 3], fill=acc + (255,))
    elif boss in ("pelerin",):
        for x in range(0, bw, 3):
            d.line([(x, 0), (x, bh)], fill=(b1 if (x // 3) % 2 else b0) + (255,))
        d.line([(0, bh - 3), (bw, bh - 3)], fill=acc + (255,), width=2)
    elif boss in ("bibliothecaire",):
        d.rectangle([0, 0, bw - 1, bh - 1], fill=b1 + (255,))
        for y in range(4, bh - 2, 4):
            d.line([(3, y), (bw - 4, y)], fill=(120, 96, 70, 255))
    elif boss in ("sentinelle_cadran", "innomme"):
        cx, cy = bw / 2, bh / 2
        d.ellipse([cx - 8, cy - 8, cx + 8, cy + 8], fill=b1 + (255,), outline=acc + (255,))
        d.line([(cx, cy), (cx, cy - 6)], fill=acc + (255,), width=1)
        d.line([(cx, cy), (cx + 4, cy + 2)], fill=acc + (255,), width=1)
    elif boss in ("kraken",):
        for y in range(2, bh, 7):
            d.ellipse([bw / 2 - 3, y, bw / 2 + 3, y + 4], fill=b1 + (255,))
        d.line([(bw / 2, 0), (bw / 2, bh)], fill=b1 + (255,), width=2)
    elif boss in ("liche",):
        for x in range(2, bw, 6):
            d.line([(x, 0), (x, bh)], fill=(220, 220, 200, 255), width=2)
        d.rectangle([0, bh // 2 - 2, bw, bh // 2 + 2], fill=b1 + (255,))
    elif boss in ("monolithe",):
        d.rectangle([2, 2, bw - 3, bh - 3], fill=b1 + (255,))
        for y in range(6, bh, 8):
            d.line([(4, y), (bw - 5, y)], fill=b0 + (255,))
    elif boss in ("pyrrhax", "titan"):
        for y in range(0, bh, 5):
            for x in range((y // 5) % 2 * 3, bw, 6):
                d.arc([x - 1, y, x + 5, y + 6], 0, 180, fill=b1 + (255,))
    elif boss in ("singularis",):
        cx, cy = bw / 2, bh / 2
        for k in range(5):
            d.ellipse([cx - 2 - k * 2, cy - 4 - k * 4, cx + 2 + k * 2, cy + 4 + k * 4], outline=b1 + (255,))
    arr = np.array(im)
    # a light at its middle in its accent, soft
    ys, xs = np.mgrid[0:bh, 0:bw]
    g = np.clip(1 - np.hypot(xs - bw / 2, (ys - bh / 2) * 0.5) / (bw * 0.7), 0, 1) * 0.35
    for k in range(3):
        arr[..., k] = np.clip(arr[..., k] + (acc[k] - arr[..., k]) * g, 0, 255)
    return arr


def door_cap(boss, top):
    c0, c1, _, _, acc = PALETTES[boss]
    im = Image.new("RGBA", (DW, CAP), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.polygon([(0, 1), (DW - 1, 1), (DW - 1, CAP - 2), (DW - 4, CAP - 1), (3, CAP - 1), (0, CAP - 2)] if top else
              [(3, 0), (DW - 4, 0), (DW - 1, 1), (DW - 1, CAP - 1), (0, CAP - 1), (0, 1)], fill=c0 + (255,))
    d.rectangle([2, 2 if top else 2, DW - 3, CAP - 4], fill=c1 + (255,))
    d.rectangle([DW // 2 - 2, CAP // 2 - 1, DW // 2 + 1, CAP // 2], fill=acc + (255,))
    return np.array(im)


def door_frames(boss):
    """closed, opening (6), open, closing (6): the barrier withdrawing into its caps."""
    rng = np.random.RandomState(abs(hash_name(boss)) % (2 ** 31))
    barrier = door_barrier(boss, rng)
    top, bottom = door_cap(boss, True), door_cap(boss, False)
    bh = DH - 2 * CAP
    half = bh // 2

    def frame(k):  # k: 0 shut … DOOR_STEPS open
        f = np.zeros((DH, DW, 4), np.uint8)
        left = int(round(half * (1 - k / DOOR_STEPS)))
        if left > 0:
            f[CAP:CAP + left, 3:3 + barrier.shape[1]] = barrier[half - left:half]
            f[DH - CAP - left:DH - CAP, 3:3 + barrier.shape[1]] = barrier[bh - half:bh - half + left]
        f[0:CAP] = np.where(top[..., 3:4] > 0, top, f[0:CAP])
        f[DH - CAP:DH] = np.where(bottom[..., 3:4] > 0, bottom, f[DH - CAP:DH])
        return quantize(f.astype(np.float64) / 255.0)

    closed = [frame(0)]
    opening = [frame(k) for k in range(1, DOOR_STEPS + 1)]
    opened = [frame(DOOR_STEPS)]
    closing = [frame(DOOR_STEPS - k) for k in range(1, DOOR_STEPS + 1)]
    return closed, opening, opened, closing


def hash_name(s):
    h = 2166136261
    for ch in s.encode():
        h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
    return h


# ============================================================================ the sheets
def sheets():
    out = []
    for boss in RAID:
        clips = [("close", [motif(boss, "close", i) for i in range(CLOSE)], {"fps": CLOSE / 0.4, "loop": False}),
                 ("open", [motif(boss, "open", i) for i in range(OPEN)], {"fps": OPEN / 0.7, "loop": False})]
        out.append(("arena_entry_" + boss, W, H, [W // 2, H // 2], clips, max(CLOSE, OPEN), {}))
    clips, nexts = [], {}
    for boss in RAID + CAMPAIGN:
        closed, opening, opened, closing = door_frames(boss)
        clips += [(boss + "_closed", closed, {"fps": 1, "loop": False}),
                  (boss + "_opening", opening, {"fps": 14, "loop": False}),
                  (boss + "_open", opened, {"fps": 1, "loop": False}),
                  (boss + "_closing", closing, {"fps": 14, "loop": False})]
        nexts[boss + "_opening"] = boss + "_open"
        nexts[boss + "_closing"] = boss + "_closed"
    out.append(("arena_doors", DW, DH, [DW // 2, DH], clips, 14, nexts))
    return out


_CACHE = {}


def packed():
    if "s" not in _CACHE:
        res = []
        for name, fw, fh, pivot, clips, columns, nexts in sheets():
            img, meta = kit.pack(clips, fw, fh, columns)
            for clip, nxt in nexts.items():
                meta[clip]["next"] = nxt
            for m in meta.values():
                if "fps" in m:
                    m["fps"] = round(float(m["fps"]), 3)
            res.append((name, fw, fh, pivot, (img, meta)))
        _CACHE["s"] = res
    return _CACHE["s"]


def outputs():
    out = []
    for name, fw, fh, pivot, (img, meta) in packed():
        out += kit.sheet_entry(name, img, meta, fw, fh, pivot, folder=FOLDER)
    return out


def fresh_outputs():
    _CACHE.clear()
    return outputs()


def review(path):
    """Every transition (its clips, x1) and the doors (x3) on a dark background, labelled (French)."""
    font = ImageFont.truetype(os.path.join(kit.ASSETS, "fonts", "ChakraPetch-Regular.ttf"), 14)
    parts = []
    for name, fw, fh, pivot, (img, meta) in packed():
        if name == "arena_doors":
            im = Image.fromarray(img, "RGBA")
            im = im.resize((im.width * 3, im.height * 3), Image.NEAREST)
            parts.append(("Portes des arènes (24x64, x3) : fermée, ouverture, ouverte, fermeture", im))
        else:
            im = Image.fromarray(img, "RGBA").resize((img.shape[1] // 2, img.shape[0] // 2), Image.NEAREST)
            parts.append(("Transition « %s » : fermeture (8), ouverture (12), x0,5" % name[len("arena_entry_"):], im))
    w = max(im.width for _, im in parts) + 16
    h = sum(im.height + 30 for _, im in parts) + 8
    sheet = Image.new("RGBA", (w, h), (60, 70, 60, 255))
    d = ImageDraw.Draw(sheet)
    yy = 6
    for title, im in parts:
        d.text((8, yy), title, fill=(235, 240, 220, 255), font=font)
        sheet.alpha_composite(im, (8, yy + 22))
        yy += im.height + 30
    sheet.save(path)
    return path


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        errs = kit.check(fresh_outputs, "arena_art", "arena_art.py")
        print("\n".join(errs) or "OK")
        sys.exit(1 if errs else 0)
    if len(sys.argv) > 2 and sys.argv[1] == "--review":
        print(review(sys.argv[2]))
    else:
        kit.build(outputs)
        for rel, data in outputs():
            print(rel, len(data))
