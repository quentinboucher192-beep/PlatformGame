"""Drakonys (phase 2) : les planches d'animation des créatures de la planète des dragons.

Chaque créature des générateurs drakonys_* (sans rien redessiner : seulement des poses) devient
une planche `assets/sprites/enemies/<id>.png` et son animation `assets/animations/<id>.json` :

* les cinq dragonnets (32x24) : idle, move, telegraph, attack (tir à l'image 1), hurt, death ;
* les quatre montures (sans cavalière : le jeu pose Nova sur `SEAT`) : idle, walk, run, jump, fall,
  leur allure propre (fly, climb ou swim), telegraph, attack, hurt, death ;
* les cinq dragons mini-boss (160x112) : idle, move, telegraph, attack, telegraph_special, special
  (le souffle), summon (le rugissement), hurt, death ;
* le Tricéphale (256x192, en vol, les pattes repliées) : idle, move, telegraph (les têtes couronnée
  et serpent se cabrent), attack (elles frappent), telegraph_special, special (le souffle de la tête
  centrale), summon (les trois têtes rugissent), perch (posé, il souffle au sol), telegraph_dive, dive
  (le piqué, ailes repliées), hurt, death.

Les effets (souffle, éclat d'un tir, lueurs qui se rassemblent) sont dessinés sur le canevas de la
créature, par-dessus et sans partie (`with_fx`) : tools/assetgen/hitparts.py (profil « rig », RIGS
« drakonys:<id> ») les laisse hors des parties de coup. Déterministe.
Usage : python3 tools/assetgen/characters/drakonys_sheets.py [id …]
        python3 tools/assetgen/characters/drakonys_sheets.py --scale 4 --out DIR [id …]
          (les versions ×K, docs/ASSET_SPEC.md § 22 : les mêmes planches K fois plus fines, sous DIR, sans JSON ;
          le Tricéphale passe à ×2 au-delà des limites)"""
import argparse
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):
    if _d not in sys.path:
        sys.path.insert(0, _d)

import numpy as np  # noqa: E402

import drakonys_gigaboss as giga  # noqa: E402
from drakonys_common import (PAL, PI, TAU, bolt, crystal, flame, glow_motes, leaf, local, polar,  # noqa: E402
                             ring_points)
from drakonys_dragonlets import KINDS, NAMES, DPose, Dragonlet  # noqa: E402
from drakonys_minibosses import BOSSES, MPose  # noqa: E402
from drakonys_mounts import MOUNTS, MPose as RPose  # noqa: E402
from raster import Canvas  # noqa: E402
from sheet import Sheet  # noqa: E402


# ------------------------------------------------------------------ effets (sur le canevas, sans partie)
FX_GLOW = {k: PAL[k].glow for k in ("feu", "glace", "foudre", "plante", "eau", "tenebres")}
FX_GLOW.update(couronnee=giga.GLOW_A, centrale=giga.GLOW_B, serpent=giga.GLOW_C)
FX_KIND = {"m_volant": "feu", "m_coureur": "feu", "m_grimpeur": "plante", "m_nageur": "eau"}


def with_fx(creature, draw, *fx):
    """Dessine une image de la créature, ses effets `fx` (des fonctions du canevas) par-dessus, sur le même
    canevas et sans partie de coup (drakonys_common.finish) : tout reste dessiné par le canevas."""
    creature.fx = (lambda cv: [f(cv) for f in fx]) if fx else None
    try:
        return draw()
    finally:
        creature.fx = None


def muzzle(mouth, kind, r=4.0, ph=0.0):
    """L'éclat d'un tir ou d'une morsure à la gueule (`mouth()` : la gueule de l'image ; reculé s'il sortait
    du cadre)."""
    m = FX_GLOW[kind]

    def draw(cv):
        (x, y), a = mouth()
        (x, y), a = local(cv, (min(x, cv.w - 2 - r * 3.3), y), a)
        cv.part(line=False)
        cv.tdisc((x, y), r, m, flat=0.55)
        cv.tdisc((x, y), r * 0.55, m, flat=0.95)
        for k in range(5):
            aa = a + (k - 2) * 0.55 + 0.15 * math.sin(ph + k)
            cv.tcapsule((x, y), polar((x, y), aa, r * (1.9 + 0.4 * (k % 2))), r * 0.3, 0.3, m, flat=0.75)
        if kind == "feu":
            flame(cv, (x, y), a, r * 2.6, r * 0.9, PAL["feu"], ph=ph, tongues=2, layers=3)
        elif kind == "foudre":
            bolt(cv, [(x, y), polar((x, y), a - 0.5, r * 1.4), polar((x, y), a + 0.3, r * 2.2),
                      polar((x, y), a - 0.2, r * 3.2)], max(0.6, r * 0.2), PAL["foudre"].horn, core=m)
    return draw


def stream(mouth, kind, ln, r0, r1, ph=0.0):
    """Un souffle qui sort de la gueule : un cône de lueur, la matière du type par-dessus (raccourci
    pour tenir dans le cadre : le jeu dessine le rayon lui-même)."""
    m = FX_GLOW[kind]

    def draw(cv):
        (x, y), a = mouth()
        n_ = min(ln, max(6.0, (cv.w - 3 - r1 - x) / max(0.3, math.cos(a))))
        room = (cv.w - 2 - x) / max(0.3, math.cos(a)) / 1.25  # les langues d'une flamme dépassent de 25 % au plus
        (x, y), a = local(cv, (x, y), a)
        n = 9
        cv.part(line=False)
        for i in range(n):
            t = i / (n - 1)
            c = polar((x, y), a + 0.05 * math.sin(ph * 2 + i), n_ * t)
            cv.tdisc(c, r0 + (r1 - r0) * t * (0.85 + 0.15 * math.sin(ph + i * 1.7)), m, flat=0.5 + 0.2 * (1 - t))
        for i in range(n - 2):
            t = i / (n - 1)
            cv.tdisc(polar((x, y), a, n_ * t), (r0 + (r1 - r0) * t) * 0.45, m, flat=0.95)
        if kind == "feu":
            flame(cv, (x, y), a, min(n_ * 1.05, room), r1 * 0.9, PAL["feu"], ph=ph, tongues=3, layers=4)
        elif kind == "glace":
            for k in range(3):
                q = polar((x, y), a + (k - 1) * 0.18, n_ * (0.45 + 0.2 * k))
                crystal(cv, q, a + (k - 1) * 0.5, r1 * 0.9, max(0.8, r1 * 0.25), PAL["glace"].horn, None, facet=False)
        elif kind == "foudre":
            for k in range(2):
                pts = [(x, y)]
                for i in range(1, 6):
                    side = (1 if (i + k) % 2 else -1) * r1 * 0.5
                    pts.append(polar(polar((x, y), a, n_ * i / 5), a + PI / 2, side))
                bolt(cv, pts, max(0.6, r0 * 0.3), PAL["foudre"].horn, core=m)
        elif kind == "plante":
            for k in range(4):
                q = polar((x, y), a + 0.2 * math.sin(ph + k * 2.1), n_ * (0.25 + 0.22 * k))
                leaf(cv, q, a + 1.2 * math.sin(ph * 1.3 + k), r1 * 0.9, max(0.8, r1 * 0.3), PAL["plante"].memb, None)
    return draw


def gather(mouth, kind, r, n, seed):
    """Des lueurs qui se rassemblent à la gueule (l'annonce d'un tir ou d'un souffle)."""
    return lambda cv: glow_motes(cv, [local(cv, q) for q in ring_points(mouth()[0], r * 0.35, r, n, seed)],
                                 [FX_GLOW[kind]])


def sparks(c, r0, r1, n, mats, seed):
    """Des étincelles autour de `c` (le rugissement d'un appel)."""
    return lambda cv: glow_motes(cv, [local(cv, q) for q in ring_points(c() if callable(c) else c, r0, r1, n, seed)],
                                 mats)


def dissolve(img, k, seed=0):
    """La mort : les pixels s'effacent un à un (le même tirage pour chaque image, selon sa position ; à toute
    taille d'image : il n'ôte que des pixels, sans rien dessiner)."""
    s = Canvas.SCALE
    r = np.random.default_rng(seed).random((img.shape[0] // s, img.shape[1] // s))
    out = img.copy()
    if s == 1:
        out[r < k] = 0
        return out
    # ×K : le même tirage, lissé à la taille fine et rangé (la même part ôtée), des trous aux bords doux
    from PIL import Image
    f = np.asarray(Image.fromarray(r.astype(np.float32), "F").resize(img.shape[1::-1], Image.BICUBIC), np.float64)
    rank = np.empty(f.size)
    rank[np.argsort(f, axis=None, kind="stable")] = np.arange(f.size) / f.size
    keep = np.clip((rank.reshape(f.shape) - k) / 0.03, 0, 1)
    out[..., 3] = np.round(out[..., 3] * keep).astype(np.uint8)
    return out


def ease(i, n):
    return 0.5 - 0.5 * math.cos(PI * i / max(1, n - 1))


def holds(n, first=0.1, last=0.2):
    return [round(first + (last - first) * (i / max(1, n - 1)) ** 2, 3) for i in range(n)]


# ------------------------------------------------------------------ les dragons mini-boss
WALKERS = {"dragon_braise", "dragon_ronce"}
FLYERS = {"dragon_orage", "dragon_abysse"}


def miniboss_sheet(cls):
    m = cls()
    x0, y0, x1, y1 = m.BOX
    sh = Sheet(f"sprites/enemies/{m.id}.png", m.W, m.H, [(x0 + x1) // 2, y1])
    kind = m.type
    fly, walk = m.id in FLYERS, m.id in WALKERS
    flap = m.id == "dragon_orage"

    def F(*fx, **kw):
        return with_fx(m, lambda: m.draw(MPose(**kw)), *fx)

    def M():
        return m.mouth

    def base(i, n, **kw):  # la pose de repos à l'image i sur n (le battement des volants)
        t = TAU * i / n
        d = dict(t=t)
        if flap:
            d["wing"] = 0.45 * (1 - math.cos(t))
        d.update(kw)
        return d

    sh.add("idle", [F(**base(i, 6)) for i in range(6)], fps=8)
    move = []
    for i in range(6):
        t = TAU * i / 6
        if walk:
            move.append(F(t=t, step=t))
        elif flap:
            move.append(F(t=t, wing=0.7 * (1 - math.cos(t)), tilt=0.05))
        elif fly:
            move.append(F(t=t, tilt=0.04, dx=1.5 * math.sin(t)))
        else:  # Givre ne marche pas : elle se balance sur place
            move.append(F(t=t, dx=1.0 * math.sin(t)))
    sh.add("move", move, fps=10)
    tel = []
    for i in range(5):
        e = ease(i, 5)
        fx = [gather(M, kind, 16 - 2 * i, 6 + 2 * i, seed=100 + i)] if i >= 2 else []
        tel.append(F(*fx, **base(0, 6, head=-0.22 * e, jaw=0.55 * e, glow=0.6 + 0.4 * e, tilt=-0.03 * e, dx=-2 * e)))
    sh.add("telegraph", tel, durations=holds(5), loop=False)
    atk = []
    for i, kw in enumerate((dict(head=0.12, jaw=0.85, dx=4, tilt=0.03, glow=1.0),
                            dict(head=0.12, jaw=0.9, dx=4, tilt=0.03, glow=1.0),
                            dict(head=0.08, jaw=0.6, dx=3, glow=0.8), dict(head=0.0, jaw=0.25, dx=1))):
        atk.append(F(*([muzzle(M, kind, r=5.0, ph=i)] if i == 1 else []), **base(0, 6, **kw)))
    sh.add("attack", atk, durations=[0.06, 0.1, 0.12, 0.14], loop=False, events=[(1, "fire")])
    tsp = []
    for i in range(6):
        e = ease(i, 6)
        fx = [gather(M, kind, 26 - 3 * i, 8 + 3 * i, seed=200 + i)] if i >= 1 else []
        tsp.append(F(*fx, **base(0, 6, head=-0.38 * e, jaw=0.25 + 0.35 * e, tilt=-0.06 * e, dy=-2 * e if fly else 0.0,
                                 glow=0.6 + 0.4 * e)))
    sh.add("telegraph_special", tsp, durations=holds(6), loop=False)
    sp = []
    for i in range(4):
        sp.append(F(stream(M, kind, 26 + 3 * (i % 2), 3.0, 8.0, ph=i * 1.6),
                    **base(0, 6, head=0.1, jaw=1.0, tilt=0.02, glow=1.0)))
    sh.add("special", sp, fps=14)
    sm = []
    for i in range(6):
        e = ease(min(i, 3), 4)
        fx = [sparks(lambda: (m.mouth[0][0] - 30, m.mouth[0][1] + 10), 20, 52, 10 + 4 * i, [FX_GLOW[kind]],
                     seed=300 + i)] if i >= 2 else []
        sm.append(F(*fx, **base(0, 6, head=-0.38 * e, jaw=e, tilt=-0.06 * e, glow=1.0)))
    sh.add("summon", sm, durations=[0.12, 0.1, 0.12, 0.12, 0.14, 0.16], loop=False)
    sh.add("hurt", [F(**base(0, 6, head=-0.15, jaw=0.6, tilt=-0.04, dx=-1.5)),
                    F(**base(0, 6, head=-0.08, jaw=0.3, tilt=-0.02, dx=-0.5))], durations=[0.08, 0.14], loop=False)
    sh.add("death", death_frames(lambda **kw: F(**base(0, 6, **kw)), fly, seed=7), loop=False,
           durations=[0.12, 0.12, 0.1, 0.1, 0.14, 0.12, 0.12, 0.12, 0.14, 0.3])
    return sh


def death_frames(F, fly, seed, fall=None, n_dissolve=5, rear=2, collapse=3, rear_tilt=-0.05):
    """La mort : il se cabre (la gueule ouverte), s'effondre (tombe s'il vole), puis se dissout."""
    out = [F(head=-0.4, jaw=1.0, tilt=rear_tilt, glow=1.0) for _ in range(rear)]
    last = None
    for i in range(collapse):
        k = (i + 1) / collapse
        last = F(head=0.35 * k, jaw=0.6, tilt=0.1 * k, dy=(fall or (14 if fly else 3)) * k, glow=0.6 - 0.5 * k)
        out.append(last)
    for i in range(n_dissolve):
        # quelques braises restent : une image jamais vide
        out.append(dissolve(last, 0.95 * (i + 1) / n_dissolve, seed))
    return out


# ------------------------------------------------------------------ le Tricéphale (gigaboss)
HEADS0 = {"couronnee": (0.0, 0.0, 0.0, 0.15), "centrale": (0.0, 0.0, 0.0, 0.4), "serpent": (0.0, 0.0, 0.0, 0.35)}


def gigaboss_sheet():
    g = giga.Gigaboss()
    x0, y0, x1, y1 = GIGA_BOX
    sh = Sheet("sprites/enemies/tricephale.png", giga.W, giga.H, [(x0 + x1) // 2, y1])

    def heads(t, **over):
        h = {}
        for j, k in enumerate(HEADS0):
            dx, dy, da, jaw = HEADS0[k]
            h[k] = (dx, dy + 1.5 * math.sin(t + j * 2.1), da + 0.03 * math.sin(t + j * 1.3), jaw)
        h.update(over)
        return h

    def P(t=0.0, *fx, **kw):
        d = dict(t=t, air=1.0, wing=0.7 * (1 - math.cos(t)), dy=3.0 * math.cos(t), heads=heads(t))
        d.update(kw)
        return with_fx(g, lambda: g.draw(giga.GPose(**d)), *fx)

    def M(k):
        return lambda: g.mouths[k]

    sh.add("idle", [P(TAU * i / 8) for i in range(8)], fps=9)
    sh.add("move", [P(TAU * i / 8, tilt=0.05) for i in range(8)], fps=12)
    tel = []
    for i in range(6):
        e = ease(i, 6)
        fx = [gather(M("couronnee"), "couronnee", 18, 6 + 2 * i, seed=400 + i),
              gather(M("serpent"), "serpent", 16, 6 + 2 * i, seed=420 + i)] if i >= 2 else []
        tel.append(P(0.0, *fx, glow=0.6 + 0.4 * e,
                     heads=heads(0.0, couronnee=(-5 * e, -5 * e, -0.3 * e, 0.15 + 0.5 * e),
                                 serpent=(-8 * e, -2 * e, -0.25 * e, 0.35 + 0.4 * e))))
    sh.add("telegraph", tel, durations=holds(6), loop=False)
    atk = []
    for i, (e, j) in enumerate(((1.0, 1.0), (1.0, 1.0), (0.7, 0.8), (0.4, 0.5), (0.1, 0.3))):
        fx = [muzzle(M("couronnee"), "couronnee", r=6.0, ph=1.0),
              muzzle(M("serpent"), "serpent", r=6.0, ph=2.0)] if i == 1 else []
        atk.append(P(0.0, *fx, glow=1.0 if i < 2 else 0.7,
                     heads=heads(0.0, couronnee=(5 * e, 3 * e, 0.2 * e, 0.15 + 0.85 * j),
                                 serpent=(8 * e, 5 * e, 0.12 * e, 0.35 + 0.65 * j))))
    sh.add("attack", atk, durations=[0.05, 0.06, 0.18, 0.12, 0.14], loop=False, events=[(1, "fire")])
    tsp = []
    for i in range(6):
        e = ease(i, 6)
        fx = [gather(M("centrale"), "centrale", 30 - 3 * i, 8 + 3 * i, seed=440 + i)] if i >= 1 else []
        tsp.append(P(0.0, *fx, wing=0.0, glow=0.6 + 0.4 * e,
                     heads=heads(0.0, centrale=(-6 * e, -10 * e, -0.4 * e, 0.4 + 0.3 * e))))
    sh.add("telegraph_special", tsp, durations=holds(6), loop=False)
    sp = []
    for i in range(4):
        sp.append(P(0.0, stream(M("centrale"), "centrale", 26 + 3 * (i % 2), 4.0, 11.0, ph=i * 1.6), wing=0.2,
                    glow=1.0, heads=heads(0.0, centrale=(4, 4, 0.22, 1.0))))
    sh.add("special", sp, fps=14)
    sm = []
    for i in range(6):
        e = ease(min(i, 3), 4)
        fx = [sparks((118, 100), 40, 100, 14 + 5 * i, [giga.GLOW_A, giga.GLOW_C], seed=500 + i)] if i >= 2 else []
        sm.append(P(0.0, *fx, wing=0.0, glow=1.0, heads={k: (-3 * e, -8 * e, -0.5 * e, 0.2 + 0.8 * e) for k in HEADS0}))
    sh.add("summon", sm, durations=[0.12, 0.1, 0.12, 0.12, 0.14, 0.16], loop=False)
    pr = []
    for i in range(4):  # posé au sol, les pattes dépliées : la tête centrale souffle à ras de terre
        pr.append(P(i * 0.4, stream(M("centrale"), "centrale", 22 + 3 * (i % 2), 4.0, 10.0, ph=i * 1.6), air=0.0,
                    wing=0.4, glow=1.0, dy=-9.0,
                    heads=heads(0.0, centrale=(4, 14, 0.55, 1.0), serpent=(2, 6, 0.2, 0.6))))
    sh.add("perch", pr, fps=12)
    tdv = []
    for i in range(6):  # il se cabre, ailes levées, puis les replie
        e = ease(i, 6)
        tdv.append(P(0.0, tilt=-0.09 * e, wing=1.0 * e, dy=-2 * e, glow=0.6 + 0.4 * e,
                     heads=heads(0.0, **{k: (-2 * e, -3 * e, -0.15 * e, 0.3 + 0.4 * e) for k in HEADS0})))
    sh.add("telegraph_dive", tdv, durations=holds(6), loop=False)
    sh.add("dive", [P(i * 1.5, tilt=0.3, wing=1.1, dy=0.0, glow=1.0,
                      heads={k: (6, 4, 0.25, 0.8) for k in HEADS0}) for i in range(4)], fps=12)
    sh.add("hurt", [P(0.0, tilt=-0.03, dx=-2, heads={k: (-3, -3, -0.2, 0.7) for k in HEADS0}),
                    P(0.0, tilt=-0.015, dx=-1, heads={k: (-1, -1, -0.1, 0.4) for k in HEADS0})],
           durations=[0.08, 0.14], loop=False)

    def D(head=0.0, jaw=0.4, tilt=0.0, dy=0.0, glow=0.6):
        return P(0.0, tilt=tilt, dy=dy, glow=glow, wing=1.3 if head > 0 else 0.0,
                 heads={k: (0.0, 10 * max(0.0, head), head, jaw) for k in HEADS0})
    sh.add("death", death_frames(D, True, seed=11, fall=22, n_dissolve=5, rear=2, collapse=3, rear_tilt=-0.02),
           loop=False,
           durations=[0.14, 0.14, 0.12, 0.12, 0.16, 0.14, 0.14, 0.14, 0.16, 0.4])
    return sh


# La boîte du Tricéphale en vol (pixels du cadre) : son corps, les pattes repliées dessous.
GIGA_BOX = (64, 116, 176, 178)


# ------------------------------------------------------------------ les montures
MOUNT_BOX = {  # (x0, y0, x1, y1) : le corps, sans la queue ni les ailes
    "wyverne": (28, 30, 60, 54),
    "drake_coureur": (18, 26, 46, 64),
    "drake_grimpeur": (20, 30, 60, 48),
    "drake_nageur": (26, 18, 66, 46),
}
OWN_GAIT = {"wyverne": "fly", "drake_coureur": None, "drake_grimpeur": "climb", "drake_nageur": "swim"}


def mount_sheet(cls):
    m = cls()
    x0, y0, x1, y1 = MOUNT_BOX[m.id]
    sh = Sheet(f"sprites/enemies/{m.id}.png", m.W, m.H, [(x0 + x1) // 2, y1])
    kind = FX_KIND[m.type]
    flyer = m.id == "wyverne"
    swim = m.id == "drake_nageur"

    def F(*fx, **kw):
        return with_fx(m, lambda: m.draw(RPose(**kw)), *fx)

    def M():
        return m.mouth

    def flapk(t, amp=1.1):
        return 0.6 + amp * 0.5 * (1 - math.cos(t))

    sh.add("idle", [F(t=TAU * i / 6, **({"wing": flapk(TAU * i / 6, 0.6)} if flyer else {})) for i in range(6)], fps=8)
    walk, run = [], []
    for i in range(6):
        t = TAU * i / 6
        if flyer:
            walk.append(F(t=t, wing=flapk(t, 0.8), dy=1.0 * math.cos(t)))
            run.append(F(t=t, wing=flapk(t, 1.3), tilt=0.06, dy=1.5 * math.cos(t)))
        elif swim:
            walk.append(F(t=t, dx=0.8 * math.sin(t)))
            run.append(F(t=t, tilt=0.03, dx=1.2 * math.sin(t)))
        else:
            walk.append(F(t=t, step=t, dy=-0.6 * abs(math.sin(t))))
            run.append(F(t=t, step=t, tilt=0.06, dy=-1.4 * abs(math.sin(t))))
    sh.add("walk", walk, fps=10)
    sh.add("run", run, fps=14)
    if flyer:
        sh.add("jump", [F(wing=0.6, tilt=-0.05), F(wing=1.5, tilt=-0.03)], fps=8, loop=False)
        sh.add("fall", [F(wing=0.7, tilt=0.04), F(wing=0.8, tilt=0.04, t=1.0)], fps=6)
    else:
        sh.add("jump", [F(step=0.0, tilt=-0.1), F(step=PI / 2, tilt=-0.06)], fps=8, loop=False)
        sh.add("fall", [F(step=PI, tilt=0.08), F(step=PI, tilt=0.1, t=1.0)], fps=6)
    own = OWN_GAIT[m.id]
    if own == "fly":
        sh.add("fly", [F(t=TAU * i / 6, wing=flapk(TAU * i / 6, 1.3), dy=1.5 * math.cos(TAU * i / 6))
                       for i in range(6)], fps=12)
    elif own == "climb":  # le pas du grimpeur : le jeu le tourne contre le mur ou le plafond
        sh.add("climb", [F(t=TAU * i / 6, step=TAU * i / 6) for i in range(6)], fps=10)
    elif own == "swim":
        sh.add("swim", [F(t=TAU * i / 6, tilt=0.05 * math.sin(TAU * i / 6), dx=1.5 * math.sin(TAU * i / 6))
                        for i in range(6)], fps=12)
    tel = []
    for i in range(4):
        e = ease(i, 4)
        fx = [gather(M, kind, 8, 4 + 2 * i, seed=600 + i)] if i >= 2 else []
        tel.append(F(*fx, jaw=0.5 * e, tilt=-0.04 * e, dx=-1.0 * e, **({"wing": 0.6} if flyer else {})))
    sh.add("telegraph", tel, durations=holds(4, 0.08, 0.16), loop=False)
    atk = []
    for i, kw in enumerate((dict(jaw=0.9, dx=2.5, tilt=0.04), dict(jaw=1.0, dx=3, tilt=0.04),
                            dict(jaw=0.6, dx=2), dict(jaw=0.2, dx=0.5))):
        atk.append(F(*([muzzle(M, kind, r=2.6, ph=i)] if i == 1 else []), **kw, **({"wing": 1.2} if flyer else {})))
    sh.add("attack", atk, durations=[0.05, 0.08, 0.1, 0.12], loop=False, events=[(1, "fire")])
    sh.add("hurt", [F(jaw=0.6, tilt=-0.04, dx=-1), F(jaw=0.3, tilt=-0.02, dx=-0.5)], durations=[0.08, 0.14],
           loop=False)
    out = [F(jaw=0.8, tilt=-0.04)]
    last = None
    for i in range(3):
        k = (i + 1) / 3
        last = F(jaw=0.4, tilt=0.12 * k, dy=(8 if flyer else 2) * k, **({"wing": 0.6 + 0.6 * k} if flyer else {}))
        out.append(last)
    out += [dissolve(last, k, seed=3) for k in (0.24, 0.48, 0.72, 0.95)]
    sh.add("death", out, durations=[0.1, 0.1, 0.1, 0.12, 0.1, 0.1, 0.12, 0.2], loop=False)
    return sh


# ------------------------------------------------------------------ les dragonnets
def dragonlet_sheet(kind):
    d = Dragonlet(kind)
    x0, y0, x1, y1 = d.BOX
    sh = Sheet(f"sprites/enemies/{d.id}.png", d.W, d.H, [(x0 + x1) // 2, y1])

    def F(*fx, **kw):
        return with_fx(d, lambda: d.draw(DPose(**kw)), *fx)

    def M():
        return d.mouth
    sh.add("idle", [F(t=TAU * i / 6, wing=math.cos(TAU * i / 6)) for i in range(6)], fps=10)
    sh.add("move", [F(t=TAU * i / 6, wing=math.cos(TAU * i / 6) * 1.1, tilt=0.08) for i in range(6)], fps=14)
    tel = []
    for i in range(4):
        e = ease(i, 4)
        fx = [gather(M, kind, 6, 3 + i, seed=700 + i)] if i >= 2 else []
        tel.append(F(*fx, wing=1.0 - 0.3 * e, jaw=0.6 * e, tilt=-0.07 * e, dx=-0.5 * e))
    sh.add("telegraph", tel, durations=holds(4, 0.08, 0.16), loop=False)
    atk = []
    for i, kw in enumerate((dict(jaw=1.0, wing=-0.4, dx=0.0, tilt=0.02), dict(jaw=1.0, wing=-0.5, dx=0.0, tilt=0.02),
                            dict(jaw=0.6, wing=0.2), dict(jaw=0.2, wing=0.7))):
        atk.append(F(*([muzzle(M, kind, r=1.8, ph=i)] if i == 1 else []), **kw))
    sh.add("attack", atk, durations=[0.05, 0.08, 0.1, 0.12], loop=False, events=[(1, "fire")])
    sh.add("hurt", [F(wing=0.4, jaw=0.6, tilt=-0.15, dx=-1), F(wing=0.7, jaw=0.3, tilt=-0.08)],
           durations=[0.08, 0.14], loop=False)
    out = [F(wing=1.0, jaw=0.8, tilt=-0.15)]
    last = None
    for i in range(2):
        k = (i + 1) / 2
        last = F(wing=-0.5 * k, jaw=0.4, tilt=0.3 * k, dy=3 * k)
        out.append(last)
    out += [dissolve(last, k, seed=5) for k in (0.24, 0.48, 0.72, 0.95)]
    sh.add("death", out, durations=[0.08, 0.08, 0.1, 0.08, 0.08, 0.1, 0.16], loop=False)
    return sh


# ------------------------------------------------------------------ toutes les planches
def builders():
    out = {}
    for k in KINDS:
        out["dragonnet_" + NAMES[k]] = (lambda k=k: dragonlet_sheet(k))
    for c in MOUNTS:
        out[c.id] = (lambda c=c: mount_sheet(c))
    for c in BOSSES:
        out[c.id] = (lambda c=c: miniboss_sheet(c))
    out["tricephale"] = gigaboss_sheet
    return out


def build(only=None):
    """Écrit les planches (toutes, ou celles de `only`) ; hitparts.py l'appelle en mode étiquettes."""
    done = []
    for eid, make in builders().items():
        if only and eid not in only:
            continue
        make().save(f"animations/{eid}.json")
        done.append(eid)
    return done


GIANT = {"tricephale"}  # ×4 dépasserait 67 108 864 pixels : ×2


def build_fine(scale, out, only=None, ss=2):
    """Les versions ×`scale` (×2 pour les GIANT) sous `out`, aux chemins des planches ; rien sous assets/."""
    done = []
    for eid, make in builders().items():
        if only and eid not in only:
            continue
        k = 2 if eid in GIANT and scale > 2 else scale
        Canvas.SCALE, Canvas.SS, Sheet.SCALE = k, ss * scale // k, k
        try:
            sh = make()
            img = sh.image()
        finally:
            Canvas.SCALE, Canvas.SS, Sheet.SCALE = 1, 1, 1
        path = os.path.join(out, sh.texture)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        from PIL import Image
        Image.fromarray(img, "RGBA").save(path, optimize=True)
        done.append(path)
    return done


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("ids", nargs="*")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "une échelle autre que 1 va dans --out (les versions ×K se proposent, jamais installées)"
    if a.scale == 1:
        for eid in build(a.ids or None):
            print("assets/animations/%s.json" % eid)
    else:
        for path in build_fine(a.scale, a.out, a.ids or None):
            print(path)
