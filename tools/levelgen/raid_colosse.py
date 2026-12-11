#!/usr/bin/env python3
"""LE COLOSSE DE GIVRE, gardien du Glacier de Demain: its arena and the rules of its fight (raid 2 « L'Horloger »,
docs/HORLOGER.md « Le Colosse de givre »). A gigaboss for eight players, its routine "colosse"
(game/raid/ColosseRoutine.cpp), its tactic for the simulated players (game/raid/bots/TacticColosse.cpp).

`lair(A, spec, n, low=None, objective=...)` writes the lair zone `n` of a branch with the raid module `A` (its Zone, tr and
T: raid_asterion.py's machinery, as raid_jardinier.lair does), the antechamber then the arena of the format of the raid's
lairs (metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* a giant hourglass of ice (the owner's validated board, HORLOGER_REVISION 3): two bulbs joined by a neck, the Colossus
  in the lower one, its six storeys at their rows (ledges climbing the lower bulb to a bridge of snow in the neck, the upper
  bulb's steps of ice), its giant snowflakes falling on them, its shards hanging under the vault;
* its four frozen pendulums (« balanciers gelés », the rules' vents), two down and two up: two on the low ledges near the
  walls, two on the upper bulb's steps (one goes through the neck to join them); held together they start the time again:
  its frost armour bursts, it kneels, its hourglass bare;
* its shards (`shards`), its breath that freezes a player (`breath`), its giant snowflakes (`flakes`), its hourglass turned
  over (`hourglass`): the numbers its routine reads, nowhere else.

Run alone, it writes the trial arena of the Colosse (data/raids/essais/colosse: branch.json and zone_1.json, one zone, its
lair), with raid_asterion.py's machinery and a world of its own (the Glacier de Demain: snow, glacier ice, frosted brass):
the administrators' test (`--raid-test colosse:1`), the simulated players' measure (COSMIC_GOAT_PARTS=colosse) and its
sheet read it. `--check` compares without writing; `--en <file>` writes the English of its texts (python3
tools/i18n/extract.py --merge <file>). Never edit the JSON by hand.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import horloger_arenas as HA  # noqa: E402

ARENA_W, FLOOR, H8 = 200, 62, 72
# Rows of its storeys (tiles over the floor): the ledges of the hall of ice.
STOREYS = (6, 12, 18, 24, 30, 36)
# Its hourglass of ice (HORLOGER_REVISION 3, the owner's board): the bulbs' columns from the west wall (mirrored on the east),
# (x0, x1, its snow cap's row, the ice's top row, its bottom row). The neck (rows 26-31, 71 tiles from each wall: 58 tiles
# open) hangs over the Colossus's head (its top 572 px, the shoulders' bottom 560): the lower bulb is its own, the whole
# floor; the upper bulb widens in steps of a storey up to its walls, its floor the neck's top (the sixth storey).
GLASS = [(0, 4, 8, 9, 56), (4, 6, 14, 15, 56), (6, 10, 14, 15, 50), (10, 12, 14, 15, 44), (12, 14, 20, 21, 44), (14, 30, 20, 21, 35),
         (30, 56, 26, 27, 35), (56, 71, 26, 27, 32)]
# Its storeys along the lower bulb up to the neck (x0, x1 from the west wall, storey, style), mirrored: the board's, the
# third and fourth beside the neck, the fifth in the neck itself (the two ends of a broken bridge of snow).
LEDGES = [(10, 33, 6, "ice_ledge"), (35, 54, 12, "ice_ledge"), (56, 72, 18, "ice_ledge"), (60, 78, 24, "snow_bridge"), (71, 80, 30, "ice_ledge")]
TRIAL_DIR = os.path.join("data", "raids", "essais", "colosse")
TRIAL_REVISION = 2  # 2: its arena of the owner's board (HORLOGER_REVISION 3)
# The Glacier de Demain (snow, glacier ice, frosted brass): its creatures are the Horloger's own (raid_horloger.WORLD_ENEMIES).
GLACIER = dict(planet="glacior", ground="snow_rock", alt="frost_metal", ledge="ice_ledge", crumble="ice", cross="ice", sea=None,
               glow="#9ff6ff", style="snow", hazard=("Avalanche au ralenti", "Slow-motion avalanche"),
               advice=("montez sur les corniches", "climb onto the ledges"),
               alarm=("L'avalanche dévale au ralenti ! Montez sur les corniches", "The avalanche rolls down in slow motion! Climb onto the ledges"),
               small="ice_gloop", mid="frost_weaver", flyer="frost_wisp", flyer2="cryo_bomber", heavy="frost_hydra", guardian="glaciarch",
               deco_small=["snow_rock_small", "ice_crystal", "frost_flower"], deco_tall=["ice_spire", "ice_crystal_big", "frozen_statue"],
               dust="snowfall")


def rules(A, boss, objective, ax0, ax1, keys):
    """metadata.raid.gigaboss of its lair (pixels): what its routine and the raid's rules read."""
    T, tr = A.T, A.tr
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/colosse_givre.json) × hpScale in the raid, × the seats (hpPerPlayer).
        "hpScale": 0.34,
        "boss": boss, "name": "Le Colosse de givre", "objective": objective, "routine": "colosse",
        # Every mark of its fight a texture (its routine draws its places itself: no ring of the screen).
        "textured": True,
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # « Les balanciers gelés » (phases 2 and 3, its frost armour: nothing hurts it): its four frozen pendulums held
        # together start the time again (the rules' vents).
        "carapace": [2, 4], "vents": keys, "hold": 2.5, "reopen": 20.0,
        "jet": {"name": tr("Bise du balancier", "Pendulum's gust"), "period": 9.0, "warn": 1.4, "duration": 0.8, "height": 128.0, "damage": 1.0},
        # The time started again: its armour bursts, it kneels, its hourglass bare (its weak point).
        "exposed": 16.0, "exposedMult": 2.5,
        "weakEnemy": "colosse_givre_sablier",
        "weakSpots": [[-41.0, -380.0, "colosse_givre_sablier"]],
        "weakShare": 0.1,
        "bounds": [left, right, floor],
        # « Éclats suspendus » (every phase): shards form round each player in play, hang in the air, then fly all at once
        # toward where their player was when they formed (`count` a player: two from its phase 3).
        "shards": {"name": tr("Éclats suspendus", "Hanging shards"), "periods": [10.0, 9.0, 8.0], "form": 0.6, "hang": [2.2, 2.0, 1.8],
                   "speed": 760.0, "count": [1, 1, 2], "distance": 300.0, "size": 34.0, "damage": 1.0, "first": 4.0},
        # « Souffle de givre » (every phase): its breath follows a player `warn` s, holds still `lock` s, then freezes whoever
        # it reaches (a wall between: sheltered) in a block of ice its allies break (a rescue), or `hold` s pass.
        "breath": {"name": tr("Souffle de givre", "Frost breath"), "periods": [17.0, 15.0, 13.0], "warn": 1.6, "lock": 0.45, "radius": 64.0,
                   "hold": 7.0, "every": 2.5, "damage": 1.0, "count": [1, 1, 2], "enemy": "colosse_givre_glace", "first": 9.0},
        # « Flocons géants » (from phase `from`): a giant snowflake over each player in play falls slowly (`fall` s) onto the
        # surface under them, then crushes it (`radius` px each side).
        "flakes": {"name": tr("Flocon géant", "Giant snowflake"), "from": 2, "periods": [12.0, 11.0, 9.5], "fall": 3.0, "height": 520.0,
                   "radius": 72.0, "damage": 2.0, "first": 5.0},
        # « Le sablier retourné » (from phase `from`): it turns its hourglass over; the players inside the ring of slowed time
        # (`radius` round it) when it turns are slowed (× `slow`) for `time` s.
        "hourglass": {"name": tr("Sablier retourné", "Hourglass turned over"), "from": 3, "period": 20.0, "warn": 2.5, "radius": 560.0,
                      "slow": 0.5, "time": 6.0, "first": 6.0},
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/colosse_givre_fx.json",
        "fallText": tr("Le Glacier de Demain se tait : sa neige retombe à sa vitesse.", "The Glacier of Tomorrow falls silent: its snow falls at its own speed again."),
        "goneText": tr("Le glacier est silencieux", "The glacier is silent"),
        "summary": tr("Quittez la ligne de ses éclats, libérez qui il gèle, relancez ses 4 balanciers ensemble pour briser sa carapace.",
                      "Leave the line of its shards, free whoever it freezes, start its 4 pendulums together to break its armour."),
    }


MUSIC = "music/glacior_boss.ogg"
SIGN = ("Le Colosse de givre, gardien du Glacier de Demain. Quittez la ligne de ses éclats ; relancez ses quatre balanciers ensemble.",
        "The Frost Colossus, keeper of the Glacier of Tomorrow. Leave the line of its shards; start its four pendulums together.")


def lair(A, spec, n, low=None, objective="colosse", music=MUSIC):
    """The lair zone `n` of `spec` (A: the raid's module: Zone, tr, T): the antechamber, its arena, its fight."""
    tr = A.tr
    F = FLOOR
    z = A.Zone(spec, n, "La salle de glace du Colosse, assez grande pour huit joueurs : ses éclats restent suspendus puis repartent ensemble, "
                        "ses flocons géants écrasent le sol, son souffle gèle un joueur, puis il retourne son sablier et tout ralentit.",
               "The Colossus's hall of ice, big enough for eight players: its shards hang in the air then fly all together, its giant "
               "snowflakes crush the floor, its breath freezes a player, then it turns its hourglass over and everything slows down.", height=H8)
    L, th = z.L, spec.theme
    L.data["bossMusic"] = music
    z.west(low=low, y=F, start=low is None)
    x0 = z.flat(28)
    L.sign(x0 + 6, F, tr(*SIGN))
    L.light(x0 + 14, F - 6, "#9ff6ff", 140, flicker=0.3)
    L.decor(th["deco_tall"][0], x0 + 2, F)
    L.emitter(x0 + 14, F - 16, x0 + 28, F, "snowfall", 2.5)
    fight(A, z, th, objective, music)
    return z.save()


def fight(A, z, th, objective="colosse", music=MUSIC):
    """The Colossus's arena from z.x (its arch, its vault of ice, its storeys, its four frozen pendulums, its hidden health
    orbs) and its fight (the boss, its combat, the objective `objective` when it falls, its phases' events,
    metadata.raid.arena and .gigaboss): the trial arena's lair and the Glacier de Demain's arena
    (tools/levelgen/raid_horloger.py) alike. Returns (the boss's object id, its place in pixels)."""
    T, tr = A.T, A.tr
    F = FLOOR
    L = z.L
    L.data.setdefault("bossMusic", music)
    dx = z.x
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    # The board's hourglass of ice (its walls at x 3 and 77): two bulbs joined by a neck where the snow runs slowly.
    bx = HA.stretch(ax0, 3, 77)
    z.slab(dx, 0, dx + 2, F - 12, "frost_metal")  # its frosted brass over the way in
    z.rock(dx, F, ax1 + 2, "frost_metal")
    z.slab(ax1, 0, ax1 + 2, F, "frost_metal")      # the far wall
    z.slab(ax0, 0, ax1, 4, "frost_metal")          # its frosted brass vault
    # Its bulbs, in steps of a storey (a staircase of rectangles keeps a storey of room over every ledge under them):
    # (x from its wall, its snow cap's row or None, the ice's top row, its bottom row), mirrored on the east.
    for x0, x1, cap, top, bottom in GLASS:
        for a0, a1 in ((ax0 + x0, ax0 + x1), (ax1 - x1, ax1 - x0)):
            if cap is not None:
                L.solid(a0, cap, a1, cap + 1, "snow_rock")
            L.solid(a0, top, a1, bottom, "glacier_ice")
    # Its storeys, the board's ledges along the lower bulb up to the neck (the two ends of a broken bridge of snow in it, over
    # the Colossus's head); the upper bulb's storeys are its steps of ice under their snow.
    for x0, x1, up, style in LEDGES:
        L.oneway(ax0 + x0, ax0 + x1, F - up, style)
        L.oneway(ax1 - x1, ax1 - x0, F - up, style)
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.2)
    # Its four frozen pendulums, two down and two up (the board's): two on the low ledges near the walls, two on the
    # upper bulb's steps; to join them, one goes through the neck.
    keys = places(T, [("balancier_ouest", bx(11), F - 6), ("balancier_haut_ouest", bx(18), F - 36),
                      ("balancier_haut_est", bx(62), F - 36), ("balancier_est", bx(69), F - 6)])
    for m in keys:
        cx, cy = (m["rect"][0] + m["rect"][2] / 2) / T, m["rect"][1] / T
        L.light(cx, cy - 1, "#bff6ff", 80, flicker=0.2)
        L.emitter(cx - 1, cy - 2, cx + 1, cy, "snowfall", 1.0)
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 50, F - 14), (2, ax1 - 50, F - 14), (2, ax0 + 100, F - 26), (3, ax0 + 40, F - 38), (3, ax1 - 40, F - 38),
                       (3, ax0 + 74, F - 20), (3, ax1 - 74, F - 20)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("colosse_givre", bx(40), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(40) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=music)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph, text, name in ((2, ("Le givre gagne : relancez ses quatre balanciers ensemble pour briser sa carapace !",
                                "The frost spreads: start its four pendulums together to break its armour!"), ("Le givre gagne", "The frost spreads")),
                           (3, ("Son sablier se brise : il le retourne et tout ralentit autour de lui !",
                                "Its hourglass shatters: it turns it over and everything slows down around it!"), ("Le sablier brisé", "The shattered hourglass"))):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                    {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr(*name))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Le Colosse de givre est vaincu : le Glacier de Demain se tait.",
                                                                          "The Frost Colossus is defeated: the Glacier of Tomorrow falls silent."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5, name=tr("Le Colosse vaincu", "The Colossus defeated"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(A, boss, objective, ax0, ax1, keys)
    # The hourglass: snow heaped on its floor under the neck, crystals, snow falling slowly in both bulbs and through the neck.
    for px in range(ax0 + 20, ax1 - 10, 36):
        L.decor(th["deco_small"][(px // 36) % len(th["deco_small"])], px, F, alpha=0.9)
    for px in (bx(34), bx(40), bx(46)):
        L.decor("snow_drift", px, F, alpha=0.95)
    for x0, x1, cap, top, bottom in GLASS:
        if bottom < F - 6:  # icicles under the overhangs
            for px in range(x0 + 2, x1 - 1, 6):
                L.decor("icicles", ax0 + px, bottom, alpha=0.9)
                L.decor("icicles", ax1 - px, bottom, alpha=0.9)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, th["dust"], 2.0)
    L.emitter(bx(38.6), 4, bx(41.4), F, "snowfall", 1.5)
    # The board's gilded pillars at the neck's lips and its hourglasses (their gold sand running), the brass of the watch
    # under the ice (atlas horloger_decor).
    x0, x1, cap = GLASS[-1][0], GLASS[-1][1], GLASS[-1][2]
    for px in (x0 + 2, x1 - 1):
        L.decor("glacier_pilier", ax0 + px, cap, alpha=0.95)
        L.decor("glacier_pilier", ax1 - px, cap, alpha=0.95)
    for px, py, sc in ((8, F, 1.5), (40, GLASS[5][2], 1.0)):
        L.decor("glacier_sablier", ax0 + px, py, scale=sc, alpha=0.95)
        L.decor("glacier_sablier", ax1 - px, py, scale=sc, alpha=0.95, flip=True)
    z.x = ax1 + 2
    # More footholds on every storey, never under the bulbs' overhangs (a storey of room over each).
    keep = []
    for x0, x1, cap, top, bottom in GLASS:
        keep += [(ax0 + x0 - 1, bottom, ax0 + x1 + 1, bottom + 4), (ax1 - x1 - 1, bottom, ax1 - x0 + 1, bottom + 4)]
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], "ice_ledge", keep=keep)
    return boss, boss_at


def places(T, points, w=3):
    """Places to stand on (the frozen pendulums): (id, x, surface row) -> {id, rect} in pixels."""
    return [{"id": pid, "rect": [(x - w / 2.0) * T, (y - 1) * T, w * T, T]} for pid, x, y in points]


# ------------------------------------------------------------------ the trial arena (run alone)
def trial(write=True):
    """data/raids/essais/colosse: a branch of one zone, its lair (zone 1). Returns {relative path: text}."""
    import raid_asterion as A
    A.THEMES["colosse"] = GLACIER
    spec = A.Spec("colosse", "Glacier de Demain", "Glacier of Tomorrow", "colosse", "Le Colosse de givre", 0,
                  [(1, "Arène d'essai du Colosse de givre", "The Frost Colossus's trial arena", "GIGABOSS · Le Colosse de givre", 0, 0,
                    "La salle de glace du Colosse : son combat seul, pour les tests et les joueurs simulés", "")],
                  [("colosse", 1, "Vaincre le Colosse de givre", "Defeat the Frost Colossus", False, "gigaboss", "")], [], {})
    spec.id = "essai_colosse"
    out = {}
    saved = A.RAID_DIR, A.write_json
    A.RAID_DIR = os.path.join(A.ROOT, "data", "raids", "essais")
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, A.ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        lv = lair(A, spec, 1)
    finally:
        A.RAID_DIR, A.write_json = saved
    lv["name"] = A.tr("L'Horloger · Glacier de Demain · Arène d'essai du Colosse de givre", "The Clockmaker · Glacier of Tomorrow · The Frost Colossus's trial arena")
    lv["metadata"]["generator"] = "tools/levelgen/raid_colosse.py"
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": "colosse",
           "name": A.tr("ESSAI · GLACIER DE DEMAIN", "TRIAL · GLACIER OF TOMORROW"),
           "gigaboss": "Le Colosse de givre", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_colosse.py: the trial arena of the Frost Colossus (its lair alone), besides the "
                      "raid « L'Horloger »'s own Glacier de Demain. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · Le Colosse de givre", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": A.tr("La salle de glace du Colosse : son combat seul, pour les tests et les joueurs simulés",
                                     "The Colossus's hall of ice: its fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": "colosse", "index": 0, "zone": 1, "label": "Vaincre le Colosse de givre", "optional": False,
                                        "role": "gigaboss", "pair": ""}]}
    out[os.path.join(TRIAL_DIR, "branch.json")] = json.dumps(cat, ensure_ascii=False, indent=1) + "\n"
    if write:
        for rel, text in out.items():
            path = os.path.join(A.ROOT, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            print("wrote %s" % rel)
    return out, A


def main():
    check = "--check" in sys.argv
    out, A = trial(write=not check)
    if check:
        bad = []
        for rel, text in out.items():
            path = os.path.join(A.ROOT, rel)
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                bad.append(rel)
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_colosse.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])


if __name__ == "__main__":
    main()
