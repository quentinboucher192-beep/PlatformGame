"""2.69 (phase 4B): the lair of GRAVITON, zone 8 of the JAMBE GAUCHE (docs/RAIDS.md §13), unsealed.

Called by raid_asterion.py (jambe_gauche()) with that module itself (`A`), never run alone. Its fight is
metadata.raid.gigaboss, its routine "graviton" (game/raid/GravitonRoutine.cpp). Titan 19 (docs/RAIDS.md
§13ter): « L'observatoire en capsule », drawn after the validated mockup (raid_arena_shapes.py):

* a capsule of ruined stone (rounded ends, a flat floor and vault), a planetarium turning in its back;
  four sectors (their edges in metadata: gravity turns over sector by sector, half the arena in its 3rd
  phase), each with its shelter: a slab of crystal at each end, and in the middle the two high slabs
  (usable from both sides: stood on, or sheltered under);
* its four gravity generators: two on the floor, two hanging from the vault (their beam held from the
  high slabs under them): one player on each, all at the same time;
* ledges on every storey, for the debris falling on each player and its wells.
"""

import raid_arena_shapes as R

W, H, TOP = 168, 86, -1.5


def lair(A, spec):
    T, tr = A.T, A.tr
    # The view starts half a board tile up: the board's floor (y 36) and vault (y 4) land on the grid's rows 74 and 10.
    z, b = R.open_lair(A, spec, W, H, TOP, 35.5,
                       "Le pied de Graviton, un observatoire en capsule au bout de la jambe gauche : la jambe flotte dans ses générateurs de "
                       "gravité. Trois phases : elle plie l'espace par secteurs, ouvre un puits sous chacun, puis retourne la moitié de l'arène ; "
                       "ses générateurs se coupent tous ensemble.",
                       "Graviton's foot, a capsule observatory at the end of the left leg: the leg floats in its gravity generators. Three "
                       "phases: it bends space by sectors, opens a well under everyone, then turns half the arena over; its generators are cut "
                       "all together.",
                       "music/singularis_boss.ogg", ("#0b1430", "#04070f"), "#283c8c", 0.25)
    L, th = z.L, spec.theme
    FLOOR = b.F  # row 74
    b.poly([(18, -8), (-8, -8), (-8, 48), (18, 48)] + R.arc(18, 20, 16, 16, 90, 270, 24), "ruin_stone")
    b.poly([(66, -8), (92, -8), (92, 48), (66, 48)] + R.arc(66, 20, 16, 16, 90, -90, 24), "ruin_stone")
    b.poly(R.box(17.5, 36, 49, 12), "ruin_stone")
    b.poly(R.box(17.5, -8, 49, 12), "ruin_stone")
    vault = b.gy(3.5)  # row 10: the vault's underside
    # The shelters: a slab of crystal at each end, the two high slabs in the middle (the ceiling generators' beams end on them).
    shelters = [(b.gx(12), b.gy(19.4), b.gx(21)), (b.gx(63), b.gy(19.4), b.gx(72))]
    high = b.storey(b.gy(12))
    shelters += [(b.gx(26), high, b.gx(37)), (b.gx(47), high, b.gx(58))]
    for x0, y0, x1 in shelters:
        b.rect(x0, y0, x1, y0 + 2, "crystal")
    x_in = R.arrival(A, z, b, 22, FLOOR, "ruin_stone",
                     "Graviton, la jambe qui plie l'espace. Ses quatre générateurs se coupent ensemble : un joueur sur chacun, au même moment.",
                     "Graviton, the leg that bends space. Its four generators are cut together: one player on each, at the same moment.")
    b.build()
    R.place_arrival(A, z)
    style = th["ledge"]
    low = [b.board_ledge(30, 28, 7, style), b.board_ledge(47, 28, 7, style)]
    edges = [4, 44, 84, 124, W - 4]
    # (id, x, top row, bottom row): the floor ones a tile on the floor, the vault's ones their beam down to the high slab.
    gens = [("generateur_ouest", b.gx(24), FLOOR - 1, FLOOR), ("generateur_haut_ouest", b.gx(28), vault, high),
            ("generateur_haut_est", b.gx(56), vault, high), ("generateur_est", b.gx(60), FLOOR - 1, FLOOR)]
    for _, gx, g0, g1 in gens:
        L.light(gx, g1 - 3, th["glow"], 100, flicker=0.2)
        L.emitter(gx - 2, g1 - 4, gx + 2, g1, "aurora_motes", 1.5)
    boss = L.enemy("graviton", 84, FLOOR - 10, patrol_tiles=30, face_left=True, dormant=True, boss=True)
    L.combat(x_in, vault, W - 4, FLOOR, waves=boss, lock=False, music="music/singularis_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective("jg_graviton", boss, "killed")
    orbs = {}
    for ph, ox, oy in ((2, gens[0][1], FLOOR - 8), (2, gens[3][1], FLOOR - 8), (2, 84, low[0][3] - 3), (3, gens[1][1] + 6, high - 3),
                       (3, gens[2][1] - 6, high - 3), (3, 33, shelters[0][1] - 3), (3, W - 33, shelters[1][1] - 3)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[2])}, {"type": "shake", "params": {"amount": 0.8}},
                                {"type": "hint", "params": {"text": tr("Ses générateurs s'allument : un joueur sur chacun, tous en même temps !",
                                                                       "Its generators light up: one player on each, all at the same time!"),
                                                            "duration": 3.5}}],
            params={"phase": 2}, name=tr("Les générateurs", "The generators"))
    L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[3])}, {"type": "shake", "params": {"amount": 1.0}},
                                {"type": "hint", "params": {"text": tr("Le haut et le bas s'échangent : la moitié de l'arène va tomber vers la voûte !",
                                                                       "Up and down swap: half the arena is about to fall toward the vault!"),
                                                            "duration": 3.5}}],
            params={"phase": 3}, name=tr("Le monde à l'envers", "The world upside down"))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Graviton est vaincu : la jambe gauche d'Asterion retombe.",
                                                                          "Graviton is defeated: Asterion's left leg falls."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5, name=tr("Graviton vaincu", "Graviton defeated"))
    R.lair_metadata(A, z, b, 4, vault, W - 4, FLOOR, FLOOR, 30, FLOOR)
    z.raid["gigaboss"] = {
        # Titan 13 (the nerf, docs/RAIDS.md §37): its definition's health × hpScale in the raid (3 / 5).
        "hpScale": 0.48,
        "boss": boss, "name": "Graviton", "objective": "jg_graviton", "routine": "graviton", "carapace": [2, 4],
        "hold": 2.5, "reopen": 15.0, "exposed": 12.0, "exposedMult": 2.0,
        "fists": {"name": tr("Chute de débris", "Falling debris"), "periods": [8.5, 7.5, 6.0], "warn": 1.4, "width": 80.0, "damage": 1.0},
        "weakEnemy": "graviton_coeur", "weakSpots": [[-30.0, -70.0], [40.0, -170.0], [-10.0, -280.0]], "weakShare": 0.04,
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # The floor ones a place on the floor; the vault's ones their beam, from the vault down to the high slab under it.
        "generators": [{"id": gid, "rect": [(gx - 1.5) * T, g0 * T, 3 * T, (g1 - g0) * T]} for gid, gx, g0, g1 in gens],
        "sectors": {"edges": [e * T for e in edges], "top": vault * T, "floor": FLOOR * T, "band": 40.0, "lift": 300.0,
                    "periods": [12.0, 10.5, 9.0], "time": [4.5, 5.0, 6.0], "warn": 2.0, "first": 10.0},
        "wells": {"periods": [0.0, 11.0, 9.0], "warn": 1.2, "time": 3.0, "speed": 90.0, "range": 240.0, "core": 30.0, "damage": 1.0},
        "fall": FLOOR * T,
        "links": {"west": "jg_generateur_ouest", "east": "jg_generateur_est"},
        "fx": "animations/graviton_fx.json",
        "fallText": tr("La jambe gauche d'Asterion retombe : plus de pièges de gravité.", "Asterion's left leg falls: no more gravity traps."),
        "goneText": tr("Le pied est retombé", "The foot has fallen"),
        "summary": tr("Coupez ses générateurs tous en même temps (un joueur sur chacun) ; abritez-vous sous une dalle quand la gravité s'inverse.",
                      "Cut its generators all at the same time (one player on each); shelter under a slab when gravity turns over."),
    }
    for px in range(16, W - 8, 30):
        L.light(px, FLOOR - 20, th["glow"], 160, flicker=0.2)
    L.light(84, b.gy(20), "#9ab8ff", 230, flicker=0.25)          # the planetarium's glow, in the back
    for wx, wy in ((b.gx(9), b.gy(28)), (b.gx(75), b.gy(12))):    # its two wells, turning by the walls
        L.light(wx, wy, "#7a8cff", 90, flicker=0.4)
        L.emitter(wx - 3, wy - 3, wx + 3, wy + 3, "abyss_motes", 2.0)
    for e in edges[1:-1]:
        L.decor(th["deco_tall"][0], e, FLOOR, alpha=0.8)
    L.emitter(8, vault + 2, W - 8, FLOOR, "aurora_motes", 2.0)
    # Titan 13: footholds on every storey, none in the beams of the vault's generators.
    z.L.footholds(8, W - 8, [FLOOR - 6 * k for k in range(1, 8)], style, min_gap=16,
                  keep=[(gx - 4, g0, gx + 4, g1) for _, gx, g0, g1 in gens if g1 != FLOOR])
    R.check_reach(L, b, (30, FLOOR), [(gx, g1) for _, gx, g0, g1 in gens] + [(W - 40, FLOOR)] + [(x0 + 3, y0) for x0, y0, x1 in shelters],
                  name="Graviton")
    # 2.140: the mockup's planetarium in the back of the capsule, under its glow (atlas asterion_decor, a clockwork:
    # its planets tick round; after everything else: the ids before it stay).
    R.stretched(L, "asterion_planetarium", 84, b.ty(20), 33.6, 12.8, alpha=0.9, glow=False)
    return z.save()
