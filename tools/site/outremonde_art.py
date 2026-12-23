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
    for planet, names in need["decor"].items():
        j = json.loads((A / "sprites/decor" / f"{planet}_decor.json").read_text())
        im = sheet(j["texture"])
        for n in names:
            s = j["sprites"][n]
            x, y, w, h = s["rect"]
            # Hung from above (its pivot at its top) or standing: the game stretches it into its box either way.
            parts["decor/" + n] = (im.crop((x, y, x + w, y + h)), None)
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
    parts["mur"] = (sheet("sprites/objects/breakable_wall.png").crop((0, 0, 32, 64)), None)  # « intact », tiled as the game does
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
    print(f"map: {n} ; pages: {m}")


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
