"""The images of L'Outremonde's objects (étape 2, docs/OUTREMONDE.md « Vies et objets »), all drawn here, animated,
deterministic (no randomness):

* assets/ui/outremonde_objets.png + assets/animations/outremonde_objets.json: the icon of each object of the catalogue
  (data/outremonde/objets.json, in its order): one row per object, 8 frames of 32 x 32 (it floats, a glint crosses it).
  The game reads the row from the object's place in the catalogue (game/outremonde/Objets.h); the animation file names
  a clip per object for the ones lying in the world.
* assets/ui/outremonde_hud.png: the icons of the HUD and of the screens, same cells: a life, the shards toward the
  next life, the purse, the bag, a free slot's mark.
* assets/ui/outremonde_bestiaire.png: the icons of the bestiary (the pause's tab « Bestiaire »), same cells: the trophy
  of a guardian beaten.
* assets/sprites/objects/outremonde_coffre.png + assets/animations/outremonde_coffre.json: the chests of the world (wood, iron,
  crystal): closed (a glint), opening, open; 8 frames of 32 x 32 a row.
* assets/sprites/objects/outremonde_sac.png + assets/animations/outremonde_sac.json: the bag left on the ground, 8 frames.
* assets/sprites/objects/outremonde_epicerie.png + assets/animations/outremonde_epicerie.json: Lumen at the stall of the
  Épicerie, 8 frames of 96 x 72 a row (waiting, greeting).

The shapes of the icons are those of the design (docs/media/outremonde_maquette.html, table SH), drawn by a small reader
of SVG shapes (paths, rects, circles, ellipses) on a large canvas, then reduced.

    python3 tools/assetgen/outremonde_objets.py
        --scale 4 --out DIR   ONLY the sheets, 4 times finer (or 2), under DIR (same tree as assets/)
"""
import argparse
import json
import math
import os
import re
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ASSETS = os.path.join(ROOT, "assets")
CELL, FRAMES = 32, 8
K = 1           # --scale: the drawings are large already, only their last reduction and the cells follow it
SS = 8          # supersampling of the icons
VIEW = 24.0     # the icons' viewBox
ICON = 26       # an icon's size inside its cell (room left to float)

# ------------------------------------------------------------------------------------------------ the icons' shapes
SH = {
    "flask": '<path d="M9 3h6v2h-1v4.2l4.6 7.3A3 3 0 0 1 16 21H8a3 3 0 0 1-2.6-4.5L10 9.2V5H9z" fill="C1"/><path d="M7.3 15h9.4l1 1.6A1.6 1.6 0 0 1 16.3 19H7.7a1.6 1.6 0 0 1-1.4-2.4z" fill="C2"/>',
    "star": '<path d="M12 2.5l2.9 6 6.6.9-4.8 4.6 1.2 6.5L12 17.4 6.1 20.5l1.2-6.5L2.5 9.4l6.6-.9z" fill="C1"/><path d="M12 6.5l1.5 3.2 3.4.5" fill="none" stroke="C2" stroke-width="1.3"/>',
    "key": '<circle cx="7.5" cy="12" r="4" fill="none" stroke="C1" stroke-width="2.6"/><path d="M11.5 10.7h9v2.6h-2v2.5h-2.4v-2.5h-4.6z" fill="C1"/><circle cx="7.5" cy="12" r="1.3" fill="C2"/>',
    "chest": '<rect x="3" y="9" width="18" height="11" rx="1.5" fill="C1"/><path d="M3 9a3 3 0 0 1 3-4h12a3 3 0 0 1 3 4z" fill="C2"/><rect x="10.5" y="10.5" width="3" height="4" rx=".8" fill="#ffe08a"/>',
    "gem": '<path d="M6 4h12l4 5-10 12L2 9z" fill="C1"/><path d="M2 9h20M8 4l4 17 4-17" fill="none" stroke="C2" stroke-width="1"/>',
    "map": '<path d="M3 6l6-2 6 2 6-2v14l-6 2-6-2-6 2z" fill="C1"/><path d="M9 4v14M15 6v14" stroke="C2" stroke-width="1.2"/><path d="M5 13l3-2 3 2 3-3 4 2" fill="none" stroke="#ff5d73" stroke-width="1.3" stroke-dasharray="1.6 1.4"/>',
    "bomb": '<circle cx="11" cy="14" r="7" fill="C1"/><path d="M14 8l3-3" stroke="C2" stroke-width="2"/><circle cx="18" cy="4" r="1.8" fill="#ffb347"/><circle cx="8.5" cy="11.5" r="1.6" fill="rgba(255,255,255,.35)"/>',
    "rope": '<ellipse cx="12" cy="13" rx="8" ry="6" fill="none" stroke="C1" stroke-width="3"/><ellipse cx="12" cy="13" rx="4" ry="2.8" fill="none" stroke="C2" stroke-width="2"/>',
    "lantern": '<rect x="8" y="2" width="8" height="3" rx="1" fill="C2"/><rect x="7" y="6" width="10" height="13" rx="2" fill="C1"/><rect x="9.5" y="8" width="5" height="9" rx="1.5" fill="#fff3b0"/><rect x="8" y="19" width="8" height="2.5" rx="1" fill="C2"/>',
    "shield": '<path d="M12 2l8 3v6c0 5-3.5 9-8 11-4.5-2-8-6-8-11V5z" fill="C1"/><path d="M12 5v14" stroke="C2" stroke-width="2"/>',
    "feather": '<path d="M20 3C11 4 5 10 5 19l2 2c9 0 15-6 13-18z" fill="C1"/><path d="M5 21L16 8" stroke="C2" stroke-width="1.4"/>',
    "compass": '<circle cx="12" cy="12" r="9" fill="C1"/><circle cx="12" cy="12" r="7" fill="C2"/><path d="M12 5l2 7-2 7-2-7z" fill="#ff5d73"/>',
    "seed": '<path d="M12 21c-5 0-7-4-7-8 0-5 4-9 7-11 3 2 7 6 7 11 0 4-2 8-7 8z" fill="C1"/><path d="M12 6v12" stroke="C2" stroke-width="1.5"/>',
    "bag": '<path d="M5 8h14l1 12H4z" fill="C1"/><path d="M9 8V6a3 3 0 0 1 6 0v2" fill="none" stroke="C2" stroke-width="2"/>',
    "orb": '<circle cx="12" cy="12" r="8" fill="C1"/><circle cx="9.5" cy="9.5" r="3" fill="C2"/>',
    "cookie": '<circle cx="12" cy="12" r="8.5" fill="C1"/><circle cx="9" cy="9" r="1.3" fill="C2"/><circle cx="14.5" cy="11" r="1.3" fill="C2"/><circle cx="10.5" cy="15" r="1.3" fill="C2"/>',
    "collar": '<circle cx="12" cy="10" r="7" fill="none" stroke="C1" stroke-width="3"/><circle cx="12" cy="18.5" r="3" fill="C2"/>',
    "ore": '<path d="M4 17l3-8 6-3 6 4 1 7-8 3z" fill="C1"/><path d="M9 10l2 3 4-1" fill="none" stroke="C2" stroke-width="1.4"/>',
    "log": '<rect x="3" y="8" width="18" height="8" rx="4" fill="C1"/><ellipse cx="18.5" cy="12" rx="2.5" ry="4" fill="C2"/>',
    "bed": '<rect x="2" y="11" width="20" height="6" rx="1.5" fill="C1"/><rect x="3" y="8" width="6" height="4" rx="1.5" fill="C2"/><path d="M3 17v3M21 17v3" stroke="C1" stroke-width="2"/>',
    "bench": '<rect x="2" y="8" width="20" height="4" rx="1" fill="C1"/><path d="M4 12v8M20 12v8" stroke="C1" stroke-width="2.4"/><path d="M8 3l4 4M16 3v4" stroke="C2" stroke-width="2"/>',
    "greenhouse": '<path d="M3 20V10l9-6 9 6v10z" fill="C1" fill-opacity=".55" stroke="C2" stroke-width="1.5"/><path d="M8 20v-4c0-2 4-2 4 0M15 20v-4" stroke="#6fd58a" stroke-width="2" fill="none"/>',
    "trophy": '<path d="M7 3h10v5a5 5 0 0 1-10 0z" fill="C1"/><path d="M7 5H4a3 3 0 0 0 3 4M17 5h3a3 3 0 0 1-3 4" fill="none" stroke="C1" stroke-width="1.6"/><rect x="10.5" y="13" width="3" height="4" fill="C2"/><rect x="7" y="17" width="10" height="3" rx="1" fill="C2"/>',
    "portal": '<ellipse cx="12" cy="12" rx="7" ry="9" fill="none" stroke="C1" stroke-width="3"/><ellipse cx="12" cy="12" rx="3.5" ry="5.5" fill="C2"/>',
    "lamp": '<path d="M8 3h8l2 6H6z" fill="C2"/><rect x="11" y="9" width="2" height="9" fill="C1"/><rect x="7" y="18" width="10" height="3" rx="1" fill="C1"/>',
    "plant": '<path d="M7 15h10l-1.5 6h-7z" fill="C2"/><path d="M12 15c0-5-3-7-6-7 0 4 3 7 6 7zm0 0c0-6 3-9 6-9 0 5-3 9-6 9z" fill="C1"/>',
    "rug": '<rect x="2" y="9" width="20" height="8" rx="1" fill="C1"/><rect x="5" y="11" width="14" height="4" fill="none" stroke="C2" stroke-width="1.2"/>',
    "fountain": '<path d="M3 15h18l-2 6H5z" fill="C1"/><path d="M12 15V7M12 7c-3 0-5 3-5 6M12 7c3 0 5 3 5 6" fill="none" stroke="C2" stroke-width="1.6"/>',
    "statue": '<rect x="7" y="18" width="10" height="3" fill="C2"/><circle cx="12" cy="6" r="3" fill="C1"/><path d="M8 18l1-8h6l1 8z" fill="C1"/>',
    "coin": '<circle cx="12" cy="12" r="8" fill="C1"/><circle cx="12" cy="12" r="5.5" fill="none" stroke="C2" stroke-width="1.5"/>',
    "scroll": '<rect x="5" y="5" width="14" height="14" rx="1" fill="#e9dcc0"/><path d="M7 9h10M7 12h10M7 15h6" stroke="#9c8a62" stroke-width="1"/><rect x="3" y="3" width="18" height="3" rx="1.5" fill="C2"/><rect x="3" y="18" width="18" height="3" rx="1.5" fill="C2"/><circle cx="16.5" cy="15.5" r="3" fill="C1"/>',
    "book": '<rect x="5" y="3" width="14" height="18" rx="1.5" fill="C1"/><rect x="7" y="3" width="2" height="18" fill="C2"/>',
    "battery": '<rect x="3" y="7" width="15" height="10" rx="2" fill="C1"/><rect x="18" y="10" width="2.5" height="4" fill="C1"/><rect x="5" y="9" width="8" height="6" fill="C2"/>',
    "whistle": '<path d="M3 10h9a5 5 0 1 1-1 7H6a3 3 0 0 1-3-3z" fill="C1"/><circle cx="15" cy="14" r="2" fill="C2"/>',
    "pocket": '<rect x="4" y="5" width="16" height="15" rx="3" fill="C1"/><path d="M4 10h16" stroke="C2" stroke-width="2"/><path d="M12 13v5M9.5 15.5h5" stroke="C2" stroke-width="2"/>',
    "crown": '<path d="M3 18l1.5-10 4.5 4 3-7 3 7 4.5-4L21 18z" fill="C1"/><rect x="3" y="18" width="18" height="3" fill="C2"/>',
    "heart_frag": '<path d="M12 21s-8-5.2-8-11a4.5 4.5 0 0 1 8-2.8V21z" fill="#ff5d73"/><path d="M12 7.2A4.5 4.5 0 0 1 20 10c0 5.8-8 11-8 11" fill="none" stroke="#ff5d73" stroke-width="1.4" stroke-dasharray="2 2"/>',
    # 2.236, the treasures of the Mer de nuages: a pearl of dew on its cloud, a drop of amber holding a flash, a glass moon on its stand.
    "pearl": '<path d="M4 19a3.5 3.5 0 0 1 1.6-6.6 5 5 0 0 1 9.6-1.4A4 4 0 0 1 20 19z" fill="C2"/><circle cx="12" cy="10.5" r="5" fill="C1"/><circle cx="10.3" cy="8.8" r="1.6" fill="#ffffff"/>',
    "amber": '<path d="M12 2c4 5 7 9 7 13a7 7 0 0 1-14 0c0-4 3-8 7-13z" fill="C1"/><path d="M13.2 7l-3.6 6h2.8l-1.2 5 3.6-6.2h-2.8z" fill="C2"/>',
    "glassmoon": '<rect x="7" y="19" width="10" height="2.5" rx="1" fill="C2"/><path d="M12 19v-2.5" stroke="C2" stroke-width="1.8"/><path d="M13.5 2.5a7 7 0 1 0 6 10.6A5.6 5.6 0 1 1 13.5 2.5z" fill="C1"/><circle cx="9.5" cy="7.5" r="1.2" fill="#ffffff" fill-opacity=".7"/>',
    # Not in the design's table (it showed the game's own sprites there): drawn here in the same manner.
    "heart": '<path d="M12 21s-8-5.2-8-11a4.5 4.5 0 0 1 8-2.8A4.5 4.5 0 0 1 20 10c0 5.8-8 11-8 11z" fill="C1"/><path d="M7.2 8.2a2.6 2.6 0 0 1 2.6-1.6" fill="none" stroke="C2" stroke-width="1.5"/><path d="M12 9v9M8 13h8" stroke="rgba(255,255,255,.28)" stroke-width="1.2"/>',
    "energy": '<circle cx="12" cy="12" r="8.5" fill="C1"/><path d="M13.5 5l-5 8h3.4l-1.4 6 5-8h-3.4z" fill="C2"/>',
    "shard": '<path d="M12 2l6 9-6 11-6-11z" fill="C1"/><path d="M12 2v20M6 11h12" stroke="C2" stroke-width="1"/><path d="M12 2l-6 9 6 3z" fill="rgba(255,255,255,.3)"/>',
    "relic": '<circle cx="12" cy="12" r="9.5" fill="C2"/><path d="M12 3.5l2.5 5.4 5.9.7-4.4 4 1.2 5.8L12 16.5 6.8 19.4 8 13.6l-4.4-4 5.9-.7z" fill="C1"/>',
    # The HUD's own.
    # Simulation 49, la Forge noyée: the lava suit (a helmet and its glowing visor over a padded body).
    "suit": '<circle cx="12" cy="7.2" r="5.2" fill="C1"/><rect x="8.6" y="5.6" width="6.8" height="3.4" rx="1.7" fill="C2"/>'
            '<path d="M6 13.2c0-1 .8-1.6 1.8-1.6h8.4c1 0 1.8.6 1.8 1.6l1.2 8.3h-4.2l-.9-5.2h-4.2l-.9 5.2H4.8z" fill="C1"/>'
            '<path d="M8.2 13.6h7.6v1.8H8.2z" fill="C2"/><circle cx="10.2" cy="6.6" r=".8" fill="rgba(255,255,255,.6)"/>',
    "life": '<path d="M12 2.2l2.2 4.6 4.8-1.6-1.6 4.8 4.6 2.2-4.6 2.2 1.6 4.8-4.8-1.6L12 22l-2.2-4.4-4.8 1.6 1.6-4.8L2 12.2l4.6-2.2L5 5.2l4.8 1.6z" fill="C2"/><circle cx="12" cy="12" r="6.2" fill="C1"/><rect x="8.2" y="10" width="7.6" height="3.6" rx="1.8" fill="#0b0f1e"/><circle cx="10.4" cy="11.8" r="1" fill="#39f0d8"/><circle cx="13.6" cy="11.8" r="1" fill="#39f0d8"/>',
    "purse": '<path d="M7 9c-3 3-4.5 6-4.5 8.5C2.500 20.500 5 22 12 22s9.500-1.500 9.500-4.500C21.500 15 20 12 17 9z" fill="C1"/><path d="M8 9l-1.500-4.500c2-1.500 3.500 1 5.500-.5 2 1.500 3.500-1 5.500.5L16 9z" fill="C1"/><rect x="7" y="8" width="10" height="2.4" rx="1.2" fill="C2"/><path d="M12 12.500l2.200 3.500-2.200 3.500-2.200-3.500z" fill="#39f0d8"/>',
    "slot": '<rect x="3" y="3" width="18" height="18" rx="4" fill="none" stroke="C1" stroke-width="1.6" stroke-dasharray="3 2.4"/><path d="M12 9v6M9 12h6" stroke="C2" stroke-width="1.6"/>',
}

# The objects, in the order of data/outremonde/objets.json: id -> (shape, colour 1, colour 2).
LOOKS = [
    ("fiole", "flask", "#ff8fa3", "#ff5d73"), ("gfiole", "flask", "#ffd0dc", "#ff3b67"), ("etoile", "star", "#ffe27a", "#f2a33a"),
    ("plume", "feather", "#ff9f43", "#ff5d73"), ("recep", "heart", "#ff5d73", "#ffd0dc"), ("frecep", "heart_frag", "", ""),
    ("graine", "seed", "#8ee07a", "#3d8a4a"), ("lanterne", "lantern", "#5b4a8f", "#3a2e66"), ("corde", "rope", "#d8b27a", "#9c7442"),
    ("balise", "portal", "#39f0d8", "#1b7f75"), ("boussole", "compass", "#d8c27a", "#2a244f"), ("carte", "map", "#e8d9b0", "#b59b62"),
    ("retour", "orb", "#a78bfa", "#ddd3ff"), ("clebronze", "key", "#d08a4a", "#7a4a1e"), ("cleargent", "key", "#d6dde8", "#7d8aa0"),
    ("clecristal", "key", "#7de3ff", "#2a9fc0"), ("cleregion", "key", "#f2c36b", "#9c6a1e"), ("passe", "key", "#ff9fd0", "#b04a86"),
    ("bombe", "bomb", "#3a3560", "#cfc8ff"), ("fgivre", "flask", "#c9f2ff", "#5ec8f0"), ("orbe", "energy", "#39f0d8", "#eafffb"),
    ("charme", "shield", "#9fb3ff", "#4a5fb0"), ("poche", "pocket", "#9c7442", "#e0c08a"), ("batterie", "battery", "#39f0d8", "#0b4a44"),
    ("plan", "book", "#c9a27a", "#7a5a32"), ("friandise", "cookie", "#e8b46a", "#7a4a1e"), ("collier", "collar", "#ff9fd0", "#f2c36b"),
    ("sifflet", "whistle", "#d6dde8", "#39f0d8"), ("bois", "log", "#a7774a", "#d9b58a"), ("pierre", "ore", "#cfd6ff", "#7d86c0"),
    ("ferraille", "ore", "#8f8a99", "#4a4558"), ("cristal", "gem", "#7de3ff", "#bff4ff"), ("soie", "rope", "#e9dcc0", "#b5a37a"),
    ("cbois", "chest", "#9c6a3a", "#c58d55"), ("cfer", "chest", "#7d8aa0", "#b8c3d6"), ("ccristal", "chest", "#3fa7c9", "#7de3ff"),
    ("clie", "chest", "#a78bfa", "#ddd3ff"), ("lit", "bed", "#5b4a8f", "#e8eef5"), ("etabli", "bench", "#a7774a", "#f2c36b"),
    ("serre", "greenhouse", "#7de3ff", "#d8f6ff"), ("vitrine", "trophy", "#f2c36b", "#9c6a1e"), ("telep", "portal", "#39f0d8", "#a78bfa"),
    ("fontaine", "fountain", "#7d86c0", "#7de3ff"), ("niche", "collar", "#d8b27a", "#39f0d8"), ("lampe", "lamp", "#8f8a99", "#ffe08a"),
    ("pot", "plant", "#6fd58a", "#a7774a"), ("tapis", "rug", "#b04a86", "#f2c36b"), ("statue", "statue", "#cfd6ff", "#7d86c0"),
    ("eclat", "shard", "#39f0d8", "#0f8f83"), ("relique", "relic", "#ffd98a", "#7a5a1e"), ("statuette", "statue", "#f2c36b", "#9c6a1e"),
    ("gemme", "gem", "#ff5d73", "#ffc0c9"), ("piece", "coin", "#b8c3d6", "#7d8aa0"), ("trophee", "crown", "#f2c36b", "#9c6a1e"),
    ("perle", "pearl", "#f4f0ff", "#9fb3ff"), ("ambre", "amber", "#ffb347", "#fff3b0"), ("lune", "glassmoon", "#d8e4ff", "#7d86c0"),
    ("combinaison", "suit", "#b88a5a", "#ff8a3a"),
    ("lanterne_braise", "lantern", "#c2481c", "#ff9a3a"),
    ("clecoeur", "key", "#f0a0d0", "#a0407a"), ("plantelep", "map", "#bff4ff", "#39a0c0"),
    # 2.244: the sand glass of the Sables creux, and the plans of the armours of the regions (their seal, its colour)
    ("verre", "ore", "#bfeee2", "#d8a868"),
    ("plan_eclaircie", "scroll", "#e6eeff", "#7a5a32"),
    ("plan_croute", "scroll", "#deb068", "#7a5a32"),
    ("plan_tison", "scroll", "#ff8030", "#7a5a32"),
    ("plan_chaudronne", "scroll", "#b87046", "#7a5a32"),
    ("plan_conque", "scroll", "#78c8dc", "#7a5a32"),
    ("plan_ressort", "scroll", "#dcba5c", "#7a5a32"),
    ("plan_corolle", "scroll", "#ff96c4", "#7a5a32"),
    ("plan_halo", "scroll", "#e2dec8", "#7a5a32"),
    ("plan_proue", "scroll", "#b08054", "#7a5a32"),
    ("plan_facette", "scroll", "#aa8cff", "#7a5a32"),
    ("plan_unisson", "scroll", "#ff7896", "#7a5a32"),
    ("plan_veilleuse", "scroll", "#ffe8a0", "#7a5a32"),
]
HUD = [("vie", "life", "#e8eef5", "#f2c36b"), ("eclats", "shard", "#39f0d8", "#0f8f83"), ("bourse", "purse", "#c58d55", "#f2c36b"),
       ("sac", "bag", "#c58d55", "#7a4a1e"), ("libre", "slot", "#6a7396", "#6a7396")]
BESTIAIRE = [("vaincu", "trophy", "#f2c36b", "#c58d55")]


# ------------------------------------------------------------------------------------------- a reader of SVG shapes
def colour(v, opacity=1.0):
    v = (v or "none").strip()
    if v == "none":
        return None
    m = re.match(r"rgba?\(([^)]+)\)", v)
    if m:
        p = [x.strip() for x in m.group(1).split(",")]
        a = float(p[3]) if len(p) > 3 else 1.0
        return (int(p[0]), int(p[1]), int(p[2]), int(round(255 * a * opacity)))
    v = v.lstrip("#")
    if len(v) == 3:
        v = "".join(c * 2 for c in v)
    return (int(v[0:2], 16), int(v[2:4], 16), int(v[4:6], 16), int(round(255 * opacity)))


def arc_points(x0, y0, rx, ry, phi, large, sweep, x1, y1, n=24):
    """An elliptical arc from (x0, y0) to (x1, y1), as SVG defines it."""
    if rx == 0 or ry == 0 or (x0 == x1 and y0 == y1):
        return [(x1, y1)]
    rx, ry = abs(rx), abs(ry)
    cp, sp = math.cos(phi), math.sin(phi)
    dx, dy = (x0 - x1) / 2.0, (y0 - y1) / 2.0
    xp, yp = cp * dx + sp * dy, -sp * dx + cp * dy
    lam = xp * xp / (rx * rx) + yp * yp / (ry * ry)
    if lam > 1:
        rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num = rx * rx * ry * ry - rx * rx * yp * yp - ry * ry * xp * xp
    den = rx * rx * yp * yp + ry * ry * xp * xp
    co = math.sqrt(max(0.0, num / den)) * (-1 if large == sweep else 1)
    cxp, cyp = co * rx * yp / ry, -co * ry * xp / rx
    cx, cy = cp * cxp - sp * cyp + (x0 + x1) / 2.0, sp * cxp + cp * cyp + (y0 + y1) / 2.0

    def ang(ux, uy, vx, vy):
        a = math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
        return a

    t0 = ang(1, 0, (xp - cxp) / rx, (yp - cyp) / ry)
    dt = ang((xp - cxp) / rx, (yp - cyp) / ry, (-xp - cxp) / rx, (-yp - cyp) / ry)
    if not sweep and dt > 0:
        dt -= 2 * math.pi
    elif sweep and dt < 0:
        dt += 2 * math.pi
    out = []
    for i in range(1, n + 1):
        t = t0 + dt * i / n
        ex, ey = rx * math.cos(t), ry * math.sin(t)
        out.append((cp * ex - sp * ey + cx, sp * ex + cp * ey + cy))
    return out


def path_polys(d):
    """The sub-paths of an SVG path as lists of points, each with whether it was closed."""
    toks = re.findall(r"[MmLlHhVvCcSsQqTtAaZz]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?", d)
    i, cmd = 0, None
    x = y = sx = sy = 0.0
    lcx = lcy = None  # the last control point (S, T)
    polys, cur = [], None

    def num():
        nonlocal i
        v = float(toks[i])
        i += 1
        return v

    def flag():
        # Arc flags may be written without a separator (« 0 0 1-1 7 »): they are single digits.
        nonlocal i
        t = toks[i]
        if len(t) > 1 and t[0] in "01" and not t.startswith(("0.", "1.")):
            toks[i] = t[1:]
            return int(t[0])
        i += 1
        return int(float(t))

    while i < len(toks):
        if re.match(r"[A-Za-z]", toks[i]):
            cmd = toks[i]
            i += 1
        rel = cmd.islower()
        c = cmd.upper()
        if c == "Z":
            if cur:
                polys.append((cur, True))
            x, y = sx, sy
            cur = None
            lcx = None
            continue
        if cur is None and c != "M":
            cur = [(x, y)]
        if c == "M":
            nx, ny = num(), num()
            if rel:
                nx, ny = x + nx, y + ny
            if cur:
                polys.append((cur, False))
            x, y = sx, sy = nx, ny
            cur = [(x, y)]
            cmd = "l" if rel else "L"
            lcx = None
        elif c == "L":
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
            lcx = None
        elif c == "H":
            nx = num()
            x = x + nx if rel else nx
            cur.append((x, y))
            lcx = None
        elif c == "V":
            ny = num()
            y = y + ny if rel else ny
            cur.append((x, y))
            lcx = None
        elif c in "CS":
            if c == "C":
                x1, y1 = num(), num()
                if rel:
                    x1, y1 = x + x1, y + y1
            else:
                x1, y1 = (2 * x - lcx, 2 * y - lcy) if lcx is not None else (x, y)
            x2, y2, x3, y3 = num(), num(), num(), num()
            if rel:
                x2, y2, x3, y3 = x + x2, y + y2, x + x3, y + y3
            for k in range(1, 17):
                t = k / 16.0
                m = 1 - t
                cur.append((m ** 3 * x + 3 * m * m * t * x1 + 3 * m * t * t * x2 + t ** 3 * x3,
                            m ** 3 * y + 3 * m * m * t * y1 + 3 * m * t * t * y2 + t ** 3 * y3))
            lcx, lcy = x2, y2
            x, y = x3, y3
        elif c in "QT":
            if c == "Q":
                x1, y1 = num(), num()
                if rel:
                    x1, y1 = x + x1, y + y1
            else:
                x1, y1 = (2 * x - lcx, 2 * y - lcy) if lcx is not None else (x, y)
            x2, y2 = num(), num()
            if rel:
                x2, y2 = x + x2, y + y2
            for k in range(1, 13):
                t = k / 12.0
                m = 1 - t
                cur.append((m * m * x + 2 * m * t * x1 + t * t * x2, m * m * y + 2 * m * t * y1 + t * t * y2))
            lcx, lcy = x1, y1
            x, y = x2, y2
        elif c == "A":
            rx, ry, rot = num(), num(), num()
            large, sweep = flag(), flag()
            nx, ny = num(), num()
            if rel:
                nx, ny = x + nx, y + ny
            cur.extend(arc_points(x, y, rx, ry, math.radians(rot), large, sweep, nx, ny))
            x, y = nx, ny
            lcx = None
    if cur:
        polys.append((cur, False))
    return polys


def dashed(pts, dash):
    """A polyline cut in dashes (lengths on, off, on…)."""
    out, seg, k, left, on = [], [pts[0]], 0, dash[0], True
    for a, b in zip(pts, pts[1:]):
        length = math.hypot(b[0] - a[0], b[1] - a[1])
        at = 0.0
        while length - at > 1e-9:
            step = min(left, length - at)
            at += step
            left -= step
            p = (a[0] + (b[0] - a[0]) * at / length, a[1] + (b[1] - a[1]) * at / length)
            if on:
                seg.append(p)
            if left <= 1e-9:
                if on and len(seg) > 1:
                    out.append(seg)
                on = not on
                k = (k + 1) % len(dash)
                left = dash[k]
                seg = [p]
    if on and len(seg) > 1:
        out.append(seg)
    return out


def draw_shape(svg, c1, c2, size):
    """The shape `svg` (elements of a 24 x 24 viewBox) on a transparent square of `size` pixels."""
    k = size / VIEW
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    svg = re.sub(r"\bC1\b", c1 or "#ffffff", svg)
    svg = re.sub(r"\bC2\b", c2 or "rgba(0,0,0,.35)", svg)
    for tag, attrs in re.findall(r"<(path|rect|circle|ellipse)\b([^>]*)/>", svg):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', attrs))
        fill = colour(a.get("fill", "#000000"), float(a.get("fill-opacity", 1)))
        stroke = colour(a.get("stroke"))
        sw = float(a.get("stroke-width", 1)) * k
        if tag == "path":
            polys = path_polys(a["d"])
        elif tag == "rect":
            x, y, w, h = float(a["x"]), float(a["y"]), float(a["width"]), float(a["height"])
            r = min(float(a.get("rx", 0)), w / 2, h / 2)
            d = ("M%f %fh%fa%f %f 0 0 1 %f %fv%fa%f %f 0 0 1 %f %fh%fa%f %f 0 0 1 %f %fv%fa%f %f 0 0 1 %f %fz" % (
                x + r, y, w - 2 * r, r, r, r, r, h - 2 * r, r, r, -r, r, -(w - 2 * r), r, r, -r, -r, -(h - 2 * r), r, r, r, -r)) if r > 0 else \
                "M%f %fh%fv%fh%fz" % (x, y, w, h, -w)
            polys = path_polys(d)
        else:
            cx, cy = float(a["cx"]), float(a["cy"])
            rx = float(a.get("r", a.get("rx", 0)))
            ry = float(a.get("r", a.get("ry", 0)))
            polys = [([(cx + rx * math.cos(2 * math.pi * i / 48), cy + ry * math.sin(2 * math.pi * i / 48)) for i in range(48)], True)]
        layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        dr = ImageDraw.Draw(layer)
        for pts, closed in polys:
            sc = [(px * k, py * k) for px, py in pts]
            if fill and len(sc) > 2:
                dr.polygon(sc, fill=fill)
        if stroke:
            for pts, closed in polys:
                line = pts + [pts[0]] if closed else pts
                parts = [line]
                if "stroke-dasharray" in a:
                    parts = dashed(line, [float(v) for v in a["stroke-dasharray"].replace(",", " ").split()])
                for part in parts:
                    sc = [(px * k, py * k) for px, py in part]
                    dr.line(sc, fill=stroke, width=max(1, int(round(sw))), joint="curve")
                    r = sw / 2.0
                    for px, py in (sc[0], sc[-1]):
                        dr.ellipse([px - r, py - r, px + r, py + r], fill=stroke)
        img = Image.alpha_composite(img, layer)
    return img


def outlined(img, width, col=(8, 10, 24, 235)):
    """`img` over a dark rim of its own shape: readable on any background."""
    alpha = img.getchannel("A")
    rim = alpha.filter(ImageFilter.MaxFilter(2 * width + 1))
    back = Image.new("RGBA", img.size, col[:3] + (0,))
    back.putalpha(rim.point(lambda v: int(v * col[3] / 255)))
    return Image.alpha_composite(back, img)


def icon_frames(shape, c1, c2):
    """The 8 frames of an icon: it floats a pixel up and down, a glint crosses it."""
    big = ICON * SS
    base = outlined(draw_shape(SH[shape], c1, c2, big), SS)
    alpha = base.getchannel("A")
    frames = []
    for f in range(FRAMES):
        t = f / FRAMES
        glint = Image.new("L", (big, big), 0)
        gd = ImageDraw.Draw(glint)
        gx = -0.5 * big + 2.0 * big * ((t * 1.0) % 1.0)
        gd.polygon([(gx, 0), (gx + big * 0.16, 0), (gx + big * 0.16 - big * 0.5, big), (gx - big * 0.5, big)], fill=110)
        glint = ImageChops.multiply(glint.filter(ImageFilter.GaussianBlur(SS * 1.2)), alpha)
        lit = Image.alpha_composite(base, Image.merge("RGBA", (Image.new("L", (big, big), 255),) * 3 + (glint,)))
        cell = Image.new("RGBA", (CELL * SS, CELL * SS), (0, 0, 0, 0))
        dy = math.sin(2 * math.pi * t) * 1.1
        off = (CELL - ICON) * SS // 2
        cell.alpha_composite(lit, (off, off + int(round(dy * SS))))
        frames.append(cell.resize((CELL * K, CELL * K), Image.LANCZOS))
    return frames


def sheet(rows, cell_w=CELL, cell_h=CELL):
    cell_w, cell_h = cell_w * K, cell_h * K
    out = Image.new("RGBA", (cell_w * FRAMES, cell_h * len(rows)), (0, 0, 0, 0))
    for r, frames in enumerate(rows):
        for f, im in enumerate(frames):
            out.alpha_composite(im, (f * cell_w, r * cell_h))
    return out


def save(img, *rel):
    path = os.path.join(ASSETS, *rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)
    print("  %s (%d x %d)" % (os.path.relpath(path, ROOT) if K == 1 else path, img.width, img.height))


def save_anim(rel, texture, fw, fh, pivot, clips):
    if K > 1:
        return  # the xK sheets are read with the x1 animation files
    path = os.path.join(ASSETS, "animations", rel)
    lines = ['{', '  "texture": "%s",' % texture, '  "frameWidth": %d,' % fw, '  "frameHeight": %d,' % fh,
             '  "pivot": [%d, %d],' % pivot, '  "clips": {']
    body = []
    for name, row, count, fps, loop in clips:
        body.append('    "%s": {"row": %d, "count": %d, "fps": %d, "loop": %s}' % (name, row, count, fps, "true" if loop else "false"))
    lines.append(",\n".join(body))
    lines += ['  }', '}']
    with open(path, "w", encoding="utf-8", newline="\n") as fh_:
        fh_.write("\n".join(lines) + "\n")
    print("  assets/animations/%s" % rel)


# -------------------------------------------------------------------------------------------------------- the chests
def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


CHESTS = {
    # body, body shade, band, band light, lock, glow
    "bois": ((156, 106, 58), (104, 66, 34), (208, 138, 74), (255, 196, 128), (255, 224, 138), (255, 206, 120)),
    "fer": ((125, 138, 160), (74, 84, 104), (184, 195, 214), (236, 242, 250), (214, 221, 232), (190, 215, 255)),
    "cristal": ((63, 167, 201), (30, 100, 140), (125, 227, 255), (224, 250, 255), (255, 255, 255), (125, 227, 255)),
}


def chest_frame(kind, lid, glint, glow):
    """A chest: `lid` 0 closed .. 1 open, `glint` 0..1 where a glint crosses its front, `glow` 0..1 of the light inside."""
    S = 6
    W = CELL * S
    body, shade, band, light, lock, halo = CHESTS[kind]
    im = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    x0, x1, yb = 4 * S, 28 * S, 31 * S      # the box's sides and its bottom
    yt = 17 * S                               # the top of the box
    if lid > 0.02 and glow > 0.0:
        g = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        gd = ImageDraw.Draw(g)
        gd.ellipse([x0 - 2 * S, yt - 12 * S * lid - 2 * S, x1 + 2 * S, yt + 5 * S], fill=halo + (int(150 * glow),))
        im.alpha_composite(g.filter(ImageFilter.GaussianBlur(2.2 * S)))
        d = ImageDraw.Draw(im)
    # The lid: a rounded top hinged at the back, rising and tilting as it opens.
    lh = 9 * S
    ly1 = yt - int(11 * S * lid)
    ly0 = ly1 - int(lh * (1.0 - 0.45 * lid))
    d.rounded_rectangle([x0 - S // 2, ly0, x1 + S // 2, ly1 + S], radius=4 * S, fill=mix(body, light, 0.12) + (255,))
    d.rectangle([x0 - S // 2, (ly0 + ly1) // 2, x1 + S // 2, ly1 + S], fill=mix(body, light, 0.12) + (255,))
    d.rectangle([x0 - S // 2, ly1 - S, x1 + S // 2, ly1 + S], fill=band + (255,))
    for bx in (9 * S, 21 * S):
        d.rectangle([bx, ly0 + S, bx + 2 * S, ly1 + S], fill=band + (255,))
    if lid > 0.05:
        # The inside of the box shows under the lid.
        d.rectangle([x0 + S, ly1 + S, x1 - S, yt + S], fill=mix(shade, (0, 0, 0), 0.55) + (255,))
        if glow > 0:
            d.rectangle([x0 + 2 * S, yt - 2 * S, x1 - 2 * S, yt + S], fill=mix(halo, (255, 255, 255), 0.4) + (int(230 * glow),))
    # The box.
    d.rounded_rectangle([x0, yt, x1, yb], radius=2 * S, fill=body + (255,))
    d.rectangle([x0, yb - 4 * S, x1, yb - S], fill=shade + (255,))
    d.rounded_rectangle([x0, yb - 2 * S, x1, yb], radius=S, fill=mix(shade, (0, 0, 0), 0.3) + (255,))
    d.rectangle([x0, yt, x1, yt + 2 * S], fill=band + (255,))
    for bx in (9 * S, 21 * S):
        d.rectangle([bx, yt, bx + 2 * S, yb - S], fill=band + (255,))
    if kind == "bois":
        for py in (22 * S, 25 * S):
            d.line([x0 + S, py, x1 - S, py], fill=mix(body, shade, 0.6) + (255,), width=max(1, S // 2))
    if kind == "cristal":
        for fx in (6 * S, 13 * S, 24 * S):
            d.polygon([(fx, yt + 3 * S), (fx + 2 * S, yt + 6 * S), (fx, yt + 10 * S), (fx - S, yt + 6 * S)], fill=mix(body, light, 0.47) + (255,))
    # The lock, on the box (it stays when the lid rises).
    d.rounded_rectangle([14 * S, yt + S, 18 * S, yt + 7 * S], radius=S, fill=lock + (255,))
    d.ellipse([15 * S + S // 2, yt + 3 * S, 16 * S + S // 2, yt + 4 * S], fill=mix(shade, (0, 0, 0), 0.5) + (255,))
    d.rectangle([15 * S + 4, yt + 4 * S - 2, 16 * S + 2, yt + 6 * S - 2], fill=mix(shade, (0, 0, 0), 0.5) + (255,))
    im = outlined(im, S)
    if glint >= 0.0:
        a = im.getchannel("A")
        gl = Image.new("L", (W, W), 0)
        gd = ImageDraw.Draw(gl)
        gx = -0.3 * W + 1.6 * W * glint
        gd.polygon([(gx, 0), (gx + W * 0.12, 0), (gx + W * 0.12 - W * 0.4, W), (gx - W * 0.4, W)], fill=120)
        gl = ImageChops.multiply(gl.filter(ImageFilter.GaussianBlur(S)), a)
        im = Image.alpha_composite(im, Image.merge("RGBA", (Image.new("L", (W, W), 255),) * 3 + (gl,)))
    return im.resize((CELL * K, CELL * K), Image.LANCZOS)


def chests():
    rows, clips = [], []
    for kind in ("bois", "fer", "cristal"):
        r = len(rows)
        rows.append([chest_frame(kind, 0.0, f / FRAMES, 0.0) for f in range(FRAMES)])
        rows.append([chest_frame(kind, min(1.0, (f + 1) / 6.0) ** 0.7, -1.0, min(1.0, f / 4.0)) for f in range(FRAMES)])
        rows.append([chest_frame(kind, 1.0, -1.0, 0.55 + 0.25 * math.sin(2 * math.pi * f / FRAMES)) for f in range(FRAMES)])
        clips += [(kind + "_ferme", r, FRAMES, 8, True), (kind + "_ouvre", r + 1, FRAMES, 14, False), (kind + "_ouvert", r + 2, FRAMES, 8, True)]
    save(sheet(rows), "sprites", "objects", "outremonde_coffre.png")
    save_anim("outremonde_coffre.json", "sprites/objects/outremonde_coffre.png", CELL, CELL, (16, 32), clips)


# ----------------------------------------------------------------------------------------- the bag left on the ground
def dropped_bag():
    S = 6
    frames = []
    for f in range(FRAMES):
        t = f / FRAMES
        W = CELL * S
        im = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        g = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        gd = ImageDraw.Draw(g)
        pulse = 0.5 + 0.5 * math.sin(2 * math.pi * t)
        gd.ellipse([3 * S, 8 * S, 29 * S, 34 * S], fill=(242, 195, 107, int(70 + 60 * pulse)))
        im.alpha_composite(g.filter(ImageFilter.GaussianBlur(2.5 * S)))
        body = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        d = ImageDraw.Draw(body)
        sq = 1.0 + 0.04 * math.sin(2 * math.pi * t)  # it breathes a little
        cx, yb = 16 * S, 31 * S
        hw, hh = 9.5 * S * sq, 13 * S / sq
        d.ellipse([cx - hw, yb - hh, cx + hw, yb], fill=(197, 141, 85, 255))
        d.ellipse([cx - hw * 0.8, yb - hh * 0.95, cx + hw * 0.2, yb - hh * 0.25], fill=(224, 178, 122, 255))
        d.polygon([(cx - 4 * S, yb - hh + S), (cx + 4 * S, yb - hh + S), (cx + 6 * S, yb - hh - 5 * S), (cx, yb - hh - 3 * S), (cx - 6 * S, yb - hh - 5 * S)],
                  fill=(197, 141, 85, 255))
        d.rounded_rectangle([cx - 5 * S, yb - hh - S, cx + 5 * S, yb - hh + 2 * S], radius=S, fill=(122, 74, 30, 255))
        d.polygon([(cx, yb - 9 * S), (cx + 2.5 * S, yb - 5.5 * S), (cx, yb - 2 * S), (cx - 2.5 * S, yb - 5.5 * S)], fill=(57, 240, 216, 255))
        body = outlined(body, S)
        im.alpha_composite(body)
        # A spark turning around it: « something of yours is here ».
        a = 2 * math.pi * t
        sx, sy = cx + math.cos(a) * 12 * S, yb - 9 * S + math.sin(a) * 5 * S
        sd = ImageDraw.Draw(im)
        sd.polygon([(sx, sy - 2.4 * S), (sx + 0.8 * S, sy), (sx, sy + 2.4 * S), (sx - 0.8 * S, sy)], fill=(255, 246, 214, 255))
        sd.polygon([(sx - 2.4 * S, sy), (sx, sy - 0.8 * S), (sx + 2.4 * S, sy), (sx, sy + 0.8 * S)], fill=(255, 246, 214, 255))
        frames.append(im.resize((CELL * K, CELL * K), Image.LANCZOS))
    save(sheet([frames]), "sprites", "objects", "outremonde_sac.png")
    save_anim("outremonde_sac.json", "sprites/objects/outremonde_sac.png", CELL, CELL, (16, 32), [("idle", 0, FRAMES, 8, True)])


# ------------------------------------------------------------------------------------------------ Lumen and the stall
SW, SHH = 96, 72


def crown():
    """The crown of stars Nova wears at 99 lives: a thin gold ring and five stars turning over her head."""
    S = 8
    frames = []
    for f in range(FRAMES):
        t = f / FRAMES
        W = CELL * S
        im = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        g = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        ImageDraw.Draw(g).ellipse([5 * S, 17 * S, 27 * S, 29 * S], fill=(255, 214, 120, 90))
        im.alpha_composite(g.filter(ImageFilter.GaussianBlur(2.2 * S)))
        cx, cy, rx, ry = 16 * S, 23 * S, 10 * S, 3.4 * S
        stars = []
        for k in range(5):
            a = 2 * math.pi * (k / 5 + t / 5)
            stars.append((math.sin(a), cx + math.cos(a) * rx, cy + math.sin(a) * ry))

        def star(layer, x, y, r, col):
            pts = []
            for i in range(10):
                ang = -math.pi / 2 + i * math.pi / 5
                rr = r if i % 2 == 0 else r * 0.45
                pts.append((x + math.cos(ang) * rr, y + math.sin(ang) * rr))
            ImageDraw.Draw(layer).polygon(pts, fill=col)

        back = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        for depth, x, y in stars:
            if depth < 0:
                star(back, x, y - 2 * S, 2.3 * S, (214, 160, 70, 255))
        im.alpha_composite(outlined(back, 6))
        ring = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        ImageDraw.Draw(ring).ellipse([cx - rx, cy - ry, cx + rx, cy + ry], outline=(242, 195, 107, 255), width=int(1.3 * S))
        im.alpha_composite(outlined(ring, 6))
        front = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        for depth, x, y in stars:
            if depth >= 0:
                star(front, x, y - 2 * S, 3.0 * S, (255, 226, 150, 255))
                star(front, x, y - 2 * S, 1.4 * S, (255, 250, 228, 255))
        im.alpha_composite(outlined(front, 6))
        frames.append(im.resize((CELL * K, CELL * K), Image.LANCZOS))
    save(sheet([frames]), "sprites", "objects", "outremonde_couronne.png")
    save_anim("outremonde_couronne.json", "sprites/objects/outremonde_couronne.png", CELL, CELL, (16, 32), [("idle", 0, FRAMES, 10, True)])


def stall_frame(t, wave):
    """Lumen, a keeper with a lantern for a head, behind the counter of the Épicerie. `t` 0..1 of the loop; `wave` 0..1 an
    arm raised in greeting."""
    S = 5
    W, H = SW * S, SHH * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gold, gold_d, wood, wood_d, cloth, cloth_d = (242, 195, 107), (156, 106, 30), (156, 106, 58), (96, 62, 32), (176, 74, 134), (116, 44, 92)
    yb = 71 * S
    bob = math.sin(2 * math.pi * t)
    flick = 0.5 + 0.5 * math.sin(2 * math.pi * (2 * t + 0.13))
    # The lantern's light on everything.
    g = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(g)
    hx, hy = 48 * S, (27 + 0.8 * bob) * S
    gd.ellipse([hx - 30 * S, hy - 26 * S, hx + 30 * S, hy + 26 * S], fill=(255, 214, 130, int(54 + 34 * flick)))
    im.alpha_composite(g.filter(ImageFilter.GaussianBlur(6 * S)))
    body = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(body)
    # The posts and the awning.
    for px in (9 * S, 84 * S):
        d.rectangle([px, 12 * S, px + 3 * S, yb], fill=wood_d + (255,))
    d.polygon([(4 * S, 14 * S), (92 * S, 14 * S), (88 * S, 4 * S), (8 * S, 4 * S)], fill=cloth + (255,))
    for i in range(8):
        x0 = 4 * S + i * 11 * S
        col = gold if i % 2 else cloth_d
        d.polygon([(x0, 14 * S), (x0 + 11 * S, 14 * S), (x0 + 5.5 * S, (19.5 + 0.6 * math.sin(2 * math.pi * (t + i / 8.0))) * S)], fill=col + (255,))
        if i % 2:
            d.polygon([(x0 + 1.4 * S, 14 * S), (x0 + 9.6 * S, 14 * S), (8 * S + i * 10 * S + 9 * S, 4 * S), (8 * S + i * 10 * S + S, 4 * S)], fill=gold + (255,))
    # Lumen: a robe, two arms, a lantern for a head.
    by = (40 + 0.8 * bob) * S
    d.polygon([(40 * S, 56 * S), (56 * S, 56 * S), (54 * S, by), (42 * S, by)], fill=(72, 54, 128, 255))
    d.polygon([(44 * S, by + 2 * S), (52 * S, by + 2 * S), (50 * S, by + 9 * S), (46 * S, by + 9 * S)], fill=(104, 84, 168, 255))
    # The arm at the left rests on the counter; the one at the right rises to greet.
    d.line([(43 * S, by + 3 * S), (37 * S, 52 * S)], fill=(72, 54, 128, 255), width=3 * S)
    d.ellipse([35.5 * S, 50.5 * S, 38.5 * S, 53.5 * S], fill=(255, 226, 150, 255))
    ang = -0.35 - 0.7 * wave + (0.3 * math.sin(4 * math.pi * t) if wave > 0.5 else 0.0)
    ex, ey = 54 * S + math.cos(ang) * 12 * S, by + 3 * S + math.sin(ang) * 12 * S
    if wave < 0.05:
        ex, ey = 59 * S, 52 * S
    d.line([(53 * S, by + 3 * S), (ex, ey)], fill=(72, 54, 128, 255), width=3 * S)
    d.ellipse([ex - 1.5 * S, ey - 1.5 * S, ex + 1.5 * S, ey + 1.5 * S], fill=(255, 226, 150, 255))
    # The head: a lantern (cap, glass, flame with two eyes), its ring above.
    d.ellipse([hx - 2 * S, hy - 15 * S, hx + 2 * S, hy - 11 * S], outline=gold_d + (255,), width=S)
    d.rounded_rectangle([hx - 6 * S, hy - 12 * S, hx + 6 * S, hy - 9 * S], radius=S, fill=gold_d + (255,))
    d.rounded_rectangle([hx - 8 * S, hy - 9 * S, hx + 8 * S, hy + 9 * S], radius=3 * S, fill=gold + (255,))
    d.rounded_rectangle([hx - 6 * S, hy - 7 * S, hx + 6 * S, hy + 7 * S], radius=2 * S, fill=mix((255, 243, 176), (255, 255, 235), flick) + (255,))
    fh = (4.5 + 1.0 * flick) * S
    d.polygon([(hx, hy + 5 * S - 2 * fh), (hx + 3 * S, hy + 4 * S), (hx, hy + 6 * S), (hx - 3 * S, hy + 4 * S)], fill=(255, 179, 71, 255))
    blink = 0.15 if abs(t - 0.75) < 0.07 else 1.0
    for ox in (-2.6, 2.6):
        d.ellipse([hx + (ox - 1.1) * S, hy - 1.4 * S * blink, hx + (ox + 1.1) * S, hy + 1.4 * S * blink], fill=(40, 28, 70, 255))
    d.rounded_rectangle([hx - 7 * S, hy + 9 * S, hx + 7 * S, hy + 11 * S], radius=S, fill=gold_d + (255,))
    # The counter, over her robe, and its wares: a flask, a bomb, a jar of shards.
    d.rounded_rectangle([14 * S, 54 * S, 82 * S, 58 * S], radius=S, fill=mix(wood, (255, 255, 255), 0.18) + (255,))
    d.rectangle([16 * S, 58 * S, 80 * S, yb], fill=wood + (255,))
    for px in range(24, 80, 8):
        d.line([(px * S, 58 * S), (px * S, yb)], fill=wood_d + (255,), width=max(1, S // 2))
    d.rectangle([16 * S, yb - 2 * S, 80 * S, yb], fill=wood_d + (255,))
    d.polygon([(21 * S, 47 * S), (24 * S, 47 * S), (24 * S, 49 * S), (26.5 * S, 54 * S), (18.5 * S, 54 * S), (21 * S, 49 * S)], fill=(255, 143, 163, 255))
    d.rectangle([21 * S, 46 * S, 24 * S, 47 * S], fill=(232, 238, 245, 255))
    d.ellipse([66 * S, 46 * S, 74 * S, 54 * S], fill=(58, 53, 96, 255))
    d.line([(72 * S, 47 * S), (74.5 * S, 44.5 * S)], fill=(207, 200, 255, 255), width=S)
    d.ellipse([74 * S, 43 * S, 76 * S, 45 * S], fill=mix((255, 179, 71), (255, 246, 214), flick) + (255,))
    d.rounded_rectangle([28 * S, 46 * S, 34 * S, 54 * S], radius=S, fill=(125, 227, 255, 150))
    d.polygon([(31 * S, 48 * S), (33 * S, 50.5 * S), (31 * S, 53 * S), (29 * S, 50.5 * S)], fill=(57, 240, 216, 255))
    # The sign: a shard on a gold plate, swinging a little.
    sx = 48 * S + math.sin(2 * math.pi * t) * 0.8 * S
    d.line([(44 * S, 14 * S), (sx - 4 * S, 17 * S)], fill=gold_d + (255,), width=max(1, S // 2))
    d.line([(52 * S, 14 * S), (sx + 4 * S, 17 * S)], fill=gold_d + (255,), width=max(1, S // 2))
    im.alpha_composite(outlined(body, S))
    return im.resize((SW * K, SHH * K), Image.LANCZOS)


def stall():
    idle = [stall_frame(f / FRAMES, 0.0) for f in range(FRAMES)]
    greet = [stall_frame(f / FRAMES, min(1.0, (f + 1) / 2.0)) for f in range(FRAMES)]
    save(sheet([idle, greet], SW, SHH), "sprites", "objects", "outremonde_epicerie.png")
    save_anim("outremonde_epicerie.json", "sprites/objects/outremonde_epicerie.png", SW, SHH, (48, 72), [("idle", 0, FRAMES, 8, True), ("salut", 1, FRAMES, 10, True)])


def main():
    global K, ASSETS
    ap = argparse.ArgumentParser(description="Outremonde: the images of the objects.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/ui/outremonde_objets.png ...")
    a = ap.parse_args()
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out:
        out = os.path.realpath(a.out)
        if (out + os.sep).startswith(os.path.realpath(ASSETS) + os.sep):
            sys.exit("--out must not be under assets/: no xK image in the repository")
        K, ASSETS = a.scale, out
    cat = json.load(open(os.path.join(ROOT, "data", "outremonde", "objets.json"), encoding="utf-8"))
    ids = [o["id"] for o in cat["objets"]]
    assert ids == [look[0] for look in LOOKS], "the icons follow the catalogue's order (data/outremonde/objets.json)"
    save(sheet([icon_frames(shape, c1, c2) for _, shape, c1, c2 in LOOKS]), "ui", "outremonde_objets.png")
    save_anim("outremonde_objets.json", "ui/outremonde_objets.png", CELL, CELL, (16, 16), [(i, r, FRAMES, 8, True) for r, i in enumerate(ids)])
    save(sheet([icon_frames(shape, c1, c2) for _, shape, c1, c2 in HUD]), "ui", "outremonde_hud.png")
    save(sheet([icon_frames(shape, c1, c2) for _, shape, c1, c2 in BESTIAIRE]), "ui", "outremonde_bestiaire.png")
    chests()
    dropped_bag()
    crown()
    stall()


if __name__ == "__main__":
    main()
