#!/usr/bin/env python3
"""The entry films of the raids' gigaboss (titan 20 / Horloger 4, docs/RAIDS.md §50, docs/HORLOGER.md §25).

When the group first reaches the arena of a gigaboss in an instance, its zone is held for the transition from the
vestiaire, this film and its fade (game/raid/EntryFilms.h: the same steps on every computer, nobody skips it); the
fight starts after it. Fifteen films, one per gigaboss: Asterion's eight (Skullmaw, Dreadfang, Pyroclast, Heartbreaker,
Voidworm, Graviton, Titanus, the Heart) and the Horloger's seven (the six guardians and l'Innommé). Each one is made of
two scenes drawn by the game (BossStoryScene): the arena in its theme with the gigaboss asleep in it (its real sprite,
dark, its eyes lit), then its awakening (its real clips: its warning, then its roar) under its name.

Writes:
  * data/raids/entree_<boss>.json: the film (its shots: captions, lengths, titles), English with --en;
  * data/raids/entree_scenes.json: the scenes of the fifteen films;
  * assets/ui/films/entree_<boss>.png: the thumbnails of the Films (a still of its awakening, as the game draws it:
    tools/assetgen/environment/story_stage.py);
  * server/src/raidEntryFilms.json: the steps each catalog's arena is held (the server refuses a report of the fight
    before they are over).

Usage: python3 tools/levelgen/entry_films.py [--check] [--en FILE]
"""
import io
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
FILM_DIR = os.path.join(ROOT, "data", "raids")
SERVER_COPY = os.path.join(ROOT, "server", "src", "raidEntryFilms.json")
SIM_HZ = 120
# The transition from the vestiaire (0.4 s closing, 0.7 s opening) before the film, and the film's fade after it
# (game/raid/EntryFilms.h kEntryLead, kEntryFade; ui/screens/BossStoryScene kFilmFade).
LEAD = 1.1
FADE = 0.9

EN = {}


def tr(fr, en):
    """A French text of the films, with its English (merged by --en)."""
    if fr in EN and EN[fr] != en:
        raise ValueError("two translations for %r" % fr)
    EN[fr] = en
    return fr


def K(t, **kw):
    k = {"t": round(float(t), 3)}
    for name, v in kw.items():
        if v is None:
            continue
        if name == "pos":
            v = [round(float(v[0]), 1), round(float(v[1]), 1)]
        elif isinstance(v, float):
            v = round(v, 3)
        k[name] = v
    return k


# One row per gigaboss, in the order of the Films (and of Progression::entryFilms' bits, game/raid/EntryFilms.cpp):
# boss, raid, server catalog, seconds, backdrop (« planet » layers or a painting), colours (title, glow), particles,
# ambience, music, its cry, its sprite's scale, its caption, its title and epithet.
BOSSES = [
    dict(boss="skullmaw", raid="asterion", catalog="asterion_crane", seconds=10.0, planet="pyralis", tint=("#9a7ab0", "#7a5a8a", "#6a4a7a"),
         color="#c9a8ff", glow="#b070ff", particles="dust", amb="sounds/story_amb_crypt.wav", music="music/liche_boss.ogg",
         cry="sounds/star_roar.wav", scale=0.78,
         line=("Au sommet du titan, le crâne d'Asterion ouvre un œil.", "At the top of the titan, Asterion's skull opens one eye."),
         title=("SKULLMAW", "SKULLMAW"), sub=("Le crâne qui voit tout", "The skull that sees everything")),
    dict(boss="dreadfang", raid="asterion", catalog="asterion_bras_gauche", seconds=10.0, planet="glacior", tint=("#b8d8ff", "#9ac0e8", "#86a8d0"),
         color="#7ff6ff", glow="#5ad8ff", particles="snow", amb="sounds/story_amb_cave.wav", music="music/glacior_boss.ogg",
         cry="sounds/boss_roar_ice.wav", scale=0.78,
         line=("Dans le bras gauche, des griffes-lames crissent sous le givre.", "In the left arm, blade-claws screech under the frost."),
         title=("DREADFANG", "DREADFANG"), sub=("Les griffes du bras gauche", "The claws of the left arm")),
    dict(boss="pyroclast", raid="asterion", catalog="asterion_bras_droit", seconds=10.0, planet="pyralis", tint=("#ffffff", "#ffd0b0", "#ffb890"),
         color="#ff8a2a", glow="#ff6a10", particles="embers", amb="sounds/story_amb_magma.wav", music="music/pyralis_boss.ogg",
         cry="sounds/boss_roar_fire.wav", scale=0.78,
         line=("Au bout du bras droit, la main de magma se referme.", "At the end of the right arm, the magma hand closes."),
         title=("PYROCLAST", "PYROCLAST"), sub=("La main de magma", "The magma hand")),
    dict(boss="heartbreaker", raid="asterion", catalog="asterion_torse", seconds=10.0, planet="noyau", tint=("#ffb0c8", "#e890b0", "#d07898"),
         color="#ff5d8f", glow="#ff2d6a", particles="sparks", amb="sounds/story_amb_deep.wav", music="music/singularis_boss.ogg",
         cry="sounds/story_heartbeat.wav", scale=0.78,
         line=("Sous les côtes du torse, quelque chose bat.", "Under the ribs of the torso, something beats."),
         title=("HEARTBREAKER", "HEARTBREAKER"), sub=("La cage qui garde le cœur", "The cage that guards the heart")),
    dict(boss="voidworm", raid="asterion", catalog="asterion_abdomen", seconds=10.0, planet="sylvanox", tint=("#c8f0a0", "#a8d880", "#90c070"),
         color="#9dff3a", glow="#6ae020", particles="dustfall", amb="sounds/story_amb_cave.wav", music="music/mycelia_boss.ogg",
         cry="sounds/wyrm_roar.wav", scale=0.68,
         line=("Dans le gouffre de l'abdomen, les anneaux se déroulent.", "In the chasm of the abdomen, the rings uncoil."),
         title=("VOIDWORM", "VOIDWORM"), sub=("Le ver du vide", "The void worm")),
    dict(boss="graviton", raid="asterion", catalog="asterion_jambe_gauche", seconds=10.0, planet="aethra", tint=("#c0e8ff", "#a0d0f0", "#88b8e0"),
         color="#7ff6ff", glow="#4ab8ff", particles="stars", amb="sounds/story_amb_space.wav", music="music/singularis_boss.ogg",
         cry="sounds/gravity_well.wav", scale=0.68,
         line=("Au pied du titan, les générateurs plient la gravité.", "At the titan's foot, the generators bend gravity."),
         title=("GRAVITON", "GRAVITON"), sub=("Le pied qui plie l'espace", "The foot that bends space")),
    dict(boss="titanus", raid="asterion", catalog="asterion_jambe_droite", seconds=10.0, planet="pyralis", tint=("#ffe0c0", "#f0c8a0", "#e0b088"),
         color="#ffb050", glow="#ff8a20", particles="ash", amb="sounds/story_amb_foundry.wav", music="music/titan_boss.ogg",
         cry="sounds/story_titan_roar.wav", scale=0.68,
         line=("Sous le talon de la jambe droite, la forge gronde.", "Under the heel of the right leg, the forge rumbles."),
         title=("TITANUS", "TITANUS"), sub=("Le talon de forge", "The forge heel")),
    dict(boss="asterion_coeur", raid="asterion", catalog="asterion_coeur", seconds=12.0, planet="noyau", tint=("#ffe0a0", "#f0c880", "#e0b070"),
         color="#ffd27a", glow="#ffb030", particles="embers", amb="sounds/story_amb_space.wav", music="music/singularis_boss.ogg",
         cry="sounds/story_heartbeat.wav", scale=0.95, float_=True,
         line=("Au centre d'Asterion, une étoile captive bat dans sa cage de chair.", "At Asterion's centre, a captive star beats in its cage of flesh."),
         title=("LE CŒUR D'ASTERION", "ASTERION'S HEART"), sub=("Le Dévoreur de mondes", "The Devourer of Worlds")),
    dict(boss="jardinier", raid="horloger", catalog="horloger_serre", seconds=10.0, painting="stories/horloger/monde_serre.png", tint=("#ffffff",),
         color="#8fe8a0", glow="#3fa85a", particles="dust", amb="sounds/story_amb_night.wav", music="music/sylvanox_boss.ogg",
         cry="sounds/thorn_wall.wav", scale=0.64,
         line=("Sous le dôme de la Serre, le vieux jardinier taille le temps.", "Under the Greenhouse's dome, the old gardener prunes time."),
         title=("LE JARDINIER", "THE GARDENER"), sub=("Gardien de la Serre d'Avant", "Guardian of the Greenhouse of Before")),
    dict(boss="colosse_givre", raid="horloger", catalog="horloger_glacier", seconds=10.0, painting="stories/horloger/monde_glacier.png", tint=("#ffffff",),
         color="#9ff6ff", glow="#5ad8ff", particles="snow", amb="sounds/story_amb_cave.wav", music="music/glacior_boss.ogg",
         cry="sounds/boss_roar_ice.wav", scale=0.64,
         line=("Sur le Glacier de Demain, le sable du sablier reste figé.", "On the Glacier of Tomorrow, the hourglass's sand stays frozen."),
         title=("LE COLOSSE DE GIVRE", "THE FROST COLOSSUS"), sub=("Gardien du Glacier de Demain", "Guardian of the Glacier of Tomorrow")),
    dict(boss="forgeron_fourneau", raid="horloger", catalog="horloger_forge", seconds=10.0, painting="stories/horloger/monde_forge.png", tint=("#ffffff",),
         color="#ffb46a", glow="#ff7a20", particles="embers", amb="sounds/story_amb_foundry.wav", music="music/pyralis_boss.ogg",
         cry="sounds/golem_slam.wav", scale=0.64,
         line=("Dans la Forge en Boucle, chaque coup de marteau revient.", "In the Looping Forge, every hammer blow comes back."),
         title=("LE FORGERON-FOURNEAU", "THE FURNACE SMITH"), sub=("Gardien de la Forge en Boucle", "Guardian of the Looping Forge")),
    dict(boss="pelerin", raid="horloger", catalog="horloger_ruines", seconds=10.0, painting="stories/horloger/monde_ruines.png", tint=("#ffffff",),
         color="#d6a8ff", glow="#9a60ff", particles="dustfall", amb="sounds/story_amb_night.wav", music="music/mecanisme_tour.ogg",
         cry="sounds/story_stone.wav", scale=0.64,
         line=("Dans les Ruines d'Aethra, les pierres remontent le temps.", "In the Ruins of Aethra, the stones go back in time."),
         title=("LE PÈLERIN", "THE PILGRIM"), sub=("Gardien des Ruines d'Aethra", "Guardian of the Ruins of Aethra")),
    dict(boss="bibliothecaire", raid="horloger", catalog="horloger_archives", seconds=10.0, painting="stories/horloger/monde_archives.png",
         tint=("#ffffff",), color="#f4e8c8", glow="#ffd27a", particles="dust", amb="sounds/story_amb_crypt.wav", music="music/pyralis_boss.ogg",
         cry="sounds/story_tock.wav", scale=0.64,
         line=("Aux Archives Figées, une lanterne tourne les pages du temps.", "In the Frozen Archives, a lantern turns the pages of time."),
         title=("LE BIBLIOTHÉCAIRE", "THE LIBRARIAN"), sub=("Gardien des Archives Figées", "Guardian of the Frozen Archives")),
    dict(boss="sentinelle_cadran", raid="horloger", catalog="horloger_cadran", seconds=10.0, painting="stories/horloger/monde_cadran.png",
         tint=("#ffffff",), color="#ffe08a", glow="#ffc040", particles="sparks", amb="sounds/story_amb_deep.wav", music="music/pyralis_boss.ogg",
         cry="sounds/story_tock.wav", scale=0.64,
         line=("Au Cadran Central, une aiguille d'or balaie le cadran.", "At the Central Dial, a golden hand sweeps the dial."),
         title=("LA SENTINELLE", "THE SENTINEL"), sub=("Gardienne du Cadran Central", "Guardian of the Central Dial")),
    dict(boss="innomme", raid="horloger", catalog="horloger_montee", seconds=12.0, painting="stories/horloger/horloges.png", tint=("#c8c0ff",),
         bench=True, color="#c8a0ff", glow="#8a60ff", particles="stars", amb="sounds/story_amb_deep.wav", music="music/mecanisme_tour.ogg",
         cry="sounds/story_tear.wav", scale=0.64,
         line=("En haut de la Montée, derrière la montre, une ombre ouvre les yeux.", "At the top of the Climb, behind the watch, a shadow opens its eyes."),
         title=("L'INNOMMÉ", "THE NAMELESS"), sub=("Le vrai maître de l'Échappement", "The true master of the Escapement")),
]
SHOTS = {10.0: (4.0, 6.0), 12.0: (5.0, 7.0)}  # the sleep, the awakening
FEET = 492.0  # where the gigaboss stands (stage units, 960 x 540)


def frame_height(boss):
    """Its sprite and the height of its frames (where its eyes are)."""
    enemy = json.load(open(os.path.join(ROOT, "data", "enemies", boss + ".json"), encoding="utf-8"))
    anim = json.load(open(os.path.join(ROOT, "assets", enemy["animation"]), encoding="utf-8"))
    return enemy["animation"], float(anim["frameHeight"])


def backdrop(b, length, bright):
    """The arena in its theme: a planet's layers (Asterion's lairs, as their levels draw them) or a world's painting (the
    Horloger's), slowly drifting."""
    k = 1.0 if bright else 0.62
    if "planet" in b:
        p = "backgrounds/%s/" % b["planet"]
        sky, far, mid = b["tint"]
        return [
            {"id": "ciel", "layer": p + "sky.png", "depth": 0.0, "tint": sky, "keys": [K(0.0, pos=(0.0, 0.0), scale=0.75, alpha=1.0)]},
            {"id": "loin", "layer": p + "far.png", "depth": 0.2, "tint": far, "drift": [-3.0, 0.0],
             "keys": [K(0.0, pos=(-40.0, -10.0), scale=0.82, alpha=0.9 * k)]},
            {"id": "milieu", "layer": p + "mid.png", "depth": 0.45, "tint": mid, "drift": [-6.0, 0.0],
             "keys": [K(0.0, pos=(-60.0, 0.0), scale=0.86, alpha=0.95 * k)]},
        ]
    out = [{"id": "monde", "layer": b["painting"], "depth": 0.2, "tint": b["tint"][0], "drift": [-3.0, 0.0],
            "keys": [K(0.0, pos=(-30.0, -18.0), scale=1.07, alpha=0.85 * k if bright else 0.55)]}]
    if b.get("bench"):  # l'Innommé: the Clockmaker's workshop, his bench in front
        out.append({"id": "etabli", "layer": "stories/horloger/etabli.png", "depth": 0.6, "keys": [K(0.0, pos=(-10.0, 440.0), scale=2.05, alpha=0.9)]})
    return out


def scenes_of(b):
    sleep, wake = SHOTS[b["seconds"]]
    anim, fh = frame_height(b["boss"])
    scale = b["scale"]
    height = fh * 2.0 * scale * 0.85  # its body (its frame's margin aside)
    feet = FEET - (70.0 if b.get("float_") else 0.0)
    head = (480.0, feet - height * 0.72)
    ash = [{"id": "particules", "particles": b["particles"], "color": b["color"], "area": [40.0, 40.0, 880.0, 460.0], "depth": 1.1,
            "keys": [K(0.0, alpha=0.55)]}]
    # 1. The arena, its gigaboss asleep in it: a dark shape, its eyes lit, breathing.
    sleeping = {
        "size": [960, 540], "length": sleep, "backdrop": "#04050a",
        "camera": [K(0.0, pos=(440.0, 300.0), zoom=1.0, ease="linear"), K(sleep, pos=(480.0, 290.0), zoom=1.1)],
        "sfx": [{"sound": b["amb"], "t": 0.0, "volume": 0.35, "fade": 0.5, "loop": True}],
        "elements": backdrop(b, sleep, False) + [
            {"id": "aura", "glow": b["glow"], "radius": 330.0, "depth": 0.8, "keys": [K(0.0, pos=(480.0, feet - height * 0.45), alpha=0.18)],
             "pulse": [0.35, 2.4]},
            {"id": "gigaboss", "sprite": anim, "depth": 1.0, "tint": "#262433",
             "keys": [K(0.0, pos=(480.0, feet), scale=scale, alpha=0.0, clip="idle"), K(0.8, alpha=0.0, ease="linear"), K(2.2, alpha=0.95)],
             "shadow": {"alpha": 0.5, "size": [260.0, 40.0]}},
            {"id": "regard", "glow": b["color"], "radius": 46.0, "depth": 1.02, "blend": "add",
             "keys": [K(0.0, pos=head, alpha=0.0), K(1.6, alpha=0.0, ease="linear"), K(2.4, alpha=0.85)], "pulse": [0.4, 1.3]},
        ] + ash,
    }
    if b["boss"] in ("heartbreaker", "asterion_coeur"):
        sleeping["sfx"] += [{"sound": "sounds/story_heartbeat.wav", "t": float(t), "volume": 0.5} for t in (0.8, 2.0, 3.2)]
    if b["raid"] == "horloger":
        sleeping["sfx"] += [{"sound": "sounds/story_tick.wav" if k % 2 == 0 else "sounds/story_tock.wav", "t": 0.5 + k, "volume": 0.35}
                            for k in range(int(sleep) - 1)]
    # 2. Its awakening: lit at once, its warning, then its roar (a flash, the stage shaking), under its name.
    roar = 1.4
    awake = {
        "size": [960, 540], "length": wake, "backdrop": "#04050a",
        "camera": [K(0.0, pos=(480.0, head[1] + 40.0), zoom=1.22, ease="out"), K(roar + 0.6, pos=(480.0, 280.0), zoom=1.0, ease="linear"),
                   K(wake, pos=(480.0, 276.0), zoom=1.04)],
        "shake": [{"from": roar, "to": roar + 1.0, "amount": 7.0}],
        "flash": [{"t": roar, "in": 0.08, "out": 0.9, "color": b["color"], "alpha": 0.5}],
        "sfx": [{"sound": b["amb"], "t": 0.0, "volume": 0.3, "fade": 0.5, "loop": True},
                {"sound": b["cry"], "t": roar, "volume": 0.9},
                {"sound": "sounds/story_reveal.wav", "t": roar + 0.5, "volume": 0.5}],
        "elements": backdrop(b, wake, True) + [
            {"id": "aura", "glow": b["glow"], "radius": 420.0, "depth": 0.8,
             "keys": [K(0.0, pos=(480.0, feet - height * 0.45), alpha=0.2), K(roar, alpha=0.2, ease="linear"), K(roar + 0.3, alpha=0.75),
                      K(wake, alpha=0.4)], "pulse": [0.25, 1.6]},
            {"id": "gigaboss", "sprite": anim, "depth": 1.0,
             "keys": [K(0.0, pos=(480.0, feet), scale=scale, alpha=1.0, clip="telegraph"), K(roar, scale=scale, clip="roar", ease="out"),
                      K(roar + 0.4, scale=scale * 1.05), K(wake, scale=scale * 1.05)],
             "shadow": {"alpha": 0.55, "size": [280.0, 44.0]}},
            {"id": "eclat", "glow": b["color"], "radius": 160.0, "depth": 1.05, "blend": "add",
             "keys": [K(0.0, pos=head, alpha=0.0), K(roar - 0.1, alpha=0.0, ease="linear"), K(roar + 0.15, alpha=0.9), K(roar + 1.2, alpha=0.0)]},
        ] + ash,
    }
    return {b["boss"] + "_sommeil": sleeping, b["boss"] + "_reveil": awake}


def film_of(b):
    sleep, wake = SHOTS[b["seconds"]]
    title = {"t": 1.9, "to": wake - 0.25, "text": tr(*b["title"]), "subtitle": tr(*b["sub"]), "pos": [0.5, 0.16], "width": 0.84, "size": 62,
             "color": b["color"]}
    where = "Asterion" if b["raid"] == "asterion" else "l'Horloger"
    return {"format": "cosmic.film", "version": 1,
            "comment": "Written by tools/levelgen/entry_films.py: the entry film of %s (docs/RAIDS.md §50), played to the whole group at its "
                       "first arrival in its arena in an instance of the raid of %s, while its zone is held (game/raid/EntryFilms.h); its "
                       "scenes are in entree_scenes.json. Never edit by hand." % (b["boss"], where),
            "boss": b["boss"], "kind": "film", "title": b["title"][0], "color": b["color"], "accent": b["glow"], "music": b["music"],
            "scenes": "raids/entree_scenes.json",
            "shots": [{"scene": b["boss"] + "_sommeil", "duration": sleep, "text": tr(*b["line"])},
                      {"scene": b["boss"] + "_reveil", "duration": wake, "text": "", "titles": [title]}]}


def server_copy():
    films = []
    for k, b in enumerate(BOSSES):
        films.append({"boss": b["boss"], "film": "entree_" + b["boss"], "raid": b["raid"], "catalog": b["catalog"], "seconds": b["seconds"],
                      "bit": k, "hold_ticks": int(round((LEAD + b["seconds"] + FADE) * SIM_HZ))})
    return {"format": "cosmic.raid_entry_films", "version": 1,
            "comment": "Written by tools/levelgen/entry_films.py (titan 20 / Horloger 4, docs/RAIDS.md §50): the steps the arena of each "
                       "catalog's gigaboss is held at the group's first arrival (the transition, its entry film, its fade), the same as "
                       "game/raid/EntryFilms.h. The server refuses a report of the fight before they are over. Never edit by hand.",
            "lead": LEAD, "fade": FADE, "sim_hz": SIM_HZ, "films": films}


def outputs():
    """{relative path: text} of every JSON file this script writes."""
    out = {}

    def put(path, d):
        out[os.path.relpath(path, ROOT)] = json.dumps(d, ensure_ascii=False, indent=1) + "\n"

    scenes = {}
    for b in BOSSES:
        put(os.path.join(FILM_DIR, "entree_%s.json" % b["boss"]), film_of(b))
        scenes.update(scenes_of(b))
    put(os.path.join(FILM_DIR, "entree_scenes.json"),
        {"format": "cosmic.film_scenes", "version": 1,
         "comment": "Written by tools/levelgen/entry_films.py: the scenes of the fifteen entry films of the raids' gigaboss. Never edit by hand.",
         "scenes": scenes})
    put(SERVER_COPY, server_copy())
    return out


def thumbs():
    """{relative path: PNG bytes} of the thumbnails (deterministic: rendered from the scenes and the pictures on disk)."""
    env = os.path.join(ROOT, "tools", "assetgen", "environment")
    if env not in sys.path:
        sys.path.insert(0, env)
    from PIL import Image
    import story_stage as S
    out = {}
    for b in BOSSES:
        scene = scenes_of(b)[b["boss"] + "_reveil"]
        img = S.render(scene, 2.6, size=(320, 180))
        buf = io.BytesIO()
        img.convert("RGB").quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(buf, format="PNG", optimize=True)
        out[os.path.join("assets", "ui", "films", "entree_%s.png" % b["boss"])] = buf.getvalue()
    return out


def main():
    out = outputs()
    pictures = thumbs()
    if "--check" in sys.argv:
        bad = [rel for rel, text in sorted(out.items())
               if not os.path.exists(os.path.join(ROOT, rel)) or open(os.path.join(ROOT, rel), encoding="utf-8").read() != text]
        bad += [rel for rel, data in sorted(pictures.items())
                if not os.path.exists(os.path.join(ROOT, rel)) or open(os.path.join(ROOT, rel), "rb").read() != data]
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/entry_films.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)
    for rel, text in sorted(out.items()):
        with open(os.path.join(ROOT, rel), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote %s" % rel)
    for rel, data in sorted(pictures.items()):
        with open(os.path.join(ROOT, rel), "wb") as f:
            f.write(data)
        print("wrote %s" % rel)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        path = sys.argv[sys.argv.index("--en") + 1]
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(dict(sorted(EN.items())), f, ensure_ascii=False, indent=1)
            f.write("\n")
        print("%s : %d textes et leur anglais" % (path, len(EN)))


if __name__ == "__main__":
    main()
