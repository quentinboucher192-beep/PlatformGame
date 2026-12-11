"""2.69 (phase 4B): the lair of TITANUS, zone 8 of the JAMBE DROITE (docs/RAIDS.md §13), unsealed.

Called by raid_asterion.py (jambe_droite()) with that module itself (`A`), never run alone. Its fight is
metadata.raid.gigaboss, its routine "titanus" (game/raid/TitanusRoutine.cpp). Titan 19 (docs/RAIDS.md
§13ter): « Le pont suspendu », drawn after the validated mockup (raid_arena_shapes.py):

* a bridge of forge metal over the lava, from one abutment of obsidian to the other: its deck the floor of
  the shockwaves (jumped over; the grates of every storey are safe);
* the forge in the middle of the deck: its crust cracks at the 2nd phase (the deck gives way over the
  forge's basin, two grates bridge it);
* its two pylons, the chains of its restraints hanging from them (the restraints themselves stay on its
  ankles: TitanusRoutine places them by its body), the boulders falling from its cables.
"""

import raid_arena_shapes as R

# The mockup's 88 board tiles across drawn 2.25 game tiles each (198): the room its old arena had (200) to run from its charges.
SX = 2.25
W, H, TOP = int(88 * SX), 90, -3


def lair(A, spec):
    T, tr = A.T, A.tr
    z, b = R.open_lair(A, spec, W, H, TOP, 28,
                       "Le talon de Titanus, un pont suspendu au-dessus de la forge au bout de la jambe droite : un colosse de forge qui "
                       "écrase tout. Trois phases : ses ondes de choc, son talon sur chacun, puis la forge à nu ; ses deux entraves se "
                       "brisent ensemble pour le mettre à genou.",
                       "Titanus's heel, a suspension bridge over the forge at the end of the right leg: a colossus of the forge that "
                       "crushes everything. Three phases: its shockwaves, its heel on everyone, then the bare forge; its two restraints "
                       "break together to bring it to its knee.",
                       "music/titan_boss.ogg", ("#24100a", "#080302"), "#501e0a", 0.25, sx=SX)
    L, th = z.L, spec.theme
    FLOOR = b.F  # row 62: the deck
    abutment = [(-8, 29.6), (4, 29.6), (6, 34), (7, 45), (-8, 45)]
    b.poly(abutment, "obsidian")
    b.poly(R.mirror(abutment, 44), "obsidian")
    b.poly(R.box(-8, 28, 104, 1.6), "forge_metal")
    for px in (20, 65):                                   # the pylons: their tower, its cap, their pier under the deck
        b.poly(R.box(px, 5, 3, 7), "obsidian")
        b.poly(R.box(px - 1, 4, 5, 1.2), "forge_metal")
        b.poly(R.box(px, 29.6, 3, 16), "obsidian")
    b.rect(0, 0, 2, FLOOR, "obsidian")                    # the gate's walls and the vault the cables hang from
    b.rect(W - 2, 0, W, FLOOR, "obsidian")
    b.rect(0, 0, W, 3, "obsidian")
    # The forge in the middle of the deck: its crust (crumbles, placed after the build) over a basin.
    f0, f1 = b.gx(36), b.gx(36) + 32
    b.rect(f0, FLOOR, f1, FLOOR + 4, None)
    b.rect(f0 - 2, FLOOR + 4, f1 + 2, FLOOR + 7, "forge_metal")
    b.rect(f0 - 2, FLOOR, f0, FLOOR + 4, "forge_metal")
    b.rect(f1, FLOOR, f1 + 2, FLOOR + 4, "forge_metal")
    x_in = R.arrival(A, z, b, 2, FLOOR, "forge_metal",
                     "Titanus, la jambe qui écrase tout. Sautez ses ondes de choc ; brisez ses deux entraves en même temps pour le mettre à genou.",
                     "Titanus, the leg that crushes everything. Jump its shockwaves; break its two restraints at the same time to bring it to its knee.")
    b.build()
    R.place_arrival(A, z)
    style = th["ledge"]
    crust = []
    for cx in range(f0, f1, 4):
        oid = L.crumble(cx, FLOOR, min(4, f1 - cx), delay=0.3, respawn=0.0, style="basalt")
        L.data["objects"][-1]["props"]["onEvent"] = True
        crust.append(oid)
    lava = L.obj("damage_zone", [f0 * T, (FLOOR + 2) * T, (f1 - f0) * T, 2 * T], "gameplay",
                 {"damage": 2, "interval": 0.6, "visible": True, "shieldProtects": True, "active": False, "style": "embers", "bounce": True})
    b.ledge(f0 + 3, f0 + 12, FLOOR - 4, style, snap=False)
    b.ledge(f1 - 12, f1 - 3, FLOOR - 4, style, snap=False)
    towers = [b.board_ledge(17, 17, 9, style), b.board_ledge(62, 17, 9, style)]
    middle = b.board_ledge(39, 21, 10, style)
    b.board_ledge(8, 22, 6, style)
    b.board_ledge(74, 22, 6, style)
    boss = L.enemy("titanus", b.gx(56), FLOOR, patrol_tiles=30, face_left=True, dormant=True, boss=True)
    L.combat(x_in, 3, W - 2, FLOOR, waves=boss, lock=False, music="music/titan_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective("jd_titanus", boss, "killed")
    orbs = {}
    for ph, ox, oy in ((2, 22, FLOOR - 9), (2, W - 18, FLOOR - 9), (2, W // 2, middle[3] - 3), (3, b.gx(21.5), towers[0][3] - 3),
                       (3, b.gx(66.5), towers[1][3] - 3), (3, b.gx(29), FLOOR - 15), (3, W - b.gx(29), FLOOR - 15)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    L.event(boss, "bossPhase", [{"type": "activate", "target": ",".join(crust)}, {"type": "enable", "target": lava},
                                {"type": "spawn", "target": ",".join(orbs[2])}, {"type": "shake", "params": {"amount": 0.9}},
                                {"type": "hint", "params": {"text": tr("Son talon fend le tablier : la forge s'ouvre sous le pont, ses entraves se verrouillent !",
                                                                       "Its heel splits the deck: the forge opens under the bridge, its restraints lock!"),
                                                            "duration": 3.5}}],
            params={"phase": 2}, name=tr("Les entraves", "The restraints"))
    L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[3])}, {"type": "shake", "params": {"amount": 1.0}},
                                {"type": "hint", "params": {"text": tr("Son blindage se fend : ses ondes de choc vont par deux !",
                                                                       "Its armour splits: its shockwaves come in pairs!"),
                                                            "duration": 3.5}}],
            params={"phase": 3}, name=tr("La forge à nu", "The bare forge"))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Titanus est vaincu : la jambe droite d'Asterion chancelle.",
                                                                          "Titanus is defeated: Asterion's right leg staggers."), "duration": 4}},
                                   {"type": "disable", "target": lava}, {"type": "shake", "params": {"amount": 0.8}}],
            delay=1.5, name=tr("Titanus vaincu", "Titanus defeated"))
    R.lair_metadata(A, z, b, 2, 3, W - 2, FLOOR, FLOOR, 20, FLOOR)
    z.raid["gigaboss"] = {
        # Titan 13 (the nerf, docs/RAIDS.md §37): its definition's health × hpScale in the raid (3 / 5).
        # Titan 15 (« allège un peu », docs/RAIDS.md §38): 0.40 → 0.34, its blows 1 s further apart, 18 s on its knee.
        "hpScale": 0.34,
        "boss": boss, "name": "Titanus", "objective": "jd_titanus", "routine": "titanus", "carapace": [2, 4],
        "hold": 3.0, "reopen": 15.0, "exposed": 18.0, "exposedMult": 2.0,
        "fists": {"name": tr("Écrasement", "Crushing heel"), "periods": [9.5, 8.0, 6.5], "warn": 1.5, "width": 96.0, "damage": 2.0},
        "weakEnemy": "titanus_genou", "weakSpots": [[50.0, -260.0], [-60.0, -110.0], [70.0, -110.0]], "weakShare": 0.04,
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        "waves": {"periods": [11.0, 9.0, 7.5], "warn": 0.9, "speed": 430.0, "height": 40.0, "width": 26.0, "damage": 1.0, "double": 3,
                  "first": 6.0, "floor": FLOOR * T, "left": 2 * T, "right": (W - 2) * T},
        "boulders": {"periods": [0.0, 10.0, 8.0], "count": [0, 6, 9], "warn": 1.3, "damage": 1.0, "top": 3 * T},
        "restraints": {"enemy": "titanus_entrave", "spots": [[-70.0, -150.0], [70.0, -150.0]], "window": 3.0, "reactors": 1.5},
        "links": {"west": "jd_reacteur_ouest", "east": "jd_reacteur_est"},
        "fx": "animations/titanus_fx.json",
        "fallText": tr("La jambe droite d'Asterion chancelle : ses charges ralentissent.", "Asterion's right leg staggers: its charges slow down."),
        "goneText": tr("Le talon est à terre", "The heel is down"),
        "summary": tr("Sautez ses ondes de choc, brisez ses 2 entraves en même temps (moins de 1,5 s d'écart) pour le mettre à genou.",
                      "Jump its shockwaves, break its 2 restraints at the same time (less than 1.5 s apart) to bring it to its knee."),
    }
    for px in range(16, W - 8, 30):
        L.light(px, FLOOR - 20, th["glow"], 160, flicker=0.2)
    for tx in (b.gx(21.5), b.gx(66.5)):                      # the pylons: the chains of its restraints, a brazier on the cap
        L.decor("hanging_chain_long", tx - 1, b.gy(12), scale=2.0, alpha=0.9, sway=0.3)
        L.decor("hanging_chain_long", tx + 1, b.gy(12), scale=1.5, alpha=0.9, sway=0.3)
        L.decor("forge_brazier", tx, b.gy(4))
        L.light(tx, b.gy(12) + 2, "#ff9a3c", 110, flicker=0.3)
        for k in range((FLOOR - b.gy(12)) // 4):               # its legs down to the deck (in the back: the deck passes between them)
            L.decor("basalt_column", tx - 2, FLOOR - 4 * k, alpha=0.55)
            L.decor("basalt_column", tx + 2, FLOOR - 4 * k, alpha=0.55)
    for lx in (b.gx(5), W - b.gx(5)):                          # the lava falling from the abutments into the sea under the bridge
        L.decor("lava_fall", lx, FLOOR + 4, scale=2.0, alpha=0.85)
    L.emitter(f0, FLOOR - 2, f1, FLOOR, "embers_rising", 2.5)
    L.emitter(16, FLOOR + 6, W - 16, H - 4, "embers_rising", 2.0)
    L.emitter(8, 4, W - 8, FLOOR, "ash_fall", 1.2)
    L.decor(th["deco_tall"][1], b.gx(30), FLOOR, alpha=0.8)
    L.decor(th["deco_tall"][2], W - b.gx(30), FLOOR, alpha=0.8)
    L.orb("health_orb", 16, FLOOR - 2)
    # Titan 13: more footholds on every storey (none in the pylons, none over the forge's grates: its shockwaves still run along the deck).
    z.L.footholds(4, W - 4, [FLOOR - 6 * k for k in range(1, 8)], style, min_gap=16,
                  keep=[(b.gx(19) - 1, 0, b.gx(24) + 1, b.gy(12) + 3), (b.gx(64) - 1, 0, b.gx(69) + 1, b.gy(12) + 3)])
    R.check_reach(L, b, (12, FLOOR), [(towers[0][1] + 2, towers[0][3]), (towers[1][2] - 2, towers[1][3]), (middle[1] + 2, middle[3]),
                                      (W - 10, FLOOR), (f0 + 4, FLOOR - 4)], name="Titanus")
    props(z, b)
    return z.save()


def props(z, b):
    """2.140: the mockup's props of the bridge (atlas asterion_decor, after everything else: the ids before them
    stay): its main cable sagging from pylon to pylon with its hangers down to the deck, a backstay from each pylon's
    top into the gate's wall, the truss under the deck from abutment to abutment. The sprites' boxes are the
    mockup's (decor_asterion: the cable from x 21.5 to 66.5, y 4.6 to the deck at 28; the backstay from x -1)."""
    L = z.L
    R.stretched(L, "asterion_cables", b.tx(44), b.ty(4.6), b.tx(66.5) - b.tx(21.5), b.ty(28) - b.ty(4.6), alpha=0.95)
    w, h = b.tx(21.5) - b.tx(-1), 9.65 * b.sy
    for x, flip in ((b.tx(10.25), False), (W - b.tx(10.25), True)):
        R.stretched(L, "asterion_hauban", x, b.ty(4.46), w, h, alpha=0.95, flip=flip)
    x = b.tx(4)
    while x < W - b.tx(4):  # its spans, 9 tiles each (two of the mockup's zigzags of 2 board tiles)
        R.stretched(L, "asterion_treillis", x + 4.5, b.ty(29.6), 9, 3.25, alpha=0.8)
        x += 9
