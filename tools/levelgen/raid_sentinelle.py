#!/usr/bin/env python3
"""LA SENTINELLE, gardienne du Cadran Central: her arena and the rules of her fight (raid 2 « L'Horloger »,
docs/HORLOGER.md « Le Cadran Central et sa gardienne, la Sentinelle »). A gigaboss for eight players, her routine
"sentinelle" (game/raid/SentinelleRoutine.cpp), her tactic for the simulated players (game/raid/bots/TacticSentinelle.cpp).

`fight(A, z, th, objective)` draws, from z.x of a zone of the raid module `A` (its Zone, tr and T), the arena of the format
of the raid's lairs (metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* the arena is a dial (the owner's validated board, HORLOGER_REVISION 3: an octagon of ancient metal): its floor's middle
  cut into twelve cells (`cells`, 12 tiles each from 28 tiles past its walls), a great dial behind the fight telling her
  hour, four storeys of gilded walkways in a zigzag along its sides (to pass over her hands), its middle open;
* her hours (`hours`): every `period` s (by phase) the hour turns, announced `warn` s before by its numeral over her head;
  each hour plays the law of a world (`concepts`: I and VII the brambles of the Serre, II and VIII the frost of the Glacier,
  III and IX the loop of the Forge, IV and X the backward sweep of the Ruines, V and XI the memory of the Archives, VI the
  instability of the Cadran: the arena's tempo changed for an hour);
* she observes (`observe`, from its phase `from`): what most players did during the hour (still, near her, high up, in a
  pack) chooses the next hour, the one that counters it (announced, its numeral the same);
* noon (`noon`): every `every` hours (by phase) both hands join on XII: a few cells of the dial are safe (`safe`, by phase,
  one in each group of cells), shown `warn` s; whoever is outside them is struck; every safe cell held by a player on the
  floor puts her « à l'heure »: stunned and bare (`exposed` s, damage × `exposedMult`).

`lair(A, spec, n, low=None, objective=...)` writes a whole zone (the antechamber and fight()). Run alone, it writes her
trial arena (data/raids/essais/sentinelle: branch.json and zone_1.json, one zone, her lair): the administrators' test
(`--raid-test sentinelle:1`), the simulated players' measure (COSMIC_GOAT_PARTS=sentinelle) and her sheet read it.
`--check` compares without writing; `--en <file>` writes the English of its texts (python3 tools/i18n/extract.py --merge
<file>). Never edit the JSON by hand.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import horloger_arenas as HA  # noqa: E402

ARENA_W, FLOOR, H8 = 200, 62, 72
# Rows of its storeys (tiles over the floor): the gilded walkways of the dial.
STOREYS = (6, 12, 18, 24)
# The twelve cells of the dial on its floor (HORLOGER_REVISION 3, the owner's board « le cadran géant »: its middle, from 28
# tiles past its west wall, 12 tiles each).
CELL_X0, CELL_W, CELLS = 28, 12, 12
# The great dial behind the fight (tiles from the arena's west wall, rows over the floor) and its radius in tiles.
DIAL = (100, 32, 24)
# Its walkways on its sides (the board's, its tiles from the west wall; mirrored on the east): x0, x1, storey.
SIDES = [(2, 10, 6), (11, 18, 12), (2, 10, 18), (11, 18, 24)]
TRIAL_DIR = os.path.join("data", "raids", "essais", "sentinelle")
TRIAL_REVISION = 2  # 2: its arena of the owner's board (HORLOGER_REVISION 3)
# The Cadran Central (the Noyau's ancient metal, white porcelain and gold): its creatures are the Horloger's own
# (raid_horloger.WORLD_ENEMIES["cadran"]).
CADRAN = dict(planet="noyau", ground="ancient_metal", alt="crystal", ledge="tech_ledge", crumble="ruins", cross="ribs", sea=None,
              glow="#ffe08a", style="plasma", hazard=("Grande aiguille", "Great hand"),
              advice=("montez sur les passerelles", "climb onto the walkways"),
              alarm=("La grande aiguille balaie le sol ! Montez sur les passerelles", "The great hand sweeps the floor! Climb onto the walkways"),
              small="burrower", mid="cinder_bloom", flyer="drone_titan", flyer2="cryo_bomber", heavy="forge_core", guardian="prime_sentinel",
              deco_small=["gear_wreck", "pipe_broken", "crystal_cluster"], deco_tall=["tech_panel", "ruin_pillar", "crystal_big"],
              dust="fireflies")


def rules(A, boss, objective, ax0, ax1):
    """metadata.raid.gigaboss of its lair (pixels): what its routine and the raid's rules read."""
    T, tr = A.T, A.tr
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/sentinelle_cadran.json) × hpScale in the raid, × the seats (hpPerPlayer).
        "hpScale": 0.3,
        "boss": boss, "name": "La Sentinelle", "objective": objective, "routine": "sentinelle",
        # Every mark of its fight a texture (its routine draws its cells and hands itself: no ring of the screen).
        "textured": True,
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # No carapace: her hours are her defence (phases [9, 9): never). Put back on time at noon, she is bare `exposed` s.
        "carapace": [9, 9], "vents": [], "exposed": 8.0, "exposedMult": 2.0,
        # « Les heures »: every `period` s (by phase) the hour turns, announced `warn` s before by its numeral; her first
        # hour `first` s into the fight.
        "hours": {"period": [8.0, 7.0, 6.0], "warn": 1.6, "first": 5.0},
        # The law of each hour (I and VII, II and VIII…): its name, its numbers.
        "concepts": {
            "ronces": {"name": tr("Les ronces", "The brambles"), "width": 112.0, "height": 176.0, "damage": 1.0},
            "gel": {"name": tr("Le gel", "The frost"), "radius": 300.0, "slow": 0.5, "seconds": 4.0, "damage": 1.0},
            "boucle": {"name": tr("La même heure", "The same hour")},
            "rebours": {"name": tr("À rebours", "Backward"), "attack": "rebours"},
            "memoire": {"name": tr("La mémoire", "The memory"), "back": 3.0, "width": 128.0, "height": 160.0, "damage": 1.0},
            "instabilite": {"name": tr("L'instabilité", "The instability"), "tempo": [1.4, 0.6]},
        },
        # « Elle vous observe » (from phase `from`): the next hour counters what most players did during this one.
        "observe": {"from": 2, "every": 0.5},
        # « Midi »: every `every` hours (by phase) both hands join on XII: `safe` cells of the dial (by phase), shown `warn` s;
        # outside them a blow of `damage`; all held, she is put back on time (stunned `stun` s, bare `exposed` s). Its warning
        # long enough to cross a group of cells at a run (four cells: 1 024 px at 150 px/s, from a walkway).
        "noon": {"name": tr("Midi", "Noon"), "every": [12, 8, 6], "safe": [4, 3, 3], "warn": 10.0, "damage": 3.0, "stun": 6.0,
                 "height": 3 * T},
        "cells": {"x0": (ax0 + CELL_X0) * T, "width": CELL_W * T, "count": CELLS},
        "dial": {"x": (ax0 + DIAL[0]) * T, "y": (FLOOR - DIAL[1]) * T, "radius": DIAL[2] * T},
        # Her giant hands (her sweeps: the attacks « balayage » and « rebours » of her definition) drawn over the arena.
        "hands": "animations/sentinelle_cadran_aiguilles.json", "sweeps": ["balayage", "rebours", "dernier_balayage"],
        # Her weak point for the sheets (« Où frapper »): the dial of her face, never bared by an exposure (no weak point
        # comes out: she is bare whole).
        "weakSpots": [], "weakShare": 0.0,
        "bare": tr("Aucun point faible ne sort d'elle : remise à l'heure à midi (toutes les cases sûres tenues), elle est à nu tout entière.",
                   "No weak point comes out of her: put back on time at noon (every safe cell held), she is bare whole."),
        "left": left, "right": right, "floor": floor, "top": 6 * T, "reportEvery": 10.0,
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/sentinelle_cadran_fx.json",  # her fight's textures (boss_o_sentinelle.py: never a flat shape)
        "fallText": tr("Le Cadran Central se tait : l'aiguille bat de nouveau la seconde.", "The Central Dial falls silent: the hand beats the second again."),
        "goneText": tr("Le cadran est à l'heure", "The dial is on time"),
        "summary": tr("Lisez le chiffre de chaque heure, quittez ses marques, passez derrière ses aiguilles ; à midi, tenez toutes les cases sûres pour la remettre à l'heure.",
                      "Read each hour's numeral, leave its marks, get behind her hands; at noon, hold every safe cell to put her back on time."),
    }


MUSIC = "music/titan_boss.ogg"
SIGN = ("La Sentinelle, gardienne du Cadran Central. Lisez le chiffre de chaque heure ; à midi, tenez toutes les cases sûres.",
        "The Sentinel, keeper of the Central Dial. Read each hour's numeral; at noon, hold every safe cell.")


def lair(A, spec, n, low=None, objective="sentinelle", music=MUSIC):
    """The lair zone `n` of `spec` (A: the raid's module: Zone, tr, T): the antechamber, its arena, its fight."""
    T, tr = A.T, A.tr
    F = FLOOR
    z = A.Zone(spec, n, "Le cadran de la Sentinelle, assez grand pour huit joueurs : chaque heure joue la loi d'un monde, ses aiguilles "
                        "géantes balaient l'arène, et à midi seules quelques cases sont sûres.",
               "The Sentinel's dial, big enough for eight players: each hour plays the law of a world, her giant hands sweep the arena, "
               "and at noon only a few cells are safe.", height=H8)
    L, th = z.L, spec.theme
    L.data["bossMusic"] = music
    z.west(low=low, y=F, start=low is None)
    x0 = z.flat(28)
    L.sign(x0 + 6, F, tr(*SIGN))
    L.light(x0 + 14, F - 6, "#fff2c0", 140, flicker=0.2)
    L.decor(th["deco_tall"][0], x0 + 2, F)
    L.emitter(x0 + 14, F - 16, x0 + 28, F, th["dust"], 2.5)
    fight(A, z, th, objective, music)
    return z.save()


def fight(A, z, th, objective="sentinelle", music=MUSIC):
    """The Sentinel's arena from z.x (its arch, its vault, its walkways, its twelve cells, its hidden health orbs) and her fight
    (the boss, its combat, the objective `objective` when she falls, her phases' events, metadata.raid.arena and .gigaboss):
    the trial arena's lair and the Cadran Central's arena (tools/levelgen/raid_horloger.py) alike.
    Returns (the boss's object id, her place in pixels)."""
    T, tr = A.T, A.tr
    F = FLOOR
    L = z.L
    L.data.setdefault("bossMusic", music)
    dx = z.x
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    bx = HA.stretch(ax0, 2, 78)  # the board's octagon: its walls at x 2 and 78
    # An octagon of ancient metal (the board's): its walls, its vault, its chamfered corners, a floor of the sanctuary's stone.
    z.slab(dx, 0, dx + 2, F - 12, "ancient_metal")  # its wall over the way in
    z.rock(dx, F, ax1 + 2, "sanctum_stone")
    z.slab(ax1, 0, ax1 + 2, F, "ancient_metal")      # the far wall
    z.slab(ax0, 0, ax1, 4, "ancient_metal")          # its vault
    cw = bx(11) - ax0  # its chamfers: from row 18 at its walls to its vault 24 tiles in
    HA.bands(L, ax0, ax0 + cw, lambda xc: (4, int(round(18 - 14.0 * (xc - ax0) / cw))), "ancient_metal")
    HA.bands(L, ax1 - cw, ax1, lambda xc: (4, int(round(18 - 14.0 * (ax1 - xc) / cw))), "ancient_metal")
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.15)
    # The great dial behind the fight (the routine draws its face and hands there).
    L.light(ax0 + DIAL[0], F - DIAL[1], "#fff2c0", 300, flicker=0.05)
    # Its storeys on its sides only, to pass over her hands (the board's): a zigzag of gilded walkways by each wall.
    for b0, b1, up in SIDES:
        L.oneway(bx(b0), bx(b1), F - up, "sanctum_ledge")
        L.oneway(ax1 - (bx(b1) - ax0), ax1 - (bx(b0) - ax0), F - up, "sanctum_ledge")
    # The twelve cells of the dial: a lamp at the boundary of each (its numeral is drawn there at noon).
    for c in range(CELLS + 1):
        L.light(ax0 + CELL_X0 + c * CELL_W, F - 2, "#ffe08a", 70, flicker=0.1)
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 50, F - 14), (2, ax1 - 50, F - 14), (2, ax0 + 33, F - 28), (3, ax0 + 30, F - 20), (3, ax1 - 30, F - 20),
                       (3, ax0 + 10, F - 9), (3, ax1 - 10, F - 9)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("sentinelle_cadran", bx(40), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(40) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=music)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph, text, name in ((2, ("Le contretemps : la Sentinelle vous observe et choisit l'heure qui vous contre !",
                                "The counter-time: the Sentinel watches you and chooses the hour that counters you!"), ("Le contretemps", "The counter-time")),
                           (3, ("Midi : ses aiguilles se rejoignent plus souvent ; tenez toutes les cases sûres !",
                                "Noon: her hands join more often; hold every safe cell!"),
                            ("Midi", "Noon"))):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                    {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr(*name))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("La Sentinelle est vaincue : le Cadran Central est de nouveau à l'heure.",
                                                                          "The Sentinel is defeated: the Central Dial is on time again."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5,
            name=tr("La Sentinelle vaincue", "The Sentinel defeated"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(A, boss, objective, ax0, ax1)
    # The dial's workings: gear wrecks and pipes along the floor, golden motes in the air.
    for px in range(ax0 + 20, ax1 - 10, 36):
        L.decor(th["deco_small"][(px // 36) % len(th["deco_small"])], px, F, alpha=0.9)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, th["dust"], 2.0)
    # The board's octagon (atlas horloger_decor): wall clocks over its walkways, the great gears of the dial's movement in
    # its upper corners, outside the dial's face.
    for px, py in ((7, F - 32), (16, F - 40), (8, F - 46), (20, F - 22)):
        L.decor("cadran_horloge", ax0 + px, py, scale=1.5, alpha=0.95)
        L.decor("cadran_horloge", ax1 - px, py, scale=1.5, alpha=0.95, flip=True)
    for px, py, name, sc in ((40, 11, "horloger_rouage_grand", 1.6), (52, 8, "horloger_rouage_moyen", 1.6), (60, 13, "horloger_rouage_petit", 1.6)):
        L.decor(name, ax0 + px, py, scale=sc, alpha=0.9)
        L.decor(name, ax1 - px, py, scale=sc, alpha=0.9, flip=True)
    z.x = ax1 + 2
    # Footholds on every storey, its middle too: the way up over her sweeping hands (without them in the middle, measured: 2
    # wins in 3, 419 s on average, against 8 in 8, 313 s, before the board).
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], "sanctum_ledge")
    return boss, boss_at


# ------------------------------------------------------------------ the trial arena (run alone)
def trial(write=True):
    """data/raids/essais/sentinelle: a branch of one zone, its lair (zone 1). Returns {relative path: text}."""
    import raid_asterion as A
    A.THEMES["sentinelle"] = CADRAN
    spec = A.Spec("sentinelle", "Cadran Central", "Cadran Central", "sentinelle", "La Sentinelle", 0,
                  [(1, "Arène d'essai de la Sentinelle", "The Sentinel's trial arena", "GIGABOSS · La Sentinelle", 0, 0,
                    "Le cadran de la Sentinelle : son combat seul, pour les tests et les joueurs simulés", "")],
                  [("sentinelle", 1, "Vaincre la Sentinelle", "Defeat the Sentinel", False, "gigaboss", "")], [], {})
    spec.id = "essai_sentinelle"
    out = {}
    saved = A.RAID_DIR, A.write_json
    A.RAID_DIR = os.path.join(A.ROOT, "data", "raids", "essais")
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, A.ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        lv = lair(A, spec, 1)
    finally:
        A.RAID_DIR, A.write_json = saved
    lv["name"] = A.tr("L'Horloger · Cadran Central · Arène d'essai de la Sentinelle", "The Clockmaker · Central Dial · The Sentinel's trial arena")
    lv["metadata"]["generator"] = "tools/levelgen/raid_sentinelle.py"
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": "sentinelle", "name": A.tr("ESSAI · CADRAN CENTRAL", "TRIAL · CENTRAL DIAL"),
           "gigaboss": "La Sentinelle", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_sentinelle.py: the trial arena of the Sentinel (her lair alone), next to her "
                      "arena in the Cadran Central. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · La Sentinelle", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": A.tr("Le cadran de la Sentinelle : son combat seul, pour les tests et les joueurs simulés",
                                     "The Sentinel's dial: her fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": "sentinelle", "index": 0, "zone": 1, "label": "Vaincre la Sentinelle", "optional": False,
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
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_sentinelle.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])


if __name__ == "__main__":
    main()
