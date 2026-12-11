"""2.69 (phase 4B): the lair of HEARTBREAKER, zone 8 of the TORSE (docs/RAIDS.md §13), unsealed.

Called by raid_asterion.py (torse()) with that module itself (`A`), never run alone. Its fight is
metadata.raid.gigaboss, its routine "heartbreaker" (game/raid/HeartbreakerRoutine). Titan 19 (docs/RAIDS.md
§13ter): « La cage thoracique », drawn after the validated mockup (raid_arena_shapes.py):

* a thorax: walls of ancient metal, a floor of roots (a membrane), ribs arching down from the spine
  along the ceiling, the titan's heart beating behind Heartbreaker in the middle;
* its four plates on the floor, two on its left and two on its right (they move with it, it never
  moves): breaking them together splits the group;
* its two ribs held from both sides at once (a ledge each side): the light of its heart bared;
* storeys of ledges up the walls and over its head.
"""

import raid_arena_shapes as R
from raid_skullmaw import SCALING, boss_events, hidden_orbs, places

W, H, TOP = 168, 86, -3


def lair(A, spec):
    T, tr = A.T, A.tr
    z, b = R.open_lair(A, spec, W, H, TOP, 34,
                       "L'antre de Heartbreaker, une cage thoracique contre le cœur du titan, assez grande pour huit joueurs : quatre plaques à "
                       "briser ensemble, des battements en rythme, des côtes à écarter des deux côtés à la fois.",
                       "Heartbreaker's lair, a ribcage against the titan's heart, big enough for eight players: four plates to break together, "
                       "beats in rhythm, ribs to pry open from both sides at once.",
                       "music/singularis_boss.ogg", ("#2a0612", "#0c0206"), "#780a28", 0.35)
    L, th = z.L, z.th
    F = b.F  # row 74
    b.poly(R.box(-8, 34, 100, 12), "root")
    b.poly(R.box(-8, -8, 10, 54), "ancient_metal")
    b.poly(R.box(82, -8, 10, 54), "ancient_metal")
    b.poly(R.box(-8, -8, 100, 9), "ancient_metal")
    x_in = R.arrival(A, z, b, 4, F, "root",
                     "Heartbreaker, la cage qui garde le cœur. Brisez ses plaques ensemble, sautez ses ondes, écartez ses côtes des deux côtés.",
                     "Heartbreaker, the cage that guards the heart. Break its plates together, jump its waves, pry its ribs from both sides.")
    b.build()
    R.place_arrival(A, z)
    style = th["ledge"]
    got = {}
    for key, (bx, by, bw) in (("haut_ouest", (2.5, 14, 6)), ("haut_est", (75.5, 14, 6)), ("mur_ouest", (2.5, 22, 6)), ("mur_est", (75.5, 22, 6)),
                              ("cote_ouest", (14, 27, 6)), ("cote_est", (64, 27, 6)), ("arche_ouest", (22, 20, 6)), ("arche_est", (56, 20, 6)),
                              ("sternum", (34, 12, 16))):
        got[key] = b.board_ledge(bx, by, bw, style)
    ribs = places(A, [("cote_ouest", (got["cote_ouest"][1] + got["cote_ouest"][2]) // 2, got["cote_ouest"][3]),
                      ("cote_est", (got["cote_est"][1] + got["cote_est"][2]) // 2, got["cote_est"][3])])
    for r in ribs:
        cx, cy = (r["rect"][0] + r["rect"][2] / 2) / T, r["rect"][1] / T
        L.light(cx, cy - 1, "#ff5d8f", 80, flicker=0.2)
    cx = 84
    orbs = hidden_orbs(z, {2: [(20, F - 3), (W - 20, F - 3), (cx, got["sternum"][3] - 2)],
                           3: [(ribs[0]["rect"][0] / T, got["cote_ouest"][3] - 3), (ribs[1]["rect"][0] / T, got["cote_est"][3] - 3),
                               (50, got["arche_ouest"][3] - 2), (118, got["arche_est"][3] - 2)]})
    boss = L.enemy("heartbreaker", cx, F, patrol_tiles=0, face_left=True, dormant=True, boss=True)
    L.combat(x_in, 8, W - 4, F, waves=boss, lock=False, music="music/singularis_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective("torse_heartbreaker", boss, "killed")
    boss_events(A, z, boss, orbs,
                ("Les côtes se referment sur le cœur : écartez-les des deux côtés à la fois !",
                 "The ribs close over the heart: pry them open from both sides at once!"),
                ("Le cœur s'affole : ses battements s'accélèrent, la cage se brise !",
                 "The heart races: its beats quicken, the cage breaks!"),
                ("Heartbreaker est vaincu : la cage du torse s'ouvre, la voie du cœur d'Asterion est libre.",
                 "Heartbreaker is defeated: the torso's cage opens, the way to Asterion's heart is free."),
                ("Heartbreaker vaincu", "Heartbreaker defeated"))
    R.lair_metadata(A, z, b, 4, 8, W - 4, F, F, 12, F)
    # Its four plates on the floor (from its feet: two on its left, two on its right, as the mockup's).
    spots = [[(b.gx(bx) - cx) * T * 1.0, -8.0] for bx in (10, 25, 59, 74)]
    z.raid["gigaboss"] = dict(SCALING, **{
        # Titan 13 (the nerf, docs/RAIDS.md §37): its definition's health × hpScale in the raid (3 / 5).
        "hpScale": 0.20,
        "boss": boss, "name": "Heartbreaker", "objective": "torse_heartbreaker", "routine": "heartbreaker",
        # « Côtes-pièges »: ribs rise around each player in play and snap shut (the rules' fists).
        "fists": {"name": tr("Côtes-pièges", "Rib traps"), "periods": [9.0, 7.5, 6.0], "warn": 1.3, "width": 112.0, "damage": 1.0, "rise": True},
        # « La cuirasse » (phase 1): its four plates, to break within `window` seconds of the first (else they grow back).
        "plates": {"enemy": "heartbreaker_plaque", "spots": spots, "window": 30.0, "share": 0.05},
        # « Battements »: a beat every period (by phase); the strong ones (every Nth) send a wave along the floor.
        "beats": {"periods": [2.0, 1.6, 1.25], "strong": [4, 3, 2], "speed": 520.0, "height": 40.0, "damage": 1.0,
                  "floor": F * T, "from": [-170.0, 170.0], "span": [4 * T, (W - 4) * T]},
        # « La cage thoracique » (phase 2): its two ribs held open together bare the light of its heart.
        "carapace": [2, 3], "vents": ribs, "hold": 2.5, "reopen": 12.0, "exposed": 16.0, "exposedMult": 3.0,
        "jet": {"name": tr("Jet de plasma", "Plasma jet"), "period": 8.0, "warn": 1.2, "duration": 0.8, "height": 96.0, "damage": 1.0},
        "weakEnemy": "heartbreaker_coeur", "weakSpots": [[0.0, -148.0]], "weakShare": 0.08,
        "fx": "animations/heartbreaker_fx.json",
        "fallText": tr("La cage du torse s'ouvre : la voie du cœur d'Asterion est libre.", "The torso's cage opens: the way to Asterion's heart is free."),
        "goneText": tr("La cage est ouverte", "The cage is open"),
        "summary": tr("Brisez ses 4 plaques ensemble (plusieurs groupes), puis écartez ses côtes des deux côtés à la fois pour frapper son cœur.",
                      "Break its 4 plates together (several groups), then pry its ribs open from both sides at once to strike its heart."),
    })
    dress(A, z, b)
    # Titan 13: footholds on every storey, none against its body (it never moves).
    L.footholds(6, W - 6, [F - 6 * k for k in range(1, 8)], style, keep=[(cx - 14, F - 26, cx + 14, F)])
    R.check_reach(L, b, (12, F), [(r["rect"][0] / T + 1.5, r["rect"][1] / T + 1) for r in ribs] +
                  [(W - 12, F), (cx, got["sternum"][3]), (10, got["haut_ouest"][3])], name="Heartbreaker")
    props(z, b)
    return z.save()


def dress(A, z, b):
    """The thorax's look (display only): the heart's glow behind it, its spores, the spine's lights."""
    L = z.L
    L.light(84, b.gy(25), "#ff2a55", 260, flicker=0.45)
    for x in range(12, W - 8, 16):
        L.light(x, 10, "#ff5a7a", 60, flicker=0.2)
    L.emitter(6, 10, W - 6, b.F, "spores", 1.8)


def rib_box(k):
    """The box (board tiles) of the rib sprite asterion_cote_<k + 1>, as decor_asterion.rib_box draws it: the mockup's
    k-th rib from the spine (38 - 8k, 1.5) to the wall (3, 9 + 6.5k), 0.8 around."""
    return 2.2, 0.7, 38.8 - 8 * k, 9.8 + 6.5 * k


def props(z, b):
    """2.140: the mockup's props of the thorax (atlas asterion_decor, after everything else: the ids before them
    stay): the heart beating behind Heartbreaker, the four ribs of each side from the spine to the walls, the spine's
    vertebrae along the ceiling, a vein up each wall."""
    L = z.L
    R.stretched(L, "asterion_coeur", 84, b.ty(25), 26, 23.8, alpha=0.8, glow=False)
    for k in range(4):  # the ribs (the mockup's curves, the sprites' boxes): the left ones, the right ones flipped
        x0, y0, x1, y1 = rib_box(k)
        w, h = b.tx(x1) - b.tx(x0), b.ty(y1) - b.ty(y0)
        mid, cy = b.tx((x0 + x1) / 2.0), b.ty((y0 + y1) / 2.0)
        for flip in (False, True):
            R.stretched(L, "asterion_cote_%d" % (k + 1), W - mid if flip else mid, cy, w, h, alpha=0.6, tint="#c8a8a4",
                        flip=flip)
    for bx in range(2, 83, 4):
        R.stretched(L, "asterion_vertebre", b.tx(bx), b.ty(0.6), 3.6, 3.0, layer="terrain")
    for x, flip in ((3.4, False), (W - 3.4, True)):
        for y in range(b.gy(4), b.F - 12, 12):  # over the niche of the way in
            R.stretched(L, "asterion_veine", x, y, 1.5, 12, layer="terrain", alpha=0.9, flip=flip)
