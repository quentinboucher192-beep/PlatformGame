#!/usr/bin/env python3
"""Writes server/site/outremonde-art.js: the pictures the wiki's map of L'Outremonde draws the world with (docs/online/
WIKI_OUTREMONDE.md, « La carte ») — the tiles of its grounds, its branches, its decor, one frame of each creature and of
each object — cut from the game's own sheets (assets/) into ONE picture, as a data URI (the Worker packs the site's text
files only). What it needs is listed by the wiki's catalogue (`art` in server/src/wikiOutremonde.generated.json, computed
from the world): run `node server/scripts/site-i18n.mjs` first, then
    python3 tools/site/outremonde_art.py
A test of the server (test/wikiOutremondeCarte.test.ts) fails when the world asks for a picture this file lacks.
"""
import base64, io, json, pathlib, sys
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
A = ROOT / "assets"
NEED = ROOT / "server/src/wikiOutremonde.generated.json"
OUT = ROOT / "server/site/outremonde-art.js"
OUT_FICHES = ROOT / "server/site/outremonde-fiches-art.js"
OUT_ANIMS = ROOT / "server/site/outremonde-anims.js"


def sheet(rel):
    return Image.open(A / rel).convert("RGBA")


def anim(name):
    return json.loads((A / "animations" / f"{name}.json").read_text())


def frame(name, clips, col=0):
    """One frame of an animation (the first clip of `clips` it has): (picture, pivot)."""
    j = anim(name)
    clip = next((j["clips"][c] for c in clips if c in j["clips"]), None) or next(iter(j["clips"].values()))
    w, h = j["frameWidth"], j["frameHeight"]
    return sheet(j["texture"]).crop((col * w, clip["row"] * h, col * w + w, clip["row"] * h + h)), j.get("pivot", [w // 2, h])


def tinted(im, hexa):
    """The picture as the game draws it with a tint: each channel multiplied."""
    t = [int(hexa[i : i + 2], 16) for i in (0, 2, 4)]
    return Image.merge("RGBA", [c.point([v * t[i] // 255 for v in range(256)]) if i < 3 else c for i, c in enumerate(im.split())])


# The decor's sheets in the game's order (DecorAtlas::builtinAtlases): a name is looked for in all of them, the first wins.
DECOR = ["sylvanox", "pyralis", "glacior", "confins", "horloger", "asterion"]
# The walls a power opens, as PowerGateEntity::render paves them (GATE_PICTURES of server/scripts/outremonde-types.mjs).
GATES = {"dash": ("breakable_wall", None), "impulse": ("breakable_wall", "ffc896"), "ground_pound": ("cracked_floor", None)}


def main():
    if not NEED.exists():
        sys.exit("server/src/wikiOutremonde.generated.json is missing: run `node server/scripts/site-i18n.mjs` first")
    need = json.loads(NEED.read_text())["index"]["art"]
    parts = {}  # key → (picture, extra)
    tiles = {}
    for m in need["materials"]:
        j = json.loads((A / "textures/tiles" / f"{m}.json").read_text())
        parts["tiles/" + m] = (sheet(j["texture"]), None)
        tiles[m] = {k: j[k] for k in ("tileSize", "maskRow", "variantRow", "variantCount", "innerCornerRow", "topDecorRow", "topDecorCount", "topDecorOffsetY", "mapColor") if k in j}
    pj = json.loads((A / "textures/tiles/platforms.json").read_text())
    plat = sheet(pj["texture"])
    for s in need["platforms"]:
        row = pj["styles"].get(s, 0)
        parts["plat/" + s] = (plat.crop((0, row * 16, 48, row * 16 + 16)), None)
    atlases = [json.loads((A / "sprites/decor" / f"{d}_decor.json").read_text()) for d in DECOR]
    for n in need["decor"]:
        name, _, tint = n.partition("@")
        j = next((j for j in atlases if name in j["sprites"]), None)
        if not j:
            sys.exit(f"décor inconnu : « {name} » n'est dans aucune planche de assets/sprites/decor ({', '.join(DECOR)})")
        x, y, w, h = j["sprites"][name]["rect"]
        # Hung from above (its pivot at its top) or standing: the game stretches it into its box either way.
        im = sheet(j["texture"]).crop((x, y, x + w, y + h))
        parts["decor/" + n] = (tinted(im, tint) if tint else im, None)
    for c in need["creatures"]:
        parts["creature/" + c] = frame(c, ["idle", "walk", "fly"])
    for k in need["chests"]:
        parts["coffre/" + k] = frame("outremonde_coffre", [k + "_ferme"])
    for b in need["shops"]:
        parts["boutique/" + b] = frame("outremonde_" + b, ["idle"])
    for p in need["powers"]:
        parts["tablette/" + p] = frame("power_unlock", [p])
    parts["balise"] = frame("checkpoint", ["active"])
    parts["eclat"] = frame("shard", ["spin"])
    parts["orbe"] = frame("health_orb", ["idle"])
    parts["coeur"] = frame("heart_container", ["idle"])
    parts["rebond"] = frame("bounce_pad", ["idle"])
    parts["pics"] = (sheet("sprites/objects/spikes.png"), None)
    parts["plateforme"] = (sheet("sprites/objects/moving_platform.png").crop((0, 0, 48, 16)), None)
    for p in need["gates"]:  # « intact », tiled by the page as the game does
        im, _ = frame(GATES[p][0], ["intact"])
        parts["mur/" + p] = (tinted(im, GATES[p][1]) if GATES[p][1] else im, None)
    parts["panneau"] = frame("sign", ["idle"])
    parts["depart"] = frame("nova", ["idle"]) if (A / "animations/nova.json").exists() else (sheet("sprites/player/nova.png").crop((0, 0, 32, 32)), [16, 32])

    for o in need["objects"]:
        parts["objet/" + o] = frame("outremonde_objets", [o])
    n = write(OUT, parts, f"export const TILES = {json.dumps(tiles, separators=(',', ':'), sort_keys=True)};\n")
    # The pages (« fiches »): a picture of every creature, object, power, playable form and shop — loaded by them only.
    f = need["fiches"]
    pages = {}
    for c in f["creatures"]:
        pages["creature/" + c] = frame(c, ["idle", "walk", "fly"])
    for o in f["objects"]:
        pages["objet/" + o] = frame("outremonde_objets", [o])
    icons = sheet("ui/icons_powers.png")
    for p, i in f["powers"].items():
        pages["pouvoir/" + p] = (icons.crop((i * 32, 0, i * 32 + 32, 32)), None)
    for form in f["forms"]:
        pages["forme/" + form] = frame("nova" if form == "nova" else "nova_" + form, ["idle"])
    for b in f["shops"]:
        pages["boutique/" + b] = frame("outremonde_" + b, ["idle"])
    m = write(OUT_FICHES, pages, "")
    print(f"map: {n} ; pages: {m} ; animations: {animations(f)}")


# ------------------------------------------------------------------ the animated sprites (« Animations » of the doc)
# Where movement explains something — a creature that walks, flies or strikes, a guardian's attacks, a form of Nova at
# work, a mount ridden, a power, a mechanic of a room — the wiki plays the game's own clips: their frames cut from the
# game's sheets, their timing read from its animation JSON. Few frames per clip (FRAMES): a clip of more is sampled
# evenly, each frame kept lasting as long as those it stands for, so the clip keeps its pace and its length.
FRAMES = {"move": 3, "telegraph": 1, "attack": 2, "form": 4, "power": 4}
# A mount ridden plays what PlayerMount.cpp chooses for its kind: on a wall, in the air, in the water, on lava.
RIDE = {"runner": "run", "climber": "climb", "flyer": "fly", "swimmer": "swim"}
# A form at work: the clips that show what it does (its sheet's own names; PlayerActions.cpp chooseAnimation).
FORM_CLIPS = {
    "nova": ["run", "attack"], "boule": ["roll", "bounce"], "helico": ["fly", "dive"], "poisson": ["swim", "hop"],
    "foreuse": ["dig", "walk"], "mini": ["run", "slide"], "geante": ["walk", "attack"], "ressort": ["charge", "hop"], "ombre": ["run", "dash"],
}
# A power: the clip Nova plays with it (its animationClip, its cast pose, its dash), then what it throws (its sheet).
# The magnet has neither: its picture stays still.
POWER_CLIPS = {
    "dash": [("nova", ["dash"])], "air_dash": [("nova", ["dash"])], "triple_jump": [("nova", ["double_jump"])],
    "wave": [("nova", ["cast"]), ("projectiles", ["player_wave"])], "shield": [("nova", ["cast"])], "time_slow": [("nova", ["cast"])],
    "charge_shot": [("nova", ["charge"]), ("projectiles", ["charge_shot"])], "ground_pound": [("nova", ["pound_dive", "pound_land"])],
    "boomerang": [("nova", ["cast"]), ("power_fx", ["boomerang"])],
}


def clip_frames(name, clip_names, n):
    """The frames of clips `clip_names` (played one after the other) of an animation, at most n per clip:
    [(picture, seconds)], or None when the animation lacks one of them."""
    j = anim(name)
    w, h = j["frameWidth"], j["frameHeight"]
    sh = sheet(j["texture"])
    out = []
    for cn in clip_names:
        c = j["clips"].get(cn)
        if not c:
            return None
        count = c.get("count", 1)
        d = [c["durations"][i] if "durations" in c and i < len(c["durations"]) else 1 / c.get("fps", 10) for i in range(count)]
        k = min(n, count)
        for i in range(k):
            a, b = i * count // k, (i + 1) * count // k
            col = c.get("start", 0) + a
            out.append((sh.crop((col * w, c["row"] * h, col * w + w, c["row"] * h + h)), sum(d[a:b])))
    return out


def crusher_frames():
    """The crusher as CrusherEntity plays it with its defaults (ObjectTypes: 48 × 48, dy 128, slamSpeed 640, backSpeed 70,
    rest 1.5 of which warn 0.5, hold 0.6): its picture (8 frames at 8 a second, hot while it warns, slams and holds),
    lowered as it goes. One frame of 1/8 s each; (picture, seconds, dy)."""
    sh = sheet("sprites/objects/crusher.png")
    L, go, back, rest, warn, hold = 128, 2 * 128 / 640, 128 / 70, 1.0, 0.5, 0.6
    total = rest + warn + go + hold + back
    out, t, i = [], 0.0, 0
    while t < total - 1e-6:
        if t < rest: y, hot = 0, False
        elif t < rest + warn: y, hot = 0, (t - rest) / warn > 0.5
        elif t < rest + warn + go: y, hot = L * ((t - rest - warn) / go) ** 2, True
        elif t < rest + warn + go + hold: y, hot = L, (t - rest - warn - go) / hold < 0.5
        else: y, hot = L * (1 - (t - rest - warn - go - hold) / back), False
        x0, y0 = 2 + (i % 8) * 52, 2 + (1 if hot else 0) * 52
        dt = min(0.125, total - t)
        out.append((sh.crop((x0, y0, x0 + 48, y0 + 48)), dt, round(y)))
        t, i = t + dt, i + 1
    return out


def crumble_frames():
    """The crumble platform as CrumblePlatformEntity plays it with its defaults (delay 0.45, respawn 3): solid, shaking
    (rows 1 then 2 of its sheet, one pixel aside), gone, back. Its three-slice drawn 48 px wide, as one of its tiles."""
    sh = sheet("sprites/objects/crumble_platform.png")
    row = lambda r: sh.crop((0, r * 16, 48, r * 16 + 16))
    return [(row(0), 1.2, 0, 0), (row(1), 0.11, 0, 1), (row(1), 0.11, 0, -1), (row(2), 0.11, 0, 1), (row(2), 0.12, 0, -1), (None, 3.0, 0, 0)]


def geyser_frames():
    """A geyser of water as LiquidJetsDraw.cpp builds it: its crown (rows kHeadTop .. kHeadTop + kHeadRows of a frame)
    on its column, frame for frame (the clips run together)."""
    j = anim("liquid_geysers")
    sh = sheet(j["texture"])
    cw, ch = j["frameWidth"], j["frameHeight"]
    crown, column = j["clips"]["water_crown"], j["clips"]["water_column"]
    fps = crown.get("fps", 10)
    out = []
    for i in range(0, crown["count"], 2):
        im = Image.new("RGBA", (cw, 28 + 48), (0, 0, 0, 0))
        im.alpha_composite(sh.crop((i * cw, column["row"] * ch, i * cw + cw, column["row"] * ch + 48)), (0, 28 - 6))
        im.alpha_composite(sh.crop((i * cw, crown["row"] * ch + 8, i * cw + cw, crown["row"] * ch + 36)), (0, 0))
        out.append((im.crop(im.getbbox() or (0, 0, cw, 76)), 2 / fps))
    return out


MECHANICS = {"crusher": crusher_frames, "crumble_platform": crumble_frames, "geyser": geyser_frames,
             "bounce_pad": lambda: clip_frames("bounce_pad", ["idle", "bounce"], 5), "updraft": lambda: clip_frames("updraft_vent", ["idle"], 6)}


def enemy(cid):
    p = ROOT / "data/enemies" / f"{cid}.json"
    return json.loads(p.read_text()) if p.exists() else {}


def animations(f):
    clips = {}  # key → [(picture | None, seconds, dy, dx)]
    sprites = {}

    def add(key, frames):
        if frames:
            clips[key] = [(fr[0], fr[1], fr[2] if len(fr) > 2 else 0, fr[3] if len(fr) > 3 else 0) for fr in frames]
            return key
        return None

    for cid in f["creatures"]:
        e = enemy(cid)
        name = pathlib.Path(e.get("animation", f"animations/{cid}.json")).stem
        j = anim(name)
        has = j["clips"].keys()
        # Its way of moving (EnemyDefinition « movement »): walking, else flying, else at rest.
        moves = e.get("movement", "patrol") in ("patrol", "guard", "hop", "bounce", "idle")
        move = next((c for c in (["walk", "fly", "idle"] if moves else ["fly", "walk", "idle"]) if c in has), next(iter(has)))
        s = {"move": add(f"creature/{cid}/{move}", clip_frames(name, [move], FRAMES["move"]))}
        atk = {}
        for a in e.get("attacks", []):
            # The clips of an attack as Enemy.cpp keeps them: its own, else « telegraph » and « attack ».
            tel = a.get("telegraphAnim", "telegraph") if a.get("telegraphAnim", "telegraph") in has else "telegraph"
            hit = a.get("attackAnim", "attack") if a.get("attackAnim", "attack") in has else "attack"
            if tel not in has or hit not in has:
                continue
            key = f"creature/{cid}/{tel}+{hit}"
            if key not in clips:
                fr = clip_frames(name, [tel], FRAMES["telegraph"]) + clip_frames(name, [hit], FRAMES["attack"])
                add(key, fr)
            atk[a["id"]] = key
        if atk:
            s["atk"] = atk
        mount = e.get("mount")
        if mount:
            ride = "surf" if mount.get("lava") and "surf" in has else RIDE.get(mount.get("kind"), "run")
            if ride in has:
                s["ride"] = add(f"creature/{cid}/{ride}", clip_frames(name, [ride], FRAMES["form"]))
                s["rideKind"] = "lava" if ride == "surf" else mount.get("kind")
        sprites["creature/" + cid] = s
    for form in f["forms"]:
        name = "nova" if form == "nova" else "nova_" + form
        keys = [add(f"forme/{form}/{c}", clip_frames(name, [c], FRAMES["form"])) for c in FORM_CLIPS.get(form, ["idle"])]
        sprites["forme/" + form] = [[k, c] for k, c in zip(keys, FORM_CLIPS.get(form, ["idle"])) if k]
    for p in f["powers"]:
        keys = [add(f"pouvoir/{p}/{a}/{'+'.join(cs)}", clip_frames(a, cs, FRAMES["power"])) for a, cs in POWER_CLIPS.get(p, [])]
        if any(keys):
            sprites["pouvoir/" + p] = [k for k in keys if k]
    for m, make in MECHANICS.items():
        sprites["meca/" + m] = add("meca/" + m, make())

    # A small picture per thing (a creature, a form, a power, a mechanic): its frames once each (the same picture in two
    # of its clips is stored once), side by side. Each has few colours: an exact palette (no colour lost) makes it
    # less than half the weight of one large RGBA picture of everything.
    groups = {}  # group → {"parts": [picture], "seen": {bytes: index}}
    out = {}
    for key, frames in clips.items():
        group = "/".join(key.split("/")[:2])
        g = groups.setdefault(group, {"parts": [], "seen": {}})
        w = max(fr[0].width for fr in frames if fr[0])
        h = max(fr[0].height for fr in frames if fr[0])
        lst = []
        for im, sec, dy, dx in frames:
            ms = max(10, round(sec * 1000))
            box = im.getbbox() if im is not None else None
            if box is None:
                lst.append([-1, ms])
                continue
            # Cut to what it shows: its place in the clip's frame goes with it (and its own move: dx, dy).
            im = im.crop(box)
            i = g["seen"].setdefault(im.tobytes() + bytes(str(im.size), "ascii"), len(g["parts"]))
            if i == len(g["parts"]):
                g["parts"].append(im)
            lst.append([i, ms, box[0] + dx, box[1] + dy, im.width, im.height])
        # The clip's box holds every frame where it goes (a shake one pixel aside, a crusher lowered): no frame is cut.
        drawn = [fr for fr in lst if fr[0] >= 0]
        x0 = min([0] + [fr[2] for fr in drawn])
        y0 = min([0] + [fr[3] for fr in drawn])
        w = max([w] + [fr[2] + fr[4] for fr in drawn]) - x0
        h = max([h] + [fr[3] + fr[5] for fr in drawn]) - y0
        for fr in drawn:
            fr[2:] = [fr[2] - x0, fr[3] - y0]
        out[key] = [group, w, h, lst]
    sheets, rects = {}, {}
    for group, g in groups.items():
        ims = g["parts"]
        W, H = sum(im.width for im in ims) + len(ims) - 1, max(im.height for im in ims)
        atlas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        x, r = 0, []
        for im in ims:
            atlas.paste(im, (x, 0))
            r.append([x, 0, im.width, im.height])
            x += im.width + 1
        rects[group] = r
        sheets[group] = png_uri(atlas)
    for key, (group, w, h, lst) in out.items():
        for fr in lst:
            if fr[0] >= 0:
                fr[0:1] = rects[group][fr[0]]
            else:
                fr[0:1] = [-1, -1, 0, 0]
    # Three files, each loaded by the pages that show them: the clips and the small things (forms, powers, mechanics);
    # the creatures; the guardians (the largest pictures).
    guardians = {c for c in f["creatures"] if enemy(c).get("boss")}
    part = lambda g: "gardiens" if g.split("/")[1] in guardians and g.startswith("creature/") else "creatures" if g.startswith("creature/") else ""
    head = "// Generated by tools/site/outremonde_art.py from the game's sheets and animations (assets/): do not edit.\n"
    sizes = []
    for name in ("", "creatures", "gardiens"):
        path = OUT_ANIMS if not name else OUT_ANIMS.with_name(f"outremonde-anims-{name}.js")
        mine = {g: u for g, u in sheets.items() if part(g) == name}
        body = f"export const SHEETS = {json.dumps(mine, separators=(',', ':'), sort_keys=True)};\n"
        if not name:
            body = (
                "// CLIPS: key → [sheet, width, height, frames]; a frame: [x, y, w, h, ms, left, top] — its picture in the sheet, how\n"
                "// long it lasts, where it goes in the clip's frame of width × height; [-1, -1, 0, 0, ms]: nothing drawn. The sheets\n"
                "// of the creatures and of the guardians are in outremonde-anims-creatures.js and outremonde-anims-gardiens.js.\n"
                f"export const CLIPS = {json.dumps(out, separators=(',', ':'), sort_keys=True)};\n"
                f"export const SPRITES = {json.dumps(sprites, separators=(',', ':'), sort_keys=True)};\n" + body
            )
        path.write_text(head + body)
        sizes.append(f"{path.name} {path.stat().st_size}")
    return f"{len(clips)} clips, {sum(len(g['parts']) for g in groups.values())} frames: " + ", ".join(sizes) + " bytes"


def png_uri(atlas):
    """The picture as a PNG data URI: with an exact palette when it has at most 256 colours (alpha included)."""
    colours = atlas.getcolors(256)
    b = io.BytesIO()
    if colours:
        cols = [c for _, c in colours]
        index = {c: i for i, c in enumerate(cols)}
        pal = Image.new("P", atlas.size)
        pal.putdata([index[c] for c in getattr(atlas, "get_flattened_data", atlas.getdata)()])
        pal.putpalette([v for c in cols for v in c[:3]])
        pal.save(b, "PNG", optimize=True, transparency=bytes(c[3] for c in cols))
    else:
        atlas.save(b, "PNG", optimize=True)
    return "data:image/png;base64," + base64.b64encode(b.getvalue()).decode()


def write(out, parts, more):
    # Shelves, tallest first: one picture, a transparent pixel between two parts (no bleeding when the map is scaled).
    order = sorted(parts, key=lambda k: (-parts[k][0].height, k))
    W, x, y, shelf = 512, 0, 0, 0
    place = {}
    for k in order:
        im = parts[k][0]
        if x + im.width > W:
            x, y, shelf = 0, y + shelf + 1, 0
        place[k] = (x, y)
        x += im.width + 1
        shelf = max(shelf, im.height)
    atlas = Image.new("RGBA", (W, y + shelf), (0, 0, 0, 0))
    art = {}
    for k in order:
        im, pivot = parts[k]
        atlas.paste(im, place[k])
        art[k] = [place[k][0], place[k][1], im.width, im.height] + (list(pivot) if pivot else [])
    b = io.BytesIO()
    atlas.save(b, "PNG", optimize=True)
    out.write_text(
        "// Generated by tools/site/outremonde_art.py from the game's sheets (assets/): do not edit.\n"
        f"export const ATLAS = \"data:image/png;base64,{base64.b64encode(b.getvalue()).decode()}\";\n"
        f"export const ART = {json.dumps(art, separators=(',', ':'), sort_keys=True)};\n"
        + more
    )
    return f"{len(art)} pictures, {atlas.width}x{atlas.height}, {out.stat().st_size} bytes"


main()
