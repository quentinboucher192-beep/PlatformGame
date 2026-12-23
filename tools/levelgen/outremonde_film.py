#!/usr/bin/env python3
"""The Otherworld's film, « L'OUTREMONDE » (docs/OUTREMONDE_ANTICHAMBRE.md § 4): 31 s in five shots.

Played once at the end of the Otherworld's entrance tutorial (the Antechamber), before the Threshold
(ui/screens/OutremondeFilm), then kept in Collection › Galerie › Films. Its thread is the luminous sap: it leaves the
Threshold and lights the world room by room. Drawn by the game (BossStoryScene) from the drawings of
tools/assetgen/environment/story_outremonde.py (the world in section, its sap, its vault of roots: run it first) and the
game's own sheets (Nova, Lumen's stall, a beacon, a crystal chest, the creatures of the roots, their guardian unnamed).

  1 passage  5 s  the portal's ring turns in its dust; Nova runs, leaps, dashes into it; a violet flash, then black
  2 monde    7 s  the world in section, unlit; the sap leaves the lit Threshold and gains the rooms, the camera pulls back
  3 seuil    6 s  Lumen waves at its stall; further on a crystal chest, alone in the dark, opens: a heart rises from it
  4 racines  6 s  three shadows warn one after the other, their hearts whiten; a far bigger heart lights up behind them
  5 titre    7 s  Nova on a ledge by a lit beacon, the whole lit world before her; « L'OUTREMONDE »

Writes:
  * data/outremonde/film_seuil.json: the film (its shots: captions, lengths, the title), English with --en;
  * data/outremonde/film_seuil_scenes.json: its five scenes;
  * assets/ui/films/outremonde_seuil.png: its thumbnail (shot 5 as the game draws it: story_stage.render).

The places of the rooms come from the section itself (story_outremonde.world): run this again when the world grows.
Before writing, every picture, animation, clip and sound a scene names is checked to exist.

Usage: python3 tools/levelgen/outremonde_film.py [--check] [--en FILE] [--preview DIR]
"""
import io
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
ASSETS = os.path.join(ROOT, "assets")
FILM = os.path.join("data", "outremonde", "film_seuil.json")
SCENES = os.path.join("data", "outremonde", "film_seuil_scenes.json")
THUMB = os.path.join("assets", "ui", "films", "outremonde_seuil.png")
ENV = os.path.join(ROOT, "tools", "assetgen", "environment")
if ENV not in sys.path:
    sys.path.insert(0, ENV)

GREEN, VIOLET, GOLD = "#8fe8a0", "#c8a0ff", "#f2c36b"
MUSIC = "music/sylvanox_depths.ogg"
A = "animations/"
ST = "animations/stories/outremonde_"
BG = "backgrounds/sylvanox/"
COUPE = "stories/outremonde/coupe.png"
PIX = 2.0        # units per image pixel at scale 1 (kStoryPixel)
WORLD_SCALE = 0.75  # the section (640 x 360) fills the stage (960 x 540)
THUMB_AT = 3.6   # the moment of shot 5 the thumbnail shows

EN = {}


def tr(fr, en):
    """A French text of the film, with its English (merged by --en)."""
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


def snd(name, t, volume, **kw):
    s = {"sound": "sounds/%s.wav" % name, "t": float(t), "volume": volume}
    s.update(kw)
    return s


def glow(id_, color, radius, keys, depth=1.0, pulse=None):
    e = {"id": id_, "glow": color, "radius": float(radius), "depth": depth, "keys": keys}
    if pulse:
        e["pulse"] = [float(v) for v in pulse]
    return e


def motes(id_, kind, color, alpha, area=(0.0, 0.0, 960.0, 540.0), depth=1.1, keys=None):
    return {"id": id_, "particles": kind, "color": color, "area": [float(v) for v in area], "depth": depth, "keys": keys or [K(0.0, alpha=alpha)]}


def backdrop(tint, depths=(0.0, 0.2, 0.45, 0.7), names=("sky", "far", "mid", "near"), alpha=1.0):
    """Sylvanox's own layers, tinted, each at its depth (repeated sideways: a travelling never shows their end)."""
    out = []
    for name, depth in zip(names, depths):
        out.append({"id": "fond_" + name, "layer": BG + name + ".png", "depth": depth, "tint": tint, "repeat": True,
                    "keys": [K(0.0, pos=(0.0, 0.0), scale=WORLD_SCALE, alpha=alpha)]})
    return out


def the_world():
    """The section's rooms and where they are on the stage (units)."""
    import story_outremonde as O
    wd = O.world()

    def at(room):
        cx, cy = O.room_centre(room)
        return (cx * PIX * WORLD_SCALE, cy * PIX * WORLD_SCALE)

    return O, wd, at


def lit_rooms(O, wd, n=9):
    """`n` rooms spread over the ranks and the picture (the glows laid on them), by the frame they light at."""
    rooms = sorted((r for r in wd["rooms"] if r["kind"] not in ("seuil", "gardien")),
                   key=lambda r: (O.frame_of(wd, r["rank"]), r["rank"], r["c0"][0] * 7 % 5, r["c0"]))
    step = len(rooms) / float(n)
    picked = [rooms[int(i * step + step / 2)] for i in range(n)]
    return picked


# =================================================================== the five scenes
def passage():
    D = 5.0
    ring = (640.0, 262.0)
    gone = 3.4  # Nova is through
    out = 4.3   # black
    els = []

    def turn(r0, r1, t):  # a turn that runs over the whole shot (every key says where it is: a key without it would hold it)
        return round(r0 + (r1 - r0) * t / D, 3)

    for i, (scale, r0, r1, a) in enumerate(((1.35, 0.0, 22.0, 0.3), (1.0, 40.0, 8.0, 0.42), (0.7, 200.0, 250.0, 0.5))):
        els.append({"id": "poussiere%d" % (i + 1), "sprite": ST + "poussiere.json", "depth": 0.8 + 0.1 * i, "blend": "add", "tint": "#9a70e8",
                    "keys": [K(0.0, pos=ring, scale=scale, alpha=a, rot=r0, clip="idle"), K(gone, alpha=a, rot=turn(r0, r1, gone), ease="linear"),
                             K(out, alpha=0.0, rot=turn(r0, r1, out), ease="linear"), K(D, rot=r1, ease="linear")]})
    els.append(glow("lueur", VIOLET, 220.0, [K(0.0, pos=ring, alpha=0.5), K(gone - 0.2, alpha=0.6, ease="linear"), K(gone, alpha=1.0, scale=1.25),
                                              K(out, alpha=0.0, scale=0.7)], pulse=(0.25, 1.6)))
    els.append({"id": "anneau", "sprite": ST + "anneau.json", "depth": 1.0,
                "keys": [K(0.0, pos=ring, scale=0.3, alpha=1.0, rot=0.0, clip="idle"), K(gone, rot=turn(0.0, 40.0, gone), alpha=1.0, ease="linear"),
                         K(out, rot=turn(0.0, 40.0, out), alpha=0.0, ease="linear"), K(D, rot=40.0, ease="linear")]})
    els.append(glow("coeur_portail", "#ffffff", 90.0, [K(0.0, pos=ring, alpha=0.0), K(gone - 0.25, alpha=0.0, ease="linear"),
                                                       K(gone, alpha=0.95, scale=1.3), K(gone + 0.7, alpha=0.0, scale=2.2)]))
    ground = 432.0
    els.append({"id": "nova", "sprite": A + "nova.json", "depth": 1.0,
                "keys": [K(0.0, pos=(-70.0, ground), scale=2.0, alpha=1.0, clip="run"),
                         K(2.6, pos=(392.0, ground), ease="linear", clip="jump"),
                         K(2.95, pos=(468.0, 318.0), ease="out"),
                         K(3.2, pos=(520.0, 286.0), ease="linear", clip="dash"),
                         K(gone - 0.04, pos=(628.0, 264.0), scale=1.5, alpha=1.0, ease="in"),
                         K(gone, pos=ring, scale=1.2, alpha=0.0, ease="linear")]})
    els.append(motes("poussiere_air", "dust", VIOLET, 0.5, keys=[K(0.0, alpha=0.5), K(gone, alpha=0.5, ease="linear"), K(out, alpha=0.0)]))
    return {"size": [960, 540], "length": D, "backdrop": "#07040f",
            "camera": [K(0.0, pos=(480.0, 270.0), zoom=1.0), K(gone, pos=(600.0, 266.0), zoom=1.35)],
            "flash": [{"t": gone, "in": 0.08, "out": 0.7, "color": VIOLET, "alpha": 0.85}],
            "sfx": [snd("story_amb_cave", 0.0, 0.35, fade=0.5, loop=True), snd("portal", 3.3, 0.9)],
            "elements": els}


def monde():
    D = 7.0
    O, wd, at = the_world()
    start, rate = 0.8, 1.7  # the sap leaves; a frame of « allume » every 1 / 1.7 s
    seuil = at(wd["seuil"])
    els = [{"id": "coupe", "layer": COUPE, "depth": 1.0, "keys": [K(0.0, pos=(0.0, 0.0), scale=WORLD_SCALE)]},
           {"id": "seve", "sprite": ST + "seve.json", "depth": 1.0,
            "keys": [K(0.0, pos=(0.0, 0.0), scale=WORLD_SCALE), K(start, clip="allume"), K(round(start + O.ALLUME / rate, 2) + 0.05, clip="bat")]},
           glow("lueur_seuil", GOLD, 70.0, [K(0.0, pos=seuil, alpha=0.5)], pulse=(0.3, 1.4))]
    for i, room in enumerate(lit_rooms(O, wd)):
        t = start + O.frame_of(wd, room["rank"]) / rate
        els.append(glow("lueur%d" % (i + 1), GREEN, 52.0,
                        [K(0.0, pos=at(room), alpha=0.0), K(round(t + 0.03 * i, 3), alpha=0.0, ease="linear"),
                         K(round(t + 0.03 * i + 0.22, 3), alpha=0.55, ease="out"), K(round(t + 0.03 * i + 1.1, 3), alpha=0.26)],
                        pulse=(0.35, 1.3, round(0.13 * i, 2))))
    els.append(motes("lucioles", "sparks", GREEN, 0.0, keys=[K(0.0, alpha=0.0), K(2.0, alpha=0.0, ease="linear"), K(4.5, alpha=0.7)]))
    els.append({"id": "voute", "sprite": ST + "voute.json", "depth": 1.3,  # it comes into the picture as the camera pulls back
                "keys": [K(0.0, pos=(-52.0, -15.0), scale=0.95, alpha=0.0, clip="idle"), K(1.6, alpha=0.0, ease="linear"), K(3.6, alpha=1.0)]})
    return {"size": [960, 540], "length": D, "backdrop": "#050b0a",
            "camera": [K(0.0, pos=seuil, zoom=2.4), K(6.0, pos=(480.0, 270.0), zoom=1.0)],
            "sfx": [snd("story_glow", t, 0.6) for t in (0.8, 2.0, 3.2, 4.4)],
            "elements": els}


def seuil():
    D = 6.0
    ground = 508.0
    stall, beacon, chest = 330.0, 566.0, 1004.0  # the chest: out of the frame until the travelling reaches it
    opens = 4.2
    els = backdrop("#8a6f9a")
    els += [glow("lueur_etal", GOLD, 230.0, [K(0.0, pos=(stall, ground - 150.0), alpha=0.34)], pulse=(0.2, 2.2)),
            {"id": "lumen", "sprite": A + "outremonde_epicerie.json", "depth": 1.0,
             "keys": [K(0.0, pos=(stall, ground), scale=2.0, clip="idle"), K(0.8, clip="salut"), K(2.4, clip="idle")]},
            glow("lueur_balise", GOLD, 120.0, [K(0.0, pos=(beacon, ground - 120.0), alpha=0.3)], pulse=(0.3, 1.1)),
            {"id": "balise", "sprite": A + "checkpoint.json", "depth": 1.0, "keys": [K(0.0, pos=(beacon, ground), scale=2.0, clip="active")]},
            glow("lueur_coffre", GOLD, 150.0, [K(0.0, pos=(chest, ground - 60.0), alpha=0.0), K(opens, alpha=0.0, ease="linear"),
                                               K(opens + 0.35, alpha=0.6, ease="out"), K(D, alpha=0.4)], pulse=(0.2, 1.0)),
            {"id": "coffre", "sprite": A + "outremonde_coffre.json", "depth": 1.0,
             "keys": [K(0.0, pos=(chest, ground), scale=2.0, clip="cristal_ferme"), K(opens, clip="cristal_ouvre"),
                      K(round(opens + 8 / 14.0, 3) + 0.01, clip="cristal_ouvert")]},
            # What a crystal chest of the world really holds: a phoenix feather (never a whole heart).
            {"id": "plume", "sprite": A + "outremonde_objets.json", "depth": 1.0,
             "keys": [K(0.0, pos=(chest, ground - 72.0), scale=1.5, alpha=0.0, clip="plume"), K(opens + 0.15, alpha=0.0, ease="linear"),
                      K(opens + 0.4, alpha=1.0, ease="linear"), K(D - 0.3, pos=(chest, ground - 192.0), ease="out")]},
            glow("lueur_plume", GOLD, 60.0, [K(0.0, pos=(chest, ground - 80.0), alpha=0.0), K(opens + 0.15, alpha=0.0, ease="linear"),
                                                  K(opens + 0.5, alpha=0.5), K(D - 0.3, pos=(chest, ground - 200.0), ease="out")], pulse=(0.3, 0.8)),
            motes("lucioles", "sparks", GREEN, 0.55, area=(0.0, 60.0, 1200.0, 420.0)),
            {"id": "voute", "sprite": ST + "voute.json", "depth": 1.25, "keys": [K(0.0, pos=(-50.0, -78.0), scale=1.15, clip="idle")]}]
    return {"size": [1200, 540], "length": D, "backdrop": "#0b0814",
            "camera": [K(0.0, pos=(480.0, 270.0), zoom=1.0), K(D, pos=(720.0, 270.0), zoom=1.0)],  # a travelling of 240 units
            "sfx": [snd("story_beacon", 0.4, 0.6), snd("collect_relic", opens, 0.8)],
            "elements": els}


def racines():
    D = 6.0
    ground = 506.0
    big = (668.0, 612.0)      # the guardian's feet (its sheet 128 x 112 at scale 3: its head leaves the frame)
    big_heart = (big[0] + 8 * PIX * 3.0, big[1] - 42 * PIX * 3.0)
    wakes, roars = 3.8, 4.6
    # The three shadows: their feet, when each warns, where its heart is from its point (sheet pixels).
    trio = [("akene", (236.0, ground), 1.2, (0, -37)), ("samarelle", (372.0, ground - 96.0), 2.0, (-5, -8)),
            ("phyllie", (500.0, ground - 30.0), 2.8, (-1, -12))]
    els = backdrop("#1a2420", depths=(0.2, 0.45, 0.7), names=("far", "mid", "near"))
    els.append(glow("brume", "#1f6b45", 520.0, [K(0.0, pos=(400.0, 400.0), alpha=0.3), K(D, alpha=0.36)], depth=0.8, pulse=(0.2, 3.0)))
    els.append(glow("brume_fond", "#2f9a5c", 460.0, [K(0.0, pos=(big[0], 330.0), alpha=0.0), K(wakes - 0.2, alpha=0.0, ease="linear"),
                                                    K(wakes + 0.5, alpha=0.2), K(roars + 0.3, alpha=0.34), K(D, alpha=0.26)], depth=0.85))
    els.append({"id": "gardienne", "sprite": A + "aieule_racine.json", "depth": 0.9, "tint": "#0a0f0e",
                "keys": [K(0.0, pos=big, scale=3.0, alpha=0.0, clip="idle"), K(wakes - 0.3, alpha=0.0, ease="linear"),
                         K(wakes, alpha=0.85, ease="linear", clip="telegraph_coeur"), K(roars, scale=3.0, alpha=1.0, clip="roar", ease="out"),
                         K(roars + 0.5, scale=3.12)]})
    els.append(glow("grand_coeur_halo", "#fff2d0", 250.0, [K(0.0, pos=big_heart, alpha=0.0), K(wakes, alpha=0.0, ease="linear"),
                                                           K(wakes + 0.5, alpha=0.3), K(roars + 0.2, alpha=0.5), K(D, alpha=0.36)], depth=0.9,
                    pulse=(0.3, 0.9)))
    els.append(glow("grand_coeur", "#ffffff", 84.0, [K(0.0, pos=big_heart, alpha=0.0), K(wakes, alpha=0.0, ease="linear"),
                                                     K(wakes + 0.35, alpha=0.9, ease="out"), K(roars + 0.2, alpha=1.0, scale=1.25), K(D, alpha=0.9, scale=1.15)],
                    depth=0.9, pulse=(0.25, 0.9)))
    for name, feet, t, (hx, hy) in trio:
        heart = (feet[0] + hx * PIX * 2.0, feet[1] + hy * PIX * 2.0)
        els.append({"id": name, "sprite": A + name + ".json", "depth": 1.0, "tint": "#101816",
                    "keys": [K(0.0, pos=feet, scale=2.0, clip="idle"), K(t, clip="telegraph")]})
        els.append(glow("coeur_" + name, "#ffffff", 30.0, [K(0.0, pos=heart, alpha=0.0), K(t, alpha=0.0, ease="linear"),
                                                           K(t + 0.3, alpha=0.95, ease="out"), K(t + 1.0, alpha=0.7)], pulse=(0.3, 0.8)))
    els.append(motes("spores", "dust", "#cfe8c0", 0.4))
    return {"size": [960, 540], "length": D, "backdrop": "#020504",
            "camera": [K(0.0, pos=(480.0, 270.0), zoom=1.0), K(D, pos=(540.0, 290.0), zoom=1.15)],
            "shake": [{"from": roars, "to": roars + 0.8, "amount": 5.0}],
            "sfx": [snd("story_heartbeat", t, v) for t, v in ((1.2, 0.6), (2.0, 0.6), (2.8, 0.6), (3.8, 0.9))],
            "elements": els}


def titre():
    D = 7.0
    O, wd, at = the_world()
    back = 0.6  # the world, further than the ledge: it moves less while the camera pulls back
    vault = (-80.0, -30.0)
    ledge = vault[1] + O.LEDGE_Y * PIX  # the top of the vault's ledge, on the stage
    beacon, nova = vault[0] + 96.0 * PIX, vault[0] + 160.0 * PIX
    # The world dims as the title comes over it (0.8 s): lit as in the second shot, its green would drown the letters.
    dim = lambda **kw: [K(0.0, alpha=1.0, **kw), K(0.5, alpha=1.0), K(1.6, alpha=0.34, ease="out")]
    els = [{"id": "coupe", "layer": COUPE, "depth": back, "keys": dim(pos=(0.0, 0.0), scale=WORLD_SCALE)},
           {"id": "seve", "sprite": ST + "seve.json", "depth": back, "keys": dim(pos=(0.0, 0.0), scale=WORLD_SCALE, clip="bat")},
           glow("lueur_seuil", GOLD, 70.0, [K(0.0, pos=at(wd["seuil"]), alpha=0.45)], depth=back, pulse=(0.3, 1.4))]
    for i, room in enumerate(lit_rooms(O, wd, 6)):
        els.append(glow("lueur%d" % (i + 1), GREEN, 52.0, [K(0.0, pos=at(room), alpha=0.28)], depth=back, pulse=(0.4, 1.3, round(0.17 * i, 2))))
    els += [{"id": "voute", "sprite": ST + "voute.json", "depth": 1.0, "keys": [K(0.0, pos=vault, scale=1.0, clip="idle")]},
            glow("lueur_balise", GOLD, 120.0, [K(0.0, pos=(beacon, ledge - 120.0), alpha=0.34)], pulse=(0.3, 1.1)),
            {"id": "balise", "sprite": A + "checkpoint.json", "depth": 1.0, "keys": [K(0.0, pos=(beacon, ledge), scale=2.0, clip="active")]},
            {"id": "nova", "sprite": A + "nova.json", "depth": 1.0, "keys": [K(0.0, pos=(nova, ledge), scale=2.0, clip="idle")]},
            motes("lucioles", "sparks", GREEN, 0.7)]
    return {"size": [960, 540], "length": D, "backdrop": "#050b0a",
            "camera": [K(0.0, pos=(480.0, 270.0), zoom=1.08, ease="out"), K(D, pos=(480.0, 270.0), zoom=1.0, ease="out")],
            "sfx": [snd("story_reveal", 0.6, 0.7)],
            "elements": els}


# (scene, seconds, caption)
SHOTS = [
    ("passage", passage, 5.0, ("De l'autre côté du portail, il n'y a pas de ligne d'arrivée.",
                               "On the other side of the portal, there is no finish line.")),
    ("monde", monde, 7.0, ("Un seul monde, des salles à perte de vue. Va où tu veux, reviens quand tu veux.",
                           "One single world, rooms as far as the eye can see. Go where you like, come back when you like.")),
    ("seuil", seuil, 6.0, ("Au Seuil, Lumen garde une lampe allumée. Au loin, des coffres attendent leur clé.",
                           "At the Threshold, Lumen keeps a lamp lit. Far off, chests await their key.")),
    ("racines", racines, 6.0, ("Et tout au fond, quelque chose garde les racines.", "And at the very bottom, something guards the roots.")),
    ("titre", titre, 7.0, None),
]
TITLE = ("L'OUTREMONDE", "THE OTHERWORLD")
SUBTITLE = ("Va partout. Rien ne presse.", "Go everywhere. There is no rush.")


def scenes():
    return {name: fn() for name, fn, _, _ in SHOTS}


def film():
    shots = []
    for name, _, seconds, line in SHOTS:
        shot = {"scene": name, "duration": seconds, "text": tr(*line) if line else "", "particles": "none", "zoom": 1.0}
        if not line:
            shot["titles"] = [{"t": 0.8, "to": 6.6, "text": tr(*TITLE), "subtitle": tr(*SUBTITLE), "pos": [0.5, 0.32], "width": 0.84, "size": 60,
                               "color": GREEN}]
        shots.append(shot)
    assert abs(sum(s["duration"] for s in shots) - 31.0) < 1e-6
    return {"format": "cosmic.film", "version": 1,
            "comment": "Written by tools/levelgen/outremonde_film.py: the Otherworld's film (docs/OUTREMONDE_ANTICHAMBRE.md § 4), played once at "
                       "the end of its entrance tutorial, before the Threshold (ui/screens/OutremondeFilm), then kept in the Collection's "
                       "films; its scenes are in film_seuil_scenes.json. Never edit by hand.",
            "boss": "outremonde", "kind": "film", "title": tr(*TITLE), "color": GREEN, "accent": VIOLET, "music": MUSIC,
            "scenes": "outremonde/film_seuil_scenes.json", "shots": shots}


# =================================================================== what the scenes name must exist
STAGE_KEYS = {"size", "length", "backdrop", "camera", "shake", "flash", "sfx", "elements"}
ELEMENT_KEYS = {"id", "layer", "sprite", "glow", "particles", "color", "depth", "blend", "tint", "radius", "area", "drift", "repeat", "hold",
                "pulse", "shadow", "keys"}
KEY_KEYS = {"t", "pos", "scale", "zoom", "alpha", "rot", "flip", "clip", "offset", "ease"}
PARTICLES = {"none", "stars", "dust", "sparks", "ember_rain", "ash", "embers", "snow", "dustfall"}


def verify(all_scenes, the_film):
    """Every picture, animation, clip and sound named exists; only keys the game reads (StoryStage::fromJson)."""
    bad = []

    def need(rel):
        if not os.path.isfile(os.path.join(ASSETS, rel)):
            bad.append("%s absent de assets/" % rel)
            return False
        return True

    need(the_film["music"])
    for shot in the_film["shots"]:
        if shot["scene"] not in all_scenes:
            bad.append("scène « %s » absente" % shot["scene"])
    for name, st in all_scenes.items():
        bad += ["%s : clé de scène inconnue « %s »" % (name, k) for k in st if k not in STAGE_KEYS]
        for fx in st.get("sfx", []):
            need(fx["sound"])
        for k in st.get("camera", []):
            bad += ["%s, caméra : clé inconnue « %s »" % (name, q) for q in k if q not in KEY_KEYS]
        ids = set()
        for el in st["elements"]:
            where = "%s, %s" % (name, el.get("id", "?"))
            if el.get("id") in ids:
                bad.append(where + " : deux éléments du même nom")
            ids.add(el.get("id"))
            bad += ["%s : clé inconnue « %s »" % (where, k) for k in el if k not in ELEMENT_KEYS]
            for k in el["keys"]:
                bad += ["%s : clé d'instant inconnue « %s »" % (where, q) for q in k if q not in KEY_KEYS]
            if [k["t"] for k in el["keys"]] != sorted(k["t"] for k in el["keys"]):
                bad.append(where + " : instants dans le désordre")
            if "layer" in el:
                need(el["layer"])
            elif "sprite" in el:
                if not need(el["sprite"]):
                    continue
                anim = json.load(open(os.path.join(ASSETS, el["sprite"]), encoding="utf-8"))
                need(anim["texture"])
                for k in el["keys"]:
                    if "clip" in k and k["clip"] not in anim["clips"]:
                        bad.append("%s : clip « %s » absent de %s" % (where, k["clip"], el["sprite"]))
            elif "particles" in el:
                if el["particles"] not in PARTICLES:
                    bad.append("%s : particules inconnues « %s »" % (where, el["particles"]))
            elif "glow" not in el:
                bad.append(where + " : ni image, ni planche, ni lueur, ni particules")
    if bad:
        raise SystemExit("outremonde_film.py :\n  " + "\n  ".join(bad))


def outputs():
    """{relative path: text} of every JSON file this script writes."""
    all_scenes, the_film = scenes(), film()
    verify(all_scenes, the_film)

    def text(d):
        return json.dumps(d, ensure_ascii=False, indent=1) + "\n"

    return {FILM: text(the_film),
            SCENES: text({"format": "cosmic.film_scenes", "version": 1,
                          "comment": "Written by tools/levelgen/outremonde_film.py: the five scenes of the Otherworld's film. Never edit by hand.",
                          "scenes": all_scenes})}


def render(stage, t, size=(960, 540)):
    """A scene at a time, as the game draws it (story_stage.render knows one size of stage: it is told the scene's own,
    the frame covered as BossStoryScene does)."""
    import story_stage as S
    w, h = S.W, S.H
    S.W, S.H = int(stage["size"][0]), int(stage["size"][1])
    try:
        return S.render(stage, t, size=size)
    finally:
        S.W, S.H = w, h


def thumbs():
    """{relative path: PNG bytes} of the thumbnail (deterministic: rendered from the scene and the pictures on disk)."""
    from PIL import Image
    img = render(titre(), THUMB_AT, size=(320, 180))
    buf = io.BytesIO()
    img.convert("RGB").quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(buf, format="PNG", optimize=True)
    return {THUMB: buf.getvalue()}


def preview(folder):
    """Every shot at a few moments, as the game draws it (to look at them; nothing of the game is written)."""
    os.makedirs(folder, exist_ok=True)
    moments = {"passage": (1.2, 3.1, 3.45, 3.9), "monde": (0.4, 2.2, 3.6, 6.5), "seuil": (1.2, 3.4, 5.4), "racines": (0.6, 3.2, 4.2, 5.2),
               "titre": (0.2, 3.6, 6.8)}
    for i, (name, fn, _, _) in enumerate(SHOTS, 1):
        stage = fn()
        for t in moments[name]:
            p = os.path.join(folder, "plan%d_%s_%04.1f.png" % (i, name, t))
            render(stage, t).save(p)
            print(p)


def main():
    if "--preview" in sys.argv and sys.argv.index("--preview") + 1 < len(sys.argv):
        preview(sys.argv[sys.argv.index("--preview") + 1])
        return
    out = outputs()
    pictures = thumbs()
    if "--check" in sys.argv:
        bad = [rel for rel, text in sorted(out.items())
               if not os.path.exists(os.path.join(ROOT, rel)) or open(os.path.join(ROOT, rel), encoding="utf-8").read() != text]
        bad += [rel for rel, data in sorted(pictures.items())
                if not os.path.exists(os.path.join(ROOT, rel)) or open(os.path.join(ROOT, rel), "rb").read() != data]
        print("\n".join("%s : pas la sortie du générateur (python3 tools/levelgen/outremonde_film.py)" % b for b in bad) or "OK")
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
