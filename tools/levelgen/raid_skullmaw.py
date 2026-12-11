"""2.69 (phase 4B): the lair of SKULLMAW, zone 8 of the CRÂNE (docs/RAIDS.md §13), unsealed.

Called by raid_asterion.py (crane()) with that module itself (`A`: its Zone, tr, T…), never run alone.
Titan 19 (docs/RAIDS.md §13ter): « La voûte du crâne », drawn after the validated mockup (raid_arena_shapes.py):

* a dome (obsidian, ringed with the sanctuary's stone), its fangs over the arena, two orbits in its
  back wall that glow, the way in at the left of the floor;
* four columns rising from the jaw: the cover from its blinding flash (hide behind them, away from it);
* four obsidian mirrors on balconies, two low (in the dome's corners) and two high: the group must
  split to hold enough of them (`need`, by the players in play) when its gaze charges;
* storeys of ledges every 6 rows up to the top of the dome, the skull hovering over the middle.

`places`, `hidden_orbs` and `boss_events` are shared by the lairs of phase 4B written here.
"""

import math

import raid_arena_shapes as R

W, H, TOP = 168, 86, -3   # the mockup's 84 × 43 tiles, its view from row -3
SCALING = {"hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06}


def places(A, points, w=3):
    """Places to stand on (mirrors, anchors, ribs): (id, x, surface row) -> {id, rect} in pixels."""
    T = A.T
    return [{"id": pid, "rect": [(x - w / 2.0) * T, (y - 1) * T, w * T, T]} for pid, x, y in points]


def hidden_orbs(z, spots):
    """Health orbs that appear at a phase: {phase: [(x, y)]} -> {phase: [ids]}."""
    out = {}
    for ph, pts in spots.items():
        for ox, oy in pts:
            z.L.orb("health_orb", ox, oy)
            z.L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
            out.setdefault(ph, []).append(z.L.data["objects"][-1]["id"])
    return out


def boss_events(A, z, boss, orbs, phase2, phase3, defeated, name, extra3=()):
    """The arena's answers to the gigaboss's phases (events « bossPhase »: orbs, a shake, a hint), its fall."""
    L, tr = z.L, A.tr
    for ph, text, extra in ((2, phase2, ()), (3, phase3, extra3)):
        L.event(boss, "bossPhase", list(extra) + [{"type": "spawn", "target": ",".join(orbs[ph])},
                                                  {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                                  {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr("Phase %d" % ph, "Phase %d" % ph))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr(*defeated), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5, name=tr(*name))


def lair(A, spec):
    T, tr = A.T, A.tr
    z, b = R.open_lair(A, spec, W, H, TOP, 34,
                       "L'antre de Skullmaw, la voûte du crâne, assez grande pour huit joueurs : son regard traque chacun, son flash aveugle ceux "
                       "qu'aucune colonne ne cache, ses miroirs se tiennent ensemble.",
                       "Skullmaw's lair, the skull's vault, big enough for eight players: its gaze tracks each one, its flash blinds those no "
                       "column hides, its mirrors are held together.",
                       "music/liche_boss.ogg", ("#1a0b24", "#07030c"), "#46145a", 0.40, planet="pyralis")
    L, th = z.L, z.th
    F = b.F  # row 74
    # The dome: obsidian over its arc, the sanctuary's stone in a band under it, the floor.
    b.poly([(-8, 36)] + R.arc(42, 36, 47, 39, 180, 360, 48) + [(92, 36), (92, -8), (-8, -8)], "obsidian")
    b.poly(R.ring(42, 36, 47, 39, 5, 180, 360, 48), "sanctum_stone")
    b.poly(R.box(-8, 34, 100, 12), "sanctum_stone")
    b.rect(0, 0, 2, H, "obsidian")
    b.rect(W - 2, 0, W, H, "obsidian")
    # The four columns from the jaw (their capitals a storey, F - 24): the cover from its flash.
    columns = [b.gx(c) for c in (17, 30, 51.8, 64.8)]
    for cx in columns:
        b.rect(cx - 1, F - 24, cx + 6, F - 23, "sanctum_stone")
        b.rect(cx, F - 23, cx + 5, F, "sanctum_stone")
    x_in = R.arrival(A, z, b, 2, F, "sanctum_stone",
                     "Skullmaw, le crâne qui voit tout. Quand son regard se charge : tenez les miroirs, ou cachez-vous derrière une colonne.",
                     "Skullmaw, the all-seeing skull. When its gaze charges: hold the mirrors, or hide behind a column.")
    b.build()
    R.place_arrival(A, z)
    style = th["ledge"]
    got = {}
    for key, (bx, by, bw) in (("bas_ouest", (2, 26, 7)), ("bas_est", (75, 26, 7)), ("haut_ouest", (21, 16, 7)), ("haut_est", (56, 16, 7)),
                              ("sommet", (37, 10, 10)), ("ouest", (9, 30, 5)), ("est", (70, 30, 5)), ("milieu", (38, 27, 8))):
        got[key] = b.board_ledge(bx, by, bw, style)
    for cx in columns:
        L.light(cx + 2, F - 26, "#c9a8ff", 70, flicker=0.15)

    def on(key, bx):
        _, a, c, row = got[key]
        return (min(max(b.gx(bx), a + 2), c - 2), row)
    spots = [("miroir_ouest",) + on("bas_ouest", 5.5), ("miroir_haut_ouest",) + on("haut_ouest", 24.5),
             ("miroir_haut_est",) + on("haut_est", 59.5), ("miroir_est",) + on("bas_est", 78.5)]
    mirrors = places(A, spots)
    for m in mirrors:
        cx, cy = (m["rect"][0] + m["rect"][2] / 2) / T, m["rect"][1] / T
        L.light(cx, cy - 1, "#ff6ad5", 80, flicker=0.2)
        L.emitter(cx - 1, cy - 2, cx + 1, cy, "aurora_motes", 1.2)
    lo, hi = spots[0][2], spots[1][2]
    orbs = hidden_orbs(z, {2: [(spots[1][1], hi - 2), (spots[2][1], hi - 2), (84, got["sommet"][3] - 2)],
                           3: [(spots[0][1], lo - 2), (spots[3][1], lo - 2), (84, got["milieu"][3] - 2), (44, F - 2)]})
    boss = L.enemy("skullmaw", 84, F - 22, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    L.combat(x_in, 2, W - 2, F, waves=boss, lock=False, music="music/liche_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective("crane_skullmaw", boss, "killed")
    boss_events(A, z, boss, orbs,
                ("Un voile psychique enveloppe le crâne : tenez les miroirs quand son regard se charge !",
                 "A psychic veil wraps the skull: hold the mirrors when its gaze charges!"),
                ("Les ténèbres tombent : seule la lumière de son œil révèle les plateformes !",
                 "Darkness falls: only the light of its eye reveals the platforms!"),
                ("Skullmaw est vaincu : le crâne d'Asterion s'éteint, le titan est aveuglé.",
                 "Skullmaw is defeated: Asterion's skull goes dark, the titan is blinded."),
                ("Skullmaw vaincu", "Skullmaw defeated"))
    R.lair_metadata(A, z, b, 2, 0, W - 2, F, F, 10, F)
    z.raid["gigaboss"] = dict(SCALING, **{
        # Titan 13 (the nerf, docs/RAIDS.md §37): its definition's health × hpScale in the raid (3 / 5).
        "hpScale": 0.25,
        "boss": boss, "name": "Skullmaw", "objective": "crane_skullmaw", "routine": "skullmaw",
        # Its eyes (from its feet, x toward where it faces): where its gazes and its flash leave from.
        "eyes": [[-55.0, -205.0], [55.0, -205.0]],
        # « Regards traqueurs »: a beam per player in play, following, frozen, fired (every phase).
        "gaze": {"periods": [8.0, 6.5, 5.0], "track": 1.5, "lock": 0.45, "fire": 0.35, "width": 18.0, "reach": 2400.0, "damage": 1.0},
        # « Voile psychique » (phases 2 and 3): its « Regard de mort » charges, then flashes on those it sees.
        "veil": [2, 4], "mirrors": mirrors,
        "flash": {"periods": [16.0, 13.0], "charge": 3.5, "damage": 2.0},
        # Mirrors held at the flash, by the players in play (1 to 8).
        "need": [1, 2, 2, 2, 3, 3, 4, 4],
        # Blind: its eyes and its crystal bare (the rules' exposure).
        "exposed": 14.0, "exposedMult": 3.0,
        "weakEnemy": "skullmaw_oeil",
        "weakSpots": [[-55.0, -181.0, "skullmaw_oeil"], [55.0, -181.0, "skullmaw_oeil"], [0.0, -256.0, "skullmaw_cristal"]],
        "weakShare": 0.05,
        # « Les ténèbres » (phase 3, display): its eye-light sweeps the arena (seconds a sweep, half-angle).
        "searchlight": {"period": 7.0, "spread": 0.32},
        "fx": "animations/skullmaw_fx.json",
        "fallText": tr("Le crâne d'Asterion s'éteint : le titan est aveuglé.", "Asterion's skull goes dark: the titan is blinded."),
        "goneText": tr("L'antre est silencieux", "The lair is silent"),
        "summary": tr("Son voile : à son flash, tenez des miroirs ensemble (jusqu'à 4) pour l'aveugler ; les autres se cachent derrière les colonnes.",
                      "Its veil: at its flash, hold mirrors together (up to 4) to blind it; the others hide behind the columns."),
    })
    dress(A, z, b)
    # Titan 13: footholds on every storey up to the dome's top, out of the columns and the walls.
    walls = [4] + [x for cx in columns for x in (cx - 1, cx + 6)] + [W - 4]
    for a, c in zip(walls[0::2], walls[1::2]):  # between the columns, each room its own stairs
        L.footholds(a, c, [F - 6 * k for k in range(1, 9)], style)
    R.check_reach(L, b, (10, F), [(s[1], s[2]) for s in spots] + [(cx + 2, F - 24) for cx in columns] +
                  [(x, F) for x in (50, 84, 120, 150)] + [(84, got["sommet"][3])], name="Skullmaw")
    props(z, b)
    return z.save()


def dress(A, z, b):
    """The vault's look (display only): its orbits glowing in the back wall, its fangs, embers and dust."""
    L = z.L
    F = b.F
    for ox in (b.gx(28), b.gx(56)):
        L.light(ox, b.gy(15), "#ff4fa0", 220, flicker=0.35)
    L.emitter(6, 8, W - 6, F, "embers_rising", 1.6)
    L.emitter(6, 8, W - 6, F, "abyss_motes", 2.0)


def props(z, b):
    """2.140: the mockup's props of the vault (atlas asterion_decor, after everything else: the ids before them stay):
    the dome's four fangs, rooted in its stone and turned toward the skull's middle, its two orbits in the back wall
    where their lights glow, its nasal cavity between them."""
    L = z.L
    for a in (205, 222, 318, 335):
        r = math.radians(a)
        x, y = b.tx(42 + math.cos(r) * 42.6), b.ty(36 + math.sin(r) * 34.6)
        R.stretched(L, "asterion_croc", x, y, 3.8, 7.2, rotation=R.toward(x, y, b.tx(42), b.ty(30)))
    for ox in (28, 56):
        R.stretched(L, "asterion_orbite", b.tx(ox), b.ty(15), 26, 20, alpha=0.9, glow=False)
    R.stretched(L, "asterion_fosse_nasale", b.tx(42), b.ty(23.5), 9.6, 10.4, alpha=0.9)
