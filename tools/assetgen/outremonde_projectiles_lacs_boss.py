#!/usr/bin/env python3
"""Outremonde, les Lacs du dessous (2.248): the shots of its nine bosses and of its new creatures, a sheet of their own beside
those of the other regions (never touched). Same format as outremonde_projectiles_lacs_boss.py: 16x16, pivot [8, 8], 4-frame
loops at 14 frames a second, drawn travelling right (the game turns them along their flight), drawn with the marks of
characters/om_kit_lacs.py (flat colours, one outer outline). Nothing touches the border.

  etincelle_anguille  a spark, yellow white                      (La Torpille noire, Anguillette)
  gravier_tuf         a tumbling lump of limestone               (Le Crabe-Meule)
  aiguille_meduse     a stinging needle, its venom tip           (La Méduse-Cloche, Médusette, Limnette)
  dent_brochet        a glass tooth                              (Le Brochet-Lame)
  boule_vase          a ball of mud                              (La Mère-Vase, L'Ammonite reine, Vasard)
  nacre_tournante     a spinning flake of nacre                  (L'Ammonite reine, Nacrelle)
  eau_bouillante      a gout of boiling water, steaming          (La Geysire, Bouillonne)
  ecaille_tourbillon  a spinning silver scale                    (Le Tourbillonneur)


Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_lacs_boss.py [--assets DIR]
                              DIR/sprites/projectiles/outremonde_projectiles_lacs_boss.png and its JSON (without --assets: assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_lacs_boss.png, 4 times finer (or 2)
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
from om_kit_lacs import Em, Pm, Px, Tm, Toile, dessine, move, turn  # noqa: E402

NAME = "outremonde_projectiles_lacs_boss"


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def etincelle_anguille():
    """A spark of an electric beast heading right: a short zigzag, yellow white, its kinks shifting, flickering."""
    out = []
    for i in range(4):
        k = (0, 1, 0, -1)[i]
        out.append(frame([Tm(2, "#e8c83a", [(3, 8), (6, 5 + k), (9, 10 - k), (13, 7)], "éclair"),
                          Tm(1, "#fff27a" if i % 2 == 0 else "#e8c83a", [(4, 8), (6, 6 + k), (9, 9 - k), (12, 7)], "éclair : coeur"),
                          Px("#fffde8", (12, 7), "pointe")]))
    return out


def gravier_tuf():
    """A lump of limestone tuf tumbling: an irregular grey stone, a lighter facet, a quarter turn a frame."""
    out = []
    for i in range(4):
        out.append(frame([Pm("#77726a", [(4, 6), (8, 3), (12, 5), (12, 10), (8, 12), (4, 10)], "caillou"),
                          Pm("#a49d8f", [(5, 6), (8, 4), (11, 6), (8, 8)], "caillou : face"),
                          Px("#4b4742", (9, 10), "trou")], moves=[("*", turn((8, 8), 90 * i))]))
    return out


def aiguille_meduse():
    """A stinging needle heading right: a thin pale violet shaft, a venom green tip, a faint trail."""
    out = []
    for i in range(4):
        w = (0, 1, 0, -1)[i]
        out.append(frame([Tm(1, "#9a78cc", [(2, 8 + w), (6, 8)], "traîne"), Tm(2, "#c9a8e8", [(6, 8), (11, 8)], "aiguille"),
                          Tm(1, "#f0e2ff", [(7, 7), (10, 7)], "aiguille : reflet"), Em("#b8e05a", 11, 7, 13, 9, "pointe")]))
    return out


def dent_brochet():
    """A glass tooth heading right: a long translucent fang, a pale glint sliding along it."""
    out = []
    for i in range(4):
        out.append(frame([Pm("#3f9fc4", [(3, 6), (13, 8), (3, 10)], "dent"), Pm("#7fe8ff", [(4, 7), (11, 8), (4, 8)], "dent : reflet"),
                          Px("#e6fbff", (4 + 2 * i, 7), "lueur")]))
    return out


def boule_vase():
    """A ball of mud flying right: a dark brown lump, a wet sheen, a drop tearing off behind it."""
    out = []
    for i in range(4):
        w = (0, 1, 0, -1)[i]
        out.append(frame([Em("#4a3228", 2, 7 + w, 3, 8 + w, "goutte"), Em("#4a3228", 6, 4, 13, 11, "boule"),
                          Em("#6e4b36", 7, 5, 12, 9, "boule : dessus"), Em("#7fa83a", 9, 5, 10, 6, "boule : reflet")]))
    return out


def nacre_tournante():
    """A flake of nacre spinning: a thin oval shell, its iridescent face turning (wide, narrow, wide, narrow)."""
    out = []
    for i in range(4):
        h = (3, 1, 3, 1)[i]
        out.append(frame([Em("#837f95", 3, 8 - h, 12, 8 + h, "nacre"), Em("#a39fab", 4, 8 - h, 10, 8 + max(0, h - 1), "nacre : face"),
                          Px("#e6fbff" if i % 2 == 0 else "#c9a8e8", (6, 7), "lueur")]))
    return out


def eau_bouillante():
    """A gout of boiling water: a pale orange drop with a white hot heart, steam curling off its back."""
    out = []
    for i in range(4):
        w = (0, 1, 0, -1)[i]
        out.append(frame([Tm(1, "#fff0d8", [(2, 6 + w), (4, 5 - w), (6, 6)], "vapeur"), Em("#e8782a", 6, 5, 12, 11, "goutte"),
                          Em("#ffb45a", 7, 6, 11, 9, "goutte : dedans"), Px("#fff0d8", (9, 7), "goutte : reflet")]))
    return out


def ecaille_tourbillon():
    """A silver scale spinning fast: a small rounded plate, a bright edge going round it."""
    out = []
    for i in range(4):
        out.append(frame([Em("#627f8c", 4, 4, 11, 11, "écaille"), Em("#87a0a9", 5, 5, 10, 10, "écaille : face"),
                          Em("#e6fbff", 5 + (i in (1, 2)) * 4, 5 + (i >= 2) * 4, 6 + (i in (1, 2)) * 4, 6 + (i >= 2) * 4, "lueur")]))
    return out


CLIPS = [("etincelle_anguille", etincelle_anguille), ("gravier_tuf", gravier_tuf), ("aiguille_meduse", aiguille_meduse),
         ("dent_brochet", dent_brochet), ("boule_vase", boule_vase), ("nacre_tournante", nacre_tournante),
         ("eau_bouillante", eau_bouillante), ("ecaille_tourbillon", ecaille_tourbillon)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "lacs"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the bosses and creatures of the Lacs du dessous.")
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
                  "outremonde_projectiles_nuages", "outremonde_projectiles_berger", "outremonde_projectiles_nuages_boss",
                  "outremonde_projectiles_galeries", "outremonde_projectiles_archipel", "outremonde_projectiles_coeur",
                  "outremonde_projectiles_ciel", "outremonde_projectiles_jardins", "outremonde_projectiles_cristal",
                  "outremonde_projectiles_racines_tirs"):  # the game looks there first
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
