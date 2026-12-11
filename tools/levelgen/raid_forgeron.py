#!/usr/bin/env python3
"""LE FORGERON-FOURNEAU, gardien de la Forge en Boucle: its arena and the rules of its fight (raid 2 « L'Horloger »,
docs/HORLOGER.md « Le Forgeron-fourneau »). A gigaboss for eight players, its routine "forgeron"
(game/raid/ForgeronRoutine.cpp), its tactic for the simulated players (game/raid/bots/TacticForgeron.cpp).

`fight(A, z, th, objective)` draws, from z.x of a zone of the raid module `A` (its Zone, tr and T), the arena of the format
of the raid's lairs (metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* an amphitheatre of basalt (the owner's validated board, HORLOGER_REVISION 3): its four terraces go down to the furnace's
  pit, each one a storey (its hammer's shock waves run along the pit's floor: jump them, or stand on a terrace); the way in
  runs under the west terraces; its anvils, its molten metal, its hidden health orbs revealed at each phase;
* its loop (`loop`): every `period` s of its fight it rewinds its health to what it was `back` s before, unless its
  balance wheel (« balancier », an enemy on its back from `warn` s before) is broken first — and the balance wheel only
  breaks while the smith is caught between players on both of its sides (`pinch`, `sides` players a side by phase: from
  the pit or from the lowest terraces);
* the echoes of its blows (`echoes`): from its phase `from`, each hammer blow of the loop before comes back at the same
  moment of the loop, where it fell: announced `warn` s, then a ghost hammer strikes (and, from phase `waves`, its shock
  waves run again).

`lair(A, spec, n, low=None, objective=...)` writes a whole zone (the antechamber and fight()). Run alone, it writes its
trial arena (data/raids/essais/forgeron: branch.json and zone_1.json, one zone, its lair): the administrators' test
(`--raid-test forgeron:1`), the simulated players' measure (COSMIC_GOAT_PARTS=forgeron) and its sheet read it. `--check`
compares without writing; `--en <file>` writes the English of its texts (python3 tools/i18n/extract.py --merge <file>).
Never edit the JSON by hand.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import horloger_arenas as HA  # noqa: E402

ARENA_W, FLOOR, H8 = 200, 62, 72
# Rows of its storeys (tiles over the floor): the grates of the foundry.
STOREYS = (6, 12, 18, 24)
# Its terraces (HORLOGER_REVISION 3, the owner's board « l'amphithéâtre de la forge »): (x0, x1 from the west wall, the
# storey of its top), mirrored on the east; the furnace's pit between them (68 tiles from each wall), its floor at FLOOR.
TERRACES = [(0, 21, 24), (21, 37, 18), (37, 53, 12), (53, 68, 6)]
TRIAL_DIR = os.path.join("data", "raids", "essais", "forgeron")
TRIAL_REVISION = 2  # 2: its arena of the owner's board (HORLOGER_REVISION 3)
# Where its balance wheel comes out (px from the middle of its feet, x toward its back): hung under the bob its bronze arm
# holds in its sheets (forgeron_fourneau*.png: frame px 54..81 × 152..179, × 2.5 from the pivot 160, 308: x -231, bottom
# -323), the top of the wheel's rod (forgeron_fourneau_balancier: 128 px over the foot of its box) at that bob — not over it:
# a shot that touches a part of its body is the body's (GameWorld: the first enemy reached), so the wheel hangs below its
# pendulum, its back edge out of its arm (x < -235), reached from behind.
WHEEL = (-231.0, -195.0)
FORGE = dict(planet="pyralis", ground="forge_metal", alt="obsidian", ledge="chain_grate", crumble="basalt", cross="pistons", sea=None,
             glow="#ffb46a", style="embers", hazard=("Coulée de lave", "Lava flow"), advice=("montez", "climb"),
             alarm=("La lave déborde !", "The lava spills over!"),
             small="ember_weaver", mid="cinder_bloom", flyer="drone_titan", flyer2="drone_titan", heavy="magmaroth", guardian="crucible_heart",
             deco_small=["slag_pile", "gear_wreck", "ash_rock_small"], deco_tall=["basalt_column", "steam_pipe"], dust="embers_rising")


def rules(A, boss, objective, ax0, ax1):
    """metadata.raid.gigaboss of its lair (pixels): what its routine and the raid's rules read."""
    T, tr = A.T, A.tr
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/forgeron_fourneau.json) × hpScale in the raid, × the seats (hpPerPlayer).
        "hpScale": 0.3,
        "boss": boss, "name": "Le Forgeron-fourneau", "objective": objective, "routine": "forgeron",
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # No carapace: its loop is its defence (phases [9, 9): never).
        "carapace": [9, 9], "vents": [],
        # « Rembobinage » (every phase): every `period` s it takes back the health it had `back` s before (never above the
        # world's: what the other groups took stays taken), unless its balance wheel is broken; the wheel comes out on its back
        # `warn` s before and breaks only while it is caught between players on both sides (`sides`: players a side, by phase,
        # within `pinch` px of it; fewer in play: one, then none alone). Broken, it staggers `stagger` s. Its `spot` (WHEEL):
        # the wheel's bob over the one its bronze arm holds on its back in its sheets.
        "loop": {"name": tr("Rembobinage", "Rewind"), "period": 20.0, "back": 10.0, "warn": 8.0, "first": 20.0,
                 "enemy": "forgeron_fourneau_balancier", "spot": list(WHEEL), "pinch": 760.0, "height": 320.0,
                 "sides": [1, 1, 2], "stagger": 3.0},
        # « Échos de la boucle » (from phase `from`): its hammer blows of the loop before come back at the same moment, where they fell:
        # announced `warn` s, then a ghost hammer strikes the spot (and, from phase `waves`, sends its shock waves again).
        "echoes": {"name": tr("Écho d'un coup", "Echo of a blow"), "from": 2, "waves": 3, "warn": 1.2, "width": 220.0, "height": 150.0,
                   "damage": 1.0, "wave": {"speed": 360.0, "range": 1100.0, "damage": 1.0}},
        "hammer": "marteau",  # the attack of its definition whose blows are recorded (its shock waves: a « slam »)
        # Its weak point for the sheets (« Où frapper »): its balance wheel, on its back (the loop's `spot`), never bared by an exposure.
        "weakEnemy": "forgeron_fourneau_balancier", "weakSpots": [[*WHEEL, "forgeron_fourneau_balancier"]], "weakShare": 0.0,
        "left": left, "right": right, "floor": floor, "reportEvery": 10.0,
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/forgeron_fourneau_combat.json",  # its fight's textures (boss_o_forgeron.py: never a flat shape)
        "fallText": tr("La Forge en Boucle se tait : la même heure ne recommence plus.", "The Looping Forge falls silent: the same hour no longer starts over."),
        "goneText": tr("La forge est éteinte", "The forge has gone out"),
        "summary": tr("Sautez ses ondes de choc, quittez les échos de ses coups, prenez-le en tenaille pour briser son balancier avant qu'il rembobine.",
                      "Jump its shock waves, leave the echoes of its blows, catch it between you to break its balance wheel before it rewinds."),
    }


MUSIC = "music/pyralis_boss.ogg"
SIGN = ("Le Forgeron-fourneau, gardien de la Forge en Boucle. Sautez ses ondes de choc ; prenez-le en tenaille pour briser son balancier.",
        "The Furnace Smith, keeper of the Looping Forge. Jump its shock waves; catch it between you to break its balance wheel.")


def lair(A, spec, n, low=None, objective="forgeron", music=MUSIC):
    """The lair zone `n` of `spec` (A: the raid's module: Zone, tr, T): the antechamber, its arena, its fight."""
    T, tr = A.T, A.tr
    F = FLOOR
    z = A.Zone(spec, n, "La forge du Forgeron-fourneau, assez grande pour huit joueurs : ses coups de marteau lancent des ondes de choc, "
                        "il rembobine ses PV, et ses coups de la boucle d'avant reviennent en échos.",
               "The Furnace Smith's forge, big enough for eight players: its hammer blows send shock waves, it rewinds its health, and "
               "its blows of the loop before come back as echoes.", height=H8)
    L, th = z.L, spec.theme
    L.data["bossMusic"] = music
    z.west(low=low, y=F, start=low is None)
    x0 = z.flat(28)
    L.sign(x0 + 6, F, tr(*SIGN))
    L.light(x0 + 14, F - 6, "#ffd27a", 140, flicker=0.3)
    L.decor(th["deco_tall"][0], x0 + 2, F)
    L.emitter(x0 + 14, F - 16, x0 + 28, F, th["dust"], 2.5)
    fight(A, z, th, objective, music)
    return z.save()


def fight(A, z, th, objective="forgeron", music=MUSIC):
    """The Furnace Smith's arena from z.x (its amphitheatre: its terraces of basalt down to the furnace's pit, its anvils, its
    hidden health orbs) and its
    fight (the boss, its combat, the objective `objective` when it falls, its phases' events, metadata.raid.arena and .gigaboss):
    the trial arena's lair and the Forge en Boucle's arena (tools/levelgen/raid_horloger.py) alike.
    Returns (the boss's object id, its place in pixels)."""
    T, tr = A.T, A.tr
    F = FLOOR
    L = z.L
    L.data.setdefault("bossMusic", music)
    dx = z.x
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    bx = HA.stretch(ax0, 0, 76)  # the board's amphitheatre: 76 of its tiles wall to wall
    z.slab(dx, 0, dx + 2, F - 12, "forge_metal")  # its iron over the way in
    z.rock(dx, F, ax1 + 2, "basalt")
    z.slab(ax1, 0, ax1 + 2, F, "forge_metal")      # the far wall
    z.slab(ax0, 0, ax1, 4, "forge_metal")          # its vault of hoods
    # Its terraces of basalt (the board's): each one a storey, down to the furnace's pit; the way in runs under the west
    # ones (rows F-5 to F), into the pit.
    for x0, x1, up in TERRACES:
        L.solid(ax0 + x0, F - up, ax0 + x1, F - 5, "basalt")
        L.solid(ax1 - x1, F - up, ax1 - x0, F, "basalt")
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.25)
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 45, F - 14), (2, ax1 - 45, F - 14), (2, ax0 + 10, F - 26), (3, ax0 + 29, F - 20), (3, ax1 - 29, F - 20),
                       (3, ax0 + 60, F - 8), (3, ax1 - 60, F - 8)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("forgeron_fourneau", bx(38), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(38) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=music)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph, text, name in ((2, ("La surchauffe : ses coups de la boucle d'avant reviennent en échos !",
                                "Overheating: its blows of the loop before come back as echoes!"), ("La surchauffe", "Overheating")),
                           (3, ("La boucle folle : ses échos relancent leurs ondes de choc ; prenez-le en tenaille à deux de chaque côté !",
                                "The mad loop: its echoes send their shock waves again; catch it between you, two on each side!"),
                            ("La boucle folle", "The mad loop"))):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                    {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr(*name))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Le Forgeron-fourneau est vaincu : la Forge en Boucle se tait.",
                                                                          "The Furnace Smith is defeated: the Looping Forge falls silent."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5,
            name=tr("Le Forgeron-fourneau vaincu", "The Furnace Smith defeated"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(A, boss, objective, ax0, ax1)
    # The amphitheatre: its anvils on the second terraces, molten metal running down their faces, slag in the pit, embers
    # rising from the furnace and ash falling.
    for x in (bx(11), ax1 - (bx(11) - ax0)):
        L.decor("forge_anvil", x, F - 18, scale=1.5)
        L.decor("forge_brazier", x + 6, F - 18)
    for x0, x1, up in TERRACES:
        L.decor("lava_fall", ax0 + x1 + 0.75, F - up, alpha=0.85)  # down its face, in front of the terrace below
        L.decor("lava_fall", ax1 - x1 - 0.75, F - up, alpha=0.85, flip=True)
        L.decor("hanging_chain_long", ax0 + (x0 + x1) // 2, 4, sway=0.4)
        L.decor("hanging_chain_long", ax1 - (x0 + x1) // 2, 4, sway=0.4)
    for px in range(ax0 + 74, ax1 - 70, 18):
        L.decor(th["deco_small"][(px // 18) % len(th["deco_small"])], px, F, alpha=0.9)
    L.emitter(bx(31), F - 12, bx(45), F, "embers_rising", 3.0)
    L.emitter(ax0 + 20, 6, ax1 - 20, F, th["dust"], 2.0)
    L.emitter(ax0 + 10, 4, ax1 - 10, F - 20, "ash_fall", 1.2)
    # The board's furnace at the pit's back, its pendulum swinging behind the smith, steam hammers under the hoods and
    # conveyors along the pit (atlas horloger_decor).
    L.decor("forge_gueule", ax0 + ARENA_W // 2, F, scale=2.0, alpha=0.95)
    L.decor("forge_balancier", ax0 + ARENA_W // 2, 4, scale=2.0, alpha=0.8)
    for x0, x1, up in TERRACES[1:3]:
        L.decor("forge_marteau", ax0 + (x0 + x1) // 2, 4, scale=1.5, alpha=0.9)
        L.decor("forge_marteau", ax1 - (x0 + x1) // 2, 4, scale=1.5, alpha=0.9, flip=True)
    for px in (TERRACES[-1][1] + 8, TERRACES[-1][1] + 16):
        L.decor("forge_tapis", ax0 + px, F, scale=1.5, alpha=0.95)
        L.decor("forge_tapis", ax1 - px, F, scale=1.5, alpha=0.95, flip=True)
    z.x = ax1 + 2
    return boss, boss_at


# ------------------------------------------------------------------ the trial arena (run alone)
def trial(write=True):
    """data/raids/essais/forgeron: a branch of one zone, its lair (zone 1). Returns {relative path: text}."""
    import raid_asterion as A
    A.THEMES["forgeron"] = FORGE
    spec = A.Spec("forgeron", "Forge en Boucle", "Forge en Boucle", "forgeron", "Le Forgeron-fourneau", 0,
                  [(1, "Arène d'essai du Forgeron-fourneau", "The Furnace Smith's trial arena", "GIGABOSS · Le Forgeron-fourneau", 0, 0,
                    "La forge du Forgeron-fourneau : son combat seul, pour les tests et les joueurs simulés", "")],
                  [("forgeron", 1, "Vaincre le Forgeron-fourneau", "Defeat the Furnace Smith", False, "gigaboss", "")], [], {})
    spec.id = "essai_forgeron"
    out = {}
    saved = A.RAID_DIR, A.write_json
    A.RAID_DIR = os.path.join(A.ROOT, "data", "raids", "essais")
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, A.ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        lv = lair(A, spec, 1)
    finally:
        A.RAID_DIR, A.write_json = saved
    lv["name"] = A.tr("L'Horloger · Forge en Boucle · Arène d'essai du Forgeron-fourneau", "The Clockmaker · Looping Forge · The Furnace Smith's trial arena")
    lv["metadata"]["generator"] = "tools/levelgen/raid_forgeron.py"
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": "forgeron", "name": A.tr("ESSAI · FORGE EN BOUCLE", "TRIAL · LOOPING FORGE"),
           "gigaboss": "Le Forgeron-fourneau", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_forgeron.py: the trial arena of the Furnace Smith (its lair alone), next to its "
                      "arena in the Forge en Boucle. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · Le Forgeron-fourneau", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": A.tr("La forge du Forgeron-fourneau : son combat seul, pour les tests et les joueurs simulés",
                                     "The Furnace Smith's forge: its fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": "forgeron", "index": 0, "zone": 1, "label": "Vaincre le Forgeron-fourneau", "optional": False,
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
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_forgeron.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])


if __name__ == "__main__":
    main()
