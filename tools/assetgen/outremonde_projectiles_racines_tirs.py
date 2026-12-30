#!/usr/bin/env python3
"""Outremonde, les Racines suspendues (31 décembre): the shots of their own for the creatures and champions of the Racines that
still threw the campaign's (pollen, spore, spore_big, rock, sticky_glob, boss_thorn of animations/projectiles.json, the Sylvanox
ones). A sheet of their own beside those of the other regions (never touched). Same format as
outremonde_projectiles_racines_roles.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second, drawn travelling right (the
game turns them along their flight), drawn with the marks of characters/om_kit_racines2.py (flat colours, one outer outline).
Nothing touches the border. A shot's size in the game is its definition's `projectileRadius`: changing the picture changes no rule.

  pelote_pollen    a ball of golden pollen, its bristles going round                               (La Bourdonne)
  lueur_lucelle    a grain of light: a white heart in a mint halo that breathes, a short trail      (La Lucelle)
  spore_brumille   a spore of the mist: a pale puff of three lobes, its mint seed, wobbling          (La Brumille)
  grain_pollinelle a star of pollen, six points, turning a twelfth each frame                       (La Pollinelle)
  spore_morille    a morel's spore, brown and pitted like its cap, tumbling                          (Le Morillon)
  spore_vesse      a puff of a puffball's dust, ochre specks in it, swelling and shrinking           (La Vesse-de-loup)
  encre            a big blot of ink, its drips behind, quivering                                    (Le Coprin : nuage d'encre)
  goutte_encre     a drop of ink, its head forward, its tail behind                                  (Le Coprin : spirale, fonte, jumeaux)
  motte_racine     a clod of brown earth bristling with rootlets, three pebbles in it, tumbling      (Le Déraciné, fiche _projectiles.md)
  pepin_voile      a pip under a short pink sail that opens and closes                               (La Haute-Voile, fiche _projectiles.md)
  baie_gui         a white berry of mistletoe, a thread of glue behind it, its glint going round     (Le Grand Gui)
  epine_ronce      a thorn of the bramble, point forward, a little leaf at its foot                  (La Roncière)
  souffle_elytre   a curl of wind from the wings, wood-dust in it                                    (Le Lucane : vrombissement)

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_racines_tirs.py [--assets DIR]
                              DIR/sprites/projectiles/outremonde_projectiles_racines_tirs.png and its JSON (without --assets: assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_racines_tirs.png, 4 times finer (or 2)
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
from om_kit_racines2 import Em, Pm, Px, Tm, Toile, dessine, move, scale, turn  # noqa: E402

NAME = "outremonde_projectiles_racines_tirs"
C = (8.0, 8.0)
WOB = (0, 1, 0, -1)


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def ring(c, r, n, a0=0.0):
    """`n` points on a circle of radius `r` round `c`, from the angle `a0` (degrees), rounded to pixels."""
    return [(round(c[0] + r * math.cos(math.radians(a0 + 360.0 * k / n))), round(c[1] + r * math.sin(math.radians(a0 + 360.0 * k / n))))
            for k in range(n)]


def pelote_pollen():
    """A ball of 8 px, gold on amber, three darker grains on it; eight bristles of one pixel round it, a sixteenth of a turn on each frame."""
    out = []
    for i in range(4):
        body = [Em("#e08a2c", 4, 4, 11, 11, "pelote"), Em("#ffc24a", 5, 5, 10, 10, "pelote"), Px("#fff2b0", (6, 6), "reflet"),
                Px("#8a4a1c", (8, 9), "grain"), Px("#8a4a1c", (9, 6), "grain"), Px("#8a4a1c", (6, 8), "grain")]
        bristles = [Px("#ffc24a", q, "soie") for q in ring((7.5, 7.5), 5.0, 8, 22.5 * i)]
        out.append(frame(body + bristles))
    return out


def lueur():
    """A white heart of 2 px in a mint halo that breathes (6 px, then 8), a trail of two fading pixels behind it (left)."""
    out = []
    for i in range(4):
        big = i % 2
        halo = [Em("#2f9a5c", 5 - big, 5 - big, 10 + big, 10 + big, "halo"), Em("#7cf0a8", 6 - big, 6 - big, 9 + big, 9 + big, "halo")]
        heart = [Em("#fff2b0", 7, 7, 8, 8, "coeur")]
        trail = [Px("#7cf0a8", (4 - big, 8), "traîne"), Px("#2f9a5c", (3 - big, 7 + (i // 2)), "traîne")]
        out.append(frame(halo + heart + trail))
    return out


def spore_brumille():
    """A pale puff of three lobes round a mint seed; the lobes swell one after the other."""
    out = []
    lobes = [(6, 6), (10, 7), (7, 10)]
    for i in range(4):
        marks = []
        for k, (x, y) in enumerate(lobes):
            g = 1 if k == i % 3 else 0
            marks.append(Em("#cfe8c0", x - 2 - g, y - 2 - g, x + 2 + g, y + 2 + g, "lobe"))
        marks += [Em("#7cf0a8", 7, 7, 9, 9, "graine"), Px("#1f6b45", (8, 8), "graine : point")]
        out.append(frame(marks, moves=[("*", move(0, WOB[i] * 0.5))]))
    return out


def grain_pollinelle():
    """A star of pollen of six points (radius 5, the hollows 2.5), amber with a gold inside and a cream heart, a twelfth of a turn each frame."""
    out = []
    for i in range(4):
        a0 = 15.0 * i
        pts = []
        for k in range(12):
            r = 5.2 if k % 2 == 0 else 2.6
            a = math.radians(a0 + 30 * k)
            pts.append((C[0] + r * math.cos(a), C[1] + r * math.sin(a)))
        inner = [(C[0] + 0.55 * (x - C[0]), C[1] + 0.55 * (y - C[1])) for x, y in pts]
        out.append(frame([Pm("#e08a2c", pts, "étoile"), Pm("#ffc24a", inner, "étoile : dedans"), Em("#fff2b0", 7, 7, 8, 8, "coeur")]))
    return out


def spore_morille():
    """An oval spore like the Morillon's cap: tan, pitted with dark cells, its foot cream; it tumbles a quarter of a turn each frame."""
    marks = [Em("#6e4b36", 5, 3, 11, 12, "spore"), Em("#96704c", 6, 4, 10, 11, "spore"),
             Px("#4a3228", (7, 5), "alvéole"), Px("#4a3228", (9, 6), "alvéole"), Px("#4a3228", (7, 8), "alvéole"), Px("#4a3228", (9, 9), "alvéole"),
             Px("#e9e2c4", (8, 11), "pied"), Px("#c49a6c", (8, 4), "reflet")]
    return [frame(marks, moves=[("*", turn((8.0, 7.5), 90 * i))]) for i in range(4)]


def spore_vesse():
    """A cloud of dust of a puffball, cream with three ochre specks; it swells and shrinks (9, 11, 9, 7 px)."""
    out = []
    for i in range(4):
        g = (0, 1, 0, -1)[i]
        marks = [Em("#96704c", 4 - g, 4 - g, 11 + g, 11 + g, "nuage"), Em("#e9e2c4", 5 - g, 5 - g, 10 + g, 10 + g, "nuage"),
                 Px("#c49a6c", (6, 7), "poussière"), Px("#c49a6c", (9, 6), "poussière"), Px("#c49a6c", (8, 9 + max(0, g)), "poussière")]
        out.append(frame(marks))
    return out


def encre():
    """A blot of ink of 10 px, black with a plum inside, its pink glint; two drips behind it (left) that lengthen and shorten."""
    out = []
    for i in range(4):
        d = (0, 1, 2, 1)[i]
        blot = [Em("#2b1d1a", 5, 3, 13, 12, "encre"), Em("#6e1f52", 6, 4, 12, 11, "encre"), Em("#ff7cc0", 9, 5, 10, 6, "reflet"),
                Tm(2, "#2b1d1a", [(6, 6), (5 - d, 5)], "coulure"), Tm(1, "#6e1f52", [(6, 10), (4 - d // 2, 11)], "coulure")]
        out.append(frame(blot, moves=[(("encre", "reflet"), scale((9.0, 7.5), 1.0 + 0.06 * WOB[i], 1.0 - 0.06 * WOB[i]))]))
    return out


def goutte_encre():
    """A drop of ink heading right: a round head of 5 px, its tail of 4 behind, a pink glint; the tail sways."""
    out = []
    for i in range(4):
        w = WOB[i]
        out.append(frame([Pm("#2b1d1a", [(3, 8 + w), (8, 6), (8, 10)], "traîne"), Em("#2b1d1a", 7, 6, 12, 10, "goutte"),
                          Em("#6e1f52", 8, 7, 11, 9, "goutte"), Px("#ff7cc0", (10, 7), "reflet")]))
    return out


def motte_racine():
    """The fiche's clod (brown, lit top left, dark bottom right, three pale pebbles), 8x8 to keep the empty border at every angle,
    four rootlets of 1 to 2 px out of its edge; a quarter of a turn each frame."""
    marks = [Em("#2b1d1a", 4, 4, 11, 11, "motte"), Em("#4a3228", 4, 4, 10, 10, "motte"), Em("#6e4b36", 5, 5, 8, 8, "motte : jour"),
             Px("#cfe8c0", (6, 9), "caillou"), Px("#cfe8c0", (9, 6), "caillou"), Px("#cfe8c0", (9, 9), "caillou"),
             Tm(1, "#96704c", [(4, 6), (3, 5)], "radicelle"), Tm(1, "#96704c", [(11, 9), (12, 10)], "radicelle"),
             Tm(1, "#96704c", [(7, 11), (6, 12)], "radicelle"), Px("#96704c", (10, 3), "radicelle")]
    return [frame(marks, moves=[("*", turn((7.5, 7.5), 90 * i))]) for i in range(4)]


def pepin_voile():
    """The fiche's pip: a brown seed of 5x4 in front (a tan glint, a pink point), behind it a pink crescent that closes by a third,
    two thirds, then a third again."""
    out = []
    for i in range(4):
        k = (1.0, 2 / 3, 1 / 3, 2 / 3)[i]
        sail = [Pm("#ff7cc0", [(2, 4), (5, 3), (9, 5), (9, 11), (5, 13), (2, 12), (4, 8)], "voile"),
                Pm("#ffe0f2", [(3, 5), (5, 4.5), (8, 6), (8, 10), (5, 11.5), (3, 11), (5, 8)], "voile : dedans"),
                Tm(1, "#c2408c", [(4, 8), (9, 8)], "arête")]
        seed = [Em("#6e4b36", 9, 6, 13, 9, "graine"), Px("#96704c", (11, 7), "graine : reflet"), Px("#ff7cc0", (12, 8), "point")]
        out.append(frame(sail + seed, moves=[(("voile", "voile : dedans", "arête"), scale((9.0, 8.0), 1.0, k))]))
    return out


def baie_gui():
    """A white berry of 8 px, cream shaded mint, a thread of glue behind it that sags (left), the glint going round."""
    out = []
    for i in range(4):
        a = math.radians(-135 + 90 * i)
        gx, gy = round(9 + 2.2 * math.cos(a)), round(8 + 2.2 * math.sin(a))
        marks = [Tm(1, "#cfe8c0", [(5, 8), (4, 9 + WOB[i]), (2, 8)], "glu"), Em("#cfe8c0", 5, 4, 13, 12, "baie"),
                 Em("#eafff4", 6, 5, 12, 11, "baie"), Px("#7cf0a8", (9, 8), "pépin"), Px("#fff2b0", (gx, gy), "reflet")]
        out.append(frame(marks))
    return out


def epine_ronce():
    """A thorn of 11 px, its point forward (right), plum at the foot, cream at the point; a little leaf at its foot; its glint runs
    down it."""
    out = []
    for i in range(4):
        marks = [Pm("#6e1f52", [(2, 6), (13, 8), (2, 10)], "épine"), Pm("#c2408c", [(3, 7), (12, 8), (3, 9)], "épine : jour"),
                 Px("#fff2b0", (13, 8), "pointe"), Pm("#2f9a5c", [(2, 10), (4, 13), (5, 10)], "feuille"),
                 Px("#ffe0f2", (4 + 2 * i, 8), "lueur")]
        out.append(frame(marks))
    return out


def souffle_elytre():
    """A curl of wind of a turn and a bit, cream, its tail out to the left; three specks of wood dust in it; it turns a quarter each
    frame."""
    n = 18
    spiral = [(C[0] + (5 - 3.2 * k / n) * math.cos(math.radians(200 + 420 * k / n)),
               C[1] + (5 - 3.2 * k / n) * math.sin(math.radians(200 + 420 * k / n))) for k in range(n + 1)]
    out = []
    for i in range(4):
        marks = [Tm(1, "#e9e2c4", spiral, "volute"), Tm(1, "#e9e2c4", [(4, 10), (2, 11)], "queue")]
        dust = [Px("#96704c", q, "sciure") for q in ring(C, 2.0 + (i % 2), 3, 40 + 90 * i)]
        out.append(frame(marks + dust, moves=[(("volute",), turn(C, 90 * i))]))
    return out


CLIPS = [("pelote_pollen", pelote_pollen), ("lueur_lucelle", lueur), ("spore_brumille", spore_brumille), ("grain_pollinelle", grain_pollinelle),
         ("spore_morille", spore_morille), ("spore_vesse", spore_vesse), ("encre", encre), ("goutte_encre", goutte_encre),
         ("motte_racine", motte_racine), ("pepin_voile", pepin_voile), ("baie_gui", baie_gui), ("epine_ronce", epine_ronce),
         ("souffle_elytre", souffle_elytre)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "racines"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of their own of the Racines suspendues.")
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
    anims = os.path.join(repo_assets, "animations")
    for path in sorted(os.listdir(anims)):  # every other sheet of shots: a clip already there would hide or be hidden
        if not (path == "projectiles.json" or path.startswith("outremonde_projectiles")) or path == NAME + ".json":
            continue
        with open(os.path.join(anims, path), encoding="utf-8") as f:
            twice = set(json.load(f)["clips"]) & {n for n, _ in CLIPS}
        if twice:
            om.fail("already in %s: %s" % (path, ", ".join(sorted(twice))))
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
