#!/usr/bin/env python3
"""LE PÈLERIN, gardien des Ruines d'Aethra: its arena and the rules of its fight (raid 2 « L'Horloger », docs/HORLOGER.md
« Les Ruines d'Aethra et leur gardien, le Pèlerin »). A gigaboss for eight players, its routine "pelerin"
(game/raid/PelerinRoutine.cpp), its tactic for the simulated players (game/raid/bots/TacticPelerin.cpp).

`fight(A, z, th, objective)` draws, from z.x of a zone of the raid module `A` (its Zone, tr and T), the arena of the format
of the raid's lairs (metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* a broken colonnade open to the sky (the owner's validated board, HORLOGER_REVISION 3): its three storeys at their rows
  carried by its columns, its cut arch and two floating islets (footholds of broken bridges between them), the great hand
  of its sky turning backward (H17: one may ride it), its hidden health orbs revealed at each phase;
* its blows played backward (its definition's « frappe_envers »: the mark of the impact first, then the blow);
* « Aiguilles du retour » (`needles`): the hands of its halo fly out along dotted lines, hang at their end, then come back
  to it along the same line; from phase 2 a second ring « à rebours » comes in from its ends first; phase 3 a wheel of 24;
* « Le renvoi » (`renvoi`): a hanging hand struck before it comes back flies back to him harmlessly (it hurts him); enough
  of one volley sent back and he is « désaccordé »: stunned, his damage taken doubled, and his next annulation broken;
* « Colonnes » (`columns`): a spot under some players, then a column of the ruins rises there (a blow), its top a platform
  for a while, then it falls (its stones lying there);
* « L'annulation » (`annul`, from phase 2): announced by its dial whose hands run backward and by each player's place
  `back` s before: when it strikes, every player in play goes back there, and its fallen columns stand again. Never
  health: what anyone took stays taken (the shared health and its reports never move back);
* « Pierres en orbite » (`orbit`, from phase 2): stones of the ruins circling it, turning the other way now and then.

`lair(A, spec, n, low=None, objective=...)` writes a whole zone (the antechamber and fight()). Run alone, it writes its
trial arena (data/raids/essais/pelerin: branch.json and zone_1.json, one zone, its lair): the administrators' test
(`--raid-test pelerin:1`), the simulated players' measure (COSMIC_GOAT_PARTS=pelerin) and its sheet read it. `--check`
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
# Rows of its storeys (tiles over the floor): the broken bridges of the temple.
STOREYS = (6, 12, 18)
# Its colonnade (HORLOGER_REVISION 3, the owner's board « la colonnade brisée », its tiles from the west wall, 76 to the
# east one): its columns (x0, x1, the storey of their top, the ledge they carry or None), its cut arch (x0, x1, its top and
# bottom storeys: its pier, its lintel, its haunch) and its two floating islets of the third storey.
COLUMNS = [(7.5, 9.5, 6, (6, 11)), (17, 19, 12, (15.5, 20.5)), (27, 29, 6, None), (44, 46, 12, None), (54, 56, 12, (52.5, 57.5)),
           (66.5, 68.5, 6, (65, 70))]
ARCH = [(32, 34, 18, 0), (34, 41, 18, 15), (34, 35.6, 15, 12)]
ISLETS = [(20, 25), (58, 64)]
TRIAL_DIR = os.path.join("data", "raids", "essais", "pelerin")
TRIAL_REVISION = 2  # 2: its arena of the owner's board (HORLOGER_REVISION 3)
RUINS = dict(planet="aethra", ground="ruin_stone", alt="sanctum_stone", ledge="ruin_bridge", crumble="ruins", cross="vertebrae", sea=None,
             glow="#c9a8ff", style="souls", hazard=("Remontée des gravats", "Rising rubble"), advice=("montez", "climb"),
             alarm=("Les gravats remontent !", "The rubble rises!"),
             small="burrower", mid="sporeflower", flyer="photophore", flyer2="eclat_stellaire", heavy="archon_catacombs", guardian="nyxara",
             deco_small=["rock_small", "bones_ancient", "crystal_cluster"], deco_tall=["ruin_pillar", "ruin_arch", "ruin_pillar_broken", "statue_head"],
             dust="abyss_motes")


def rules(A, boss, objective, ax0, ax1):
    """metadata.raid.gigaboss of its lair (pixels): what its routine and the raid's rules read."""
    T, tr = A.T, A.tr
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/pelerin.json) × hpScale in the raid, × the seats (hpPerPlayer).
        "hpScale": 0.3,
        "boss": boss, "name": "Le Pèlerin", "objective": objective, "routine": "pelerin",
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # No carapace: « désaccordé » (its renvoi) is its opening: stunned `exposed` s, its damage taken × exposedMult.
        "carapace": [9, 9], "vents": [], "exposed": 9.0, "exposedMult": 2.0,
        # « Aiguilles du retour »: every `periods` s (by phase) `out` hands fly out from him (evenly round him, turned a little
        # each volley), each along its line (`range` px, or a wall) at `speed`, announced `warn` s (dotted lines, the ring at
        # their end); they hang `hang` s at their end (each an enemy: its weak point, `weakEnemy`), then come back to where he
        # threw them along the
        # same line. From phase 2, `inward` more come « à rebours »: they appear at their end first (between the others), hang
        # there (struck, sent back too), then fly in to him. Whoever a flying hand meets is hurt (`damage`).
        "needles": {"name": tr("Aiguille du retour", "Returning hand"), "periods": [13.0, 13.0, 12.0], "out": [12, 12, 24], "inward": [0, 12, 0],
                    "warn": 1.4, "speed": 560.0, "range": 720.0, "hang": [3.5, 3.2, 3.0], "size": 26.0, "damage": 1.0, "first": 5.0},
        # « Le renvoi »: a hanging hand struck flies back to him along its line, harmless to the players: it takes `weakShare`
        # of his health; `need` of one volley sent back (by phase, for 8 players: fewer in play, fewer needed) and he is
        # « désaccordé » (the rules' exposed), and his next annulation breaks.
        "renvoi": {"name": tr("Renvoi", "Sent back"), "need": [3, 4, 5], "stagger": 2.5},
        # « Colonnes »: under `count` players (by phase) a spot announced `warn` s, then a column rises there (`height` px,
        # `width` px: a blow), its top a platform `stay` s, then it falls; fallen, it stands again when he annuls.
        "columns": {"name": tr("Colonne du retour", "Column of the return"), "periods": [10.0, 9.5, 9.0], "count": [2, 3, 4], "warn": 1.6,
                    "height": 112.0, "width": 64.0, "stay": 8.0, "damage": 1.0, "first": 8.0},
        # « L'annulation » (from phase `from`): every `periods` s, announced `warn` s (its dial running backward, each player's
        # place `back` s before): every player in play goes back there (a place in a wall: they stay), its fallen columns
        # stand again. Never health.
        "annul": {"name": tr("L'annulation", "The cancellation"), "from": 2, "periods": [0.0, 24.0, 19.0], "warn": 4.0, "back": 3.0,
                  "first": 9.0},
        # « Pierres en orbite » (by phase: none, then `count`): round him at `radius` px, `speed` degrees a second, turning the
        # other way every `flip` s; a stone hurts whoever it meets (`damage`).
        "orbit": {"name": tr("Pierre en orbite", "Orbiting stone"), "count": [0, 3, 5], "radius": 230.0, "speed": [0.0, 55.0, 75.0],
                  "flip": 8.0, "size": 40.0, "damage": 1.0},
        # Its weak points: its hanging hands (`weakEnemy`, far from him: no spot on him, its sheet names them), each sent back
        # taking `weakShare` of his health; on him, its halo of clock hands (its part « auréole », × 2).
        "weakSpots": [], "weakEnemy": "pelerin_aiguille", "weakShare": 0.004,
        "left": left, "right": right, "floor": floor, "reportEvery": 10.0,
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/pelerin_fx.json",  # its fight's textures (boss_o_pelerin.py: never a flat shape)
        "fallText": tr("Les Ruines d'Aethra se taisent : les pierres restent où elles tombent.", "The Ruins of Aethra fall silent: the stones stay where they fall."),
        "goneText": tr("Le Pèlerin est reparti", "The Pilgrim has left"),
        "summary": tr("Frappez ses aiguilles suspendues pour les lui renvoyer, quittez la ligne de celles qui reviennent et la marque de ses coups ; "
                      "son cadran tourne à l'envers : soyez, 3 s avant, là où vous voulez revenir.",
                      "Strike its hanging hands to send them back, leave the line of those coming back and the mark of its blows; its dial "
                      "runs backward: be, 3 s before, where you want to come back to."),
    }


MUSIC = "music/nyxara_boss.ogg"  # Aethra's night
SIGN = ("Le Pèlerin, gardien des Ruines d'Aethra. Frappez ses aiguilles suspendues pour les lui renvoyer ; quand son cadran tourne à "
        "l'envers, chacun revient où il était 3 s plus tôt.",
        "The Pilgrim, keeper of the Ruins of Aethra. Strike its hanging hands to send them back; when its dial runs backward, everyone "
        "goes back to where they were 3 s earlier.")


def lair(A, spec, n, low=None, objective="pelerin", music=MUSIC):
    """The lair zone `n` of `spec` (A: the raid's module: Zone, tr, T): the antechamber, its arena, its fight."""
    T, tr = A.T, A.tr
    F = FLOOR
    z = A.Zone(spec, n, "Le temple du Pèlerin, assez grand pour huit joueurs : ses aiguilles reviennent vers lui, ses coups se jouent à "
                        "l'envers, ses colonnes se relèvent et son cadran ramène chacun où il était.",
               "The Pilgrim's temple, big enough for eight players: its hands come back to it, its blows are played backward, its columns "
               "rise again and its dial takes everyone back to where they were.", height=H8)
    L, th = z.L, spec.theme
    L.data["bossMusic"] = music
    z.west(low=low, y=F, start=low is None)
    x0 = z.flat(28)
    L.sign(x0 + 6, F, tr(*SIGN))
    L.light(x0 + 14, F - 6, "#d6a8ff", 140, flicker=0.3)
    L.decor(th["deco_tall"][0], x0 + 2, F)
    L.emitter(x0 + 14, F - 16, x0 + 28, F, th["dust"], 2.5)
    fight(A, z, th, objective, music)
    return z.save()


def fight(A, z, th, objective="pelerin", music=MUSIC):
    """The Pilgrim's arena from z.x (its broken colonnade open to the sky, its ledges on its columns and its cut arch, its two
    islets, its great hand in the sky, its hidden health orbs) and its fight (the boss, its combat, the objective `objective` when it falls, its phases'
    events, metadata.raid.arena and .gigaboss): the trial arena's lair and the Ruines d'Aethra's arena
    (tools/levelgen/raid_horloger.py) alike. Returns (the boss's object id, its place in pixels)."""
    T, tr = A.T, A.tr
    F = FLOOR
    L = z.L
    L.data.setdefault("bossMusic", music)
    dx = z.x
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    bx = HA.stretch(ax0, 0, 76)  # the board's colonnade: 76 of its tiles wall to wall
    # A ruin open to the sky (no vault): its broken walls of the sanctuary's stone, the floor of the ruins.
    z.slab(dx, 14, dx + 2, F - 12, "sanctum_stone")  # its wall over the way in
    z.rock(dx, F, ax1 + 2, "ruin_stone")
    z.slab(ax1, 14, ax1 + 2, F, "sanctum_stone")      # the far wall
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.25)
    # Its storeys are carried by its columns, its cut arch and its islets, at the same rows as before (the board's):
    # columns under the ledges of the first two storeys, a broken one and a stump, the arch whose top is the third storey.
    # The stones stand behind the fight (no collision: the Pilgrim walks the whole floor as before); one stands on their
    # tops, ledges of the ruins.
    for b0, b1, up, ledge in COLUMNS:
        L.solid(bx(b0), F - up, bx(b1), F, "sanctum_stone", layer="bg_decor", collision=False)
        a, b = ledge or (b0, b1)
        L.oneway(bx(a), bx(b), F - up, "ruin_bridge" if ledge else "sanctum_ledge")
    for x0, x1, top, bottom in ARCH:
        L.solid(bx(x0), F - top, bx(x1), F - bottom, "sanctum_stone", layer="bg_decor", collision=False)
    L.oneway(bx(ARCH[0][0]), bx(ARCH[1][1]), F - ARCH[0][2], "sanctum_ledge")
    # Its two islets floating at the third storey (a floating rock under each).
    for b0, b1 in ISLETS:
        L.oneway(bx(b0), bx(b1), F - 18, "sanctum_ledge")
        L.decor("floating_rock", (bx(b0) + bx(b1)) / 2.0, F - 15.5, scale=1.6, alpha=0.95)
    # The great hand of its sky turns backward (one may ride it, H17), high over the columns.
    hx, hy = bx(17), HA.row(10)
    L.clock_hand(hx, hy, length_tiles=14, back_tiles=2, speed=-8, angle=270, ticks=12, max_slope=40, world="ruines")
    L.light(hx, hy, "#ffd27a", 110, flicker=0.1)
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 50, F - 14), (2, ax1 - 50, F - 14), (2, ax0 + 100, F - 20), (3, ax0 + 30, F - 20), (3, ax1 - 30, F - 20),
                       (3, ax0 + 74, F - 14), (3, ax1 - 74, F - 14)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("pelerin", bx(49.5), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(49.5) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=music)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph, text, name in ((2, ("L'usure : un second anneau d'aiguilles revient à rebours, et son cadran annule vos derniers pas !",
                                "The wearing: a second ring of hands comes back backward, and its dial cancels your last steps!"), ("L'usure", "The wearing")),
                           (3, ("Le commencement : une roue de vingt-quatre aiguilles ; renvoyez-les-lui ensemble !",
                                "The beginning: a wheel of twenty-four hands; send them back to it together!"),
                            ("Le commencement", "The beginning"))):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                    {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr(*name))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Le Pèlerin est vaincu : les Ruines d'Aethra se taisent.",
                                                                          "The Pilgrim is defeated: the Ruins of Aethra fall silent."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5,
            name=tr("Le Pèlerin vaincu", "The Pilgrim defeated"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(A, boss, objective, ax0, ax1)
    # The ruins: silhouettes of columns against the sky, stones and bones along the floor, mauve dust and motes in the air.
    for k, px in enumerate(range(ax0 + 12, ax1 - 6, 23)):
        L.decor(("ruin_pillar", "ruin_pillar_broken")[k % 2], px, F - 1, scale=2.2, alpha=0.45, tint="#b9a2e8")
    for px in range(ax0 + 20, ax1 - 10, 36):
        L.decor(th["deco_small"][(px // 36) % len(th["deco_small"])], px, F, alpha=0.9)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, th["dust"], 2.0)
    L.emitter(ax0 + 10, 30, ax1 - 10, F, "rune_glow", 0.8)
    # The board's sundial in the east sky, facing the great hand: its shadow turns backward (atlas horloger_decor).
    L.decor("ruines_cadran_solaire", bx(60), HA.row(6), scale=2.5, alpha=0.9)
    L.decor("ruines_cadran_solaire", bx(36), HA.row(4), scale=1.4, alpha=0.6, flip=True)
    z.x = ax1 + 2
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], "ruin_bridge")
    return boss, boss_at


# ------------------------------------------------------------------ the trial arena (run alone)
def trial(write=True):
    """data/raids/essais/pelerin: a branch of one zone, its lair (zone 1). Returns {relative path: text}."""
    import raid_asterion as A
    A.THEMES["pelerin"] = RUINS
    spec = A.Spec("pelerin", "Ruines d'Aethra", "Ruines d'Aethra", "pelerin", "Le Pèlerin", 0,
                  [(1, "Arène d'essai du Pèlerin", "The Pilgrim's trial arena", "GIGABOSS · Le Pèlerin", 0, 0,
                    "Le temple du Pèlerin : son combat seul, pour les tests et les joueurs simulés", "")],
                  [("pelerin", 1, "Vaincre le Pèlerin", "Defeat the Pilgrim", False, "gigaboss", "")], [], {})
    spec.id = "essai_pelerin"
    out = {}
    saved = A.RAID_DIR, A.write_json
    A.RAID_DIR = os.path.join(A.ROOT, "data", "raids", "essais")
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, A.ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        lv = lair(A, spec, 1)
    finally:
        A.RAID_DIR, A.write_json = saved
    lv["name"] = A.tr("L'Horloger · Ruines d'Aethra · Arène d'essai du Pèlerin", "The Clockmaker · Ruins of Aethra · The Pilgrim's trial arena")
    lv["metadata"]["generator"] = "tools/levelgen/raid_pelerin.py"
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": "pelerin", "name": A.tr("ESSAI · RUINES D'AETHRA", "TRIAL · RUINS OF AETHRA"),
           "gigaboss": "Le Pèlerin", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_pelerin.py: the trial arena of the Pilgrim (its lair alone), next to its "
                      "arena in the Ruines d'Aethra. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · Le Pèlerin", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": A.tr("Le temple du Pèlerin : son combat seul, pour les tests et les joueurs simulés",
                                     "The Pilgrim's temple: its fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": "pelerin", "index": 0, "zone": 1, "label": "Vaincre le Pèlerin", "optional": False,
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
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_pelerin.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])


if __name__ == "__main__":
    main()
