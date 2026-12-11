"""2.69 (phase 4B): the lair of DREADFANG, zone 8 of the BRAS GAUCHE (docs/RAIDS.md §13), unsealed.

Called by raid_asterion.py (bras_gauche()) with that module itself (`A`), never run alone. Its fight is
metadata.raid.gigaboss, its routine "dreadfang" (game/raid/DreadfangRoutine). Titan 19 (docs/RAIDS.md §13ter):
« La crevasse gelée », drawn after the validated mockup (raid_arena_shapes.py):

* two cliffs of snowy rock and the hollow of a crevasse between them: Dreadfang holds its bottom, the
  players its heights (the way in on the left cliff); a jagged ceiling of glacier ice, icicles;
* its claws sweep whole storeys (the crevasse's floor, its ice bridge, the cliffs, the high ledge):
  jump over the blade or change storey;
* an ice bridge over it, shredded at its 3rd phase (crumbling platforms set off by its « bossPhase »);
* the three anchors of its chains: the edge of each cliff and the high ledge under the ceiling, so that
  the group must split to hold them together (it is nailed from three directions).
"""

import raid_arena_shapes as R
from raid_skullmaw import SCALING, boss_events, hidden_orbs, places

W, H, TOP = 168, 86, -3


def lair(A, spec):
    T, tr = A.T, A.tr
    z, b = R.open_lair(A, spec, W, H, TOP, 35,
                       "Les griffes de Dreadfang, au fond d'une crevasse gelée, assez grande pour huit joueurs : elles balaient des étages "
                       "entiers, clouent un joueur au sol, et ses trois chaînes se tiennent ensemble.",
                       "Dreadfang's claws, at the bottom of a frozen crevasse, big enough for eight players: they sweep whole storeys, nail a "
                       "player to the ground, and its three chains are held together.",
                       "music/glacior_boss.ogg", ("#0b1e3a", "#050b18"), "#1e508c", 0.18)
    L, th = z.L, z.th
    F = b.F  # row 76: the crevasse's floor
    cliff = [(-8, 22), (13, 22), (15, 22.6), (16.5, 25), (17.6, 28), (18.6, 31), (19.2, 34), (19.2, 46), (-8, 46)]
    b.poly(cliff, "snow_rock")
    b.poly(R.mirror(cliff, 42), "snow_rock")
    b.poly([(18, 34), (24, 35), (60, 35), (66, 34), (66, 46), (18, 46)], "glacier_ice")
    b.poly([(-8, -8), (92, -8), (92, 5), (84, 4), (78, 6.5), (70, 4.5), (63, 7.5), (56, 5), (49, 8), (42, 5.5), (35, 8), (28, 5),
            (21, 7.5), (14, 4.5), (6, 6), (-8, 4.5)], "glacier_ice")
    b.rect(0, 0, 2, H, "snow_rock")
    b.rect(W - 2, 0, W, H, "snow_rock")
    top = b.gy(22)  # row 50: the cliffs' top
    x_in = R.arrival(A, z, b, 2, top, "snow_rock",
                     "Dreadfang, les griffes qui déchirent. Sautez ses lames, libérez qui est cloué, tenez ses trois chaînes ensemble.",
                     "Dreadfang, the tearing claws. Jump its blades, free whoever is nailed, hold its three chains together.")
    b.build()
    R.place_arrival(A, z)
    style = th["ledge"]
    b.board_ledge(36, 17, 12, style)               # the high ledge
    high = b.board_ledge(39, 11, 6, style)         # the ceiling's anchor: held right under it, out of its body's way
    tops = [b.board_ledge(2, 15, 6, style), b.board_ledge(76, 15, 6, style)]
    # The ice bridge over the crevasse: whole until its 3rd phase, then shredded (no coming back).
    bridge_row = b.storey(b.gy(26))
    shred = []
    for bx in (21, 30, 48, 57):
        x0 = b.gx(bx)
        for cx in range(x0, x0 + 12, 4):
            shred.append(L.crumble(cx, bridge_row, 4, delay=0.3, respawn=0.0, style="ice"))
            L.data["objects"][-1]["props"]["onEvent"] = True
    edge_w, edge_e = b.gx(14) - 1, W - b.gx(14) + 1
    anchors = places(A, [("ancre_ouest", edge_w, top), ("ancre_haute", 84, high[3]), ("ancre_est", edge_e, top)])
    for a in anchors:
        cx, cy = (a["rect"][0] + a["rect"][2] / 2) / T, a["rect"][1] / T
        L.light(cx, cy - 1, "#7ff6ff", 80, flicker=0.15)
    orbs = hidden_orbs(z, {2: [(edge_w - 6, top - 3), (edge_e + 6, top - 3), (84, high[3] - 3)],
                           3: [(14, top - 3), (W - 14, top - 3), (84, F - 3), (60, bridge_row - 3)]})
    boss = L.enemy("dreadfang", 118, F - 6, patrol_tiles=30, face_left=True, dormant=True, boss=True)
    L.combat(x_in, 14, W - 2, F, waves=boss, lock=False, music="music/glacior_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective("bg_dreadfang", boss, "killed")
    boss_events(A, z, boss, orbs,
                ("Une armure de givre le couvre : tenez ses trois chaînes ensemble pour l'enchaîner !",
                 "Frost armour covers it: hold its three chains together to chain it down!"),
                ("Ses griffes déchaînées tranchent le pont de glace : changez d'étage !",
                 "Its unleashed claws shred the ice bridge: change storeys!"),
                ("Dreadfang est vaincu : le bras gauche d'Asterion retombe, ses griffes arrachées.",
                 "Dreadfang is defeated: Asterion's left arm falls, its claws torn off."),
                ("Dreadfang vaincu", "Dreadfang defeated"),
                extra3=[{"type": "activate", "target": ",".join(shred)}])
    R.lair_metadata(A, z, b, 2, 12, W - 2, F, F, 10, top)
    z.raid["gigaboss"] = dict(SCALING, **{
        # Titan 13 (the nerf, docs/RAIDS.md §37): its definition's health × hpScale in the raid (3 / 5).
        "hpScale": 0.85,
        "boss": boss, "name": "Dreadfang", "objective": "bg_dreadfang", "routine": "dreadfang",
        # « Griffes du sol »: under each player in play, claws of ice burst out of the ground (the rules' fists).
        "fists": {"name": tr("Griffes du sol", "Ground claws"), "periods": [8.0, 6.5, 5.0], "warn": 1.2, "width": 56.0, "damage": 1.0, "rise": True},
        # « Balayage des griffes »: a blade across whole storeys (their surfaces in pixels: the crevasse's floor, its
        # bridge, the cliffs, the high ledge), low: jump over it.
        "sweep": {"periods": [11.0, 9.0, 7.5], "warn": 1.6, "speed": 1500.0, "height": 34.0, "damage": 2.0,
                  "storeys": [F * T, bridge_row * T, top * T, high[3] * T], "count": [1, 2, 3],
                  "span": [2 * T, (W - 2) * T]},
        # « Griffe clouante » (phases 2 and 3): it nails a player to the ground; the others break the claw.
        "pin": {"from": 2, "period": 15.0, "warn": 1.2, "reach": 56.0, "hold": 8.0, "every": 2.5, "damage": 1.0, "enemy": "dreadfang_griffe"},
        # « Le bras enchaîné » (phase 2): its frost armour holds until its three chains are held together.
        "carapace": [2, 3], "vents": anchors, "hold": 2.5, "reopen": 18.0, "exposed": 10.0, "exposedMult": 2.0,
        "jet": {"name": tr("Éclats de givre", "Frost shards"), "period": 7.0, "warn": 1.2, "duration": 0.8, "height": 112.0, "damage": 1.0},
        "weakEnemy": "dreadfang_jointure", "weakSpots": [[70.0, -151.0], [100.0, -156.0], [130.0, -141.0]], "weakShare": 0.04,
        "fx": "animations/dreadfang_fx.json",
        "fallText": tr("Le bras gauche d'Asterion retombe, ses griffes arrachées.", "Asterion's left arm falls, its claws torn off."),
        "goneText": tr("Les griffes sont froides", "The claws are cold"),
        "summary": tr("Son armure de givre : tenez ses 3 chaînes ensemble pour le plaquer au sol, brisez ses jointures, libérez les joueurs cloués.",
                      "Its frost armour: hold its 3 chains together to pin it to the floor, break its joints, free the nailed players."),
    })
    dress(A, z, b)
    # Titan 13: footholds on every storey, from the crevasse's floor to the cliffs and the ceiling (out of the bridge).
    L.footholds(4, W - 4, [F - 6 * k for k in range(1, 8)], style, keep=[(70, high[3] - 2, 98, high[3] + 4)])
    R.check_reach(L, b, (10, top), [((a["rect"][0] + a["rect"][2] / 2) / T, a["rect"][1] / T + 1) for a in anchors] +
                  [(84, F), (W - 10, top), (10, tops[0][3]), (W - 10, tops[1][3])], name="Dreadfang")
    props(z, b)
    return z.save()


def dress(A, z, b):
    """The crevasse's look (display only): snow, an aurora's light, the cold glow of its bottom."""
    L = z.L
    L.emitter(4, 14, W - 4, b.F, "snowfall", 2.4)
    L.emitter(40, b.F - 8, W - 40, b.F, "frost_mist", 1.2)
    for x in (40, 84, 128):
        L.light(x, 24, "#5fffc4", 200, flicker=0.25)


def props(z, b):
    """2.140: the mockup's props of the crevasse (after everything else: the ids before them stay): the icicles under
    its vault of glacier ice (their tip down where the mockup draws them), and its aurora, three ribbons over the
    crevasse (curtains of the atlas asterion_decor overlapping, each waving at its own pace)."""
    L = z.L
    for i, (bx, by) in enumerate(((7, 5.8), (15, 4.9), (23, 7), (31, 7.2), (40, 6), (50, 7.6), (59, 6), (67, 6.6), (76, 5))):
        x = b.tx(bx)
        top = b.ceiling(int(x), b.gy(12)) - 0.5  # rooted in the ice over that column
        R.stretched(L, "icicles_long", x, top, 2.2, 2 * (1.8 + (i % 3) * 0.8) + 1, alpha=0.9, flip=i % 2 == 1)
    for k, x in enumerate((22, 52, 84, 116, 146)):
        R.stretched(L, "asterion_aurore", x, b.ty(12.2) + (0.8, -0.6, 0.4, -0.8, 0.6)[k], 40, 23.5, alpha=0.5, flip=k % 2 == 1)
