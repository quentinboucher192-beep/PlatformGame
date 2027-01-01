#!/usr/bin/env python3
"""Outremonde, les Jardins à l'envers: the shots of its creatures and of its guardian, a sheet of its own beside those of the other
regions (never touched). Same format as outremonde_projectiles_racines_roles.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second, drawn
travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_jardins.py. Nothing
touches the border.

  goutte_montante  a drop of dew that falls upward: drawn travelling right, its round end forward, a pale highlight, a short
                   streak behind; it wobbles. La Bruinelle and Le Jardinier renversé (shots with a negative gravity).
  petale           a sharp rose petal spinning on itself, a white edge. The blade of La Fauchette, the crown of the Jardinier.
  graine_lourde    a heavy seed of soil with a green sprout that grows frame after frame (it takes root: an enemy shot
                   « mine »). La Pendeloque and the Jardinier.
  (1er janvier, the nine bosses of the gardens, tools/contentgen/outremonde_jardins_boss.py:)
  epine_vive       a wine-red thorn, its point forward, a green base; it quivers. The hedgehog, the vine-snake.
  pollen_dore      a ball of golden pollen, its grains shifting round it. The bumblebee.
  fil_de_soie      a white thread of silk that waves as it flies. The caterpillar.
  baie_acide       an acid berry, green with a pale shine, a drop of juice trailing. The vine-snake, the flytrap.
  corbeau_paille   a crow of straw beating its wings. The scarecrow.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_jardins.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_jardins.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_jardins.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import math
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS, H, W  # noqa: E402  (it adds characters/ to the path)
import outremonde_common as om  # noqa: E402
from outremonde_common import Canvas, finish, np  # noqa: E402
from om_kit_jardins import Em, Pm, Tm, Toile, dessine, move, scale, turn  # noqa: E402  (adds the Jardins colours to the kit)

NAME = "outremonde_projectiles_jardins"
MID = (8.5, 8.5)                    # the middle of the 16x16 frame, between pixels 8 and 9... of a pixel grid counted from its corners


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def goutte_montante():
    """A drop 6 pixels long, its round head forward (right), a point behind, a highlight; it stretches and wobbles."""
    drop = [Pm("#5cc0e0", [(4, 8), (8, 6), (11, 7), (12, 8), (11, 10), (8, 11)], "goutte"),
            Pm("#9ff0ff", [(6, 8), (9, 7), (11, 8), (9, 10)], "goutte : clair"),
            Em("#e8fdff", 9, 7, 10, 7, "goutte : reflet"),
            Tm(1, "#9ff0ff", [(2, 8), (3, 8)], "traînée")]
    return [frame(drop, moves=[(("goutte",), scale(MID, s, 2.0 - s))]) for s in (1.0, 1.08, 1.0, 0.92)]


def petale():
    """A pointed petal 9 pixels long, rose with a white edge, turning a quarter each frame."""
    leaf = [Pm("#d8608e", [(4, 8), (8, 5), (13, 8), (8, 11)], "pétale"),
            Pm("#ff9cc4", [(6, 8), (8, 6), (11, 8), (8, 10)], "pétale : clair"),
            Tm(1, "#ffe4ee", [(5, 7), (8, 5)], "pétale : fil")]
    return [frame(leaf, moves=[(("pétale",), turn(MID, 45 * i))]) for i in range(4)]


def graine_lourde():
    """A round seed of soil, a ring of darker soil; its green sprout comes out and grows, frame after frame."""
    seed = [Em("#6c4c3c", 5, 7, 11, 13, "graine"), Em("#9a7458", 6, 8, 9, 11, "graine : clair")]
    out = []
    for k in (0, 1, 2, 2):
        sprout = [Tm(1, "#5aa886", [(8, 7), (8, 5 - k)], "pousse")] + ([Pm("#9fe0b8", [(8, 5 - k), (11, 4 - k), (10, 6 - k)], "pousse : feuille")] if k else [])
        out.append(frame(seed + sprout))
    return out


def epine_vive():
    """A thorn 9 pixels long, its point forward (right), a green base; it quivers a pixel."""
    out = []
    for dy in (0, -0.5, 0, 0.5):
        m = [Pm("#8e3460", [(4, 7 + dy), (12, 8.5 + dy), (4, 10 + dy)], "épine"),
             Tm(1, "#d8608e", [(5, 8 + dy), (10, 8.5 + dy)], "épine : clair"),
             Pm("#357060", [(3, 7 + dy), (5, 7 + dy), (5, 10 + dy), (3, 10 + dy)], "épine : base")]
        out.append(frame(m))
    return out


def pollen_dore():
    """A ball of golden pollen, four grains turning round it."""
    out = []
    for i in range(4):
        m = [Em("#e08a2c", 5, 5, 11, 11, "pollen"), Em("#ffc24a", 6, 6, 10, 10, "pollen : clair"),
             Em("#fff2b0", 7, 6, 8, 7, "pollen : reflet")]
        for j in range(4):
            a = math.radians(90 * j + 22.5 * i)
            x, y = 8 + 4 * math.cos(a), 8 + 4 * math.sin(a)
            m.append(Em("#ffc24a", x - 0.5, y - 0.5, x + 0.5, y + 0.5, "grain"))
        out.append(frame(m))
    return out


def fil_de_soie():
    """A white thread of silk, waving."""
    out = []
    for i in range(4):
        w = [1.5 * math.sin(math.radians(90 * i + 60 * k)) for k in range(4)]
        m = [Tm(1, "#e8fdff", [(3, 8 + w[0]), (6, 8 + w[1]), (9, 8 + w[2]), (12, 8 + w[3])], "soie"),
             Em("#e8fdff", 11, 7, 13, 9, "soie : bout")]
        out.append(frame(m))
    return out


def baie_acide():
    """A round green berry with a pale shine, a drop of juice trailing behind it."""
    out = []
    for k in range(4):
        m = [Em("#2fb98a", 6, 5, 12, 11, "baie"), Em("#7cf0a8", 7, 6, 10, 9, "baie : clair"), Em("#eafff4", 8, 6, 9, 7, "baie : reflet"),
             Em("#7cf0a8", 3 - (k % 2), 7, 4 - (k % 2), 8, "jus")]
        out.append(frame(m))
    return out


def corbeau_paille():
    """A crow of straw beating its wings: a black body, a straw wing up then down, an amber beak forward."""
    out = []
    for k in (0, 1, 2, 1):
        wy = (4, 7, 11)[k]
        m = [Pm("#c49a6c", [(6, 8), (8, wy), (10, 8)], "aile"),
             Em("#2b1d1a", 4, 7, 11, 10, "corbeau"), Em("#2b1d1a", 9, 6, 12, 9, "corbeau : tête"),
             Pm("#ffc24a", [(12, 7), (13, 8), (12, 8)], "bec"), Tm(1, "#c49a6c", [(4, 8), (3, 9)], "queue")]
        out.append(frame(m))
    return out


CLIPS = [("goutte_montante", goutte_montante), ("petale", petale), ("graine_lourde", graine_lourde),
         ("epine_vive", epine_vive), ("pollen_dore", pollen_dore), ("fil_de_soie", fil_de_soie), ("baie_acide", baie_acide),
         ("corbeau_paille", corbeau_paille)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "jardins"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of les Jardins à l'envers.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/projectiles/%s.png" % NAME)
    ap.add_argument("--assets", help="write the x1 sheet and JSON under this folder instead of assets/")
    ap.add_argument("--contact", help="also a contact sheet, FILE.png")
    a = ap.parse_args()
    repo_assets = om.sheet_mod.ASSETS
    if (a.scale != 1) != bool(a.out):
        om.fail("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out and os.path.abspath(a.out).startswith(repo_assets):
        om.fail("--out must not be under assets/: no xK image in the repository")
    for other in ("projectiles", "outremonde_projectiles", "outremonde_projectiles_conduits", "outremonde_projectiles_sables",
                  "outremonde_projectiles_forge", "outremonde_projectiles_lacs", "outremonde_projectiles_racines_roles",
                  "outremonde_projectiles_nuages", "outremonde_projectiles_berger"):  # the game looks there first
        path = os.path.join(repo_assets, "animations", other + ".json")
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                twice = set(json.load(f)["clips"]) & {n for n, _ in CLIPS}
            if twice:
                om.fail("already in %s, which would hide them: %s" % (other, ", ".join(sorted(twice))))
    sh = sheet()
    img = sh.image()
    assert np.array_equal(img, sheet().image()), "not deterministic"
    if a.scale == 1:
        om.sheet_mod.ASSETS = os.path.abspath(a.assets) if a.assets else repo_assets
        sh.save("animations/%s.json" % NAME)
    else:
        Canvas.SCALE, Canvas.SS, om.Sheet.SCALE = a.scale, 2, a.scale
        fine = sheet()
        img = fine.image()
        for (name, fa, _), (_, fb, _) in zip(sh.rows, fine.rows):
            for i, (x, y) in enumerate(zip(fa, fb)):
                if om._likeness(x, y, a.scale) < om.LIKENESS:
                    print("WARNING %s frame %d: %d %% in common with the x1" % (name, i, 100 * om._likeness(x, y, a.scale)))
        path = os.path.join(a.out, sh.texture)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        om.Image.fromarray(img).save(path, optimize=True)
    if a.contact:
        om.contact(img, sh, (0, 0, W, H), a.scale, a.contact)


if __name__ == "__main__":
    main()
