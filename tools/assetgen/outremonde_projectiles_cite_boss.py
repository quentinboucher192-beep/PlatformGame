#!/usr/bin/env python3
"""Outremonde, la Cité des engrenages: the shots of the bosses of the second wave, a sheet of their own beside the region's
first one (outremonde_projectiles_cite.py: delivered, never touched again). Same format: 16x16, pivot [8, 8], 4-frame loops at 14
frames a second, drawn travelling right (the game turns them along their flight), with the kit of the region and its second
wave (characters/om_kit_cite2.py: verdigris and gas flame added), flat colours, one outline of 1 px. They move by NOTCHES like
the beasts that throw them: no frame in between.

  battant_de_cloche       the clapper of a bell, a brass pear on its iron stem, swinging a notch a frame (Le Beffroi).
  goutte_de_vert_de_gris  a drop of verdigris, its light rim turning round it (Le Lustre, La Herse).
  palette_d_acier         a steel pallet of the escapement, turning a quarter turn a frame (L'Échappement, la Gavotte).
  rivet_rougi             a rivet red from the forge, its head ahead, a spark trailing (Le Manège).
  flan_de_laiton          a blank of brass struck by the press, seen turning on its edge (Le Balancier).
  pampille                a glass drop of the chandelier, point ahead, its light beating (Le Lustre).
  flammeche_de_gaz        a tongue of gas flame, flickering (Le Réverbère noir).

Every frame keeps an empty pixel all round (the game turns them to any angle).

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_cite_boss.py
                              assets/sprites/projectiles/outremonde_projectiles_cite_boss.png
                              and assets/animations/outremonde_projectiles_cite_boss.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_cite_boss.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS, H, W  # noqa: E402  (it adds characters/ to the path)
import om_kit_cite2 as kit2  # noqa: E402,F401  (adds the colours of the second wave to the style sheet)
import om_kit_cite as kit  # noqa: E402
from om_kit_cite import (ACIER, CENTRE, COEUR, LAITON, VERRE, Canvas, Em, Pm, Px, Tm, cadre, decale, dessine,  # noqa: E402
                         finish, losange, np, tourne)
from om_kit_cite2 import FEU, VERDET  # noqa: E402

om = kit.om
NAME = "outremonde_projectiles_cite_boss"
C = (8, 8)


def frame(marks, moves=()):
    cv = cadre(W, H)
    dessine(cv, marks, moves)
    return finish(cv)


def battant_de_cloche():
    """The pear (rows 5 to 11) ahead on its stem (x 3 to 8), swinging round the back of the stem: 0, +12, 0, -12 degrees."""
    out = []
    for i in range(4):
        deg = (0, 12, 0, -12)[i]
        out.append(frame([Tm(2, ACIER[2], [(3, 8), (8, 8)], "tige"),
                          Pm(LAITON[3], [(8, 6), (10, 5), (12, 6), (13, 8), (12, 10), (10, 11), (8, 10)], "poire"),
                          Pm(LAITON[2], [(9, 10), (12, 10), (10, 11)], "ombre de la poire"),
                          Tm(1, LAITON[4], [(9, 6), (11, 6)], "reflet")],
                         [("*", tourne((3, 8), deg))]))
    return out


def goutte_de_vert_de_gris():
    """A round drop (rows 4 to 12), its pale rim a quarter turn further each frame."""
    out = []
    for i in range(4):
        out.append(frame([Em(VERDET[2], 4, 4, 12, 12, "goutte"),
                          Pm(VERDET[1], [(5, 10), (11, 10), (9, 12), (7, 12)], "ombre"),
                          Tm(1, VERDET[3], [(6, 5), (9, 5)], "reflet"),
                          Px(VERDET[3], (10, 7), "éclat")],
                         [(("reflet", "éclat"), tourne(C, 90 * i))]))
    return out


def palette_d_acier():
    """A pallet: a steel bar with a brass jewel at its end, a quarter turn a frame round (8, 8)."""
    out = []
    for i in range(4):
        out.append(frame([Pm(ACIER[3], [(4, 6), (10, 6), (12, 8), (10, 10), (4, 10)], "palette"),
                          Tm(1, ACIER[4], [(5, 6), (10, 6)], "arête"),
                          Pm(LAITON[3], [(10, 7), (12, 8), (10, 9)], "pierre"),
                          Px(COEUR, (6, 8), "goupille")],
                         [("*", tourne(C, 90 * i))]))
    return out


def rivet_rougi():
    """The head ahead (x 8 to 12), the shank behind; the glow beats, a spark behind on frames 1 and 3."""
    out = []
    for i in range(4):
        hot = FEU[3] if i % 2 else FEU[2]
        spark = [Px(FEU[3], (3, 7 + (i // 2)), "étincelle", nu=True)] if i % 2 else []
        out.append(frame([Pm(FEU[1], [(4, 7), (8, 7), (8, 9), (4, 9)], "tige"),
                          Pm(hot, [(8, 5), (11, 5), (12, 7), (12, 9), (11, 11), (8, 11)], "tête"),
                          Tm(1, FEU[4], [(9, 6), (10, 6)], "reflet")] + spark))
    return out


def flan_de_laiton():
    """A blank turning on its edge: full face, three quarters, edge, three quarters."""
    out = []
    for i in range(4):
        hw = (4, 3, 1, 3)[i]
        marks = [Em(LAITON[3], 8 - hw, 4, 8 + hw, 12, "flan")]
        if hw > 1:
            marks += [Em(LAITON[2], 8 - hw + 1, 6, 8 + hw - 1, 10, "frappe"), Tm(1, LAITON[4], [(8 - hw + 1, 5), (8, 4)], "reflet")]
        else:
            marks += [Tm(1, LAITON[4], [(8, 5), (8, 11)], "tranche")]
        out.append(frame(marks))
    return out


def pampille():
    """A glass drop point ahead (x 12), round behind; its light beats."""
    out = []
    for i in range(4):
        lit = VERRE[4] if i in (1, 2) else VERRE[3]
        out.append(frame([Pm(VERRE[3], [(4, 8), (5, 5), (8, 4), (12, 8), (8, 12), (5, 11)], "goutte"),
                          Pm(VERRE[2], [(5, 10), (8, 12), (11, 9), (7, 9)], "ombre"),
                          Tm(1, lit, [(6, 6), (8, 5)], "reflet"), Px(CENTRE, (7, 8), "lueur")]))
    return out


def flammeche_de_gaz():
    """A tongue of flame pointing back (the wind of its flight): its tip flickers up and down."""
    out = []
    for i in range(4):
        tip = (8, 7, 8, 9)[i]
        out.append(frame([Pm(FEU[1], [(12, 8), (10, 5), (7, 6), (3, tip), (7, 10), (10, 11)], "flamme"),
                          Pm(FEU[2], [(11, 8), (9, 6), (6, 8), (9, 10)], "cœur de la flamme"),
                          Pm(FEU[3], [(10, 8), (9, 7), (8, 8), (9, 9)], "blanc de la flamme")]))
    return out


CLIPS = [("battant_de_cloche", battant_de_cloche), ("goutte_de_vert_de_gris", goutte_de_vert_de_gris),
         ("palette_d_acier", palette_d_acier), ("rivet_rougi", rivet_rougi), ("flan_de_laiton", flan_de_laiton),
         ("pampille", pampille), ("flammeche_de_gaz", flammeche_de_gaz)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "cite"
    allowed = {tuple(om.hex_rgba(c)[:3]) for c in kit.STYLE}
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
            if Canvas.SCALE == 1:
                if not set(np.unique(f[..., 3])) <= {0, 255}:
                    om.fail("%s frame %d has partial alpha at x1" % (name, i))
                cols = {tuple(int(v) for v in px[:3]) for px in f[f[..., 3] > 0]}
                if not cols <= allowed:
                    om.fail("%s frame %d has colours outside _style.md: %s" % (name, i, sorted(cols - allowed)[:4]))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


OTHERS = ("projectiles", "outremonde_projectiles", "outremonde_projectiles_conduits", "outremonde_projectiles_sables",
          "outremonde_projectiles_forge", "outremonde_projectiles_lacs", "outremonde_projectiles_cite",
          "outremonde_projectiles_racines_roles", "outremonde_projectiles_nuages", "outremonde_projectiles_berger",
          "outremonde_projectiles_nuages_boss", "outremonde_projectiles_galeries", "outremonde_projectiles_archipel",
          "outremonde_projectiles_coeur", "outremonde_projectiles_ciel", "outremonde_projectiles_jardins",
          "outremonde_projectiles_cristal", "outremonde_projectiles_racines_tirs", "outremonde_projectiles_sables_boss",
          "outremonde_projectiles_lacs_boss")


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the bosses of the Cité des engrenages.")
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
    for other in OTHERS:  # the game looks there first
        path = os.path.join(repo_assets, "animations", other + ".json")
        if not os.path.exists(path):
            continue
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
