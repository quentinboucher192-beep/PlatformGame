"""Les passages cachés : la gemme dorée d'une salle cachée trouvée, sur la carte de la pause et la Grande carte
(ui/screens/PauseMap.cpp, ui/screens/OutremondeCarte.cpp). Une pierre taillée en losange, or chaud, cerclée d'encre
(lisible sur toute carte), quatre images : un éclat qui passe sur ses facettes. Dessinée grande puis réduite (bords
doux), sans hasard.

* assets/ui/map/secret_gem.png (64 x 16) : quatre images de 16 x 16, de gauche à droite.

    python3 tools/assetgen/outremonde_gemme_secrete.py            # ×1, dans le dépôt
    python3 tools/assetgen/outremonde_gemme_secrete.py --x4 DIR    # ×4 (256 x 64) dans DIR, pour le site
"""
import argparse
import os

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "ui", "map", "secret_gem.png")
CELL, FRAMES, SS = 16, 4, 16  # SS : sur-échantillonnage du dessin

INK = (14, 10, 6, 255)
GOLD_DEEP = (150, 92, 18)
GOLD = (236, 176, 52)
GOLD_HIGH = (255, 226, 130)
WHITE = (255, 250, 228)


def frame(k, size):
    s = size * SS // CELL
    big = Image.new("RGBA", (CELL * s, CELL * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    c = CELL * s / 2
    r_out, r_in = 7.4 * s, 5.9 * s
    d.polygon([(c, c - r_out), (c + r_out, c), (c, c + r_out), (c - r_out, c)], fill=INK)
    top, right, bottom, left = (c, c - r_in), (c + r_in, c), (c, c + r_in), (c - r_in, c)
    mid = (c, c - r_in * 0.15)
    # Les quatre facettes, éclairées d'en haut à gauche.
    d.polygon([top, mid, left], fill=GOLD_HIGH + (255,))
    d.polygon([top, right, mid], fill=GOLD + (255,))
    d.polygon([left, mid, bottom], fill=GOLD + (255,))
    d.polygon([mid, right, bottom], fill=GOLD_DEEP + (255,))
    # La table, petite facette du haut.
    t = r_in * 0.32
    d.polygon([(c, c - r_in * 0.62), (c + t, c - r_in * 0.3), (c, c - r_in * 0.05), (c - t, c - r_in * 0.3)], fill=GOLD_HIGH + (255,))
    # L'éclat qui passe : une étoile fine, d'une facette à l'autre.
    pos = [(-0.35, -0.35), (0.05, -0.45), (0.35, -0.05), (-0.1, 0.25)][k]
    gx, gy = c + pos[0] * r_in, c + pos[1] * r_in
    g = Image.new("RGBA", big.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(g)
    a = 2.6 * s
    w = max(1, int(0.45 * s))
    gd.line([(gx - a, gy), (gx + a, gy)], fill=WHITE + (230,), width=w)
    gd.line([(gx, gy - a), (gx, gy + a)], fill=WHITE + (230,), width=w)
    gd.ellipse([gx - 0.8 * s, gy - 0.8 * s, gx + 0.8 * s, gy + 0.8 * s], fill=WHITE + (255,))
    g = g.filter(ImageFilter.GaussianBlur(0.25 * s))
    big = Image.alpha_composite(big, g)
    return big.resize((size, size), Image.LANCZOS)


def sheet(size):
    out = Image.new("RGBA", (size * FRAMES, size), (0, 0, 0, 0))
    for k in range(FRAMES):
        out.alpha_composite(frame(k, size), (k * size, 0))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--x4", help="dossier où écrire la version ×4")
    a = ap.parse_args()
    if a.x4:
        os.makedirs(a.x4, exist_ok=True)
        path = os.path.join(a.x4, "secret_gem.png")
        sheet(CELL * 4).save(path)
    else:
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        path = OUT
        sheet(CELL).save(path)
    print(path)


if __name__ == "__main__":
    main()
