"""The decor of L'Horloger's arenas and vestiaires (HORLOGER_REVISION 3, the owner's validated board « Arènes de
l'Horloger »): sprites/decor/horloger_decor.png + .json, the format of the planets' decor atlases (ASSET_SPEC section 9),
packed 1024 pixels wide (its set pieces are larger than a planet's props).

The brass of the Échappement's films (story_horloger_art.py: its palette, its gears) for every world of the watch:
  * the greenhouse: a pane of its glass roof, a shaft of light;
  * the glacier: an hourglass of ice whose gold sand runs (8 s), a gilded pillar of its neck;
  * the forge: the furnace's maw (its fire), its pendulum swinging behind the smith, a steam hammer, a conveyor;
  * the ruins: a sundial whose shadow turns backward;
  * the archives: a bookcase, the rose window turning slowly, a pointed stained-glass window, a page in flight, ink;
  * the dial and the workshop: gears that turn (three sizes), a wall clock, the giant open watch (its second hand
    trembling on the last second), its lid, a golden thread, the six niches of the worlds lighting one after the other.
Each painter returns an RGBA array (animated sprites: frames laid horizontally). Deterministic (fixed seeds, no clock).
Run: python3 tools/assetgen/environment/generate.py decor_horloger
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw

from helpers import ASSETS, save_json, save_png
import story_horloger_art as S

TAU = 2 * math.pi
ATLAS_W = 1024
GAP = 2
BR = S.BRASS
INK = (12, 6, 4, 255)


def rgba(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


def canvas(w, h):
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def arr(im):
    return np.array(im, np.uint8)


def strip(frames):
    """Frames side by side (the same size)."""
    return np.concatenate(frames, axis=1)


def ink_outline(a):
    """A dark outline around the opaque pixels of `a` (uint8 RGBA)."""
    m = a[..., 3] > 40
    o = S.dilate(m) & ~m
    out = a.copy()
    out[o] = INK
    return out


# ------------------------------------------------------------------ gears (the films' brass, turning)
def _gears(R, teeth, spokes, seed):
    def paint():
        return strip(S.gear_sheet(R, teeth, spokes, n=8, seed=seed))
    return paint


# ------------------------------------------------------------------ the greenhouse
def serre_vitre():
    """A pane of the glass roof: a brass frame, two mullions, green glass with its sheen."""
    w, h = 48, 96
    im, d = canvas(w, h)
    d.rectangle([0, 0, w - 1, h - 1], fill=rgba("#2c5a48", 70))
    for k in range(6):  # the sheen, diagonal
        x = 6 + k * 9
        d.line([(x, h - 1), (x + 20, 0)], fill=rgba("#c8ffe0", 26 if k % 2 else 42), width=3)
    for x in (0, 15, 31, 46):
        d.rectangle([x, 0, x + 1, h - 1], fill=rgba(BR[3]))
        d.line([(x, 0), (x, h - 1)], fill=rgba(BR[5]))
    for y in (0, 31, 63, 94):
        d.rectangle([0, y, w - 1, y + 1], fill=rgba(BR[3]))
        d.line([(0, y), (w - 1, y)], fill=rgba(BR[5]))
    return arr(im)


def rai_lumiere():
    """A shaft of light falling through the roof (soft, faint)."""
    w, h = 40, 176
    a = np.zeros((h, w, 4), np.uint8)
    X, Y = np.meshgrid(np.arange(w) + 0.5, np.arange(h) + 0.5)
    lean = Y * 0.12
    half = 8 + Y * 0.06
    t = np.clip(1.0 - np.abs(X - 12 - lean) / half, 0, 1) ** 1.5
    fade = np.clip(1.0 - Y / h, 0, 1) ** 0.8
    a[..., 0], a[..., 1], a[..., 2] = 236, 255, 208
    a[..., 3] = (t * fade * 70).astype(np.uint8)
    return a


# ------------------------------------------------------------------ the glacier
def sablier():
    """An hourglass of ice in a brass frame, its gold sand running from the top bulb to the bottom one (8 frames)."""
    w, h = 40, 76
    frames = []
    for f in range(8):
        u = f / 7.0
        im, d = canvas(w, h)
        d.rectangle([2, 0, w - 3, 4], fill=rgba(BR[4]))
        d.rectangle([2, h - 5, w - 3, h - 1], fill=rgba(BR[4]))
        d.line([(2, 0), (w - 3, 0)], fill=rgba(BR[6]))
        for x in (4, w - 6):
            d.rectangle([x, 5, x + 1, h - 6], fill=rgba(BR[3]))
        glass = [(7, 6), (w - 8, 6), (w // 2 + 2, h // 2), (w - 8, h - 7), (7, h - 7), (w // 2 - 2, h // 2)]
        d.polygon(glass, fill=rgba("#bfe8ff", 70), outline=rgba("#e8fbff", 200))
        top = 8 + int(u * 26)  # the sand of the top bulb sinks
        if top < h // 2 - 2:
            k = (top - 6) / float(h // 2 - 6)
            hw = (w // 2 - 9) * (1 - k) + 1
            d.polygon([(w // 2 - hw, top), (w // 2 + hw, top), (w // 2 + 1, h // 2 - 1), (w // 2 - 1, h // 2 - 1)], fill=rgba("#ffd27a"))
        if u < 0.98:
            d.line([(w // 2, h // 2), (w // 2, h - 8)], fill=rgba("#ffe6a8"), width=1)
        pile = int(3 + u * 22)  # the heap of the bottom bulb grows
        d.polygon([(10, h - 7), (w - 11, h - 7), (w // 2, h - 7 - pile)], fill=rgba("#f0b850"))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


def pilier_dore():
    w, h = 10, 64
    im, d = canvas(w, h)
    d.rectangle([2, 4, 7, h - 5], fill=rgba(BR[4]))
    d.line([(3, 4), (3, h - 5)], fill=rgba(BR[6]))
    d.line([(6, 4), (6, h - 5)], fill=rgba(BR[2]))
    for y in (0, h - 4):
        d.rectangle([0, y, w - 1, y + 3], fill=rgba(BR[5]))
    for y in range(10, h - 8, 9):
        d.line([(2, y), (7, y)], fill=rgba(BR[2]))
    return ink_outline(arr(im))


# ------------------------------------------------------------------ the forge
def gueule_fourneau():
    """The furnace's maw: an arch of bricks around its fire (6 frames)."""
    w, h = 96, 84
    frames = []
    rnd = np.random.RandomState(31)
    flick = rnd.rand(6, 7)
    for f in range(6):
        im, d = canvas(w, h)
        d.rectangle([4, 34, w - 5, h - 1], fill=rgba("#4a2a20"))
        d.pieslice([4, 4, w - 5, 64], 180, 360, fill=rgba("#4a2a20"))
        for y in range(8, h, 6):  # its bricks
            off = 0 if (y // 6) % 2 else 5
            d.line([(4, y), (w - 5, y)], fill=rgba("#2a1610"))
            for x in range(4 + off, w - 5, 10):
                d.line([(x, y), (x, y + 6)], fill=rgba("#2a1610"))
        d.rectangle([18, 40, w - 19, h - 1], fill=rgba("#140604"))
        d.pieslice([18, 22, w - 19, 58], 180, 360, fill=rgba("#140604"))
        glow = 0.85 + 0.15 * math.sin(f * TAU / 6)
        d.rectangle([22, 50, w - 23, h - 1], fill=rgba("#a02808", int(230 * glow)))
        for k in range(7):  # its flames
            x = 26 + k * 7
            fh = 10 + int(18 * flick[f, k])
            d.polygon([(x - 4, h - 1), (x + 4, h - 1), (x + (1 if k % 2 else -1), h - 1 - fh)], fill=rgba("#ff8a2a"))
            d.polygon([(x - 2, h - 1), (x + 2, h - 1), (x, h - 1 - fh // 2)], fill=rgba("#ffe08a"))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


def balancier_fourneau():
    """The forge's pendulum, swinging behind the smith (8 frames, from one side to the other and back)."""
    w, h = 64, 132
    frames = []
    for f in range(8):
        a = 0.42 * math.sin(f / 8.0 * TAU)
        im, d = canvas(w, h)
        px, py = w // 2, 4
        L = h - 22
        bx, by = px + math.sin(a) * L * 0.36, py + math.cos(a) * L
        d.line([(px, py), (bx, by)], fill=rgba(BR[3]), width=3)
        d.line([(px - 1, py), (bx - 1, by)], fill=rgba(BR[5]), width=1)
        d.ellipse([bx - 13, by - 13, bx + 13, by + 13], fill=rgba(BR[4]), outline=rgba(BR[2]))
        d.ellipse([bx - 7, by - 9, bx + 3, by - 1], fill=rgba(BR[6]))
        d.ellipse([px - 4, py - 3, px + 4, py + 5], fill=rgba(BR[5]))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


def marteau_pilon():
    """A steam hammer: its frame, its ram falling and rising (6 frames)."""
    w, h = 28, 72
    frames = []
    for f in range(6):
        drop = [0, 10, 26, 30, 18, 6][f]
        im, d = canvas(w, h)
        d.rectangle([1, 0, 4, h - 1], fill=rgba("#3a2a28"))
        d.rectangle([w - 5, 0, w - 2, h - 1], fill=rgba("#3a2a28"))
        d.rectangle([0, 0, w - 1, 6], fill=rgba("#5a4038"))
        d.rectangle([w // 2 - 2, 6, w // 2 + 1, 12 + drop], fill=rgba("#8a8a90"))
        d.rectangle([6, 12 + drop, w - 7, 30 + drop], fill=rgba("#6a5a58"))
        d.line([(6, 12 + drop), (w - 7, 12 + drop)], fill=rgba("#a89890"))
        if drop >= 26:
            d.line([(4, 31 + drop), (w - 5, 31 + drop)], fill=rgba("#ffd08a"))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


def tapis_roulant():
    w, h = 48, 12
    frames = []
    for f in range(4):
        im, d = canvas(w, h)
        d.rounded_rectangle([0, 2, w - 1, h - 1], radius=5, fill=rgba("#2a2224"))
        d.rectangle([3, 3, w - 4, 5], fill=rgba("#5a4a48"))
        for x in range(-8 + f * 2, w, 8):
            d.line([(x, 3), (x + 3, 5)], fill=rgba("#8a7a70"))
        for cx in (6, w // 2, w - 7):
            d.ellipse([cx - 3, 6, cx + 3, 11], fill=rgba(BR[3]))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


# ------------------------------------------------------------------ the ruins
def cadran_solaire():
    """A sundial seen from below, its shadow turning backward (8 frames)."""
    w, h = 96, 44
    frames = []
    for f in range(8):
        im, d = canvas(w, h)
        d.ellipse([2, 6, w - 3, h - 3], fill=rgba("#c9bfd8"), outline=rgba("#6a5a80"))
        d.ellipse([8, 10, w - 9, h - 7], outline=rgba("#8a7aa0"))
        for k in range(12):
            a = k / 12.0 * TAU
            x, y = w / 2 + math.cos(a) * (w / 2 - 10), h / 2 + 1 + math.sin(a) * (h / 2 - 8)
            d.line([(x, y), (w / 2 + math.cos(a) * (w / 2 - 6), h / 2 + 1 + math.sin(a) * (h / 2 - 5))], fill=rgba("#5a4a70"))
        a = -f / 8.0 * TAU  # backward
        d.line([(w / 2, h / 2 + 1), (w / 2 + math.cos(a) * (w / 2 - 12), h / 2 + 1 + math.sin(a) * (h / 2 - 9))], fill=rgba("#3a2a50", 220), width=3)
        d.polygon([(w / 2 - 3, h / 2 + 1), (w / 2 + 3, h / 2 + 1), (w / 2, 0)], fill=rgba(BR[4]))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


# ------------------------------------------------------------------ the archives
def rayonnage():
    """A bookcase of the nave: shelves of coloured books."""
    w, h = 64, 160
    im, d = canvas(w, h)
    d.rectangle([0, 0, w - 1, h - 1], fill=rgba("#2a1c18"))
    d.rectangle([0, 0, w - 1, 5], fill=rgba("#4a3228"))
    rnd = np.random.RandomState(7)
    cols = ["#6a2a24", "#2a4a6a", "#5a5a2a", "#3a2a4a", "#7a5a2a", "#2a5a4a"]
    for r in range(6):
        y0 = 8 + r * 25
        d.rectangle([3, y0 + 21, w - 4, y0 + 23], fill=rgba("#4a3228"))
        x = 5
        while x < w - 7:
            bw = 3 + rnd.randint(0, 3)
            bh = 14 + rnd.randint(0, 6)
            c = cols[rnd.randint(0, len(cols))]
            d.rectangle([x, y0 + 21 - bh, x + bw - 1, y0 + 20], fill=rgba(c))
            d.line([(x, y0 + 21 - bh + 3), (x + bw - 1, y0 + 21 - bh + 3)], fill=rgba("#d8b860"))
            x += bw + (1 if rnd.rand() < 0.7 else 0)
    return ink_outline(arr(im))


def rosace():
    """The rose window of the nave, turning slowly (8 frames: one twelfth of a turn)."""
    w = h = 96
    frames = []
    for f in range(8):
        im, d = canvas(w, h)
        c = w / 2.0
        d.ellipse([1, 1, w - 2, h - 2], fill=rgba("#2a1c18"), outline=rgba(BR[3]))
        rot = f / 8.0 * TAU / 12
        glass = ["#ffd27a", "#c84a3a", "#3a6ac8", "#e8b84a", "#7a3ac8", "#3aa878"]
        for k in range(12):
            a0 = rot + k / 12.0 * TAU
            pts = [(c, c)]
            for j in range(7):
                a = a0 + j / 6.0 * TAU / 12
                pts.append((c + math.cos(a) * 42, c + math.sin(a) * 42))
            d.polygon(pts, fill=rgba(glass[k % 6], 230))
            d.line([(c, c), (c + math.cos(a0) * 44, c + math.sin(a0) * 44)], fill=rgba(BR[2]), width=2)
        d.ellipse([c - 30, c - 30, c + 30, c + 30], outline=rgba(BR[4]), width=2)
        d.ellipse([c - 10, c - 10, c + 10, c + 10], fill=rgba("#fff0c0"), outline=rgba(BR[3]))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


def vitrail():
    """A pointed stained-glass window, lit."""
    w, h = 32, 64
    im, d = canvas(w, h)
    pts = [(2, h - 1), (2, 22), (w // 2, 1), (w - 3, 22), (w - 3, h - 1)]
    d.polygon(pts, fill=rgba("#2a1c18"))
    inner = [(5, h - 4), (5, 23), (w // 2, 5), (w - 6, 23), (w - 6, h - 4)]
    d.polygon(inner, fill=rgba("#ffd27a", 220))
    cols = ["#c84a3a", "#3a6ac8", "#e8b84a", "#7a3ac8"]
    for k, y in enumerate(range(26, h - 6, 8)):
        d.rectangle([6, y, w // 2 - 1, y + 6], fill=rgba(cols[k % 4], 200))
        d.rectangle([w // 2 + 1, y, w - 7, y + 6], fill=rgba(cols[(k + 2) % 4], 200))
    d.line([(w // 2, 6), (w // 2, h - 4)], fill=rgba(BR[2]), width=1)
    return ink_outline(arr(im))


def page_volante():
    w, h = 12, 10
    frames = []
    for f in range(4):
        im, d = canvas(w, h)
        s = [0, 2, 4, 2][f]
        d.polygon([(1, 2 + s // 2), (w - 2, 1), (w - 2, h - 2 - s // 2), (1, h - 2)], fill=rgba("#f0e6d2"))
        for y in range(3, h - 2, 2):
            d.line([(3, y), (w - 4, y)], fill=rgba("#8a7a6a"))
        frames.append(arr(im))
    return strip(frames)


def encre():
    w, h = 56, 8
    frames = []
    for f in range(4):
        im, d = canvas(w, h)
        g = [0, 3, 5, 3][f]
        d.ellipse([6 - g, 1, w - 7 + g, h - 1], fill=rgba("#0c0a1c", 220))
        d.ellipse([16, 2, 30, 5], fill=rgba("#3a3a6a", 200))
        frames.append(arr(im))
    return strip(frames)


# ------------------------------------------------------------------ the dial and the workshop
def _dial(d, c, R, numerals=True):
    d.ellipse([c - R, c - R, c + R, c + R], fill=rgba("#efe2c0"), outline=rgba(BR[3]), width=3)
    for k in range(60):
        a = k / 60.0 * TAU
        r0 = R - (7 if k % 5 == 0 else 4)
        d.line([(c + math.cos(a) * r0, c + math.sin(a) * r0), (c + math.cos(a) * (R - 2), c + math.sin(a) * (R - 2))],
               fill=rgba("#3a2a14"), width=2 if k % 5 == 0 else 1)
    if numerals:  # its twelve hours, a bar each (XII: a double one)
        for k in range(12):
            a = k / 12.0 * TAU - TAU / 4
            x, y = c + math.cos(a) * (R - 13), c + math.sin(a) * (R - 13)
            d.rectangle([x - 1, y - 3, x + (2 if k == 0 else 0), y + 3], fill=rgba("#3a2a14"))


def horloge_murale():
    """A wall clock whose hands turn (12 frames)."""
    w = h = 56
    frames = []
    for f in range(12):
        im, d = canvas(w, h)
        c = w / 2.0
        _dial(d, c, 25, numerals=False)
        a1 = f / 12.0 * TAU - TAU / 4
        a2 = f / 144.0 * TAU - TAU / 4 + 1.0
        d.line([(c, c), (c + math.cos(a1) * 19, c + math.sin(a1) * 19)], fill=rgba("#3a2a14"), width=2)
        d.line([(c, c), (c + math.cos(a2) * 12, c + math.sin(a2) * 12)], fill=rgba("#3a2a14"), width=3)
        d.ellipse([c - 2, c - 2, c + 2, c + 2], fill=rgba(BR[5]))
        frames.append(ink_outline(arr(im)))
    return strip(frames)


def montre_ouverte():
    """The giant open watch, stopped on the last second: its brass case, its dial over its movement (gears seen through
    the cut-out), its crown; its red second hand trembling without passing (4 frames)."""
    w = h = 192
    c = w / 2.0
    base_im, d = canvas(w, h)
    d.ellipse([4, 4, w - 5, h - 5], fill=rgba(BR[3]), outline=rgba(BR[1]), width=2)
    d.ellipse([10, 10, w - 11, h - 11], fill=rgba(BR[5]))
    _dial(d, c, 80)
    base = arr(base_im)
    # Its movement, seen through the dial's cut-out (lower half).
    hole = S.ell_mask(w, h, c, c + 34, 34, 26)
    for (gx, gy, R, sd) in ((c - 14, c + 30, 22, 1), (c + 20, c + 40, 15, 2), (c + 4, c + 18, 10, 3)):
        g = S.gear(R, 12 + R // 2, 5, sd * 0.3, seed=sd)
        gh, gw = g.shape[:2]
        x0, y0 = int(gx - gw / 2), int(gy - gh / 2)
        sub = base[y0:y0 + gh, x0:x0 + gw]
        m = (g[..., 3] > 0) & hole[y0:y0 + gh, x0:x0 + gw]
        sub[m] = g[m]
    rim = S.dilate(hole) & ~hole
    base[rim] = rgba(BR[2])
    frames = []
    for f in range(4):
        im = Image.fromarray(base.copy())
        d = ImageDraw.Draw(im)
        d.line([(c, c), (c + 6, c - 64)], fill=rgba("#3a2a14"), width=4)    # its hour hand
        d.line([(c, c), (c - 2, c - 76)], fill=rgba("#3a2a14"), width=3)    # its minute hand: one minute to
        a = -TAU / 4 - 0.105 + [0.0, 0.02, -0.01, 0.025][f]                  # the second hand, trembling short of XII
        d.line([(c - math.cos(a) * 14, c - math.sin(a) * 14), (c + math.cos(a) * 74, c + math.sin(a) * 74)], fill=rgba("#d82a2a"), width=2)
        d.ellipse([c - 5, c - 5, c + 5, c + 5], fill=rgba(BR[6]), outline=rgba(BR[2]))
        frames.append(ink_outline(np.array(im, np.uint8)))
    return strip(frames)


def couvercle_montre():
    """The watch's lid, open and tilted on its hinge (seen edge-on, its engraving)."""
    w, h = 160, 72
    im, d = canvas(w, h)
    d.ellipse([2, 2, w - 3, h - 3], fill=rgba(BR[4]), outline=rgba(BR[1]), width=2)
    d.ellipse([12, 8, w - 13, h - 9], outline=rgba(BR[6]), width=2)
    for k in range(8):
        a = k / 8.0 * TAU
        d.line([(w / 2, h / 2), (w / 2 + math.cos(a) * 50, h / 2 + math.sin(a) * 20)], fill=rgba(BR[3]))
    return ink_outline(arr(im))


def fil_dore():
    """A golden thread (laid along a line with a rotation)."""
    w, h = 4, 96
    im, d = canvas(w, h)
    d.line([(1, 0), (1, h - 1)], fill=rgba("#ffd27a"), width=1)
    d.line([(2, 0), (2, h - 1)], fill=rgba("#fff0b0", 160), width=1)
    return arr(im)


NICHE_WORLDS = ["serre", "glacier", "forge", "ruines", "archives", "cadran"]


def _niche(k):
    """The niche of a world: a picture of it in a brass frame, lit in its turn (12 frames, a world each two)."""
    w, h = 40, 56
    pic = Image.open(os.path.join(ASSETS, "stories", "horloger", "monde_%s.png" % NICHE_WORLDS[k])).convert("RGBA")
    pic = pic.crop((120, 30, 360, 270)).resize((28, 28), Image.BILINEAR)

    def paint():
        frames = []
        for f in range(12):
            lit = f // 2 == k
            im, d = canvas(w, h)
            d.rectangle([0, 10, w - 1, h - 1], fill=rgba("#1a1420"))
            d.pieslice([0, 0, w - 1, 22], 180, 360, fill=rgba("#1a1420"))
            p = pic if lit else Image.eval(pic, lambda v: v // 3)
            im.alpha_composite(p, (6, 16))
            d.rectangle([5, 15, 34, 44], outline=rgba(BR[5] if lit else BR[2]), width=1)
            d.rectangle([2, h - 8, w - 3, h - 1], fill=rgba(BR[4] if lit else BR[2]))
            frames.append(ink_outline(arr(im)))
        return strip(frames)
    return paint


# name: (painter, frames, fps, pivot, glow)  glow = (colour, radius, (ox, oy))
SPRITES = {
    "horloger_rouage_grand": (_gears(40, 24, 6, 1), 8, 4, "center", None),
    "horloger_rouage_moyen": (_gears(26, 16, 5, 2), 8, 5, "center", None),
    "horloger_rouage_petit": (_gears(16, 10, 4, 3), 8, 6, "center", None),
    "serre_vitre": (serre_vitre, 1, 0, "bottom", None),
    "serre_rai": (rai_lumiere, 1, 0, "top", None),
    "glacier_sablier": (sablier, 8, 1, "bottom", ("#ffd27a", 30, (0, -38))),
    "glacier_pilier": (pilier_dore, 1, 0, "bottom", ("#ffd27a", 16, (0, -32))),
    "forge_gueule": (gueule_fourneau, 6, 8, "bottom", ("#ff7a2a", 70, (0, -24))),
    "forge_balancier": (balancier_fourneau, 8, 4, "top", None),
    "forge_marteau": (marteau_pilon, 6, 6, "top", None),
    "forge_tapis": (tapis_roulant, 4, 8, "bottom", None),
    "ruines_cadran_solaire": (cadran_solaire, 8, 0.5, "center", ("#c9a8ff", 40, (0, 0))),
    "archives_rayonnage": (rayonnage, 1, 0, "bottom", None),
    "archives_rosace": (rosace, 8, 1, "center", ("#ffd27a", 70, (0, 0))),
    "archives_vitrail": (vitrail, 1, 0, "bottom", ("#ffd27a", 34, (0, -32))),
    "archives_page": (page_volante, 4, 6, "center", None),
    "archives_encre": (encre, 4, 1, "bottom", None),
    "cadran_horloge": (horloge_murale, 12, 2, "center", ("#ffe9a8", 34, (0, 0))),
    "montre_ouverte": (montre_ouverte, 4, 6, "center", ("#ffd27a", 110, (0, 0))),
    "montre_couvercle": (couvercle_montre, 1, 0, "center", None),
    "montre_fil": (fil_dore, 1, 0, "top", ("#ffd27a", 8, (0, 48))),
}
for _k, _w in enumerate(NICHE_WORLDS):
    SPRITES["niche_%s" % _w] = (_niche(_k), 12, 0.5, "bottom", None)


def pack(items):
    """Shelf packing, ATLAS_W wide. items: (name, w, h). Returns {name: (x, y)} and the atlas' height."""
    order = sorted(items, key=lambda it: (-it[2], -it[1], it[0]))
    pos, x, y, shelf = {}, 0, 0, 0
    for name, w, h in order:
        assert w <= ATLAS_W, name
        if x + w > ATLAS_W:
            x, y, shelf = 0, y + shelf + GAP, 0
        pos[name] = (x, y)
        x += w + GAP
        shelf = max(shelf, h)
    return pos, y + shelf


def build():
    imgs = {}
    for name, (fn, frames, fps, piv, glow) in SPRITES.items():
        img = fn()
        assert img.shape[1] % frames == 0, name
        imgs[name] = img
    pos, H = pack([(n, im.shape[1], im.shape[0]) for n, im in imgs.items()])
    atlas = np.zeros((H, ATLAS_W, 4), np.uint8)
    meta = {"texture": "sprites/decor/horloger_decor.png", "sprites": {}}
    for name, (fn, frames, fps, piv, glow) in SPRITES.items():
        im = imgs[name]
        x, y = pos[name]
        atlas[y:y + im.shape[0], x:x + im.shape[1]] = im
        fw, fh = im.shape[1] // frames, im.shape[0]
        pivot = {"bottom": [fw // 2, fh], "top": [fw // 2, 0], "center": [fw // 2, fh // 2]}[piv]
        e = {"rect": [x, y, fw, fh], "pivot": pivot, "frames": frames, "fps": fps}
        if glow:
            e["glow"], e["glowRadius"], e["glowOffset"] = glow[0], glow[1], list(glow[2])
        meta["sprites"][name] = e
    return atlas, meta


def generate():
    atlas, meta = build()
    return [save_png(atlas, "sprites/decor/horloger_decor.png"), save_json(meta, "sprites/decor/horloger_decor.json")]


if __name__ == "__main__":
    import sys
    sys.dont_write_bytecode = True
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    print("\n".join(generate()))
