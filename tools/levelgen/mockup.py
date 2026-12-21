#!/usr/bin/env python3
"""Draws a schematic map (PNG) of a level JSON: terrain, lava, secrets, portals, collectibles.

    python3 tools/levelgen/mockup.py data/levels/pyralis_01.json out.png [--scale 6] [--rows 2]

Secret walls (solid + secret) are hatched magenta, secret areas outlined gold, portals violet with
their link, relics as gold stars, hearts pink, checkpoints blue with their label. The level is cut
into --rows bands stacked vertically so a long level stays readable.
"""
import json
import sys

from PIL import Image, ImageDraw, ImageFont

T = 16
MAT = {"basalt": (92, 70, 66), "forge_metal": (104, 98, 112), "obsidian": (58, 44, 70)}
GATE = {"dash": (90, 200, 255), "teleport": (190, 110, 255), "wave": (255, 230, 90), "impulse": (200, 150, 90),
        "shield": (255, 120, 200), "ground_pound": (200, 120, 60)}


def font(size):
    for path in ("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(path, size)
        except OSError:
            pass
    return ImageFont.load_default()


def draw_level(d, s):
    bx, by, bw, bh = d["bounds"]
    img = Image.new("RGB", (int(bw / T * s), int(bh / T * s)), (22, 12, 14))
    g = ImageDraw.Draw(img, "RGBA")
    small = font(max(9, int(s * 1.6)))

    def R(r):
        x, y, w, h = r
        return [(x - bx) / T * s, (y - by) / T * s, (x - bx + w) / T * s, (y - by + h) / T * s]

    def C(r):
        a = R(r)
        return (a[0] + a[2]) / 2, (a[1] + a[3]) / 2

    objs = d["objects"]
    labels = []
    for o in objs:  # zones under everything
        p, t = o.get("props") or {}, o["type"]
        if t == "updraft":
            g.rectangle(R(o["rect"]), fill=(80, 220, 255, 45))
        elif t == "liquid":
            g.rectangle(R(o["rect"]), fill=(235, 80, 20, 255) if p.get("kind") == "lava" else (60, 120, 220, 255))
        elif t == "damage_zone" and p.get("style") == "rising":
            g.rectangle(R(o["rect"]), outline=(255, 90, 30, 200), width=2)
        elif t == "damage_zone":  # lava falls and burning curtains (the shield protects)
            g.rectangle(R(o["rect"]), fill=(255, 120, 40, 150))
    for o in objs:
        p, t = o.get("props") or {}, o["type"]
        r = R(o["rect"])
        if t == "solid" and p.get("seal"):  # anti-shortcut column (tools/levelgen/seals): real but discreet
            g.rectangle(r, fill=(70, 52, 50))
        elif t == "solid" and p.get("collision", True):
            g.rectangle(r, fill=MAT.get(p.get("material"), (110, 90, 80)))
        elif t == "solid":  # secret wall: drawn like terrain, hatched
            g.rectangle(r, fill=(150, 40, 150, 200))
            step = max(4, int(s * 1.5))
            for k in range(int(r[0] - (r[3] - r[1])), int(r[2]), step):
                g.line([(max(k, r[0]), r[1] + max(0, r[0] - k)), (min(k + (r[3] - r[1]), r[2]), r[3] - max(0, k + (r[3] - r[1]) - r[2]))],
                       fill=(255, 140, 255, 220), width=1)
        elif t in ("oneway", "moving_platform"):
            g.rectangle([r[0], r[1], r[2], r[1] + max(2, s / 2)], fill=(230, 200, 160))
        elif t == "crumble_platform":
            g.rectangle(r, outline=(230, 160, 110), width=2)
        elif t == "power_gate":
            g.rectangle(r, fill=GATE.get(p.get("power"), (255, 255, 255)) + (200,))
        elif t == "cracked_wall":
            g.rectangle(r, fill=(150, 100, 70, 220), outline=(230, 160, 110), width=2)
        elif t == "bomb":
            g.ellipse([r[0], r[1], r[2], r[3]], fill=(40, 40, 40), outline=(255, 200, 80), width=2)
        elif t == "door":
            g.rectangle(r, fill=(180, 180, 200, 160))
    for o in objs:
        p, t = o.get("props") or {}, o["type"]
        r = R(o["rect"])
        cx, cy = C(o["rect"])
        if t == "secret_area":
            g.rectangle(r, outline=(255, 215, 80), width=2)
        elif t == "camera_zone" or t == "combat_zone":
            g.rectangle(r, outline=(255, 255, 255, 60), width=1)
        elif t == "grapple_point":
            g.ellipse([cx - s * 0.6, cy - s * 0.6, cx + s * 0.6, cy + s * 0.6], outline=(255, 240, 120), width=2)
        elif t == "portal":
            g.ellipse(r, fill=(170, 90, 255, 220), outline=(240, 220, 255), width=2)
        elif t == "pipe":  # 2.186
            g.rectangle(r, fill=(90, 190, 110, 230), outline=(200, 255, 210), width=2)
        elif t == "hit_block":
            kind = p.get("contents", "brick")
            col = {"brick": (200, 120, 80), "shards": (255, 200, 80), "heart": (255, 110, 150), "health": (120, 255, 120),
                   "vine": (110, 210, 90)}.get(kind, (255, 200, 80))
            g.rectangle(r, fill=col + (235,), outline=(255, 255, 255), width=1)
            if kind == "vine":
                h = int(p.get("count", 4)) * s
                g.line([(cx, r[1]), (cx, r[1] - h)], fill=(110, 210, 90), width=2)
        elif t == "zipline":
            a, b = ((r[0], r[1]), (r[2], r[3])) if p.get("dir", "right") == "right" else ((r[2], r[1]), (r[0], r[3]))
            g.line([a, b], fill=(200, 210, 240), width=2)
            g.ellipse([a[0] - 3, a[1] - 3, a[0] + 3, a[1] + 3], fill=(200, 210, 240))
        elif t == "conveyor":
            g.rectangle(r, fill=(90, 90, 110), outline=(255, 220, 120), width=1)
            way = 1 if p.get("speed", 0) > 0 else -1
            for k in range(int(r[0] + s), int(r[2] - s), int(s * 2)):
                g.line([(k, cy), (k + way * s * 0.6, cy)], fill=(255, 220, 120), width=2)
        elif t == "relic":
            star = [(cx + (s * 1.4 if k % 2 == 0 else s * 0.6) * __import__("math").cos(k * 0.6283 - 1.5708),
                     cy + (s * 1.4 if k % 2 == 0 else s * 0.6) * __import__("math").sin(k * 0.6283 - 1.5708)) for k in range(10)]
            g.polygon(star, fill=(255, 210, 60), outline=(120, 80, 0))
        elif t == "heart_container":
            g.ellipse([cx - s, cy - s, cx + s, cy + s], fill=(255, 90, 140), outline=(255, 220, 230))
        elif t == "shard":
            g.ellipse([cx - 1.5, cy - 1.5, cx + 1.5, cy + 1.5], fill=(120, 255, 240))
        elif t in ("health_orb", "energy_orb"):
            g.ellipse([cx - 2.5, cy - 2.5, cx + 2.5, cy + 2.5], fill=(120, 255, 120) if t == "health_orb" else (120, 160, 255))
        elif t == "enemy":
            big = p.get("boss")
            k = s * (1.6 if big else 0.55)
            g.ellipse([cx - k, cy - k, cx + k, cy + k], fill=(255, 50, 50, 230 if big else 170))
        elif t == "power_unlock" and p.get("station"):
            g.polygon([(cx, cy - s * 0.7), (cx + s * 0.7, cy), (cx, cy + s * 0.7), (cx - s * 0.7, cy)], fill=(120, 255, 240))
        elif t == "power_unlock":
            g.rectangle([cx - s, cy - s, cx + s, cy + s], fill=(120, 255, 240), outline=(255, 255, 255), width=2)
        elif t in ("player_start", "exit", "checkpoint"):
            col = {"player_start": (90, 255, 120), "exit": (255, 215, 80), "checkpoint": (90, 170, 255)}[t]
            g.line([(cx, r[3]), (cx, r[3] - s * 3)], fill=col, width=2)
            g.polygon([(cx, r[3] - s * 3), (cx + s * 1.6, r[3] - s * 2.5), (cx, r[3] - s * 2)], fill=col)
            label = {"player_start": "DÉPART", "exit": "SORTIE"}.get(t) or p.get("label", "")
            if label:
                labels.append((cx + 3, r[3] - s * 3 - small.size - 4, label, col))
    # labels last, above everything; one that would overlap a placed one moves up a line
    placed = []
    for tx, ty, label, col in labels:
        tx = max(2, min(tx, img.width - g.textlength(label, font=small) - 4))  # inside the image
        box = [tx - 2, ty - 1, tx + g.textlength(label, font=small) + 2, ty + small.size + 2]
        while any(box[0] < b[2] and b[0] < box[2] and box[1] < b[3] and b[1] < box[3] for b in placed):
            box[1] -= small.size + 4
            box[3] -= small.size + 4
        placed.append(box)
        g.rectangle(box, fill=(0, 0, 0, 170))
        g.text((box[0] + 2, box[1] + 1), label, font=small, fill=col)
    # portal pairs: the same number at both ends (a line would cross the bands)
    pair = {}
    for o in objs:
        if o["type"] in ("portal", "pipe"):
            key = tuple(sorted((o["id"], (o.get("props") or {}).get("link", ""))))
            n = pair.setdefault(key, len(pair) + 1)
            cx, cy = C(o["rect"])
            g.text((cx - s * 0.6, cy - s * 5), ("P%d" if o["type"] == "portal" else "T%d") % n, font=small,
                   fill=(220, 190, 255) if o["type"] == "portal" else (190, 255, 200))
    for w in d.get("worlds", []):
        x0 = (w["x"] - bx) / T * s
        g.line([(x0, 0), (x0, img.height)], fill=(255, 255, 255, 90), width=2)
        g.text((x0 + 6, 6), w.get("name") or w["id"], font=font(int(s * 3)), fill=(255, 255, 255))
    return img


LEGEND = [((150, 40, 150), "Mur secret (traversable)"), ((255, 215, 80), "Zone secrète"), ((255, 210, 60), "Relique"),
          ((255, 90, 140), "Cœur"), ((170, 90, 255), "Portails liés (même numéro)"), ((255, 240, 120), "Ancrage du grappin"),
          ((80, 220, 255), "Courant ascendant"), ((235, 80, 20), "Lave"), ((200, 120, 60), "Sol fissuré (Frappe)"), ((150, 100, 70), "Mur fissuré (bombe)"), ((255, 120, 40), "Chute de lave"),
          ((90, 200, 255), "Mur de cristal (Dash)"), ((190, 110, 255), "Barrière de phase"),
          ((255, 120, 200), "Rideau de plasma (Bouclier)"), ((255, 50, 50), "Ennemi / boss"), ((90, 170, 255), "Point de passage"),
          ((120, 255, 240), "Tablette / station de pouvoir"), ((70, 52, 50), "Colonne anti-raccourci")]


def main():
    args = sys.argv[1:]
    scale = float(args[args.index("--scale") + 1]) if "--scale" in args else 6
    rows = int(args[args.index("--rows") + 1]) if "--rows" in args else 2
    d = json.load(open(args[0], encoding="utf-8"))
    cols = int(args[args.index("--cols") + 1]) if "--cols" in args else 0
    full = draw_level(d, scale)
    title_h, legend_h = int(scale * 7), int(scale * 14)
    if cols:  # a tower: slices of its height side by side, the bottom one on the left
        part = -(-full.height // cols)
        band = max(cols * (full.width + 16), int(scale * 120))
        out = Image.new("RGB", (band, title_h + part + legend_h), (12, 8, 10))
        for i in range(cols):
            y1 = full.height - i * part
            out.paste(full.crop((0, max(0, y1 - part), full.width, y1)), (8 + i * (full.width + 16), title_h + max(0, part - y1)))
        y = title_h + part + 8
    else:
        band = -(-full.width // rows)
        out = Image.new("RGB", (band, title_h + rows * (full.height + 8) + legend_h), (12, 8, 10))
        for i in range(rows):
            out.paste(full.crop((i * band, 0, min(full.width, (i + 1) * band), full.height)), (0, title_h + i * (full.height + 8)))
        y = title_h + rows * (full.height + 8) + 8
    g = ImageDraw.Draw(out)
    g.text((10, 8), "%s — %s" % (d["id"], d["name"]), font=font(int(scale * 4)), fill=(255, 230, 200))
    f, x = font(int(scale * 2)), 10
    for col, name in LEGEND:
        w = g.textlength(name, font=f) + scale * 5
        if x + w > band:
            x, y = 10, y + scale * 3.5
        g.rectangle([x, y, x + scale * 2, y + scale * 2], fill=col)
        g.text((x + scale * 2.8, y), name, font=f, fill=(230, 230, 230))
        x += w
    out.save(args[1])
    print("wrote %s (%dx%d)" % (args[1], out.width, out.height))


if __name__ == "__main__":
    main()
