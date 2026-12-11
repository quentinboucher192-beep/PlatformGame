"""2.69 (phase 4B): the lair of VOIDWORM, zone 8 of the ABDOMEN (docs/RAIDS.md §13), unsealed.

Called by raid_asterion.py (abdomen()) with that module itself (`A`: its Zone, tr, T…), never run alone.
Its fight is metadata.raid.gigaboss, its routine "voidworm" (game/raid/VoidwormRoutine.cpp). Titan 19
(docs/RAIDS.md §13ter): « Les entrailles », drawn after the validated mockup (raid_arena_shapes.py):

* an organic tube: its ceiling and its floor of roots undulate; the worm rears out of the middle of
  the floor (it splits the group in two halves);
* its three rings hang from the ceiling on hooks, over three high roots: three players hold them
  together to pin it;
* its stomach: a closed pocket under the floor, where the players it swallows wait to be freed;
* its parasites come out of four holes along the floor; its acid tide spares only the high roots
  (the first ones too once the Intestine's two valves are closed).
"""

import math

import raid_arena_shapes as R

W, H, TOP = 168, 86, -3


def lair(A, spec):
    T, tr = A.T, A.tr
    z, b = R.open_lair(A, spec, W, H, TOP, 35,
                       "L'antre de Voidworm, les entrailles de l'abdomen : le ver du vide surgit du sol. Trois phases : il fouit sous chacun, "
                       "avale ceux qu'il vise, puis l'acide monte ; dans sa chitine, ses trois anneaux doivent être tenus ensemble.",
                       "Voidworm's lair, the abdomen's bowels: the worm of the void bursts out of the floor. Three phases: it burrows under "
                       "everyone, swallows those it aims at, then the acid rises; in its chitin, its three rings must be held together.",
                       "music/mycelia_boss.ogg", ("#0b2210", "#030a05"), "#285a1e", 0.30)
    L, th = z.L, spec.theme
    FLOOR = b.F  # row 76
    ceil = [(-8, -8), (92, -8)] + [(x, 4.5 + 1.6 * math.sin(x / 5.5) + 0.8 * math.sin(x / 2.3)) for x in range(92, -10, -2)]
    b.poly(ceil, "root")
    b.poly(R.wave(-8, 92, lambda x: 35 + 0.5 * math.sin(x / 6 + 1) + 0.2 * math.sin(x / 2.7), 46, 60), "root")
    b.rect(0, 0, 2, H, "root")
    b.rect(W - 2, 0, W, H, "root")
    # Its stomach under the floor: a closed pocket (roof, walls and bottom of roots), the floor flat over it.
    s0, s1 = 30, 46
    b.rect(s0 - 2, FLOOR - 2, s1 + 2, FLOOR, None)
    b.rect(s0 - 2, FLOOR, s1 + 2, H, "root")
    b.rect(s0, FLOOR + 2, s1, FLOOR + 7, None)
    cx = b.gx(52)  # the worm rears out of the floor there (the mockup's), right of the middle ring
    b.rect(cx - 12, FLOOR - 2, cx + 12, FLOOR, None)   # flat under the worm
    b.rect(cx - 12, FLOOR, cx + 12, FLOOR + 2, "root")
    x_in = R.arrival(A, z, b, 2, FLOOR, "root",
                     "Voidworm, le ver du vide. Tenez ses trois anneaux ensemble pour l'épingler ; crevez sa poche pour libérer un avalé.",
                     "Voidworm, the worm of the void. Hold its three rings together to pin it; burst its stomach to free a swallowed ally.")
    b.build()
    R.place_arrival(A, z)
    L.emitter(s0, FLOOR + 3, s1, FLOOR + 7, "acid_bubbles", 3.0)
    L.light((s0 + s1) // 2, FLOOR + 5, th["glow"], 90, flicker=0.3)
    style = th["ledge"]
    roots = [b.board_ledge(bx, by, bw, style) for bx, by, bw in ((3, 26, 7), (15, 21, 7), (29, 16, 7), (48, 16, 7), (62, 21, 7), (74, 26, 7),
                                                                 (37, 25, 8))]
    # The three rings hang from hooks in the ceiling, over three high roots where they are held.
    hold_row = FLOOR - 42
    hooks = []
    for vid, vx in (("crochet_ouest", b.gx(24)), ("crochet_couronne", b.gx(42)), ("crochet_est", b.gx(60))):
        b.ledge(vx - 5, vx + 5, hold_row, style, snap=False)
        hooks.append((vid, vx, hold_row))
    boss = L.enemy("voidworm", cx, FLOOR, patrol_tiles=0, face_left=True, dormant=True, boss=True)
    L.combat(x_in, 8, W - 2, FLOOR, waves=boss, lock=False, music="music/mycelia_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective("abd_voidworm", boss, "killed")
    vents = []
    for vid, vx, vy in hooks:
        vents.append({"id": vid, "rect": [(vx - 1.5) * T, (vy - 1) * T, 3 * T, 1 * T]})
        L.light(vx, vy - 2, th["glow"], 80, flicker=0.25)
    holes = [14, 56, 112, 154]
    for hx in holes:
        L.emitter(hx - 2, FLOOR - 2, hx + 2, FLOOR, "spores", 1.5)
    orbs = {}
    for ph, ox, oy in ((2, 22, FLOOR - 8), (2, W - 22, FLOOR - 8), (2, hooks[1][1], hold_row - 3), (3, 12, roots[0][3] - 3), (3, W - 12, roots[5][3] - 3),
                       (3, hooks[0][1], hold_row - 3), (3, hooks[2][1], hold_row - 3)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[2])}, {"type": "shake", "params": {"amount": 0.8}},
                                {"type": "hint", "params": {"text": tr("Voidworm se love dans sa chitine : tenez ses trois crochets ensemble !",
                                                                       "Voidworm coils in its chitin: hold its three hooks together!"),
                                                            "duration": 3.5}}],
            params={"phase": 2}, name=tr("Les anneaux de chitine", "The rings of chitin"))
    L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[3])}, {"type": "shake", "params": {"amount": 1.0}},
                                {"type": "hint", "params": {"text": tr("Le ventre se retourne : l'acide va monter, grimpez sur les racines !",
                                                                       "The belly turns over: the acid is about to rise, climb the roots!"),
                                                            "duration": 3.5}}],
            params={"phase": 3}, name=tr("Le reflux", "The reflux"))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Voidworm est vaincu : le ventre d'Asterion se tait.",
                                                                          "Voidworm is defeated: Asterion's belly falls silent."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5, name=tr("Voidworm vaincu", "Voidworm defeated"))
    # The arena (the format of the seven lairs: the arena camera reads it) and the fight.
    R.lair_metadata(A, z, b, 2, 8, W - 2, FLOOR, FLOOR, 10, FLOOR)
    z.raid["gigaboss"] = {
        # Titan 13 (the nerf, docs/RAIDS.md §37): its definition's health × hpScale in the raid (3 / 5).
        "hpScale": 0.35,
        "boss": boss, "name": "Voidworm", "objective": "abd_voidworm", "routine": "voidworm", "vents": vents, "carapace": [2, 3],
        "hold": 2.0, "reopen": 30.0, "exposed": 14.0, "exposedMult": 2.5,
        "jet": {"name": tr("Geyser d'acide", "Acid geyser"), "period": 6.0, "warn": 1.2, "duration": 1.0, "height": 128.0, "damage": 1.0},
        "fists": {"name": tr("Fouissement", "Burrowing"), "periods": [9.5, 8.0, 6.5], "warn": 1.5, "width": 72.0, "damage": 1.0},
        "weakEnemy": "voidworm_anneau", "weakSpots": [[-40.0, -120.0], [60.0, -210.0], [0.0, -300.0]], "weakShare": 0.04,
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        "swallow": {"periods": [0.0, 20.0, 15.0], "track": 1.0, "lock": 0.8, "width": 96.0, "height": 150.0, "digest": 12.0, "tick": 3.0,
                    "stomach": [s0 * T, (FLOOR + 2) * T, (s1 - s0) * T, 5 * T], "exits": [[(cx - 16) * T, FLOOR * T], [(cx + 16) * T, FLOOR * T]],
                    "poche": "voidworm_poche", "pocheSpot": [-70.0, -150.0]},
        "parasites": {"periods": [24.0, 22.0, 18.0], "first": 14.0, "kinds": ["gloop_small", "wisp"],
                      "spawns": [[hx * T, FLOOR * T] for hx in holes]},
        "acid": {"from": 3, "period": 22.0, "first": 5.0, "warn": 3.0, "rise": 2.5, "hold": 6.0, "fall": 2.0, "height": 150.0, "damage": 2.0,
                 "valves": 0.6, "left": 2 * T, "right": (W - 2) * T, "floor": FLOOR * T},
        "links": {"nest": "abd_nid", "valve_high": "abd_valve_haute", "valve_low": "abd_valve_basse"},
        "fx": "animations/voidworm_fx.json",
        "fallText": tr("Le ventre d'Asterion se tait : plus de parasites en renfort.", "Asterion's belly falls silent: no more parasite reinforcements."),
        "goneText": tr("Le gouffre est vide", "The pit is empty"),
        "summary": tr("Épinglez ses 3 anneaux (ses crochets tenus ensemble), crevez sa poche pour libérer les avalés, fuyez l'acide sur les racines hautes.",
                      "Pin its 3 rings (its hooks held together), burst its stomach to free the swallowed, flee the acid onto the high roots."),
    }
    for k, hx in enumerate(holes):
        L.decor(th["deco_small"][k % len(th["deco_small"])], hx + 3, FLOOR)
    for px in range(10, W, 30):
        L.light(px, FLOOR - 20, th["glow"], 160, flicker=0.2)
    for _, hx, hy in hooks:  # the rings' hooks in the ceiling, their light
        L.light(hx, hy - 8, "#b8ff6a", 110, flicker=0.3)
    L.emitter(6, 10, W - 6, FLOOR, "toxic_mist", 2.0)
    L.emitter(6, FLOOR - 14, W - 6, FLOOR, "bubbles", 1.4)
    L.orb("health_orb", 16, FLOOR - 2)
    # Titan 13: footholds on every storey of roots, none in the worm (it rears out of the middle).
    z.L.footholds(4, W - 4, [FLOOR - 6 * k for k in range(1, 7)], style, min_gap=16, keep=[(cx - 10, 30, cx + 10, FLOOR)])
    R.check_reach(L, b, (10, FLOOR), [(hx, hy) for _, hx, hy in hooks] + [(W - 10, FLOOR)] + [(r[1] + 2, r[3]) for r in roots if r],
                  name="Voidworm")
    # 2.140: the mockup's tendrils of flesh hanging from the bowels' ceiling (atlas asterion_decor, swaying; after
    # everything else: the ids before them stay), rooted in it over their column.
    for i, bx in enumerate((6, 12, 33, 37, 52, 55, 70, 78)):
        x = b.tx(bx)
        top = b.ceiling(int(x), b.gy(14)) - 0.6
        R.stretched(L, "asterion_villosite", x, top, 2.2, 2 * (2.5 + i % 3) + 1.2, alpha=0.9, tint="#e8c8dc", sway=3.0,
                    flip=i % 2 == 1)
    return z.save()
