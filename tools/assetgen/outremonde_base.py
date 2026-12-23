"""The images of L'Outremonde's base (étape 4, docs/OUTREMONDE.md « La base »), all drawn here, animated, deterministic
(no randomness):

* assets/sprites/objects/outremonde_meubles.png + assets/animations/outremonde_meubles.json: the furniture of the plot,
  one row per clip, 8 frames of 72 x 48 (three cells by two of 24 pixels: the largest piece, the greenhouse). Each
  piece is drawn from the lower left corner of its frame; a clip is named after its object in the catalogue
  (data/outremonde/objets.json), « <id>_ouvert » for a chest open, then the plot's own marks (a paving stone, a post).
* assets/sprites/objects/outremonde_brocante.png + assets/animations/outremonde_brocante.json: the keeper of the
  Brocante at the stall, 8 frames of 96 x 72 a row (waiting, greeting).

Drawn in the furniture's own pixels on a canvas several times finer, then reduced: the same drawing gives the sheets
2 or 4 times finer.

    python3 tools/assetgen/outremonde_base.py
        --scale 4 --out DIR   ONLY the sheets, 4 times finer (or 2), under DIR (same tree as assets/)
"""
import argparse
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import outremonde_objets as oo  # noqa: E402  (its helpers: the dark rim, the sheets, the animation files)

FRAMES = oo.FRAMES
CASE = 24           # a cell of the plot
FW, FH = 72, 48     # a frame of the furniture's sheet
S = 8               # supersampling: 8 fine pixels a pixel
TAU = 2 * math.pi


def rgba(c, a=255):
    return tuple(c[:3]) + (a,)


def mix(a, b, t):
    return oo.mix(a, b, t)


class Toile:
    """A canvas of w x h pixels drawn in its own pixels (floats), S times finer underneath."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def rect(self, x0, y0, x1, y1, c, r=0.0, a=255):
        box = [x0 * S, y0 * S, x1 * S - 1, y1 * S - 1]
        if box[2] < box[0] or box[3] < box[1]:
            return
        if r > 0:
            self.d.rounded_rectangle(box, radius=r * S, fill=rgba(c, a))
        else:
            self.d.rectangle(box, fill=rgba(c, a))

    def ell(self, x0, y0, x1, y1, c, a=255, outline=None, width=1.0):
        if outline is not None:
            self.d.ellipse([x0 * S, y0 * S, x1 * S, y1 * S], outline=rgba(outline, a), width=max(1, int(round(width * S))))
        else:
            self.d.ellipse([x0 * S, y0 * S, x1 * S, y1 * S], fill=rgba(c, a))

    def poly(self, pts, c, a=255):
        self.d.polygon([(x * S, y * S) for x, y in pts], fill=rgba(c, a))

    def line(self, pts, c, width=1.0, a=255):
        self.d.line([(x * S, y * S) for x, y in pts], fill=rgba(c, a), width=max(1, int(round(width * S))), joint="curve")

    def over(self, other):
        self.im.alpha_composite(other.im)
        self.d = ImageDraw.Draw(self.im)

    def layer(self):
        return Toile(self.w, self.h)

    def rim(self, width=1.0):
        """A dark rim of its own shape around what is drawn: readable on any background."""
        self.im = oo.outlined(self.im, max(1, int(round(width * S))))
        self.d = ImageDraw.Draw(self.im)
        return self

    def glow(self, x, y, rx, ry, c, a):
        g = Image.new("RGBA", self.im.size, (0, 0, 0, 0))
        ImageDraw.Draw(g).ellipse([(x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S], fill=rgba(c, int(max(0, min(255, a)))))
        self.im = Image.alpha_composite(g.filter(ImageFilter.GaussianBlur(min(rx, ry) * S * 0.45)), self.im)
        self.d = ImageDraw.Draw(self.im)

    def shine(self, x, y, rx, ry, c, a):
        """A soft light over what is drawn."""
        g = Image.new("RGBA", self.im.size, (0, 0, 0, 0))
        ImageDraw.Draw(g).ellipse([(x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S], fill=rgba(c, int(max(0, min(255, a)))))
        self.im.alpha_composite(g.filter(ImageFilter.GaussianBlur(min(rx, ry) * S * 0.45)))
        self.d = ImageDraw.Draw(self.im)

    def glint(self, t, strength=110):
        """A glint crossing what is drawn, `t` 0..1 (outside: none)."""
        if t < 0.0 or t > 1.0:
            return
        W, H = self.im.size
        gl = Image.new("L", (W, H), 0)
        gx = -0.3 * W + 1.6 * W * t
        ImageDraw.Draw(gl).polygon([(gx, 0), (gx + W * 0.1, 0), (gx + W * 0.1 - H * 0.5, H), (gx - H * 0.5, H)], fill=strength)
        gl = ImageChops.multiply(gl.filter(ImageFilter.GaussianBlur(S)), self.im.getchannel("A"))
        self.im = Image.alpha_composite(self.im, Image.merge("RGBA", (Image.new("L", (W, H), 255),) * 3 + (gl,)))
        self.d = ImageDraw.Draw(self.im)

    def frame(self, fw=FW, fh=FH):
        """In a frame of the sheet, from its lower left corner, at the scale asked."""
        cell = Image.new("RGBA", (fw * S, fh * S), (0, 0, 0, 0))
        cell.alpha_composite(self.im, (0, (fh - self.h) * S))
        return cell.resize((fw * oo.K, fh * oo.K), Image.LANCZOS)


WOOD, WOOD_D, WOOD_L = (156, 106, 58), (96, 62, 32), (208, 152, 96)
STONE, STONE_D, STONE_L = (125, 134, 192), (74, 80, 130), (207, 214, 255)
GOLD, GOLD_D, GOLD_L = (242, 195, 107), (156, 106, 30), (255, 232, 170)
CYAN, WATER = (57, 240, 216), (125, 227, 255)
INK = (20, 18, 44)


# ------------------------------------------------------------------------------------------------------- the chests
CHESTS = {
    # body, shade, band, light, halo
    "cbois": (WOOD, WOOD_D, (208, 138, 74), (255, 196, 128), (255, 206, 120)),
    "cfer": ((125, 138, 160), (74, 84, 104), (184, 195, 214), (236, 242, 250), (190, 215, 255)),
    "ccristal": ((63, 167, 201), (30, 100, 140), (125, 227, 255), (224, 250, 255), (125, 227, 255)),
    "clie": ((120, 96, 200), (72, 54, 128), (167, 139, 250), (221, 211, 255), (167, 139, 250)),
}


def chest(kind, t, lid):
    """A chest of the base: no lock (it is the player's), two handles; `lid` 0 closed, 1 open."""
    body, shade, band, light, halo = CHESTS[kind]
    c = Toile(24, 24)
    pulse = 0.5 + 0.5 * math.sin(TAU * t)
    x0, x1, yb, yt = 3, 21, 23, 12
    ly1 = yt - 7.0 * lid
    ly0 = ly1 - 6.0 * (1.0 - 0.4 * lid)
    c.rect(x0 - 0.5, ly0, x1 + 0.5, ly1 + 1, mix(body, light, 0.15), r=2.6)
    c.rect(x0 - 0.5, (ly0 + ly1) / 2, x1 + 0.5, ly1 + 1, mix(body, light, 0.15))
    c.rect(x0 - 0.5, ly1 - 0.6, x1 + 0.5, ly1 + 1, band)
    for bx in (6.5, 16):
        c.rect(bx, ly0 + 0.6, bx + 1.5, ly1 + 1, band)
    if lid > 0.05:
        c.rect(x0 + 0.8, ly1 + 1, x1 - 0.8, yt + 0.8, mix(shade, (0, 0, 0), 0.6))
        c.rect(x0 + 1.6, yt - 1.6, x1 - 1.6, yt + 0.8, mix(halo, (255, 255, 255), 0.4), a=int(150 + 80 * pulse))
    c.rect(x0, yt, x1, yb, body, r=1.4)
    c.rect(x0, yb - 3, x1, yb - 0.8, shade)
    c.rect(x0, yb - 1.4, x1, yb, mix(shade, (0, 0, 0), 0.3), r=0.7)
    c.rect(x0, yt, x1, yt + 1.5, band)
    for bx in (6.5, 16):
        c.rect(bx, yt, bx + 1.5, yb - 0.8, band)
    if kind == "cbois":
        for py in (16.5, 19):
            c.line([(x0 + 0.8, py), (x1 - 0.8, py)], mix(body, shade, 0.6), 0.45)
    if kind == "ccristal":
        for fx in (5, 12, 19):
            c.poly([(fx, yt + 2.4), (fx + 1.4, yt + 4.6), (fx, yt + 7.4), (fx - 0.9, yt + 4.6)], mix(body, light, 0.5))
    # The clasp: a plate (a rune that pulses on the linked chest).
    c.rect(10.3, yt + 0.8, 13.7, yt + 5, light, r=0.7)
    if kind == "clie":
        c.poly([(12, yt + 1.3), (13.2, yt + 2.9), (12, yt + 4.5), (10.8, yt + 2.9)], mix(CYAN, (255, 255, 255), 0.5 * pulse))
    else:
        c.rect(11.3, yt + 2.2, 12.7, yt + 3.6, shade, r=0.5)
    c.rim()
    if lid > 0.05:
        c.glow(12, yt - 3, 13, 8, halo, 70 + 60 * pulse)
    elif kind == "clie":
        c.glow(12, yt + 3, 9, 7, halo, 50 + 70 * pulse)
    if lid <= 0.05:
        c.glint(t * 2.0 if kind != "clie" else -1.0)
    return c


# --------------------------------------------------------------------------------------------------- the furniture
def bed(t):
    c = Toile(48, 24)
    br = math.sin(TAU * t)
    c.rect(3, 19, 45, 22, WOOD, r=0.8)                      # the frame
    for x in (4, 42):
        c.rect(x, 21, x + 2, 24, WOOD_D)
    c.rect(2, 6, 6, 23, WOOD, r=1.5)                        # the headboard
    c.rect(3, 8, 5, 17, WOOD_L, r=0.8)
    c.rect(44, 13, 46.5, 23, WOOD, r=1.0)
    c.rect(6, 14, 44.5, 19.5, (232, 238, 245), r=1.6)       # the mattress
    c.rect(7, 10.5, 17, 15, (255, 255, 255), r=2.0)         # the pillow
    c.rect(8.5, 11.5, 15, 13, (214, 224, 240), r=1.0)
    top = 11.6 - 0.5 * br                                   # the blanket breathes
    c.rect(18, top, 45, 19.5, (91, 74, 143), r=2.2)
    c.rect(18, top, 22, 19.5, (167, 139, 250), r=1.4)
    for i in range(3):                                      # three stars sewn on it
        sx = 27 + i * 6.5
        c.poly([(sx, top + 2.2), (sx + 0.9, top + 3.6), (sx, top + 5), (sx - 0.9, top + 3.6)], GOLD_L)
    c.rim()
    return c


def workbench(t):
    c = Toile(48, 24)
    c.rect(3, 9.5, 45, 12.5, WOOD_L, r=0.8)                 # the top
    c.rect(3, 11.5, 45, 12.5, WOOD)
    for x in (5, 40.5):
        c.rect(x, 12.5, x + 2.5, 24, WOOD_D)
    c.rect(7.5, 18, 40.5, 19.8, WOOD_D)
    c.rect(9, 13.5, 21, 17.5, WOOD, r=0.6)                  # a drawer
    c.ell(14.2, 14.8, 15.8, 16.4, GOLD)
    # A vise at the left, a gear turning at the right, a hammer that taps.
    c.rect(5.5, 5.5, 8, 9.5, (125, 138, 160), r=0.5)
    c.rect(10.5, 6.5, 12.5, 9.5, (125, 138, 160), r=0.5)
    c.line([(8, 7.5), (10.5, 7.5)], (74, 84, 104), 0.9)
    gx, gy, a0 = 36.5, 5.2, TAU * t / 2.0
    for k in range(8):
        a = a0 + k * TAU / 8
        c.line([(gx, gy), (gx + math.cos(a) * 4.4, gy + math.sin(a) * 4.4)], GOLD_D, 1.5)
    c.ell(gx - 3.2, gy - 3.2, gx + 3.2, gy + 3.2, GOLD)
    c.ell(gx - 1.2, gy - 1.2, gx + 1.2, gy + 1.2, INK)
    hit = max(0.0, math.sin(TAU * t * 2.0))
    ang = -0.95 + 0.75 * hit
    hx, hy = 20.5, 9.2
    ex, ey = hx + math.cos(ang) * 8.5, hy + math.sin(ang) * 8.5
    c.line([(hx, hy), (ex, ey)], WOOD_D, 1.2)
    px, py = -math.sin(ang), math.cos(ang)
    c.poly([(ex - px * 2.6 - math.cos(ang) * 1.3, ey - py * 2.6 - math.sin(ang) * 1.3), (ex + px * 2.6 - math.cos(ang) * 1.3, ey + py * 2.6 - math.sin(ang) * 1.3),
            (ex + px * 2.6 + math.cos(ang) * 1.3, ey + py * 2.6 + math.sin(ang) * 1.3), (ex - px * 2.6 + math.cos(ang) * 1.3, ey - py * 2.6 + math.sin(ang) * 1.3)],
           (184, 195, 214))
    c.rim()
    return c


def greenhouse(t, growth=0.0):
    """`growth` 0: empty beds; 0..1: a plant of life growing; 1: its fruit ready."""
    c = Toile(72, 48)
    frame, glass = (63, 167, 201), (216, 246, 255)
    back = c.layer()
    back.rect(5, 19, 67, 45, glass, a=70)
    back.poly([(5, 19), (36, 4), (67, 19)], glass, a=70)
    c.over(back)
    c.rect(4, 42, 68, 48, WOOD, r=1.0)                      # the bed of earth
    c.rect(6, 40.5, 66, 43.5, (74, 54, 44), r=1.0)
    sway = math.sin(TAU * t) * 1.3
    for i, px in enumerate((16, 36, 56)):                   # three plants (the middle one is the plant of life)
        g = growth if i == 1 else 0.35
        if g <= 0.0:
            continue
        hgt = 5 + 17 * g
        tipx = px + sway * (0.5 + g)
        c.line([(px, 41), (px + sway * 0.3, 41 - hgt * 0.5), (tipx, 41 - hgt)], (61, 138, 74), 1.3)
        for k in range(int(1 + 3 * g)):
            ly = 41 - hgt * (0.3 + 0.22 * k)
            side = 1 if k % 2 else -1
            lx = px + sway * 0.4 * (0.3 + 0.22 * k)
            c.poly([(lx, ly), (lx + side * 4.6, ly - 2.2), (lx + side * 2.2, ly + 1.2)], (142, 224, 122))
        if i == 1 and g >= 0.99:
            pul = 0.5 + 0.5 * math.sin(TAU * t)
            c.ell(tipx - 2.6, 41 - hgt - 3.4, tipx + 2.6, 41 - hgt + 1.8, mix((255, 143, 163), (255, 220, 228), pul))
    for x in (4, 24.5, 46, 66.5):                           # the posts
        c.rect(x, 19, x + 1.5, 42, frame)
    c.rect(4, 18.2, 68, 19.8, frame)
    c.rect(4, 30, 68, 31, frame, a=200)
    c.line([(4.5, 19), (36, 3.8), (67.5, 19)], frame, 1.6)
    c.line([(36, 4), (36, 19)], frame, 1.0)
    c.line([(20, 11.5), (20, 19)], frame, 0.8)
    c.line([(52, 11.5), (52, 19)], frame, 0.8)
    c.rim()
    c.glint((t * 1.6) % 1.6, 70)
    return c


def showcase(t, trophy=False):
    c = Toile(48, 48)
    glass = (216, 246, 255)
    c.rect(4, 6, 44, 46, mix(WOOD_D, INK, 0.4), r=1.5)      # the back of the cabinet
    c.rect(6, 9, 42, 39, (36, 30, 72))
    c.rect(6, 23.2, 42, 24.8, WOOD)                         # a shelf
    if trophy:
        pul = 0.5 + 0.5 * math.sin(TAU * t)
        for cx, cy in ((24, 22.8),):
            c.rect(cx - 3.2, cy - 2.2, cx + 3.2, cy, GOLD_D, r=0.5)
            c.rect(cx - 0.9, cy - 5, cx + 0.9, cy - 2, GOLD)
            c.poly([(cx - 5, cy - 12.5), (cx + 5, cy - 12.5), (cx + 3.2, cy - 5.6), (cx - 3.2, cy - 5.6)], mix(GOLD, GOLD_L, pul))
            c.ell(cx - 7.2, cy - 12, cx - 3.6, cy - 7.6, None, outline=GOLD, width=0.9)
            c.ell(cx + 3.6, cy - 12, cx + 7.2, cy - 7.6, None, outline=GOLD, width=0.9)
            c.poly([(cx, cy - 11.4), (cx + 1.2, cy - 9.6), (cx, cy - 7.8), (cx - 1.2, cy - 9.6)], (255, 255, 255))
    else:
        for cx in (15, 33):                                 # two empty stands waiting
            c.rect(cx - 2.6, 21.4, cx + 2.6, 23.2, mix(GOLD_D, INK, 0.5), r=0.4)
    for cx in (14, 24, 34):
        c.rect(cx - 2.2, 37.2, cx + 2.2, 39, mix(GOLD_D, INK, 0.5), r=0.4)
    front = c.layer()
    front.rect(6, 9, 42, 39, glass, a=46)
    c.over(front)
    c.rect(4, 5, 44, 9, GOLD, r=1.2)                        # the gold cornice and the plinth
    c.rect(4, 7.6, 44, 9, GOLD_D)
    c.rect(4, 39, 44, 46, WOOD, r=1.0)
    c.rect(4, 39, 44, 40.6, GOLD_D)
    c.rect(20, 41.6, 28, 44, GOLD, r=0.6)
    for x in (4, 23.2, 42):
        c.rect(x, 9, x + 1.8 if x != 23.2 else x + 1.6, 39, GOLD_D if x != 23.2 else mix(GOLD_D, INK, 0.2))
    for x in (5, 40):
        c.rect(x, 46, x + 3, 48, WOOD_D)
    c.rim()
    if trophy:
        c.shine(24, 15, 10, 9, GOLD_L, 60 + 50 * math.sin(TAU * t))
    c.glint((t * 1.5) % 1.5, 90)
    return c


def teleporter(t):
    c = Toile(48, 48)
    pul = 0.5 + 0.5 * math.sin(TAU * t)
    c.rect(4, 42, 44, 48, STONE_D, r=1.4)                   # the pad
    c.rect(7, 40.5, 41, 43.5, STONE, r=1.2)
    c.rect(11, 41.2, 37, 42.4, mix(CYAN, (255, 255, 255), 0.4 * pul))
    for x, side in ((6, 1), (39, -1)):                      # two pylons
        c.rect(x, 12, x + 3, 41, STONE, r=1.0)
        c.rect(x + (2 if side > 0 else 0), 12, x + (3 if side > 0 else 1), 41, STONE_D)
        c.poly([(x - 1, 12), (x + 4, 12), (x + 1.5, 6)], (167, 139, 250))
        for k in range(3):
            on = ((t * 8 + k * (1 if side > 0 else 2)) % 3) < 1.2
            c.rect(x + 0.8, 18 + k * 7, x + 2.2, 21 + k * 7, CYAN if on else mix(CYAN, STONE_D, 0.7), r=0.4)
    c.rim()
    ring = c.layer()                                        # the gate: two arcs turning in a ring of light
    cx, cy, rx, ry = 24, 24, 10.5, 14
    ring.ell(cx - rx, cy - ry, cx + rx, cy + ry, None, outline=(167, 139, 250), width=1.6, a=230)
    a0 = TAU * t
    for k, col in ((0, CYAN), (1, (255, 255, 255))):
        pts = []
        for i in range(13):
            a = a0 + k * math.pi + i * 0.11
            rr = 0.72 - 0.012 * i
            pts.append((cx + math.cos(a) * rx * rr, cy + math.sin(a) * ry * rr))
        ring.line(pts, col, 1.4)
    for k in range(5):
        a = -a0 * 1.5 + k * TAU / 5
        px, py = cx + math.cos(a) * rx * 0.4, cy + math.sin(a) * ry * 0.4
        ring.ell(px - 0.8, py - 0.8, px + 0.8, py + 0.8, (221, 211, 255))
    ring.glow(cx, cy, rx * 0.95, ry * 0.95, CYAN, 80 + 50 * pul)
    c.over(ring)
    return c


def fountain(t):
    c = Toile(48, 48)
    c.rect(5, 37, 43, 47, STONE, r=2.5)                     # the basin
    c.rect(5, 43, 43, 47, STONE_D, r=1.6)
    c.rect(3.5, 35, 44.5, 38.5, STONE_L, r=1.5)
    c.rect(7, 36, 41, 37.6, WATER)
    for k in range(4):                                      # the water shimmers
        wx = 9 + ((k * 8.3 + t * 16) % 30)
        c.rect(wx, 36.3, wx + 2.6, 36.9, (255, 255, 255), a=210)
    c.rect(21.5, 18, 26.5, 36, STONE, r=1.2)                # the column and its bowl
    c.rect(24.6, 18, 26.5, 36, STONE_D)
    c.rect(14, 15, 34, 19, STONE_L, r=1.8)
    c.rect(14, 17.4, 34, 19, STONE)
    c.rect(16, 15.6, 32, 16.6, WATER)
    c.poly([(24, 5.5), (26.4, 9.5), (24, 13.5), (21.6, 9.5)], CYAN)      # the crystal the water comes from
    c.poly([(24, 7), (25.2, 9.5), (24, 12), (23.3, 9.5)], (255, 255, 255))
    c.rect(22.6, 13, 25.4, 15.6, STONE_D, r=0.5)
    c.rim()
    w = c.layer()
    for side in (-1, 1):                                    # two falls from the bowl, their drops going down
        x = 24 + side * 9.2
        w.rect(x - 0.9, 18.6, x + 0.9, 36.2, WATER, a=170)
        for k in range(4):
            dy = 18.6 + ((k / 4.0 + t) % 1.0) * 17.0
            w.rect(x - 0.9, dy, x + 0.9, dy + 2.2, (255, 255, 255), a=220)
        sp = 0.5 + 0.5 * math.sin(TAU * (t * 2 + (0.3 if side > 0 else 0.0)))
        w.ell(x - 2.2 - sp, 34.6 - sp, x + 2.2 + sp, 36.8, (255, 255, 255), a=150)
    w.glow(24, 9.5, 7, 7, CYAN, 70 + 50 * math.sin(TAU * t))
    c.over(w)
    return c


def kennel(t):
    c = Toile(48, 24)
    c.rect(5, 9, 31, 24, (216, 178, 122), r=1.0)            # the house
    for y in (13, 17, 21):
        c.line([(5.4, y), (30.6, y)], (176, 138, 88), 0.45)
    c.poly([(2.5, 10.5), (18, 0.8), (33.5, 10.5), (31.5, 12), (18, 3.6), (4.5, 12)], (57, 190, 180))
    c.poly([(5, 10.2), (18, 2.2), (31, 10.2)], (216, 178, 122))
    c.rect(12.5, 12.5, 23.5, 24, INK, r=5.2)                # its door
    c.rect(12.5, 18.5, 23.5, 24, INK)
    blink = 0.2 if abs(t - 0.6) < 0.07 else 1.0             # two eyes in the dark
    for ex in (15.8, 20.2):
        c.ell(ex - 1.0, 17.4 - 1.0 * blink, ex + 1.0, 17.4 + 1.0 * blink, GOLD_L)
    c.ell(16.4, 5.6, 19.6, 8.8, (255, 159, 208))            # a paw print over the door
    c.rect(35, 19.5, 45, 24, (57, 190, 180), r=1.4)         # the bowl
    c.rect(36.2, 18.6, 43.8, 20.4, mix(GOLD, WOOD, 0.3), r=0.8)
    st = math.sin(TAU * t)
    c.poly([(40, 12.5 - st), (41, 14.6 - st), (40, 16.7 - st), (39, 14.6 - st)], GOLD_L)   # a treat's sparkle
    c.rim()
    return c


def lamp(t):
    c = Toile(24, 48)
    fl = 0.5 + 0.5 * math.sin(TAU * (2 * t + 0.13))
    c.rect(7, 44.5, 17, 48, (74, 70, 88), r=1.2)            # the foot
    c.rect(11, 16, 13, 45, (143, 138, 153))
    c.rect(12.2, 16, 13, 45, (74, 70, 88))
    c.rect(8, 14, 16, 16.4, (74, 70, 88), r=0.8)
    c.rect(7, 4, 17, 14.4, (143, 138, 153), r=2.0)          # the lantern
    c.rect(8.6, 5.6, 15.4, 12.8, mix((255, 224, 138), (255, 250, 220), fl), r=1.2)
    fh = 3.2 + 0.9 * fl
    c.poly([(12, 11.6 - fh), (13.8, 10.6), (12, 12), (10.2, 10.6)], (255, 159, 67))
    c.rect(9, 2.4, 15, 4.6, (74, 70, 88), r=1.0)
    c.ell(10.8, 0.6, 13.2, 3, None, outline=(143, 138, 153), width=0.7)
    c.rim()
    c.glow(12, 9.5, 11, 11, (255, 224, 138), 80 + 60 * fl)
    return c


def potted(t):
    c = Toile(24, 24)
    sw = math.sin(TAU * t) * 1.2
    c.poly([(6.5, 14.5), (17.5, 14.5), (15.6, 23.6), (8.4, 23.6)], (184, 110, 70))    # the pot
    c.rect(5.6, 13, 18.4, 15.6, (208, 138, 92), r=0.8)
    c.rect(8.6, 21.6, 15.4, 23.6, (132, 76, 48), r=0.6)
    for k, (dx, hgt, col) in enumerate(((-5.5, 8.5, (61, 158, 94)), (5.5, 8.0, (61, 158, 94)), (-2.4, 11.6, (111, 213, 138)), (2.6, 11.0, (111, 213, 138)),
                                        (0.0, 12.6, (142, 224, 122)))):
        tipx, tipy = 12 + dx + sw * (0.4 + hgt / 14.0), 13.4 - hgt
        c.poly([(11 + dx * 0.2, 13.4), (13 + dx * 0.2, 13.4), (tipx + 1.6, tipy + 3.2), (tipx, tipy), (tipx - 1.6, tipy + 3.2)], col)
    bx, by = 12 + sw * 1.2, 2.2
    c.ell(bx - 1.6, by - 1.2, bx + 1.6, by + 2.0, (255, 159, 208))                    # a bud
    c.rim()
    return c


def rug(t):
    c = Toile(48, 24)
    c.rect(3, 20.4, 45, 24, (176, 74, 134), r=0.9)
    c.rect(5, 21.2, 43, 23.2, (116, 44, 92), r=0.5)
    for k in range(6):                                      # gold diamonds, a light running along them
        cx = 8.5 + k * 6.2
        lit = max(0.0, 1.0 - abs(((t * 8) % 8) - k) * 0.9)
        c.poly([(cx, 21.1), (cx + 1.7, 22.2), (cx, 23.3), (cx - 1.7, 22.2)], mix(GOLD, (255, 255, 255), lit * 0.8))
    for k in range(4):                                      # the tassels
        for x0 in (1.2, 45.2):
            c.rect(x0, 20.8 + k * 0.8, x0 + 1.6, 21.2 + k * 0.8, GOLD_L)
    c.rim(0.8)
    return c


def statue(t):
    """The statue of a guardian beaten: L'Aïeule-Racine in stone — a stump of roots, a crest, a heart of sap."""
    c = Toile(24, 48)
    st, sd, sl = (160, 168, 214), (96, 104, 156), (207, 214, 255)
    c.rect(3, 40, 21, 48, sd, r=1.2)                        # the pedestal
    c.rect(4.5, 37, 19.5, 41, st, r=1.0)
    c.rect(7, 43, 17, 45.4, GOLD_D, r=0.5)
    c.poly([(6.5, 37), (17.5, 37), (16, 20), (8, 20)], st)  # the trunk
    c.poly([(13, 37), (17.5, 37), (16, 20), (13.5, 20)], sd)
    for sx, ex in ((7.5, 3.5), (16.5, 20.5)):               # two roots for arms
        c.line([(sx, 26), ((sx + ex) / 2, 29.5), (ex, 25)], st, 1.8)
    c.ell(5.5, 8.5, 18.5, 22, st)                           # the head
    c.ell(12, 9.5, 18.5, 22, sd)
    c.ell(6.5, 9.5, 16, 20.5, st)
    for k, (dx, hh) in enumerate(((-4.2, 5.0), (-1.6, 7.6), (1.4, 8.4), (4.2, 5.6))):   # the crest of branches
        c.line([(12 + dx * 0.7, 10.5), (12 + dx, 10.5 - hh)], sl if k < 2 else st, 1.3)
    for ex in (9.4, 14.2):
        c.ell(ex - 1.1, 13.6, ex + 1.1, 16, INK)
    c.line([(9.6, 18.4), (12, 19.2), (14.4, 18.4)], sd, 0.6)
    pul = 0.5 + 0.5 * math.sin(TAU * t)                     # the heart of sap, in stone, a faint light left in it
    c.poly([(12, 27), (14.2, 30), (12, 33), (9.8, 30)], mix(sl, (142, 224, 122), 0.25 + 0.45 * pul))
    c.rim()
    c.glint((t * 1.7) % 1.7, 70)
    return c


# ------------------------------------------------------------------------------------------------ the plot's marks
def paving(t):
    """The ground of the plot: a paving stone a cell wide, a rune that lights now and then."""
    c = Toile(24, 24)
    c.rect(0.4, 20.5, 23.6, 24, (112, 100, 150), r=0.8)
    c.rect(0.4, 22.6, 23.6, 24, (74, 64, 110), r=0.5)
    c.rect(1.4, 20.9, 22.6, 21.6, (150, 140, 190), a=200)
    lit = max(0.0, math.sin(TAU * t))
    c.poly([(12, 21.3), (13.6, 22.3), (12, 23.3), (10.4, 22.3)], mix((150, 140, 190), GOLD_L, lit))
    return c


def post(t):
    """A post at each end of the plot: a stake, a little lantern, a pennant."""
    c = Toile(24, 48)
    fl = 0.5 + 0.5 * math.sin(TAU * (t + 0.2))
    c.rect(10.8, 22, 13.2, 48, WOOD_D, r=0.6)
    c.rect(10.8, 22, 12, 48, WOOD)
    c.rect(9.2, 20.5, 14.8, 23, WOOD_L, r=0.8)
    wave = math.sin(TAU * t)
    c.poly([(13.2, 24.5), (21 + wave * 0.6, 26.4 + wave * 0.8), (13.2, 29.5)], (176, 74, 134))
    c.rect(9.6, 13.6, 14.4, 20.6, GOLD_D, r=1.0)
    c.rect(10.5, 14.6, 13.5, 19.6, mix((255, 224, 138), (255, 252, 230), fl), r=0.6)
    c.ell(10.9, 11.6, 13.1, 13.8, None, outline=GOLD_D, width=0.6)
    c.rim()
    c.glow(12, 17, 7, 7, (255, 224, 138), 60 + 50 * fl)
    return c


# ----------------------------------------------------------------------------------------------- the Brocante's stall
SW, SH = 96, 72


def brocante_frame(t, wave):
    """The keeper of the Brocante — a snail whose shell is a chest of drawers — behind a table of odds and ends. `wave`
    0..1: a feeler raised in greeting, the top drawer sliding out."""
    c = Toile(SW, SH)
    bob = math.sin(TAU * t)
    teal, teal_d, cream = (57, 190, 180), (30, 120, 116), (240, 228, 196)
    yb = 71
    # The posts and the awning, patched.
    for px in (8, 85):
        c.rect(px, 12, px + 3, yb, WOOD_D)
    c.poly([(3, 15), (93, 15), (89, 4), (7, 4)], teal)
    for i in range(9):
        x0 = 3 + i * 10
        col = cream if i % 2 else teal_d
        c.poly([(x0, 15), (x0 + 10, 15), (x0 + 5, 20 + 0.6 * math.sin(TAU * (t + i / 9.0)))], col)
        if i % 2:
            c.poly([(x0 + 1.2, 15), (x0 + 8.8, 15), (7 + i * 9.1 + 8, 4), (7 + i * 9.1 + 1, 4)], cream)
    c.rect(30, 6.5, 37, 12, (176, 74, 134), r=0.8)           # a patch sewn on it
    # The keeper: the shell (a chest of three drawers), the body, two feelers with eyes.
    sx, sy = 50, 30 + 0.6 * bob
    c.rect(sx, sy, sx + 22, sy + 25, WOOD, r=3.0)
    c.rect(sx + 16, sy, sx + 22, sy + 25, WOOD_D, r=3.0)
    for k in range(3):
        out = 2.4 * wave if k == 0 else 0.0
        dy = sy + 2.5 + k * 7.4
        c.rect(sx + 2 - out, dy, sx + 17 - out, dy + 5.6, WOOD_L, r=0.8)
        c.ell(sx + 8.4 - out, dy + 1.8, sx + 10.6 - out, dy + 4, GOLD)
    body = (150, 200, 150)
    c.rect(30, 46 + 0.6 * bob, 58, 57, body, r=4.5)
    c.ell(27, 34 + 0.8 * bob, 43, 54 + 0.6 * bob, body)
    hx, hy = 35, 40 + 0.8 * bob
    for k, fx in enumerate((-3.2, 3.6)):
        lift = (5.5 * wave + 1.2 * math.sin(TAU * t * 2)) if (k == 1 and wave > 0.05) else 0.0
        tx, ty = hx + fx * 1.6, hy - 11 - lift + 0.8 * math.sin(TAU * (t + k * 0.3))
        c.line([(hx + fx, hy - 3), (tx, ty)], body, 1.6)
        c.ell(tx - 2.3, ty - 2.3, tx + 2.3, ty + 2.3, (255, 255, 255))
        blink = 0.15 if abs(t - 0.7) < 0.07 else 1.0
        c.ell(tx - 1.0, ty - 1.0 * blink, tx + 1.0, ty + 1.0 * blink, INK)
    c.line([(31.5, hy + 5), (35, hy + 6.6 + 0.8 * wave), (38.5, hy + 5)], teal_d, 0.9)
    # The table, over the keeper, and what it sells: a lamp, a plant in its pot, a small chest, a frame.
    c.rect(12, 54, 84, 58, WOOD_L, r=1.0)
    c.rect(14, 58, 82, yb, WOOD)
    for px in range(22, 82, 8):
        c.line([(px, 58), (px, yb)], WOOD_D, 0.5)
    c.rect(14, yb - 2, 82, yb, WOOD_D)
    c.rect(17, 51.5, 23, 54, (74, 70, 88), r=0.6)            # the lamp
    c.rect(19.4, 44, 20.6, 52, (143, 138, 153))
    fl = 0.5 + 0.5 * math.sin(TAU * (2 * t + 0.4))
    c.rect(17.4, 38.5, 22.6, 44.5, mix((255, 224, 138), (255, 252, 230), fl), r=1.2)
    c.poly([(66.4, 48), (73.6, 48), (72.4, 54), (67.6, 54)], (184, 110, 70))   # the pot
    for dx in (-2.6, 0, 2.6):
        c.poly([(69.2, 48), (70.8, 48), (70 + dx * 1.5 + 0.6 * bob, 42 + abs(dx) * 0.6)], (111, 213, 138))
    c.rect(75, 47.5, 83, 54, (125, 138, 160), r=1.0)         # the small chest
    c.rect(75, 49.6, 83, 50.8, (184, 195, 214))
    c.rect(78.2, 49.2, 79.8, 51.6, GOLD)
    c.rect(24.5, 46.5, 30.5, 54, GOLD_D, r=0.5)              # the frame
    c.rect(25.6, 47.6, 29.4, 52.9, (91, 74, 143))
    # The sign: a hanging board with a little chair painted on it, swinging.
    swx = 19 + math.sin(TAU * t) * 0.8
    c.line([(15, 15), (swx - 5, 22)], GOLD_D, 0.5)
    c.line([(23, 15), (swx + 5, 22)], GOLD_D, 0.5)
    c.rect(swx - 6.5, 22, swx + 6.5, 32, cream, r=1.2)
    c.rect(swx - 3, 24, swx - 2, 30, teal_d)
    c.rect(swx - 3, 27, swx + 3, 28, teal_d)
    c.rect(swx + 2, 27, swx + 3, 30, teal_d)
    c.rim()
    c.glow(20, 41.5, 12, 12, (255, 224, 138), 70 + 40 * fl)
    return c


def brocante():
    idle = [brocante_frame(f / FRAMES, 0.0).frame(SW, SH) for f in range(FRAMES)]
    greet = [brocante_frame(f / FRAMES, min(1.0, (f + 1) / 2.0)).frame(SW, SH) for f in range(FRAMES)]
    oo.save(oo.sheet([idle, greet], SW, SH), "sprites", "objects", "outremonde_brocante.png")
    oo.save_anim("outremonde_brocante.json", "sprites/objects/outremonde_brocante.png", SW, SH, (48, 72),
                 [("idle", 0, FRAMES, 8, True), ("salut", 1, FRAMES, 10, True)])


# The clips of the furniture's sheet, in the order of its rows: never reordered (a row added goes last).
CLIPS = [
    ("cbois", lambda t: chest("cbois", t, 0.0)), ("cbois_ouvert", lambda t: chest("cbois", t, 1.0)),
    ("cfer", lambda t: chest("cfer", t, 0.0)), ("cfer_ouvert", lambda t: chest("cfer", t, 1.0)),
    ("ccristal", lambda t: chest("ccristal", t, 0.0)), ("ccristal_ouvert", lambda t: chest("ccristal", t, 1.0)),
    ("clie", lambda t: chest("clie", t, 0.0)), ("clie_ouvert", lambda t: chest("clie", t, 1.0)),
    ("lit", bed), ("etabli", workbench), ("serre", lambda t: greenhouse(t, 0.0)), ("vitrine", lambda t: showcase(t, False)),
    ("telep", teleporter), ("fontaine", fountain), ("niche", kennel), ("lampe", lamp), ("pot", potted), ("tapis", rug),
    ("statue", statue),
    ("vitrine_trophee", lambda t: showcase(t, True)), ("serre_pousse", lambda t: greenhouse(t, 0.55)), ("serre_mure", lambda t: greenhouse(t, 1.0)),
    ("dalle", paving), ("borne", post),
]


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the images of the base.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/objects/outremonde_meubles.png ...")
    a = ap.parse_args()
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out:
        out = os.path.realpath(a.out)
        if (out + os.sep).startswith(os.path.realpath(oo.ASSETS) + os.sep):
            sys.exit("--out must not be under assets/: no xK image in the repository")
        oo.K, oo.ASSETS = a.scale, out
    rows = [[draw(f / FRAMES).frame() for f in range(FRAMES)] for _, draw in CLIPS]
    oo.save(oo.sheet(rows, FW, FH), "sprites", "objects", "outremonde_meubles.png")
    oo.save_anim("outremonde_meubles.json", "sprites/objects/outremonde_meubles.png", FW, FH, (0, 48),
                 [(name, r, FRAMES, 8, True) for r, (name, _) in enumerate(CLIPS)])
    brocante()


if __name__ == "__main__":
    main()
