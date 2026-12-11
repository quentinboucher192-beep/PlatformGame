#!/usr/bin/env python3
"""LA MONTÉE VERS L'ATELIER, l'Horloger et L'INNOMMÉ: the end of raid 2 « L'Horloger » (docs/HORLOGER.md « La Montée,
l'Horloger et l'Innommé »). Written by tools/levelgen/raid_horloger.py (its main calls build()), or run alone:

* data/raids/horloger/montee/ — the final route, its branch « horloger_montee » (open once the six guardians fell):
  zone_1.json « La Montée vers l'atelier »: a climb through the movement of the watch, from its bottom plate to the
  workshop, its six stages each with the law of time of a world (la croissance of the Serre, le ralenti of the Glacier,
  la boucle of the Forge, le retour arrière of the Ruines, le figé of the Archives, l'instabilité of the Cadran), NO
  AMBUSH and no enemy: its way up is terraces and ledges of the watch's frame (the simulated players walk it), its
  mechanisms open the shortcuts and the hidden orbs beside it; armory_lair.json the armory (zone 9 of the game);
  zone_2.json « L'atelier de l'Horloger »: the workshop full of stopped clocks where the Horloger turns round and speaks
  (his three lines of the scenario, then he opens a window: the silhouette behind the six worlds), then the arena of
  l'Innommé (metadata.raid.gigaboss, its routine « innomme »: game/raid/InnommeRoutine.cpp);
* data/raids/horloger_innomme_*.json — the films of the end (the revelation, the apparition, the victory, after the
  credits: ui/screens/HorlogerFilm), drawn with the Horloger's own film drawings, and their thumbnails
  (assets/ui/films/horloger_innomme_*.png, rendered by tools/assetgen/environment/story_stage.py);
* data/raids/essais/innomme/ — its trial arena (one zone: the workshop and the arena): the administrators' test
  (`--raid-test innomme:1`) and the simulated players' measure (COSMIC_GOAT_PARTS=innomme).

    python3 tools/levelgen/raid_montee.py [--check] [--en FILE] [--map FILE.png]

`--check` compares without writing; `--en` writes the English of its texts (python3 tools/i18n/extract.py --merge FILE);
`--map` draws the overview of the Montée (for the reviews only). Never edit the JSON by hand.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import horloger_arenas as HA  # noqa: E402
import raid_asterion as A  # noqa: E402
from levelkit import Level, ROOT, T  # noqa: E402

tr = A.tr
PART, FOLDER = "horloger_montee", "montee"
TRIAL_DIR = os.path.join("data", "raids", "essais", "innomme")
# Raise when the Montée, the workshop or the Innommé's fight change how they play (the relay's GO carries
# « <MONTEE_REVISION>.<HORLOGER_REVISION> »).
MONTEE_REVISION = 2  # 1: the Montée, the workshop and l'Innommé's fight (its seven phases); 2: its arena (the Clockmaker's
# workbench) and its vestiaire of the owner's board (HORLOGER_REVISION 3)
TRIAL_REVISION = 2  # 2: the arena of the board (HORLOGER_REVISION 3)
ARENA_W, FLOOR, H8 = 200, 62, 72
STOREYS = (6, 12, 18, 24)
# The workbench's ledges (HORLOGER_REVISION 3, the owner's board « l'établi de l'Horloger », its tiles from the west wall,
# mirrored on the east): x0, x1, storey, style. Its niches over the first, third and fourth; its mechanisms on the third.
WORKBENCH = [(2, 10, 6, "sanctum_ledge"), (14, 22, 12, "sanctum_ledge"), (26, 32, 18, "tech_ledge"), (3, 11, 24, "sanctum_ledge")]
H1 = 150          # the Montée's height (rows)
OBJECTIVE = "montee_innomme"
BOSS = "innomme"
MUSIC = "music/noyau_boss.ogg"
# The watch's movement: dark brass and steel, its light of brass.
MONTEE = dict(planet="noyau", ground="ancient_metal", alt="forge_metal", ledge="chain_grate", crumble="ruins", cross="pistons",
              sea=None, glow="#ffd27a", style="plasma", hazard=("Effacement", "Erasure"), advice=("bougez", "move"),
              alarm=("Une seconde s'efface !", "A second is erased!"),
              small="glowmite", mid="stalker", flyer="sentinel", flyer2="etincelle", heavy="bulwark", guardian="eclat_de_roche",
              deco_small=["crystal_cluster", "rock_small", "pipe_broken"], deco_tall=["crystal_big", "tech_panel", "ruin_pillar"],
              dust="fireflies")
# The six laws of the Montée, in the order of the hours (their world's mechanisms: tools/levelgen/levelkit.py H1-H18).
LAWS = [
    ("serre", ("La croissance", "Growth"),
     ("La croissance : les lianes de la Serre d'Avant ont grimpé jusqu'ici. Elles poussent et fanent ; les bourgeons s'ouvrent sous vos pieds.",
      "Growth: the vines of the Greenhouse of Before have climbed up here. They grow and wither; the buds open under your feet.")),
    ("glacier", ("Le ralenti", "Slow motion"),
     ("Le ralenti : le froid du Glacier de Demain retient le temps. Les flocons tombent assez lentement pour qu'on marche dessus.",
      "Slow motion: the cold of the Glacier of Tomorrow holds time back. The snowflakes fall slowly enough to walk on.")),
    ("forge", ("La boucle", "The loop"),
     ("La boucle : l'échappement de la Forge recommence la même marche. L'escalier monte d'un cran à chaque seconde.",
      "The loop: the Forge's escapement starts the same step over. The staircase rises a notch every second.")),
    ("ruines", ("Le retour arrière", "Rewind"),
     ("Le retour arrière : les pierres des Ruines d'Aethra remontent à leur place. Le pont se reconstruit sous vos pas.",
      "Rewind: the stones of the Ruins of Aethra rise back to their place. The bridge rebuilds itself under your steps.")),
    ("archives", ("Le figé", "The frozen second"),
     ("Le figé : une seconde des Archives reste suspendue. Pendant qu'elle dure, les pages tiennent en l'air.",
      "The frozen second: a second of the Archives hangs still. While it lasts, the pages stay up in the air.")),
    ("cadran", ("L'instabilité", "Instability"),
     ("L'instabilité : l'aiguille du Cadran tourne sans régularité. Montez dessus quand elle passe.",
      "Instability: the Dial's hand turns without regularity. Get on it as it passes.")),
]
# The Horloger's lines when the players enter his workshop (the scenario, docs/HORLOGER.md): (delay s, FR, EN, duration).
LINES = [
    (0.5, "Vous avez donc réussi à remonter jusqu'ici…", "So you managed to climb all the way up here…", 4.0),
    (5.0, "Vous avez détruit mes six Gardiens.", "You destroyed my six Guardians.", 3.5),
    (10.5, "Alors vous ne comprenez toujours pas ce que vous avez libéré.", "Then you still do not understand what you have set free.", 5.0),
]
SPEAKER = ("L'Horloger", "The Clockmaker")
WINDOW = ("L'Horloger ouvre une fenêtre dans le cadran : derrière les six mondes, une silhouette attend. Elle sort du dôme.",
          "The Clockmaker opens a window in the dial: behind the six worlds, a silhouette waits. It comes out of the dome.")
SIGN = ("L'Innommé : une phase par monde, dans l'ordre où vous les avez réparés, puis il efface les secondes. Ses fenêtres "
        "s'ouvrent quand le groupe remplit l'objectif de la loi : frappez-le alors.",
        "The Nameless: one phase per world, in the order you repaired them, then it erases the seconds. Its windows open when "
        "the group fulfils the law's objective: strike it then.")


# ------------------------------------------------------------------ the rules of its fight
def rules(boss, objective, ax0, ax1, plates, spots, horloger):
    """metadata.raid.gigaboss of its arena (pixels): what its routine (game/raid/InnommeRoutine.cpp) and the raid's rules read."""
    left, right, floor = ax0 * T, ax1 * T, FLOOR * T
    return {
        # Its definition's health (data/enemies/innomme.json) × hpScale in the raid, × the seats (hpPerPlayer). Its health is
        # shared by every group of the event (« world_boss »): it is pushed back once for all.
        "hpScale": 0.2,
        "boss": boss, "name": "L'Innommé", "objective": objective, "routine": "innomme",
        "hpPerPlayer": 0.55, "weakHpPerPlayer": 0.1, "pressurePerPlayer": 0.05,
        # No carapace of the raid's rules: its routine keeps it out of time (nothing hurts it) except in its windows.
        "carapace": [9, 9], "vents": [],
        # A window: `exposed` s where it takes `exposedMult` × the blows (opened by the law's objective).
        "exposed": 12.0, "exposedMult": 1.0,
        # Each law (its phase): its hazard and its objective (seconds). The order of the laws is the order the worlds were
        # repaired (the server's, given to the game: RaidRun::setWorldOrder); the last phase erases the seconds.
        "law": {"cycle": 30.0, "first": 4.0, "punish": 2.0, "announce": 4.0},
        "serre": {"knots": 3, "enemy": "jardinier_noeud", "bramble": {"every": 3.2, "warn": 1.4, "width": 96.0, "grow": 24.0, "height": 120.0,
                                                                      "damage": 1.0, "name": tr("Ronces de la croissance", "Brambles of growth")}},
        "glacier": {"hourglasses": 3, "enemy": "colosse_givre_sablier", "sync": 4.0,
                    "frost": {"every": 4.0, "warn": 2.2, "radius": 110.0, "slow": 0.5, "damage": 1.0, "name": tr("Givre du ralenti", "Frost of slow motion")}},
        "forge": {"enemy": "forgeron_fourneau_balancier", "spot": [-150.0, -230.0], "pinch": 420.0, "height": 320.0,
                  "echo": {"every": 3.5, "back": 8.0, "warn": 1.2, "width": 200.0, "height": 140.0, "damage": 1.0, "name": tr("Écho de la boucle", "Echo of the loop")}},
        "ruines": {"hold": 2.0, "column": {"every": 3.0, "warn": 1.6, "width": 90.0, "height": 220.0, "damage": 1.0,
                                           "name": tr("Colonne à rebours", "Backward column")}},
        "archives": {"length": 3, "pages": {"every": 5.0, "frozen": 2.0, "count": 5, "width": 80.0, "damage": 1.0, "name": tr("Pages figées", "Frozen pages")}},
        "cadran": {"switch": 15.0},
        "final": {"drain": 6.0, "repair": 22.0, "hands": 2, "every": 11.0, "enemy": "innomme_main",
                  "erase": {"every": 5.0, "warn": 2.0, "width": 260.0, "damage": 1.0, "name": tr("Seconde effacée", "Erased second")}},
        "plates": plates, "spots": spots, "horloger": horloger,
        "left": left, "right": right, "floor": floor, "reportEvery": 10.0,
        "storeys": [floor - k * T for k in (0,) + STOREYS],
        "fx": "animations/innomme_fx.json",  # its fight's textures (boss_o_innomme.py: never a flat shape)
        "fallText": tr("L'Innommé est repoussé derrière la montre : les six mondes battent de nouveau leur seconde.",
                       "The Nameless is pushed back behind the watch: the six worlds beat their second again."),
        "goneText": tr("L'Innommé est repoussé", "The Nameless has been pushed back"),
        "summary": tr("Chaque phase prend la loi d'un monde : remplissez son objectif pour ouvrir une fenêtre, puis frappez. À la fin, il "
                      "efface les secondes : protégez les quatre mécanismes que l'Horloger retient.",
                      "Each phase takes the law of a world: fulfil its objective to open a window, then strike. At the end it erases the "
                      "seconds: protect the four mechanisms the Clockmaker holds."),
    }


def plate(x0, row, w=6):
    """A plate standing on the surface of row `row` (tiles): the rectangle over it (pixels)."""
    return [x0 * T, (row - 2) * T, w * T, 2 * T]


# ------------------------------------------------------------------ zone 2 (and the trial): the workshop and the arena
def workshop_and_arena(z, objective=OBJECTIVE):
    """From z.x: the workshop of the Horloger (stopped clocks; his lines when the players come in; his window), then the
    arena of l'Innommé and its fight. Returns (the boss's object id, its place in pixels)."""
    L, th = z.L, z.th
    F = FLOOR
    L.data["bossMusic"] = MUSIC
    # The workshop: a long room under a low ceiling, its back wall of stopped clocks (gears and hands that do not turn).
    wx0 = z.x
    z.rock(wx0, F, wx0 + 64)
    z.slab(wx0, 30, wx0 + 64, 32)
    for k, (gx, gy, r) in enumerate(((wx0 + 8, 40, 4), (wx0 + 18, 46, 3), (wx0 + 50, 42, 5), (wx0 + 58, 50, 3), (wx0 + 28, 38, 2))):
        L.gear(gx, gy, radius_tiles=r, teeth=8 + 2 * r, speed=0, active=False, solid=False, world="cadran")
    for hx, hy, ang in ((wx0 + 12, 52, 300), (wx0 + 40, 48, 30), (wx0 + 56, 56, 200)):
        L.clock_hand(hx, hy, length_tiles=4, back_tiles=1, speed=0, angle=ang, active=False, world="cadran")
    for lx in range(wx0 + 6, wx0 + 64, 14):
        L.light(lx, 36, "#ffd27a", 120, flicker=0.05)
    # His lines when someone comes in (once: from the arrival in the zone, before his room), then the window and the
    # silhouette (drawn by its routine: display only).
    trig = L.trigger(max(1, wx0 - 28), F - 10, wx0 + 30, F)
    for delay, fr, en, dur in LINES:
        L.event(trig, "enter", [{"type": "dialogue", "params": {"speaker": tr(*SPEAKER), "text": tr(fr, en), "duration": dur}}], delay=delay,
                name=tr("L'Horloger parle", "The Clockmaker speaks"))
    L.event(trig, "enter", [{"type": "hint", "params": {"text": tr(*WINDOW), "duration": 4.5}}, {"type": "shake", "params": {"amount": 0.5}}],
            delay=16.0, name=tr("La fenêtre de l'Horloger", "The Clockmaker's window"))
    L.sign(wx0 + 3, F, tr("L'atelier de l'Horloger : toutes ses horloges sont arrêtées.", "The Clockmaker's workshop: all its clocks have stopped."))
    horloger = [(wx0 + 34) * T, F * T]
    z.x = wx0 + 64
    # The arena.
    dx = z.x
    z.slab(dx, 6, dx + 2, F - 12, "obsidian")  # the arch over the way in
    # Its door: the Horloger is heard and seen first; it opens on the arena once his window is shown (never during his
    # lines: the Innommé wakes only after them).
    gate = L.door(dx + 1, F - 12, h_tiles=12)
    L.event(trig, "enter", [{"type": "open", "target": gate}, {"type": "shake", "params": {"amount": 0.4}}], delay=20.5,
            name=tr("L'atelier s'ouvre sur l'arène", "The workshop opens onto the arena"))
    ax0, ax1 = dx + 2, dx + 2 + ARENA_W
    bx = HA.stretch(ax0, 1.5, 78.5)  # the board's workshop: its walls of obsidian at x 1.5 and 78.5
    # The Clockmaker's workbench (the board's, HORLOGER_REVISION 3): walls of obsidian, its plank of forge metal for a floor.
    z.slab(dx, 0, dx + 2, 6, "obsidian")
    z.rock(dx, F, ax1 + 2, "forge_metal")
    z.slab(ax0, 0, ax1, 4, "obsidian")
    z.slab(ax1, 0, ax1 + 2, F, "obsidian")
    for px in range(ax0 + 10, ax1, 30):
        L.light(px, F - 20, th["glow"], 160, flicker=0.25)
    # Its storeys (the board's, mirrored): niches' ledges by its walls, the mechanisms' ledges by the watch.
    for b0, b1, up, style in WORKBENCH:
        x0, x1 = bx(b0), bx(b1)
        L.oneway(x0, x1, F - up, style)
        L.oneway(ax1 - (x1 - ax0), ax1 - (x0 - ax0), F - up, style)
    # Its plates: the columns of the Ruines (3, held together), the seals of the Archives (6, on the floor: a sequence of
    # them), the mechanisms of the end (4, that the Horloger holds: two on the floor, two on the ledges by the watch).
    mw, mh = bx(11) - 3, bx(29) - 3  # the board's mechanisms (their plates centred there)
    plates = {
        "colonnes": [plate(ax0 + 30, F), plate(ax0 + 64, F), plate(ax1 - 36, F)],
        "sceaux": [plate(ax0 + 14, F), plate(ax0 + 50, F), plate(ax0 + 78, F), plate(ax1 - 84, F), plate(ax1 - 56, F), plate(ax1 - 20, F)],
        "mecanismes": [plate(mw, F), plate(mh, F - 18), plate(ax1 - (mh - ax0) - 6, F - 18), plate(ax1 - (mw - ax0) - 6, F)],
    }
    # Where its law's targets appear (pixels: feet): the knots, the hourglasses (floor and storeys, spread over the arena).
    spots = {
        # Six of each: its routine takes the three nearest to the group (where it stands: never all behind its body).
        "noeuds": [[(ax0 + 24) * T, F * T], [(ax0 + 42) * T, (F - 12) * T], [(ax0 + 84) * T, F * T], [(ax1 - 42) * T, (F - 12) * T],
                   [(ax0 + 160) * T, F * T], [(ax1 - 16) * T, F * T]],
        "sabliers": [[(ax0 + 20) * T, F * T], [(ax0 + 52) * T, F * T], [(ax0 + 84) * T, F * T], [(ax0 + 116) * T, F * T],
                     [(ax0 + 148) * T, F * T], [(ax1 - 20) * T, F * T]],
        "mains": [[(mw + 3) * T, F * T], [(mh + 3) * T, (F - 18) * T], [(ax1 - (mh - ax0) - 3) * T, (F - 18) * T], [(ax1 - (mw - ax0) - 3) * T, F * T]],
    }
    orbs = {}
    for ph, ox, oy in ((3, ax0 + 50, F - 14), (3, ax1 - 50, F - 14), (5, ax0 + 100, F - 20), (5, ax0 + 30, F - 20), (5, ax1 - 30, F - 20),
                       (7, ax0 + 74, F - 14), (7, ax1 - 74, F - 14), (7, ax0 + 120, F - 26)):
        L.orb("health_orb", ox, oy)
        L.data["objects"][-1]["props"] = {"amount": 4, "hidden": True}
        orbs.setdefault(ph, []).append(L.data["objects"][-1]["id"])
    boss = L.enemy(BOSS, bx(40), F, patrol_tiles=40, face_left=True, dormant=True, boss=True)
    boss_at = [bx(40) * T, F * T]
    L.combat(ax0 + 1, 6, ax1, F, waves=boss, lock=False, music=MUSIC)
    L.data["objects"][-1]["props"]["announce"] = False
    z.objective(objective, boss, "killed")
    for ph in sorted(orbs):
        L.event(boss, "bossPhase", [{"type": "spawn", "target": ",".join(orbs[ph])}, {"type": "shake", "params": {"amount": 0.6}}],
                params={"phase": ph}, name=tr("Les orbes de l'atelier", "The workshop's orbs"))
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": tr("L'Innommé est repoussé derrière la montre. L'Horloger referme le cadran.",
                                                                          "The Nameless is pushed back behind the watch. The Clockmaker closes the dial."),
                                                                "duration": 5}},
                                   {"type": "shake", "params": {"amount": 0.8}}], delay=1.5, name=tr("L'Innommé repoussé", "The Nameless pushed back"))
    z.raid["arena"] = {"rect": [ax0 * T, 6 * T, ARENA_W * T, (F - 6) * T], "floor": F * T, "door": "", "entry": [(ax0 + 6) * T, F * T], "players": 8}
    z.raid["gigaboss"] = rules(boss, objective, ax0, ax1, plates, spots, horloger)
    L.emitter(ax0 + 20, 10, ax1 - 20, F, "fireflies", 2.0)
    # The board's workbench (atlas horloger_decor): the giant open watch behind the Nameless, stopped on its last second,
    # its lid open over it, golden threads from the vault, gears of its movement, and the six worlds' niches by the walls
    # on their ledges (lit one after the other: a cycle of their own, not the law's).
    cx = ax0 + ARENA_W // 2
    L.decor("montre_ouverte", cx, F - 26, scale=2.5, alpha=0.92)
    L.decor("montre_couvercle", cx, 12, scale=2.5, alpha=0.92)
    for px, rot in ((cx - 22, 8), (cx + 22, -8)):
        L.decor("montre_fil", px, 4, scale=2.0, alpha=0.9, sway=0.3, rotation=rot)
    for px, py, name in ((cx - 32, F - 44, "horloger_rouage_grand"), (cx + 30, F - 46, "horloger_rouage_moyen"), (cx + 38, F - 38, "horloger_rouage_petit")):
        L.decor(name, px, py, scale=1.5, alpha=0.9)
    worlds = ["serre", "glacier", "forge", "ruines", "archives", "cadran"]
    for k, (b, up) in enumerate(((4, 6), (8.5, 6), (7, 24))):
        L.decor("niche_" + worlds[k], bx(b), F - up, scale=1.5, alpha=0.95)
        L.decor("niche_" + worlds[5 - k], ax1 - (bx(b) - ax0), F - up, scale=1.5, alpha=0.95)
    z.x = ax1 + 2
    keep = [(p[0] // T - 1, p[1] // T - 4, (p[0] + p[2]) // T + 1, (p[1] + p[3]) // T + 1) for k in plates.values() for p in k]
    z.L.footholds(ax0 + 2, ax1 - 2, [F - k for k in STOREYS], z.th["ledge"], keep=keep)
    return boss, boss_at


# ------------------------------------------------------------------ the branch
def spec_of():
    import raid_horloger as RH
    zones = [(1, "La Montée vers l'atelier", "The Climb to the Workshop", "PARCOURS FINAL · sans embuscade", 0, 0,
              "Une montée dans le mouvement de la montre : les six lois du temps, sans embuscade", ""),
             (2, "L'atelier de l'Horloger", "The Clockmaker's Workshop", "COMBAT FINAL · L'Innommé", 1, 0,
              "L'atelier aux horloges arrêtées, puis le combat de tous les groupes contre l'Innommé", "")]
    objectives = [(OBJECTIVE, 2, "Repousser l'Innommé", "Push back the Nameless", False, "gigaboss", "", "", 0)]
    spec = RH.WorldSpec(PART, FOLDER, "La Montée vers l'atelier", "The Climb to the Workshop", "L'Innommé", "The Nameless", zones, objectives,
                        [(1, 2, "", False)], dict(MONTEE))
    spec.world = MONTEE
    return spec, RH


def montee(spec, RH):
    """Zone 1: the climb, six stages of a law each, from the bottom plate (row 140) to the workshop's door (row ~50)."""
    z = RH.WorldZone(spec, 1, "La Montée vers l'atelier : six paliers dans le mouvement de la montre, chacun avec la loi d'un monde, "
                              "sans embuscade, jusqu'à l'atelier de l'Horloger.",
                     "The Climb to the Workshop: six stages in the watch's movement, each with the law of a world, without ambushes, "
                     "up to the Clockmaker's workshop.", height=H1)
    L = z.L
    L.data["timer"]["referenceTime"] = 300
    z.y = 140
    z.rock(0, 140, 24)
    z.slab(0, 60, 2, 140)
    z.start([(6 + 2 * k, 140) for k in range(8)])
    z.x = 24
    L.sign(20, 140, tr("La Montée vers l'atelier : les six lois du temps des mondes réparés, une par palier. Aucune embuscade ; "
                       "les mécanismes ouvrent des raccourcis et des orbes cachées.",
                       "The Climb to the Workshop: the six laws of time of the repaired worlds, one per stage. No ambushes; the "
                       "mechanisms open shortcuts and hidden orbs."))
    marks = []
    for k, (world, name, text) in enumerate(LAWS):
        x0 = z.flat(26)
        y = z.y
        L.checkpoint(x0 + 4, y, tr("Palier %d · %s" % (k + 1, name[0]), "Stage %d · %s" % (k + 1, name[1])))
        L.sign(x0 + 8, y, tr(*text))
        L.light(x0 + 12, y - 5, RH_COLOURS[world], 130, flicker=0.15)
        L.gear(x0 + 18, y - 12, radius_tiles=4, teeth=16, speed=24 if k % 2 else -24, active=True, solid=False, world=world)
        cx = z.x
        z.up(5, 8)  # the way up: five terraces of the watch's frame (the simulated players' way)
        law(z, RH, world, x0, cx, y)
        marks.append((world, x0, y))
    # The last landing: the workshop's door (the way on, through the armory).
    x0 = z.flat(30)
    y = z.y
    L.sign(x0 + 6, y, tr("L'atelier de l'Horloger est au bout du palier.", "The Clockmaker's workshop is at the end of the landing."))
    L.light(x0 + 16, y - 4, "#ffd27a", 150, flicker=0.2)
    p = z.passage(2, x0 + 24, y)
    p["via"] = RH.LAIR_ARMORY
    z.arrive(RH.LAIR_ARMORY, x0 + 18, y)
    z.raid["spawns"]["2"] = [[(x0 + 18) * T, y * T]]
    z.x = x0 + 30
    z.rock(z.x, y - 30, z.x + 2)
    z.x += 2
    z.raid["laws"] = [{"world": w, "x": x * T, "y": yy * T} for w, x, yy in marks]
    return z.save()


RH_COLOURS = {"serre": "#7fe08a", "glacier": "#9ff6ff", "forge": "#ffb46a", "ruines": "#c89cff", "archives": "#d8dce6", "cadran": "#ffe9a8"}


def law(z, RH, world, x0, cx, y):
    """The mechanisms of a stage's law around its terraces (from cx, 5 terraces of 8 tiles climbing 3 rows each): never on the way
    up itself (its terraces stay free), they open the shortcuts and the hidden orbs beside it."""
    L = z.L
    top = y - 15
    if world == "serre":
        # Vines that grow and wither up to a high ledge (its orb); buds that open into steps over the terraces.
        L.flash_vine(x0 + 22, y - 14, y, world="serre")
        z.ledge(x0 + 20, x0 + 26, y - 14)
        L.orb("health_orb", x0 + 23, y - 15)
        for k, (bx, by) in enumerate(((x0 + 12, y - 5), (x0 + 15, y - 8), (x0 + 11, y - 11))):
            L.bud(bx, by, world="serre")
    elif world == "glacier":
        # Time runs slower over its landing (never over the terraces: a slowed jump would not climb them); snowflakes fall
        # slowly enough to be climbed, to an orb.
        L.time_field(x0, top - 10, cx - 2, y + 1, factor=0.6, world="glacier")
        for k in range(3):
            L.snowflake(x0 + 4 + 6 * k, y - 22 + 2 * k, fall_tiles=14, speed=24, phase=0.3 * k, world="glacier")
        z.ledge(x0 + 2, x0 + 8, y - 22)
        L.orb("energy_orb", x0 + 5, y - 23)
        L.frozen_hourglass(x0 + 14, y, world="glacier")
    elif world == "forge":
        # An escapement staircase climbs one notch a second beside the landing; gears turn behind the terraces.
        L.escapement_stairs(x0 + 14, y, n=4, w_tiles=2, rise=2, interval=1.0, world="forge")
        z.ledge(x0 + 22, x0 + 26, y - 10)
        L.orb("health_orb", x0 + 24, y - 11)
        L.gear_train(cx + 6, top - 8, [3, 2, 3], speed=30, world="forge")
    elif world == "ruines":
        # A bridge of stones that rise back into place under the feet, over the landing, to an orb.
        L.rewind_bridge(x0 + 2, x0 + 20, y - 7, w_tiles=2, mode="approach", world="ruines")
        L.orb("health_orb", x0 + 11, y - 9)
        for k in range(3):
            L.rewind_stone(x0 + 22 + 2 * k, y - 12 - 2 * k, 2, mode="cycle", period=4.0, phase=0.6 * k, world="ruines")
    elif world == "archives":
        # A suspended second over the landing: while it holds, the pages hang in the air (steps up to an orb).
        sid = L.suspended_second(x0, y - 24, x0 + 26, y, frozen=2.5, running=2.0, world="archives")
        for k in range(4):
            L.suspended_page(x0 + 4 + 5 * k, y - 5 - 4 * k, second=sid, world="archives")
        z.ledge(x0 + 20, x0 + 26, y - 22)
        L.orb("energy_orb", x0 + 23, y - 23)
    elif world == "cadran":
        # A hand as long as a terrace turns irregularly over the landing; a clock that opens its cache at three to five.
        L.clock_hand(x0 + 13, y - 12, length_tiles=9, back_tiles=2, speed=18, angle=90, ticks=4, world="cadran")
        z.ledge(x0 + 18, x0 + 25, y - 10)
        door = L.door(x0 + 19, y - 14, 4)
        L.hour_clock(x0 + 6, y - 7, door, hours="3-5", hour=2.0, world="cadran")
        L.orb("health_orb", x0 + 23, y - 11)


def armory(spec, RH):
    return RH.lair_armory(spec)


def zone2(spec, RH):
    """Zone 2: the antechamber (the way back, the arrival from the armory), the workshop, the arena."""
    F = FLOOR
    z = RH.WorldZone(spec, 2, "L'atelier de l'Horloger, plein d'horloges arrêtées, puis l'arène de l'Innommé, assez grande pour huit joueurs.",
                     "The Clockmaker's workshop, full of stopped clocks, then the Nameless's arena, big enough for eight players.", height=H8)
    z.y = F
    z.rock(0, F, 32)
    z.passage(1, 1, F)
    z.arrive(1, 9, F)
    z.start([(10, F), (14, F)])
    z.raid["spawns"][str(RH.LAIR_ARMORY)] = [[10 * T, F * T], [14 * T, F * T]]
    z.L.sign(20, F, tr(*SIGN))
    z.x = 32
    _, boss_at = workshop_and_arena(z)
    z.raid["arena"]["boss"] = BOSS
    z.raid["arena"]["boss_at"] = boss_at
    return z.save()


def catalog(spec, minutes):
    zones = [{"id": n, "name": name, "sub": sub, "x": x, "y": y, "level": "zone_%d.json" % n, "inside": inside, "event": event,
              "secret": False, "boss": n == 2, "groups_required": 1, "minutes": minutes.get(n, 0)}
             for n, name, _, sub, x, y, inside, event in spec.zones]
    objectives = [{"id": oid, "index": i, "zone": zone, "label": label, "optional": opt, "role": role, "pair": pair}
                  for i, (oid, zone, label, _, opt, role, pair, _m, _w) in enumerate(spec.objectives)]
    return {"id": spec.id, "revision": MONTEE_REVISION, "raid": "horloger", "branch": spec.part, "world": spec.folder,
            "name": spec.title.upper(), "gigaboss": spec.gigaboss, "start_zone": 1, "generators_needed": 0, "lock_texts": {},
            "zones": zones, "edges": [{"a": a, "b": b, "lock": lock, "secret": s} for a, b, lock, s in spec.edges], "objectives": objectives}


def build():
    """The final route (data/raids/horloger/montee): its zones, its armory, its catalog. Returns (its catalog, its levels)."""
    spec, RH = spec_of()
    lv1 = montee(spec, RH)
    armory(spec, RH)
    lv2 = zone2(spec, RH)
    cat = catalog(spec, {1: 6, 2: 12})
    A.write_json(os.path.join(RH.RAID_DIR, FOLDER, "branch.json"), cat)
    write_films()
    return cat, {1: lv1, 2: lv2}


# ------------------------------------------------------------------ the films of the end (ui/screens/HorlogerFilm)
# Drawn with the Horloger's own film drawings (assets/animations/stories/horloger_*, assets/stories/horloger/*) and
# l'Innommé's sheet; the scene of his four arms at work is the one of « Encore un tour » (data/raids/asterion_tour_scenes.json,
# copied as it is). Each film: data/raids/horloger_innomme_<id>.json, their scenes in horloger_innomme_scenes.json.
FILM_DIR = os.path.join(ROOT, "data", "raids")
STORY = "animations/stories/horloger_%s.json"
WORLD_COLOURS = ["#7fe08a", "#9ff6ff", "#ffb46a", "#c89cff", "#d8dce6", "#ffe9a8"]


def _tick(t0, n, vol=0.4, pitch=1.0):
    return [{"sound": "sounds/story_tick.wav" if k % 2 == 0 else "sounds/story_tock.wav", "t": float(t0 + k), "volume": vol, "pitch": pitch}
            for k in range(n)]


def _workshop(length, horloger, extra=(), zoom=(1.0, 1.12), lamp=0.55):
    """The workshop of stopped clocks: its wall of clocks, eight great clocks stopped, its lamp, the bench; `horloger` the
    Clockmaker's elements."""
    clocks = [{"id": "horloge%d" % k, "sprite": STORY % "grande_horloge", "depth": 0.45 + 0.02 * (k % 3), "hold": [0.0],
               "keys": [{"t": 0.0, "pos": [70.0 + 118.0 * k, 150.0 + 26.0 * (k % 2)], "scale": 1.5 + 0.2 * (k % 3), "alpha": 0.75, "clip": "idle",
                         "offset": 0.11 * k}]}
              for k in range(8)]
    return {
        "size": [960, 540], "length": length, "backdrop": "#05060c",
        "camera": [{"t": 0.0, "pos": [480.0, 280.0], "zoom": zoom[0], "ease": "linear"}, {"t": length, "pos": [480.0, 286.0], "zoom": zoom[1]}],
        "sfx": [{"sound": "sounds/story_amb_deep.wav", "t": 0.0, "volume": 0.22, "fade": 0.6, "loop": True}],
        "elements": [
            {"id": "mur", "layer": "stories/horloger/horloges.png", "depth": 0.3, "drift": [-2.0, 0.0],
             "keys": [{"t": 0.0, "pos": [-60.0, -40.0], "scale": 2.25, "alpha": 0.8}]},
        ] + clocks + [
            {"id": "lampe", "glow": "#ffd8a0", "radius": 300.0, "depth": 0.55, "keys": [{"t": 0.0, "pos": [480.0, 300.0], "alpha": lamp}],
             "pulse": [0.08, 3.0]},
            {"id": "etabli", "layer": "stories/horloger/etabli.png", "depth": 0.6, "keys": [{"t": 0.0, "pos": [-10.0, 430.0], "scale": 2.05}]},
        ] + list(horloger) + list(extra) + [
            {"id": "poussiere", "particles": "dust", "color": "#ffd27a", "area": [80.0, 60.0, 800.0, 420.0], "depth": 1.1, "keys": [{"t": 0.0, "alpha": 0.35}]},
        ]}


def _old_man(eid, sheet, clip, x, a0, a1, t0, t1, flip=False):
    """The Clockmaker (his back: « vieil_homme », a bust; his profile: « vieil_homme_profil », his whole height, as in his own
    films: story_horloger.py), fading from a0 to a1 between t0 and t1."""
    y, scale = (560.0, 1.45) if sheet == "vieil_homme" else (528.0, 1.22)
    k0 = {"t": 0.0, "pos": [x, y], "scale": scale, "alpha": a0, "clip": clip}
    if flip:
        k0["flip"] = True
    return {"id": eid, "sprite": STORY % sheet, "depth": 0.9, "keys": [k0, {"t": t0, "alpha": a0, "ease": "linear"}, {"t": t1, "alpha": a1}]}


def _innomme(eid, clip, pos, scale, alpha, keys=(), tint=None, depth=1.0):
    el = {"id": eid, "sprite": "animations/innomme.json", "depth": depth,
          "keys": [{"t": 0.0, "pos": pos, "scale": scale, "alpha": alpha, "clip": clip}] + list(keys)}
    if tint:
        el["tint"] = tint
    return el


def _fragments(cx, cy, r, t0=0.0, alpha=0.6):
    """Six glows of the worlds' colours around a point (the fragments of the six worlds in its shadow)."""
    out = []
    for k, c in enumerate(WORLD_COLOURS):
        import math
        a = k / 6.0 * 2.0 * math.pi - math.pi / 2.0
        p = [round(cx + math.cos(a) * r, 1), round(cy + math.sin(a) * r * 0.8, 1)]
        out.append({"id": "fragment%d" % k, "glow": c, "radius": 46.0, "depth": 1.05,
                    "keys": [{"t": 0.0, "pos": p, "alpha": 0.0}, {"t": t0, "alpha": 0.0, "ease": "linear"}, {"t": t0 + 1.2, "alpha": alpha}],
                    "pulse": [0.3, 1.6 + 0.2 * k, 0.3 * k]})
    return out


def film_scenes():
    tour = json.load(open(os.path.join(FILM_DIR, "asterion_tour_scenes.json"), encoding="utf-8"))["scenes"]
    back = _old_man("horloger", "vieil_homme", "immobile", 480.0, 1.0, 1.0, 0.0, 0.1)
    scenes = {
        # « Vous avez donc réussi à remonter jusqu'ici… »: his back to the players, at the centre of the stopped clocks.
        "atelier_dos": _workshop(6.0, [back]),
        # « Vous avez détruit mes six Gardiens. »: he turns round (his back fades, his profile comes).
        "atelier_profil": _workshop(6.0, [_old_man("dos", "vieil_homme", "immobile", 480.0, 1.0, 0.0, 0.6, 1.6),
                                          _old_man("profil", "vieil_homme_profil", "immobile", 480.0, 0.0, 1.0, 0.6, 1.6)],
                                    zoom=(1.12, 1.25)),
        # The pause: the ticking of a clock that does not tick.
        "atelier_silence": dict(_workshop(3.0, [_old_man("profil", "vieil_homme_profil", "immobile", 480.0, 1.0, 1.0, 0.0, 0.1)],
                                          zoom=(1.25, 1.3), lamp=0.4),
                                sfx=_tick(0.5, 2, 0.3, 0.8)),
        # « Alors vous ne comprenez toujours pas ce que vous avez libéré. »: he opens a window in the dial; behind the six worlds,
        # a silhouette waits.
        "fenetre": _workshop(8.0, [_old_man("profil", "vieil_homme_profil", "tend", 300.0, 1.0, 1.0, 0.0, 0.1),
                                   _old_man("bras", "vieil_homme_profil", "tendu", 300.0, 0.0, 1.0, 1.2, 1.8)],
                             extra=[{"id": "fenetre_lueur", "sprite": STORY % "dechirure_lueur", "depth": 0.95, "blend": "add",
                                     "keys": [{"t": 0.0, "pos": [640.0, 270.0], "scale": 1.9, "alpha": 0.0, "clip": "ouverture"},
                                              {"t": 1.6, "alpha": 0.0, "ease": "linear"}, {"t": 2.4, "alpha": 0.8}]},
                                    {"id": "fenetre", "sprite": STORY % "dechirure", "depth": 0.97,
                                     "keys": [{"t": 0.0, "pos": [640.0, 270.0], "scale": 1.9, "alpha": 0.0, "clip": "ouverture"},
                                              {"t": 1.6, "alpha": 0.0, "ease": "linear"}, {"t": 2.2, "alpha": 1.0}]},
                                    _innomme("silhouette", "idle", [640.0, 470.0], 0.95, 0.0,
                                             [{"t": 2.6, "alpha": 0.0, "ease": "linear"}, {"t": 5.0, "alpha": 0.9}], tint="#2a2050", depth=0.99)]
                             + _fragments(640.0, 300.0, 150.0, 4.0, 0.55),
                             zoom=(1.0, 1.08)),
        # L'apparition: the dome of the watch flickers; behind it, a gaze opens.
        "dome": {
            "size": [960, 540], "length": 7.0, "backdrop": "#04040a",
            "camera": [{"t": 0.0, "pos": [480.0, 280.0], "zoom": 1.0, "ease": "linear"}, {"t": 7.0, "pos": [480.0, 270.0], "zoom": 1.18}],
            "flash": [{"t": 4.6, "in": 0.1, "out": 0.8, "color": "#c8a0ff", "alpha": 0.3}],
            "sfx": [{"sound": "sounds/story_amb_space.wav", "t": 0.0, "volume": 0.25, "fade": 0.6, "loop": True},
                    {"sound": "sounds/story_glow.wav", "t": 1.0, "volume": 0.35, "pitch": 0.8},
                    {"sound": "sounds/story_tear.wav", "t": 4.4, "volume": 0.6, "pitch": 0.8}],
            "elements": [
                {"id": "etoiles", "layer": "stories/horloger/etoiles.png", "depth": 0.2, "drift": [-3.0, 0.0],
                 "keys": [{"t": 0.0, "pos": [-60.0, -40.0], "scale": 2.25, "alpha": 0.7}]},
                {"id": "regard", "sprite": STORY % "regard", "depth": 0.4,
                 "keys": [{"t": 0.0, "pos": [480.0, 170.0], "scale": 2.4, "alpha": 0.0, "clip": "ouvre"}, {"t": 2.5, "alpha": 0.0, "ease": "linear"},
                          {"t": 5.0, "alpha": 0.5}]},
                {"id": "dome", "sprite": STORY % "dome", "depth": 0.8,
                 "keys": [{"t": 0.0, "pos": [480.0, 330.0], "scale": 2.6, "clip": "allume"}, {"t": 2.0, "clip": "vacille"}, {"t": 4.5, "clip": "eteint"}]},
                {"id": "faille", "sprite": STORY % "dechirure", "depth": 0.85,
                 "keys": [{"t": 0.0, "pos": [480.0, 320.0], "scale": 1.6, "alpha": 0.0, "clip": "faille_ouverture"}, {"t": 4.4, "alpha": 0.0, "ease": "linear"},
                          {"t": 4.8, "alpha": 1.0}]},
                {"id": "poussiere", "particles": "dust", "color": "#d6a8ff", "area": [200.0, 120.0, 560.0, 360.0], "depth": 1.1, "keys": [{"t": 0.0, "alpha": 0.5}]},
            ]},
        # It comes out of the dome: a shadow full of stars, fragments of the six worlds turning in it.
        "sortie": {
            "size": [960, 540], "length": 8.0, "backdrop": "#030308",
            "camera": [{"t": 0.0, "pos": [480.0, 300.0], "zoom": 1.15, "ease": "out"}, {"t": 8.0, "pos": [480.0, 270.0], "zoom": 1.0}],
            "flash": [{"t": 2.0, "in": 0.1, "out": 1.0, "color": "#ffffff", "alpha": 0.35}],
            "sfx": [{"sound": "sounds/story_gong.wav", "t": 2.0, "volume": 0.8, "duck": True, "pitch": 0.6},
                    {"sound": "sounds/story_amb_deep.wav", "t": 0.0, "volume": 0.3, "fade": 0.6, "loop": True}],
            "elements": [
                {"id": "etoiles", "layer": "stories/horloger/etoiles.png", "depth": 0.2, "keys": [{"t": 0.0, "pos": [-60.0, -40.0], "scale": 2.25, "alpha": 0.6}]},
                {"id": "ombre", "glow": "#2a1d50", "radius": 520.0, "depth": 0.4, "keys": [{"t": 0.0, "pos": [480.0, 300.0], "alpha": 0.8}]},
                _innomme("innomme", "roar", [480.0, 760.0], 1.45, 0.0,
                         [{"t": 0.4, "alpha": 1.0, "ease": "linear"}, {"t": 2.4, "pos": [480.0, 560.0], "ease": "out"}, {"t": 4.0, "clip": "idle"}]),
            ] + _fragments(480.0, 300.0, 230.0, 2.4, 0.65) + [
                {"id": "poussiere", "particles": "dust", "color": "#bff6ff", "area": [120.0, 60.0, 720.0, 420.0], "depth": 1.1, "keys": [{"t": 0.0, "alpha": 0.4}]},
            ]},
        # Pushed back: caught in time by every group at once, it shrinks back into the tear, which closes.
        "recul": {
            "size": [960, 540], "length": 7.0, "backdrop": "#04040a",
            "camera": [{"t": 0.0, "pos": [480.0, 280.0], "zoom": 1.1, "ease": "linear"}, {"t": 7.0, "pos": [480.0, 270.0], "zoom": 1.0}],
            "flash": [{"t": 0.3, "in": 0.1, "out": 0.9, "color": "#fff2c0", "alpha": 0.4}],
            "sfx": [{"sound": "sounds/story_gong.wav", "t": 0.3, "volume": 0.8, "duck": True},
                    {"sound": "sounds/story_tear.wav", "t": 4.6, "volume": 0.5, "pitch": 0.7}] + _tick(5.5, 2, 0.4, 1.0),
            "elements": [
                {"id": "etoiles", "layer": "stories/horloger/etoiles.png", "depth": 0.2, "keys": [{"t": 0.0, "pos": [-60.0, -40.0], "scale": 2.25, "alpha": 0.5}]},
                {"id": "faille", "sprite": STORY % "dechirure", "depth": 0.6,
                 "keys": [{"t": 0.0, "pos": [480.0, 290.0], "scale": 2.3, "clip": "vibre"}, {"t": 4.0, "clip": "fermeture"}]},
                _innomme("innomme", "death", [480.0, 520.0], 1.3, 1.0,
                         [{"t": 3.6, "pos": [480.0, 420.0], "scale": 0.5, "alpha": 0.6, "ease": "in"}, {"t": 4.6, "alpha": 0.0}], depth=0.7),
                {"id": "lumiere", "glow": "#ffd27a", "radius": 260.0, "depth": 1.0,
                 "keys": [{"t": 0.0, "pos": [480.0, 300.0], "alpha": 0.0}, {"t": 4.6, "alpha": 0.0, "ease": "linear"}, {"t": 5.6, "alpha": 0.5}]},
                {"id": "poussiere", "particles": "dust", "color": "#ffe6a0", "area": [160.0, 80.0, 640.0, 400.0], "depth": 1.1, "keys": [{"t": 0.0, "alpha": 0.5}]},
            ]},
        # His four arms close the watch (the scene of « Encore un tour », as it is).
        "manipulations": tour["manipulations"],
        "victoire": {
            "size": [960, 540], "length": 7.0, "backdrop": "#05060c",
            "camera": [{"t": 0.0, "pos": [480.0, 270.0], "zoom": 1.0, "ease": "linear"}, {"t": 7.0, "pos": [480.0, 270.0], "zoom": 1.1}],
            "sfx": _tick(0.0, 7, 0.35, 1.0),
            "elements": [
                {"id": "cadran", "layer": "stories/horloger/cadran_fantome.png", "depth": 0.3,
                 "keys": [{"t": 0.0, "pos": [240.0, 30.0], "scale": 1.5, "alpha": 0.35}]},
                {"id": "grand", "sprite": STORY % "engrenage_grand", "depth": 0.5, "keys": [{"t": 0.0, "pos": [480.0, 300.0], "scale": 3.4, "alpha": 0.5, "clip": "tourne"}]},
                {"id": "moyen", "sprite": STORY % "engrenage_moyen", "depth": 0.5, "keys": [{"t": 0.0, "pos": [292.0, 352.0], "scale": 2.5, "alpha": 0.5, "clip": "tourne"}]},
                {"id": "petit", "sprite": STORY % "engrenage_petit", "depth": 0.5, "keys": [{"t": 0.0, "pos": [660.0, 368.0], "scale": 2.3, "alpha": 0.5, "clip": "tourne"}]},
                {"id": "lueur", "glow": "#ffd27a", "radius": 320.0, "depth": 0.6, "keys": [{"t": 0.0, "pos": [480.0, 300.0], "alpha": 0.3}], "pulse": [0.2, 1.0]},
            ] + _fragments(480.0, 300.0, 250.0, 0.0, 0.5)},
        # After the credits: the Clockmaker alone. « Six mondes remis en marche… Il ne reste plus que la mienne. »
        "seul": dict(_workshop(8.0, [_old_man("profil", "vieil_homme_profil", "immobile", 560.0, 1.0, 1.0, 0.0, 0.1)], zoom=(1.0, 1.15), lamp=0.3),
                     sfx=[{"sound": "sounds/story_amb_deep.wav", "t": 0.0, "volume": 0.2, "fade": 0.8, "loop": True}] + _tick(1.0, 6, 0.25, 0.9)),
        # His pocket watch opens: inside, a seventh hand.
        "montre": {
            "size": [960, 540], "length": 7.0, "backdrop": "#030306",
            "camera": [{"t": 0.0, "pos": [480.0, 270.0], "zoom": 1.0, "ease": "linear"}, {"t": 7.0, "pos": [480.0, 262.0], "zoom": 1.25}],
            "sfx": [{"sound": "sounds/story_servo.wav", "t": 0.6, "volume": 0.4, "pitch": 1.2}] + _tick(1.5, 5, 0.45, 1.0),
            "elements": [
                {"id": "lampe", "glow": "#ffd8a0", "radius": 260.0, "depth": 0.3, "keys": [{"t": 0.0, "pos": [480.0, 270.0], "alpha": 0.25}]},
                {"id": "montre", "sprite": STORY % "montre_galaxie", "depth": 0.6,
                 "keys": [{"t": 0.0, "pos": [480.0, 300.0], "scale": 3.6, "alpha": 0.0, "clip": "galaxie"}, {"t": 0.4, "alpha": 0.0, "ease": "linear"},
                          {"t": 1.2, "alpha": 1.0}]},
                {"id": "galaxie", "glow": "#bff6ff", "radius": 120.0, "depth": 0.65, "keys": [{"t": 0.0, "pos": [480.0, 266.0], "alpha": 0.0},
                                                                                            {"t": 1.2, "alpha": 0.0, "ease": "linear"}, {"t": 2.0, "alpha": 0.5}]},
            ] + [
                # Its hands: six still, the seventh turning (« la septième aiguille »).
                {"id": "aiguille%d" % k, "sprite": STORY % "aiguille_fantome", "depth": 0.7,
                 "keys": [{"t": 0.0, "pos": [480.0, 266.0], "scale": 0.55, "alpha": 0.0, "rot": 60.0 * k, "clip": "idle"},
                          {"t": 1.2, "alpha": 0.0, "ease": "linear"}, {"t": 1.8, "alpha": 0.45}]}
                for k in range(6)
            ] + [
                {"id": "septieme", "sprite": STORY % "aiguille_fantome", "depth": 0.75, "tint": "#ffd27a",
                 "keys": [{"t": 0.0, "pos": [480.0, 266.0], "scale": 0.62, "alpha": 0.0, "rot": 15.0, "clip": "idle"},
                          {"t": 2.4, "alpha": 0.0, "ease": "linear"}, {"t": 3.0, "alpha": 1.0, "rot": 15.0}, {"t": 7.0, "rot": 375.0, "ease": "linear"}]},
                {"id": "septieme_lueur", "glow": "#ffd27a", "radius": 60.0, "depth": 0.8,
                 "keys": [{"t": 0.0, "pos": [480.0, 266.0], "alpha": 0.0}, {"t": 2.4, "alpha": 0.0, "ease": "linear"}, {"t": 3.0, "alpha": 0.7}],
                 "pulse": [0.3, 1.0]},
            ]},
        # Black. « Tic. Tac. À SUIVRE. »
        "noir": {"size": [960, 540], "length": 6.0, "backdrop": "#000000",
                 "camera": [{"t": 0.0, "pos": [480.0, 270.0], "zoom": 1.0}],
                 "sfx": [{"sound": "sounds/story_tick.wav", "t": 0.8, "volume": 0.6, "pitch": 1.0},
                         {"sound": "sounds/story_tock.wav", "t": 2.0, "volume": 0.6, "pitch": 1.0}],
                 # Black: only the last gleam of the seventh hand going out.
                 "elements": [{"id": "lueur", "glow": "#ffd27a", "radius": 40.0, "depth": 1.0,
                               "keys": [{"t": 0.0, "pos": [480.0, 270.0], "alpha": 0.3, "ease": "linear"}, {"t": 0.8, "alpha": 0.0}]}]},
    }
    return scenes


def _title(fr, en, t, to, sub=None, colour="#ffd27a", size=60, pos=(0.5, 0.36)):
    out = {"t": t, "to": to, "text": tr(fr, en), "pos": list(pos), "width": 0.84, "size": size, "color": colour}
    if sub:
        out["subtitle"] = tr(*sub)
    return out


FILMS = [
    ("revelation", ("L'HORLOGER SE RETOURNE", "THE CLOCKMAKER TURNS ROUND"), "music/mecanisme_tour.ogg",
     "the Clockmaker in his workshop of stopped clocks turns round, speaks his three lines, then opens a window on the silhouette behind the six worlds",
     [("atelier_dos", 6.0, LINES[0][1:3], None), ("atelier_profil", 6.0, LINES[1][1:3], None), ("atelier_silence", 3.0, None, None),
      ("fenetre", 8.0, LINES[2][1:3], None)]),
    ("apparition", ("L'INNOMMÉ", "THE NAMELESS"), "music/noyau_boss.ogg",
     "the entity out of time comes out of the dome",
     [("dome", 7.0, ("Derrière les six mondes, sous le dôme de la montre, quelque chose ouvre les yeux.",
                     "Behind the six worlds, under the watch's dome, something opens its eyes."), None),
      ("sortie", 8.0, None, [_title("L'INNOMMÉ", "THE NAMELESS", 2.2, 7.8, ("Le vrai maître de l'Échappement", "The true master of the Escapement"),
                                    "#c8a0ff", 72)])]),
    ("victoire", ("L'INNOMMÉ REPOUSSÉ", "THE NAMELESS PUSHED BACK"), "music/mecanisme_balancier.ogg",
     "the victory, written once for every group: the Nameless pushed back behind the watch (never destroyed)",
     [("recul", 7.0, ("Pris dans le temps par tous les groupes à la fois, l'Innommé recule.",
                      "Caught in time by every group at once, the Nameless draws back."), None),
      ("manipulations", 8.0, ("L'Horloger referme la fenêtre de ses quatre bras. Derrière la montre, l'ombre attend.",
                              "The Clockmaker closes the window with his four arms. Behind the watch, the shadow waits."), None),
      ("victoire", 7.0, None, [_title("VICTOIRE", "VICTORY", 0.6, 6.8, ("L'Innommé est repoussé derrière la montre", "The Nameless is pushed back behind the watch"))])]),
    ("generique", ("APRÈS LE GÉNÉRIQUE", "AFTER THE CREDITS"), "music/mecanisme_tour.ogg",
     "after the credits: the Clockmaker alone, his pocket watch and its seventh hand, then its closing words",
     [("seul", 8.0, ("Six mondes remis en marche… Il ne reste plus que la mienne.", "Six worlds set going again… Only mine is left."), None),
      ("montre", 7.0, None, None),
      ("noir", 6.0, None, [_title("Tic. Tac.", "Tick. Tock.", 0.8, 3.4, None, "#e6e6e6", 54, (0.5, 0.4)),
                           _title("À SUIVRE.", "TO BE CONTINUED.", 3.2, 5.9, None, "#ffd27a", 64, (0.5, 0.42))])]),
]


def write_films():
    """data/raids/horloger_innomme_<id>.json (the shots: captions, lengths, titles; English with --en) and their scenes."""
    for fid, title, music, what, shots in FILMS:
        out = []
        for scene, length, text, titles in shots:
            shot = {"scene": scene, "duration": length, "text": tr(*text) if text else ""}
            if titles:
                shot["titles"] = titles
            out.append(shot)
        film = {"format": "cosmic.film", "version": 1,
                "comment": "Written by tools/levelgen/raid_montee.py (write_films): a film of the end of raid 2 (docs/HORLOGER.md): %s. Its "
                           "scenes are in horloger_innomme_scenes.json. Never edit by hand." % what,
                "boss": "horloger", "kind": "film", "title": tr(*title), "color": "#ffd27a", "accent": "#c8a0ff", "music": music,
                "scenes": "raids/horloger_innomme_scenes.json", "shots": out}
        A.write_json(os.path.join(FILM_DIR, "horloger_innomme_%s.json" % fid), film)
    scenes = {"format": "cosmic.film_scenes", "version": 1,
              "comment": "Written by tools/levelgen/raid_montee.py (write_films): the scenes of the films of the end of raid 2. Never edit by hand.",
              "scenes": film_scenes()}
    A.write_json(os.path.join(FILM_DIR, "horloger_innomme_scenes.json"), scenes)


# The thumbnails of the films' lists (ADMINISTRATION › Films, Collection › Galerie › Films): a still of one of each film's
# scenes as the game draws it (tools/assetgen/environment/story_stage.py), assets/ui/films/horloger_innomme_<id>.png.
THUMBS = {"revelation": ("fenetre", 6.0), "apparition": ("sortie", 5.0), "victoire": ("victoire", 5.5), "generique": ("montre", 4.0)}


def thumbs():
    """{relative path: PNG bytes} of the four thumbnails (deterministic: rendered from the scenes and the pictures on disk)."""
    import io
    env = os.path.join(ROOT, "tools", "assetgen", "environment")
    if env not in sys.path:
        sys.path.insert(0, env)
    from PIL import Image
    import story_stage as S
    scenes = film_scenes()
    out = {}
    for fid, (scene, t) in sorted(THUMBS.items()):
        img = S.render(scenes[scene], t, size=(320, 180))
        buf = io.BytesIO()
        img.convert("RGB").quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(buf, format="PNG", optimize=True)
        out[os.path.join("assets", "ui", "films", "horloger_innomme_%s.png" % fid)] = buf.getvalue()
    return out


# ------------------------------------------------------------------ the trial arena (data/raids/essais/innomme)
def trial(out):
    import raid_horloger as RH
    A.THEMES[BOSS] = dict(MONTEE)
    spec = A.Spec(BOSS, "Atelier", "Workshop", "innomme", "L'Innommé", 0,
                  [(1, "Arène d'essai de l'Innommé", "The Nameless's trial arena", "GIGABOSS · L'Innommé", 0, 0,
                    "L'atelier de l'Horloger et l'arène de l'Innommé : son combat seul, pour les tests et les joueurs simulés", "")],
                  [(BOSS, 1, "Repousser l'Innommé", "Push back the Nameless", False, "gigaboss", "")], [], {})
    spec.id = "essai_innomme"
    z = A.Zone(spec, 1, "L'atelier de l'Horloger et l'arène de l'Innommé, assez grande pour huit joueurs.",
               "The Clockmaker's workshop and the Nameless's arena, big enough for eight players.", height=H8)
    F = FLOOR
    z.west(y=F, start=True)
    z.x = 16
    z.flat(8)
    workshop_and_arena(z, BOSS)
    z.L.data["bounds"] = [0, 0, z.x * T, H8 * T]
    lv = z.L.data
    lv["name"] = tr("L'Horloger · Atelier · Arène d'essai de l'Innommé", "The Clockmaker · Workshop · The Nameless's trial arena")
    lv["metadata"]["generator"] = "tools/levelgen/raid_montee.py"
    ids = [o["id"] for o in lv["objects"]]
    assert len(ids) == len(set(ids))
    out[os.path.join(TRIAL_DIR, "zone_1.json")] = json.dumps(lv, ensure_ascii=False, indent=1) + "\n"
    cat = {"id": spec.id, "revision": TRIAL_REVISION, "raid": "horloger", "branch": BOSS, "name": tr("ESSAI · ATELIER DE L'HORLOGER", "TRIAL · CLOCKMAKER'S WORKSHOP"),
           "gigaboss": "L'Innommé", "start_zone": 1, "generators_needed": 0, "lock_texts": {},
           "comment": "Written by tools/levelgen/raid_montee.py: the trial arena of the Nameless (the workshop and its arena), next to "
                      "the final route's. Never edit by hand.",
           "zones": [{"id": 1, "name": spec.zone_names[1], "sub": "GIGABOSS · L'Innommé", "x": 0, "y": 0, "level": "zone_1.json",
                      "inside": tr("L'atelier de l'Horloger et l'arène de l'Innommé : son combat seul, pour les tests et les joueurs simulés",
                                   "The Clockmaker's workshop and the Nameless's arena: its fight alone, for the tests and the simulated players"),
                      "event": "", "secret": False, "boss": True, "groups_required": 1, "minutes": 0}],
           "edges": [], "objectives": [{"id": BOSS, "index": 0, "zone": 1, "label": "Repousser l'Innommé", "optional": False, "role": "gigaboss", "pair": ""}]}
    out[os.path.join(TRIAL_DIR, "branch.json")] = json.dumps(cat, ensure_ascii=False, indent=1) + "\n"
    return RH


# ------------------------------------------------------------------ the overview (--map FILE.png)
def overview(level, path, scale=2):
    """A reduced picture of the Montée (PIL): its rock, its ledges, its mechanisms by world, its stages named. Reviews only."""
    from PIL import Image, ImageDraw, ImageFont
    W, Hh = int(level["bounds"][2] // T), int(level["bounds"][3] // T)
    img = Image.new("RGB", (W * scale + 20, Hh * scale + 60), (11, 15, 30))
    d = ImageDraw.Draw(img)
    try:
        font = ImageFont.truetype(os.path.join(ROOT, "assets", "fonts", "ChakraPetch-SemiBold.ttf"), 14)
    except OSError:
        font = ImageFont.load_default()
    ox, oy = 10, 40
    d.text((ox, 10), "La Montée vers l'atelier — %d × %d tuiles, six paliers, aucune embuscade" % (W, Hh), fill=(255, 210, 122), font=font)
    cols = {k: tuple(int(v[i:i + 2], 16) for i in (1, 3, 5)) for k, v in RH_COLOURS.items()}
    for o in level["objects"]:
        x, y, w, h = [v / T for v in o["rect"]]
        box = [ox + x * scale, oy + y * scale, ox + (x + w) * scale, oy + (y + h) * scale]
        if o["type"] == "solid":
            d.rectangle(box, fill=(70, 64, 58))
        elif o["type"] == "oneway":
            d.rectangle([box[0], box[1], box[2], box[1] + 2], fill=(196, 160, 96))
        elif "world" in o.get("props", {}):
            c = cols.get(o["props"]["world"], (200, 200, 200))
            d.rectangle([box[0], box[1], max(box[0] + 3, box[2]), max(box[1] + 3, box[3])], outline=c)
        elif o["type"] in ("health_orb", "energy_orb"):
            d.ellipse([box[0] - 2, box[1] - 2, box[0] + 4, box[1] + 4], fill=(120, 255, 160))
        elif o["type"] == "checkpoint":
            d.rectangle(box, fill=(120, 200, 255))
    for p in level["metadata"]["raid"]["passages"]:
        x, y, w, h = [v / T for v in p["rect"]]
        d.rectangle([ox + x * scale, oy + y * scale, ox + (x + w) * scale, oy + (y + h) * scale], outline=(159, 216, 255), width=2)
    names = {w: n for w, n, _ in LAWS}
    last = -999
    for m in level["metadata"]["raid"]["laws"]:
        x, y = m["x"] / T, m["y"] / T
        label = names[m["world"]][0]
        lx = max(ox + x * scale, last + 4)
        d.text((lx, oy + (y - 30) * scale), label, fill=cols[m["world"]], font=font)
        last = lx + d.textlength(label, font=font)
    img.save(path)
    print("wrote %s" % path)


def outputs():
    """Every file this script writes: {relative path: text} (its levels and catalogs, without writing them)."""
    out = {}
    saved = A.write_json
    A.write_json = lambda path, d: out.__setitem__(os.path.relpath(path, ROOT), json.dumps(d, ensure_ascii=False, indent=1) + "\n")
    try:
        cat, levels = build()
        trial(out)
    finally:
        A.write_json = saved
    return out, levels


def main():
    check = "--check" in sys.argv
    out, levels = outputs()
    pictures = thumbs()
    if check:
        bad = [rel for rel, text in out.items()
               if not os.path.exists(os.path.join(ROOT, rel)) or open(os.path.join(ROOT, rel), encoding="utf-8").read() != text]
        bad += [rel for rel, data in sorted(pictures.items())
                if not os.path.exists(os.path.join(ROOT, rel)) or open(os.path.join(ROOT, rel), "rb").read() != data]
        if pictures != thumbs():
            bad.append("assets/ui/films/horloger_innomme_*.png (deux rendus différents : pas déterministe)")
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/raid_montee.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    for rel, text in sorted(out.items()):
        path = os.path.join(ROOT, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote %s" % rel)
    for rel, data in sorted(pictures.items()):
        with open(os.path.join(ROOT, rel), "wb") as f:
            f.write(data)
        print("wrote %s" % rel)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])
    if "--map" in sys.argv and sys.argv.index("--map") + 1 < len(sys.argv):
        overview(levels[1], sys.argv[sys.argv.index("--map") + 1])


if __name__ == "__main__":
    main()
