#!/usr/bin/env python3
"""LE COLOSSE DE GIVRE, gardien du Glacier de Demain: its arena and the rules of its fight (raid 2 « L'Horloger »,
docs/HORLOGER.md « Le Colosse de givre »). A gigaboss for eight players, its routine "colosse"
(game/raid/ColosseRoutine.cpp), its tactic for the simulated players (game/raid/bots/TacticColosse.cpp).

`lair(A, spec, n, low=None, objective=...)` writes the lair zone `n` of a branch with the raid module `A` (its Zone, tr and
T: raid_asterion.py's machinery, as raid_jardinier.lair does), the antechamber then the arena of the format of the raid's
lairs (metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* a hall of ice of six storeys of ledges over a long floor (its giant snowflakes fall on it, its shards hang over it);
* its four frozen pendulums (« balanciers gelés », the rules' vents), the group split in four: two on the floor 58 tiles
  from the walls, two on high ledges 44 tiles from the walls; held together they start the time again: its frost armour
  bursts, it kneels, its hourglass bare;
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

ARENA_W, FLOOR, H8 = 200, 62, 72
# Rows of its storeys (tiles over the floor): the ledges of the hall of ice.
STOREYS = (6, 12, 18, 24, 30, 36)
TRIAL_DIR = os.path.join("data", "raids", "essais", "colosse")
TRIAL_REVISION = 1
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
    z.slab(dx, 6, dx + 2, F - 12)  # the arch over the way in
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    z.rock(dx, F, ax1 + 2)
    z.slab(ax0, 4, ax1, 6)          # the vault of ice
    z.slab(ax1, 4, ax1 + 2, F)      # the far wall
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.2)
    # Its storeys: rows of ledges, staggered (footholds below fill the gaps).
    for k, up in enumerate(STOREYS):
        for px in range(ax0 + 8 + (13 if k % 2 else 0), ax1 - 12, 26):
            z.ledge(px, px + 10, F - up)
    # Its frozen pendulums: two on the floor, two high near the walls; a ledge under each high one.
    hw, he = ax0 + 44, ax1 - 44
    z.ledge(hw - 6, hw + 7, F - 30)
    z.ledge(he - 7, he + 6, F - 30)
    keys = places(T, [("balancier_ouest", ax0 + 58, F), ("balancier_haut_ouest", hw, F - 30),
                      ("balancier_haut_est", he, F - 30), ("balancier_est", ax1 - 58, F)])
    for m in keys:
        cx, cy = (m["rect"][0] + m["rect"][2] / 2) / T, m["rect"][1] / T
        L.light(cx, cy - 1, "#bff6ff", 80, flicker=0.2)
        L.emitter(cx - 1, cy - 2, cx + 1, cy, "snowfall", 1.0)
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 50, F - 14), (2, ax1 - 50, F - 14), (2, ax0 + 100, F - 26), (3, ax0 + 30, F - 26), (3, ax1 - 30, F - 26),
                       (3, ax0 + 74, F - 20), (3, ax1 - 74, F - 20)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("colosse_givre", ax0 + 120, F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [(ax0 + 120) * T, F * T]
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
    # The hall of ice: crystals and its lights along the floor, snow in the air (falling slowly).
    for px in range(ax0 + 20, ax1 - 10, 36):
        L.decor(th["deco_small"][(px // 36) % len(th["deco_small"])], px, F, alpha=0.9)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, th["dust"], 2.0)
    z.x = ax1 + 2
    # More footholds on every storey (none over the pendulums' ledges).
    keep = [(hw - 8, F - 34, hw + 9, F - 26), (he - 9, F - 34, he + 8, F - 26)]
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], z.th["ledge"], keep=keep)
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
