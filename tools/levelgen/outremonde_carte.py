#!/usr/bin/env python3
"""La carte d'un monde de l'Outremonde, pour la relire avant de la livrer : une case par salle, une couleur par type de
salle, les salles déjà livrées marquées d'un point blanc, les balises d'un losange. Écrit aussi le tableau
« type → salles → variantes ».

    python3 tools/levelgen/outremonde_carte.py <outremonde.json> <carte.png> [--livre <outremonde.json livré>]

Sans --livre, les salles livrées sont celles du monde du dépôt (data/outremonde/outremonde.json). Rien n'est lu ni écrit
ailleurs ; l'image ne fait pas partie du jeu.
"""
import collections
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CELL = (72 * 16, 40 * 16)  # une case du monde, en pixels du jeu (outremonde.py : CW, CH, T)
C = 46  # une case sur l'image
SORTES = {"seuil": ("Le Seuil", "#f2e9c9"), "gardien": ("L'antre du gardien", "#c2364a"), "sanctuaire": ("Sanctuaire", "#e8c341"),
          "cachee": ("Salle cachée", "#5d5470")}
ORDINAIRE = ("Salle ordinaire", "#3f5a52")
TEINTES = ["#4fa3e0", "#e07a4f", "#7fd06a", "#c77fe0", "#e0c14f", "#4fe0c9", "#e04f8b", "#8f9be8", "#b7e04f", "#e0a04f",
           "#5fd0a0", "#d06a6a", "#6ab0d0", "#d0a0d8", "#a0d86a", "#e8d890", "#70c0c0", "#f090b0", "#90a0f0", "#c0c070"]


def police(taille):
    for chemin in ("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", os.path.join(ROOT, "assets", "fonts", "NotoSans-Regular.ttf")):
        if os.path.exists(chemin):
            return ImageFont.truetype(chemin, taille)
    return ImageFont.load_default()


def lire(chemin):
    with open(chemin, encoding="utf-8") as f:
        monde = json.load(f)
    om = monde["metadata"]["outremonde"]
    ox, oy = om.get("origine", [0, 0])
    balises = set()
    for o in monde["objects"]:
        if o["type"] == "checkpoint":
            x, y = o["rect"][0] + ox, o["rect"][1] + oy
            balises.update(r["id"] for r in om["rooms"] if r["rect"][0] + ox <= x < r["rect"][0] + ox + r["rect"][2]
                           and r["rect"][1] + oy <= y < r["rect"][1] + oy + r["rect"][3])
    return [dict(r, rect=[r["rect"][0] + ox, r["rect"][1] + oy, r["rect"][2], r["rect"][3]]) for r in om["rooms"]], balises


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    livre = argv[argv.index("--livre") + 1] if "--livre" in argv else os.path.join(ROOT, "data", "outremonde", "outremonde.json")
    salles, balises = lire(argv[0])
    livrees = {r["id"] for r in lire(livre)[0]}
    types = sorted({r["type"] for r in salles if r.get("type")})
    teinte = {t: TEINTES[i % len(TEINTES)] for i, t in enumerate(types)}

    with open(os.path.join(ROOT, "docs", "media", "outremonde_salles.json"), encoding="utf-8") as f:
        noms = {t["id"]: t["nom"] for t in json.load(f)["types"]}  # le nom que le joueur lit dans le catalogue

    def de(r):
        if r.get("type"):
            return noms.get(r["type"], r["type"]), teinte[r["type"]]
        return SORTES.get(r["kind"], ORDINAIRE)

    x0 = min(r["rect"][0] for r in salles) // CELL[0]
    y0 = min(r["rect"][1] for r in salles) // CELL[1]
    x1 = -(-max((r["rect"][0] + r["rect"][2]) for r in salles) // CELL[0])
    y1 = -(-max((r["rect"][1] + r["rect"][3]) for r in salles) // CELL[1])
    compte = collections.Counter(de(r) for r in salles)
    variantes = collections.defaultdict(collections.Counter)
    for r in salles:
        if r.get("type"):
            variantes[r["type"]][r.get("variante", 1)] += 1
    petit, gros = police(13), police(17)
    marge, legende = 16, 330
    haut = max((y1 - y0) * C, 60 + 22 * (len(compte) + 4)) + 2 * marge + 30
    image = Image.new("RGB", ((x1 - x0) * C + 3 * marge + legende, haut), "#0b1512")
    d = ImageDraw.Draw(image)
    neuves = [r for r in salles if r["id"] not in livrees]
    d.text((marge, 8), "L'Outremonde : %d salles (%d livrées, %d nouvelles)" % (len(salles), len(salles) - len(neuves), len(neuves)),
           font=gros, fill="#e8f0ea")
    for r in salles:
        a = marge + round((r["rect"][0] / CELL[0] - x0) * C)  # une salle cachée est plus petite qu'une case : à sa taille
        b = marge + 30 + round((r["rect"][1] / CELL[1] - y0) * C)
        c = max(a + 12, a + round(r["rect"][2] / CELL[0] * C))
        e = max(b + 12, b + round(r["rect"][3] / CELL[1] * C))
        d.rectangle([a + 2, b + 2, c - 3, e - 3], fill=de(r)[1], outline="#0b1512")
        if r.get("variante") and r["type"] != "halte":
            d.text((a + 6, b + 4), str(r["variante"]), font=petit, fill="#0b1512")
        if r["id"] in livrees:
            d.ellipse([c - 14, b + 6, c - 8, b + 12], fill="#ffffff", outline="#0b1512")
        if r["id"] in balises:
            mx, my = a + 12, e - 13
            d.polygon([(mx, my - 6), (mx + 6, my), (mx, my + 6), (mx - 6, my)], fill="#ffffff", outline="#0b1512")
    lx, ly = (x1 - x0) * C + 2 * marge, 38
    for (nom, couleur), n in sorted(compte.items(), key=lambda kv: (-kv[1], kv[0][0])):
        d.rectangle([lx, ly, lx + 16, ly + 16], fill=couleur)
        d.text((lx + 24, ly), "%s : %d" % (nom, n), font=petit, fill="#e8f0ea")
        ly += 22
    ly += 8
    d.ellipse([lx + 5, ly + 5, lx + 11, ly + 11], fill="#ffffff")
    d.text((lx + 24, ly), "salle déjà livrée (elle ne bouge pas)", font=petit, fill="#e8f0ea")
    ly += 22
    d.polygon([(lx + 8, ly + 2), (lx + 14, ly + 8), (lx + 8, ly + 14), (lx + 2, ly + 8)], fill="#ffffff")
    d.text((lx + 24, ly), "balise : %d" % len(balises), font=petit, fill="#e8f0ea")
    ly += 22
    d.text((lx, ly), "le chiffre : la variante du type", font=petit, fill="#e8f0ea")
    image.save(argv[1])
    print("%d salles, %d nouvelles, %d balises -> %s" % (len(salles), len(neuves), len(balises), argv[1]))
    print("%-28s %6s  %s" % ("type", "salles", "variantes (numéro × salles)"))
    for t in sorted(variantes, key=lambda t: -sum(variantes[t].values())):
        print("%-28s %6d  %s" % (noms.get(t, t), sum(variantes[t].values()), ", ".join("%d × %d" % kv for kv in sorted(variantes[t].items()))))
    plain = collections.Counter(r["kind"] for r in salles if not r.get("type"))
    print("sans type : " + ", ".join("%s %d" % kv for kv in sorted(plain.items())))


if __name__ == "__main__":
    main(sys.argv[1:])
