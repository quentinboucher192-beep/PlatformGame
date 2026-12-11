#!/usr/bin/env python3
"""LE BIBLIOTHÉCAIRE, gardien des Archives Figées: its arena and the rules of its fight (raid 2 « L'Horloger »,
docs/HORLOGER.md « Les Archives Figées et leur gardien, le Bibliothécaire »). A gigaboss for eight players, its routine
"bibliothecaire" (game/raid/BibliothecaireRoutine.cpp), its tactic for the simulated players
(game/raid/bots/TacticBibliothecaire.cpp).

`fight(A, z, th, objective)` draws, from z.x of a zone of the raid module `A` (its Zone, tr and T), the arena of the format
of the raid's lairs (metadata.raid.arena: 200 tiles wide, its floor at row 62) and the fight (metadata.raid.gigaboss):

* a high nave of shelves (the owner's validated board, HORLOGER_REVISION 3): its two storeys at their rows are mezzanines
  along its walls with rolling ladders, the middle of the nave open, under a suspended second (H16) over it all: time
  freezes (`second`: frozen 5 s) and runs again (11 s) in turn — frozen, the Librarian, its pages and every shot stand still,
  only the players move (a frozen shot is a step);
* « Pages-lames » (`pages`): before each freeze, its book throws two staircases of page-blades (one on each of its sides) that
  reach their places as time freezes and hang there, steps up to its head; its head, armoured while time runs, is its weak
  point while it is frozen (`head`);
* its six arms (`arms`): each carries its own rule (gravity, speed, platforms, projectiles, enemies, memory), active from its
  phase; each breaks once it took its share of its health (struck by part), and its rule then turns against it (`rules`).

`lair(A, spec, n, low=None, objective=...)` writes a whole zone (the antechamber and fight()). Run alone, it writes its
trial arena (data/raids/essais/bibliothecaire: branch.json and zone_1.json, one zone, its lair): the administrators' test
(`--raid-test bibliothecaire:1`), the simulated players' measure (COSMIC_GOAT_PARTS=bibliothecaire) and its sheet read it.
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
# Rows of its shelves (tiles over the floor): low, its head is reached by its pages only (or its arms' rules).
STOREYS = (5, 10)
TRIAL_DIR = os.path.join("data", "raids", "essais", "bibliothecaire")
TRIAL_REVISION = 2  # 2: its arena of the owner's board (HORLOGER_REVISION 3)
FROZEN, RUNNING = 5.0, 11.0  # the arena's suspended second (s)
HEAD_FROZEN = 3.0            # the blows on its head while time is frozen (× ; × 0,25 while it runs)
ARCHIVES = dict(planet="noyau", ground="ancient_metal", alt="crystal", ledge="tech_ledge", crumble="ruins", cross="pistons", sea=None,
                glow="#c9d4ff", style="abyss", hazard=("Marée d'encre", "Ink tide"), advice=("montez", "climb"),
                alarm=("L'encre déborde !", "The ink spills over!"),
                small="gloop_dormeur", mid="frost_bloom", flyer="eclat_stellaire", flyer2="frost_wisp", heavy="aurorax", guardian="astrarque",
                deco_small=["crystal_cluster", "holo_glyph", "pipe_broken"], deco_tall=["tech_panel", "ruin_pillar", "statue_head"],
                dust="abyss_motes")

# Its arms (the parts of its sheets, tools/assetgen/characters/boss_o_bibliothecaire.py) and the rules they carry, in the order
# they come (`from`: the phase from which the rule is on; broken before, it turns against it from that phase).
ARMS = [
    ("bras montre", "vitesse", 1, ("Vitesse", "Speed")),
    ("bras livre", "plateformes", 1, ("Plateformes", "Platforms")),
    ("bras plume", "memoire", 1, ("Mémoire", "Memory")),
    ("bras tampon", "gravite", 2, ("Gravité", "Gravity")),
    ("bras coupe-papier", "ennemis", 2, ("Ennemis", "Enemies")),
    ("bras loupe", "projectiles", 3, ("Projectiles", "Projectiles")),
]


def rules(A, boss, objective, ax0, ax1, second):
    """metadata.raid.gigaboss of its lair (pixels): what its routine and the raid's rules read."""
    T, tr = A.T, A.tr
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/bibliothecaire.json) × hpScale in the raid, × the seats (hpPerPlayer).
        "hpScale": 0.27,
        "boss": boss, "name": "Le Bibliothécaire", "objective": objective, "routine": "bibliothecaire",
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.25, "pressurePerPlayer": 0.06,
        # No carapace: its frozen time is its defence (phases [9, 9): never). What its sheet says of its weak point (« À nu »): its
        # head, bare while time is frozen, × its head's frozen multiplier (no exposure of the gigaboss ever comes without a carapace).
        "carapace": [9, 9], "vents": [], "exposed": FROZEN, "exposedMult": HEAD_FROZEN,
        # The suspended second over its arena (its object): the routine reads when time freezes and runs again.
        "second": second, "warn": 3.0, "time": {"frozen": FROZEN, "running": RUNNING},
        # « Pages-lames »: `lead` s before each freeze its book throws `steps` page-blades on each of its sides, each reaching its
        # place as time freezes: a staircase from `first` px over the floor, `rise` px higher and `run` px nearer its head each,
        # the last `near` px from its middle. Flying, they cut (`damage`); frozen, they are steps.
        "pages": {"name": tr("Pages-lames", "Page-blades"), "lead": 1.2, "steps": 8, "first": 70.0, "rise": 56.0, "run": 40.0, "near": 96.0,
                  "radius": 12.0, "damage": 1.0},
        # Its head: armoured while time runs (× running), its weak point while it is frozen (× frozen).
        "head": {"part": "tête", "running": 0.25, "frozen": HEAD_FROZEN},
        # Its arms: each breaks once it took `share` of its health (× the seats like its health); its rule then turns against it.
        "arms": {"share": 0.08, "list": [{"part": part, "rule": rule, "from": ph, "name": tr(*name)} for part, rule, ph, name in ARMS]},
        # Vitesse: after each thaw, its tempo × fast (intact) or × slow (broken) for `seconds`.
        "tempo": {"fast": 1.35, "slow": 0.6, "seconds": 4.0},
        # Mémoire: as time freezes its quill writes where each player stands; at the thaw its ink falls there (intact) or on itself
        # (broken: `back` of its health per mark).
        "ink": {"width": 110.0, "height": 96.0, "damage": 1.0, "back": 0.006},
        # Gravité: `warn` s before the thaw its stamp marks the floor under each player on it, and crushes there at the thaw (intact);
        # broken, while time is frozen a column beside it lifts the players toward its head (`lift` px/s).
        "stamp": {"warn": 1.5, "width": 120.0, "height": 110.0, "damage": 1.5},
        "lift": {"width": 84.0, "speed": 150.0, "near": 150.0},
        # Ennemis: at each thaw its paper-knife cuts out shards of star (intact, `count` by phase, never more than `max`).
        "minions": {"enemy": "eclat_stellaire", "count": [2, 2, 3], "max": 4},
        # Projectiles: as time freezes a shard of star hangs over each player and falls at the thaw (intact); broken, the players hit it
        # `double` times as hard for the tempo's `seconds` after the thaw.
        "shots": {"double": 2.0, "over": 150.0, "speed": 300.0, "radius": 9.0, "damage": 1.0},
        "left": left, "right": right, "floor": floor, "reportEvery": 10.0,
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/bibliothecaire_fx.json",  # its fight's textures (boss_o_bibliothecaire.py: never a flat shape)
        "fallText": tr("Les Archives Figées se remettent à tourner leurs pages.", "The Frozen Archives start turning their pages again."),
        "goneText": tr("Les registres sont refermés", "The registers are closed"),
        "summary": tr("Pendant le temps figé, montez sur ses pages jusqu'à sa tête ; brisez ses bras un à un pour retourner leurs règles contre lui.",
                      "While time is frozen, climb its pages up to its head; break its arms one by one to turn their rules against it."),
    }


MUSIC = "music/liche_boss.ogg"
SIGN = ("Le Bibliothécaire, gardien des Archives Figées. Quand le temps se fige, montez sur ses pages jusqu'à sa tête ; brisez ses bras.",
        "The Librarian, keeper of the Frozen Archives. When time freezes, climb its pages up to its head; break its arms.")


def lair(A, spec, n, low=None, objective="bibliothecaire", music=MUSIC):
    """The lair zone `n` of `spec` (A: the raid's module: Zone, tr, T): the antechamber, its arena, its fight."""
    tr = A.tr
    F = FLOOR
    z = A.Zone(spec, n, "La salle de lecture du Bibliothécaire, assez grande pour huit joueurs : le temps s'y fige et repart, ses "
                        "pages-lames restent suspendues en marches, ses six bras portent chacun sa règle.",
               "The Librarian's reading room, big enough for eight players: time freezes and runs again there, its page-blades hang as "
               "steps, each of its six arms carries its own rule.", height=H8)
    L, th = z.L, spec.theme
    L.data["bossMusic"] = music
    z.west(low=low, y=F, start=low is None)
    x0 = z.flat(28)
    L.sign(x0 + 6, F, tr(*SIGN))
    L.light(x0 + 14, F - 6, "#f4e8c8", 140, flicker=0.3)
    L.decor(th["deco_tall"][0], x0 + 2, F)
    L.emitter(x0 + 14, F - 16, x0 + 28, F, th["dust"], 2.5)
    fight(A, z, th, objective, music)
    return z.save()


def fight(A, z, th, objective="bibliothecaire", music=MUSIC):
    """The Librarian's arena from z.x (its arch, its vault, its shelves, its suspended second, its hidden health orbs) and its
    fight (the boss, its combat, the objective `objective` when it falls, its phases' events, metadata.raid.arena and .gigaboss):
    the trial arena's lair and the Archives Figées' arena (tools/levelgen/raid_horloger.py) alike.
    Returns (the boss's object id, its place in pixels)."""
    T, tr = A.T, A.tr
    F = FLOOR
    L = z.L
    L.data.setdefault("bossMusic", music)
    dx = z.x
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    bx = HA.stretch(ax0, 3, 69)  # the board's nave: its walls' inner faces at x 3 and 69
    # A high nave of the sanctuary's stone (the board's): its walls, its vault, the floor of the ruins.
    z.slab(dx, 0, dx + 2, F - 12, "sanctum_stone")  # its wall over the way in
    z.rock(dx, F, ax1 + 2, "ruin_stone")
    z.slab(ax1, 0, ax1 + 2, F, "sanctum_stone")      # the far wall
    z.slab(ax0, 0, ax1, 4, "sanctum_stone")          # its vault
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 24, th["glow"], 160, flicker=0.15)
    # Its storeys stay at 992, 912 and 832 px: mezzanines along its shelves, the long ones by the walls (first storey), the
    # short ones inside (second); its rolling ladders from the floor to the mezzanines and up the shelves.
    for b0, b1, up, style in ((3, 15, 5, "tech_ledge"), (14, 23, 10, "sanctum_ledge")):
        L.oneway(bx(b0), bx(b1), F - up, style)
        L.oneway(ax1 - (bx(b1) - ax0), ax1 - (bx(b0) - ax0), F - up, style)
    for x, y0, y1 in ((bx(11), F - 5, F), (bx(18.5), F - 24, F - 10)):
        L.ladder(x, y0, y1)
        L.ladder(ax1 - (x - ax0) - 1, y0, y1)
    # The suspended second over the whole arena: frozen FROZEN s every FROZEN + RUNNING s.
    second = L.suspended_second(ax0, 6, ax1, F, frozen=FROZEN, running=RUNNING, phase=0.0, world="archives")
    orbs = {}
    for ph, ox, oy in ((2, ax0 + 50, F - 14), (2, ax1 - 50, F - 14), (2, ax0 + 100, F - 18), (3, ax0 + 14, F - 9), (3, ax1 - 14, F - 9),
                       (3, ax0 + 58, F - 14), (3, ax1 - 58, F - 14)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy("bibliothecaire", bx(36), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(36) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=music)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph, text, name in ((2, ("Les feuillets : son tampon et son coupe-papier entrent en jeu !",
                                "The leaves: its stamp and its paper-knife come into play!"), ("Les feuillets", "The leaves")),
                           (3, ("L'index : sa loupe entre en jeu, ses six règles tour à tour !",
                                "The index: its magnifier comes into play, its six rules in turn!"),
                            ("L'index", "The index"))):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.8 + 0.2 * (ph - 2)}},
                                    {"type": "hint", "params": {"text": tr(*text), "duration": 3.5}}],
                params={"phase": ph}, name=tr(*name))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("Le Bibliothécaire est vaincu : les Archives Figées se remettent à tourner leurs pages.",
                                                                          "The Librarian is defeated: the Frozen Archives start turning their pages again."), "duration": 4}},
                                   {"type": "shake", "params": {"amount": 0.6}}], delay=1.5,
            name=tr("Le Bibliothécaire vaincu", "The Librarian defeated"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(A, boss, objective, ax0, ax1, second)
    # The nave: panels and columns along the floor, golden dust and pale motes in the air.
    for px in range(ax0 + 20, ax1 - 10, 36):
        L.decor(th["deco_small"][(px // 36) % len(th["deco_small"])], px, F, alpha=0.9)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, th["dust"], 2.0)
    L.emitter(ax0 + 30, 8, ax1 - 30, F - 10, "fireflies", 1.0)
    # The board's nave (atlas horloger_decor): its bookcases behind the mezzanines up to the vault, its rose window turning over
    # the Librarian, two pointed windows each side, pages frozen in flight, ink spilt on the floor.
    for k, px in enumerate(range(4, bx(23) - ax0 - 2, 6)):
        for base in (F, F - 15):
            L.decor("archives_rayonnage", ax0 + px, base, scale=1.5, alpha=0.9, flip=k % 2 == 1)
            L.decor("archives_rayonnage", ax1 - px, base, scale=1.5, alpha=0.9, flip=k % 2 == 0)
    L.decor("archives_rosace", ax0 + ARENA_W // 2, 14, scale=2.5, alpha=0.95)
    for px in (74, 86):
        L.decor("archives_vitrail", ax0 + px, 26, scale=2.0, alpha=0.9)
        L.decor("archives_vitrail", ax1 - px, 26, scale=2.0, alpha=0.9)
    for k, (px, py) in enumerate(((70, 34), (82, 24), (96, 40), (108, 30), (120, 22), (130, 38), (90, 46), (114, 48))):
        L.decor("archives_page", ax0 + px, py, scale=1.5, alpha=0.95, sway=0.5, rotation=(k * 37) % 60 - 30)
    for px in (88, 114):
        L.decor("archives_encre", ax0 + px, F, scale=1.5, alpha=0.9)
    z.x = ax1 + 2
    # Footholds by the mezzanines only: the middle of the nave stays open (its pages are the way up to its head).
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], "tech_ledge", keep=[(ax0 + 62, F - 14, ax1 - 62, F)])
    return boss, boss_at


# ------------------------------------------------------------------ the trial arena (run alone)
def trial(write=True):
    """data/raids/essais/bibliothecaire: a branch of one zone, its lair (zone 1). Returns {relative path: text}."""
    import raid_asterion as A
    A.THEMES["bibliothecaire"] = ARCHIVES
    spec = A.Spec("bibliothecaire", "Archives Figées", "Archives Figées", "bibliothecaire", "Le Bibliothécaire", 0,
                  [(1, "Arène d'essai du Bibliothécaire", "The Librarian's trial arena", "GIGABOSS · Le Bibliothécaire", 0, 0,
                    "La salle de lecture du Bibliothécaire : son combat seul, pour les tests et les joueurs simulés", "")],
                  [("bibliothecaire", 1, "Vaincre le Bibliothécaire", "Defeat the Librarian", False, "gigaboss", "")], [], {})
    spec.id = "essai_bibliothecaire"
    out = {}
    saved = A.RAID_DIR, A.write_json
    A.RAID_DIR = os.path.join(A.ROOT, "data", "raids", "essais")
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, A.ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        lv = lair(A, spec, 1)
    finally:
        A.RAID_DIR, A.write_json = saved
    lv["name"] = A.tr("L'Horloger · Archives Figées · Arène d'essai du Bibliothécaire", "The Clockmaker · Frozen Archives · The Librarian's trial arena")
    lv["metadata"]["generator"] = "tools/levelgen/raid_bibliothecaire.py"
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": "bibliothecaire", "name": A.tr("ESSAI · ARCHIVES FIGÉES", "TRIAL · FROZEN ARCHIVES"),
           "gigaboss": "Le Bibliothécaire", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_bibliothecaire.py: the trial arena of the Librarian (its lair alone), next to its "
                      "arena in the Archives Figées. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · Le Bibliothécaire", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": A.tr("La salle de lecture du Bibliothécaire : son combat seul, pour les tests et les joueurs simulés",
                                     "The Librarian's reading room: its fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": "bibliothecaire", "index": 0, "zone": 1, "label": "Vaincre le Bibliothécaire", "optional": False,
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
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_bibliothecaire.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])


if __name__ == "__main__":
    main()
