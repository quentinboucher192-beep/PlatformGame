#!/usr/bin/env python3
"""LE JARDINIER, gardien de la Serre d'Avant: its arena and the rules of its fight (raid 2 « L'Horloger »,
docs/HORLOGER.md « Le Jardinier »). A gigaboss for eight players, its routine "jardinier"
(game/raid/JardinierRoutine.cpp), its tactic for the simulated players (game/raid/bots/TacticJardinier.cpp).

`lair(A, spec, n, low=None, objective=...)` writes the lair zone `n` of a branch with the raid module `A` (its
Zone, tr and T: raid_asterion.py's machinery, as raid_skullmaw.lair does for Asterion's lairs): the antechamber
(its passage back to zone `low` when given), then the arena of the format of the raid's lairs
(metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* a glass greenhouse under a pointed brass roof (the owner's validated board, HORLOGER_REVISION 3: horloger_arenas.py),
  its six storeys at their rows become planters (footholds between them), over a long floor of roots (its shears sweep
  it, its seeds fall on it);
* its four winding keys (« remontoirs », the rules' vents) on two storeys left and right, two teams: two on the low
  planters near the walls, two on the planters of the fourth storey (all out of the brambles' reach);
* its brambles' reach (`brambles`: from both walls, along the floor alone, under the low planters), its seeds' vines
  (`seeds`), its shears (`shears`), its tempo (`tempo`): the numbers its routine reads, nowhere else.

Run alone, it writes the trial arena of the Jardinier (data/raids/essais/jardinier: branch.json and zone_1.json,
one zone, its lair), with raid_asterion.py's machinery and a world of its own (the Serre d'Avant: brass, roots,
green glass): the administrators' test (`--raid-test jardinier:1`), the simulated players' measure
(COSMIC_GOAT_PARTS=jardinier) and its sheet read it until the raid's own Serre welcomes it. `--check` compares
without writing; `--en <file>` writes the English of its texts (python3 tools/i18n/extract.py --merge <file>).
Never edit the JSON by hand.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import horloger_arenas as HA  # noqa: E402

ARENA_W, FLOOR, H8 = 200, 62, 72
# Rows of its storeys (tiles over the floor): the ledges of the greenhouse.
STOREYS = (6, 12, 18, 24, 30, 36)
TRIAL_DIR = os.path.join("data", "raids", "essais", "jardinier")
TRIAL_REVISION = 2  # 2: its arena of the owner's board (HORLOGER_REVISION 3)
SERRE = dict(planet="sylvanox", ground="root", alt="ancient_metal", ledge="root_branch", crumble="ruins", cross="vertebrae", sea=None,
             glow="#8fe8a0", style="toxic", hazard=("Ronces", "Brambles"), advice=("montez", "climb"),
             alarm=("Les ronces avancent !", "The brambles are spreading!"),
             small="glowmite", mid="stalker", flyer="wisp", flyer2="bomber", heavy="weaver", guardian="golem",
             deco_small=["glow_fern", "glow_flowers", "mushroom_small"], deco_tall=["mushroom_tall", "crystal_big"], dust="spores")


def rules(A, boss, objective, ax0, ax1, keys):
    """metadata.raid.gigaboss of its lair (pixels): what its routine and the raid's rules read."""
    T, tr = A.T, A.tr
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/jardinier.json) × hpScale in the raid (3 / 5), × the seats (hpPerPlayer).
        "hpScale": 0.36,
        "boss": boss, "name": "Le Jardinier", "objective": objective, "routine": "jardinier",
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # « Les remontoirs » (phases 2 and 3, its bark): its four winding keys held together (the rules' vents).
        "carapace": [2, 4], "vents": keys, "hold": 2.5, "reopen": 20.0,
        "jet": {"name": tr("Jet de sève", "Sap jet"), "period": 9.0, "warn": 1.4, "duration": 0.8, "height": 128.0, "damage": 1.0},
        # Its spring jammed: slumped on the floor, its balance wheel and the two springs of its legs bare.
        "exposed": 16.0, "exposedMult": 2.5,
        "weakEnemy": "jardinier_balancier",
        "weakSpots": [[32.0, -260.0, "jardinier_balancier"], [-42.0, -14.0, "jardinier_ressort"], [30.0, -16.0, "jardinier_ressort"]],
        "weakShare": 0.05,
        # « Coup de cisailles » (every phase): its shears open toward a player (a wedge from their hinge, announced),
        # then snap shut: whoever is inside the wedge, within its reach and not behind a wall or a vine, is cut.
        "shears": {"name": tr("Coup de cisailles", "Shears snap"), "periods": [9.0, 8.0, 7.0], "warn": 1.5, "snap": 0.3,
                   "open": [0.32, 0.38, 0.42], "reach": 1500.0, "damage": 2.0, "double": 3, "pivot": [92.0, -250.0]},
        # « Semis » (every phase): a seed under each player in play; in `grow` seconds of the greenhouse it becomes a vine
        # (an obstacle against its shears, its top a platform for `life` s); whoever stays on it is seized at its foot
        # until the others break its knot (a rescue) or `hold` s.
        "seeds": {"name": tr("Liane", "Vine"), "periods": [12.0, 10.5, 9.0], "grow": 2.0, "reach": 30.0, "height": 96.0, "width": 48.0,
                  "life": 10.0, "hold": 6.0, "every": 2.5, "damage": 1.0, "enemy": "jardinier_noeud", "first": 7.0},
        # « Les ronces » (phases 2 and 3): its seeds sprout on the floor, from both walls (HORLOGER_REVISION 3: the floor
        # alone, under its low planters, where two of its keys are); they advance while its bark holds, wither back to the
        # walls while its spring is jammed.
        "brambles": {"name": tr("Ronces", "Brambles"), "from": 2, "speed": [0.0, 12.0, 15.0], "max": 620.0, "height": 64.0,
                     "retreat": 160.0, "damage": 1.0, "left": left, "right": right, "floor": floor},
        # « L'heure folle » (phase 3): the greenhouse's time runs faster (its blows, its shots, its vines, its brambles, its
        # platforms), in surges announced by its ticking; normal again while its spring is jammed. The players keep theirs.
        "tempo": {"from": 3, "base": 1.25, "surge": 1.6, "period": 22.0, "warn": 3.0, "time": 8.0, "first": 6.0},
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/jardinier_fx.json",
        "fallText": tr("La Serre d'Avant se tait : ses lianes cessent de pousser.", "The Serre d'Avant falls silent: its vines stop growing."),
        "goneText": tr("La serre est silencieuse", "The greenhouse is silent"),
        "summary": tr("Quittez le coin de ses cisailles, ne restez pas sur une graine, tenez ses 4 remontoirs ensemble pour bloquer son ressort.",
                      "Leave the wedge of its shears, never stay on a seed, hold its 4 winding keys together to jam its spring."),
    }


MUSIC = "music/mycelia_boss.ogg"
SIGN = ("Le Jardinier, gardien de la Serre d'Avant. Quittez le coin de ses cisailles ; tenez ses quatre remontoirs ensemble.",
        "The Gardener, keeper of the Serre d'Avant. Leave the wedge of its shears; hold its four winding keys together.")


def lair(A, spec, n, low=None, objective="jardinier", music=MUSIC):
    """The lair zone `n` of `spec` (A: the raid's module: Zone, tr, T): the antechamber, its arena, its fight."""
    T, tr = A.T, A.tr
    F = FLOOR
    z = A.Zone(spec, n, "La serre du Jardinier, assez grande pour huit joueurs : ses cisailles balaient l'arène, ses graines deviennent des "
                        "lianes, ses ronces avancent depuis les murs, puis il accélère le temps de toute la serre.",
               "The Gardener's greenhouse, big enough for eight players: its shears sweep the arena, its seeds turn into vines, its "
               "brambles spread from the walls, then it speeds up the time of the whole greenhouse.", height=H8)
    L, th = z.L, spec.theme
    L.data["bossMusic"] = music
    z.west(low=low, y=F, start=low is None)
    x0 = z.flat(28)
    L.sign(x0 + 6, F, tr(*SIGN))
    L.light(x0 + 14, F - 6, "#ffd27a", 140, flicker=0.3)
    L.decor(th["deco_tall"][0], x0 + 2, F)
    L.emitter(x0 + 14, F - 16, x0 + 28, F, "fireflies", 2.5)
    fight(A, z, th, objective, music)
    return z.save()


def fight(A, z, th, objective="jardinier", music=MUSIC):
    """The Gardener's arena from z.x (its arch, its glass vault, its storeys, its four winding keys, its hidden health orbs)
    and its fight (the boss, its combat, the objective `objective` when it falls, its phases' events, metadata.raid.arena and
    .gigaboss): the trial arena's lair and the Serre d'Avant's arena (tools/levelgen/raid_horloger.py) alike.
    Returns (the boss's object id, its place in pixels)."""
    T, tr = A.T, A.tr
    F = FLOOR
    L = z.L
    L.data.setdefault("bossMusic", music)
    dx = z.x
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    bx = HA.stretch(ax0, 2, 78)  # the board's greenhouse: its walls at x 2 and 78
    z.slab(dx, 0, dx + 2, F - 12, "ancient_metal")  # its brass wall over the way in
    z.rock(dx, F, ax1 + 2, "root")
    z.slab(ax1, 0, ax1 + 2, F, "ancient_metal")      # the far wall
    # Its glass roof, a pointed vault of brass (rows 20 at the walls to 4 at its ridge): a staircase of bands.
    HA.bands(L, ax0, ax1, lambda xc: (0, int(round(HA.ogive(min(xc - ax0, ax1 - xc), ARENA_W / 2.0, 20, 4)))), "ancient_metal")
    # Its storeys keep their rows but become planters (the board's, in its order: floor to ridge), roots under them.
    planters = [(5, 28, 10), (65, 28, 10), (24, 25, 8), (48, 25, 8), (8, 22, 9), (63, 22, 9), (25, 19, 8), (47, 19, 8),
                (10, 16, 8), (62, 16, 8), (33, 13, 14)]
    for b, by, bw in planters:
        x0, x1, y = bx(b), bx(b + bw), HA.row(by)
        L.oneway(x0, x1, y, "root_branch")
        for k, px in enumerate(range(x0 + 2, x1 - 1, 5)):
            L.decor(("hanging_vine_short", "hanging_vine_long")[k % 2], px, y + 1, sway=0.6, alpha=0.9)
        L.decor(("glow_flowers", "grass_tuft", "glow_fern")[(x0 // 7) % 3], (x0 + x1) / 2.0, y, alpha=0.95)
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.2)
    # Its four winding keys, on two storeys left and right (the board's): two on the low planters near the walls, two on
    # the planters of the fourth storey; two teams, each its side.
    keys = A_places(T, [("remontoir_ouest", bx(9), F - 6), ("remontoir_haut_ouest", bx(28), F - 24),
                        ("remontoir_haut_est", bx(52), F - 24), ("remontoir_est", bx(71), F - 6)])
    for m in keys:
        cx, cy = (m["rect"][0] + m["rect"][2] / 2) / T, m["rect"][1] / T
        L.light(cx, cy - 1, "#ffd27a", 80, flicker=0.2)
        L.emitter(cx - 1, cy - 2, cx + 1, cy, "fireflies", 1.0)
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 50, F - 14), (2, ax1 - 50, F - 14), (2, ax0 + 100, F - 26), (3, ax0 + 30, F - 26), (3, ax1 - 30, F - 26),
                       (3, ax0 + 74, F - 20), (3, ax1 - 74, F - 20)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("jardinier", bx(44), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(44) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=music)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph, text, name in ((2, ("Les ronces envahissent la serre : tenez ses quatre remontoirs ensemble pour bloquer son ressort !",
                                "The brambles overrun the greenhouse: hold its four winding keys together to jam its spring!"), ("Les ronces", "The brambles")),
                           (3, ("Le tic-tac s'emballe : le temps de la serre s'accélère !", "The ticking runs wild: the greenhouse's time speeds up!"),
                            ("L'heure folle", "The mad hour"))):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                    {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr(*name))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Le Jardinier est vaincu : la Serre d'Avant se tait.",
                                                                          "The Gardener is defeated: the Serre d'Avant falls silent."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5, name=tr("Le Jardinier vaincu", "The Gardener defeated"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(A, boss, objective, ax0, ax1, keys)
    # The greenhouse: sprouts on the floor where its seeds fell, leaves and spores in the air.
    for b in (18, 30, 58, 66):
        L.decor(("glow_fern", "mushroom_cluster", "glow_fern", "mushroom_small")[b % 4], bx(b), F, alpha=0.95)
    for px in range(ax0 + 20, ax1 - 10, 36):
        L.decor(th["deco_small"][(px // 36) % len(th["deco_small"])], px, F, alpha=0.9)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, th["dust"], 2.0)
    L.emitter(ax0 + 30, 8, ax1 - 30, F - 30, "falling_leaves", 1.2)
    # Its glass roof (the board's): panes under the brass ribs, shafts of light falling through them, the gears of
    # its spring turning in the ridge (decor of the atlas horloger_decor, tools/assetgen/environment/decor_horloger.py).
    roof = lambda xc: int(round(HA.ogive(min(xc - ax0, ax1 - xc), ARENA_W / 2.0, 20, 4)))
    for xc in range(ax0 + 4, ax1 - 2, 6):
        L.decor("serre_vitre", xc, roof(xc) + 6, alpha=0.7)
    for k, xc in enumerate(range(ax0 + 22, ax1 - 20, 26)):
        L.decor("serre_rai", xc, roof(xc), alpha=0.85, flip=k % 2 == 1)
    for cx, name in ((ax0 + 92, "horloger_rouage_grand"), (ax0 + 104, "horloger_rouage_moyen"), (ax0 + 112, "horloger_rouage_petit")):
        L.decor(name, cx, roof(cx) + 3, alpha=0.9)
    z.x = ax1 + 2
    # More footholds on every storey, between its planters (the roof keeps its own: none in a solid).
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], "root_branch")
    return boss, boss_at


def A_places(T, points, w=3):
    """Places to stand on (the winding keys): (id, x, surface row) -> {id, rect} in pixels."""
    return [{"id": pid, "rect": [(x - w / 2.0) * T, (y - 1) * T, w * T, T]} for pid, x, y in points]


# ------------------------------------------------------------------ the trial arena (run alone)
def trial(write=True):
    """data/raids/essais/jardinier: a branch of one zone, its lair (zone 1). Returns {relative path: text}."""
    import raid_asterion as A
    A.THEMES["jardinier"] = SERRE
    spec = A.Spec("jardinier", "Serre d'Avant", "Serre d'Avant", "jardinier", "Le Jardinier", 0,
                  [(1, "Arène d'essai du Jardinier", "The Gardener's trial arena", "GIGABOSS · Le Jardinier", 0, 0,
                    "La serre du Jardinier : son combat seul, pour les tests et les joueurs simulés", "")],
                  [("jardinier", 1, "Vaincre le Jardinier", "Defeat the Gardener", False, "gigaboss", "")], [], {})
    spec.id = "essai_jardinier"
    out = {}
    saved = A.RAID_DIR, A.write_json
    A.RAID_DIR = os.path.join(A.ROOT, "data", "raids", "essais")
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, A.ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        lv = lair(A, spec, 1)
    finally:
        A.RAID_DIR, A.write_json = saved
    lv_name = A.tr("L'Horloger · Serre d'Avant · Arène d'essai du Jardinier", "The Clockmaker · Serre d'Avant · The Gardener's trial arena")
    lv["name"] = lv_name
    lv["metadata"]["generator"] = "tools/levelgen/raid_jardinier.py"
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": "jardinier", "name": A.tr("ESSAI · SERRE D'AVANT", "TRIAL · SERRE D'AVANT"),
           "gigaboss": "Le Jardinier", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_jardinier.py: the trial arena of the Gardener (its lair alone), until the raid "
                      "« L'Horloger » welcomes it in its own Serre d'Avant. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · Le Jardinier", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": A.tr("La serre du Jardinier : son combat seul, pour les tests et les joueurs simulés",
                                     "The Gardener's greenhouse: its fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": "jardinier", "index": 0, "zone": 1, "label": "Vaincre le Jardinier", "optional": False,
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
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_jardinier.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])


if __name__ == "__main__":
    main()
