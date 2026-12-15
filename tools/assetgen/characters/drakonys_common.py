"""Drakonys, la planète des dragons : la boîte à outils commune des créatures (mini-boss, gigaboss,
montures, dragonnets), dessinées comme les autres boss (raster.TCanvas : matériaux ombrés, lumière
en haut à gauche, contours intérieurs entre les pièces, contour de 1 px).

* `PAL` : les palettes des six types (feu, glace, foudre, plante, eau, ténèbres) et des montures ;
  chaque palette donne ses matériaux (corps, corps lointain, ventre, membrane, corne, griffe,
  lumière, œil) ;
* les pièces d'un dragon, en coordonnées du cadre : `tube` (cou, queue : bande ventrale à écailles),
  `blob` (torse), `wing` (aile membraneuse), `limb` / `foot` (pattes, griffes), `spike`, `crystal`,
  `leaf`, `flame`, `bolt`, `fin` ; `Head` (repère local de la tête, mâchoire articulée) ;
* `plate` : la planche de présentation (chaque image à sa taille de jeu, agrandie ×k au plus proche
  voisin, sur un fond sombre neutre).

Déterministe (aucun hasard, sinon des graines fixes)."""
import math

import numpy as np

from boss_a_common import bezier, mat  # noqa: F401  (bezier : réexporté pour les créatures)

PI = math.pi
TAU = 2 * PI
CHUNK = 16384  # samples per block of a distance table (the ×K versions draw 16 to 64 times more of them)


# ------------------------------------------------------------------ palettes (clair -> sombre)
TYPES = {
    "feu": dict(
        body=["#f2785a", "#c63c2e", "#8e2228", "#5a1424", "#300a18"],
        belly=["#ffeaa6", "#ffc45c", "#e48a30", "#a8581c"],
        memb=["#ff8c52", "#d44a2c", "#922622", "#561218"],
        horn=["#7c6a74", "#4e4050", "#332838", "#1e1624"],
        claw=["#f4ead6", "#c8b494", "#86745a"],
        glow=["#fffbe2", "#ffe27c", "#ffa83a", "#ff6a1e", "#c83c14"],
        eye=["#ffffff", "#fff2a0", "#ffc23a", "#e07018"]),
    "glace": dict(
        body=["#9ccaf4", "#5a8cd8", "#3a62b0", "#243e80", "#14244e"],
        belly=["#ffffff", "#e2f2ff", "#b2d2ee", "#7ea2cc"],
        memb=["#a8dcf6", "#6aa8e0", "#4278c0", "#28508e"],
        horn=["#ffffff", "#c8f4ff", "#80d6ff", "#4296e0", "#2260aa"],
        claw=["#ffffff", "#d4f2ff", "#8cc8ee"],
        glow=["#ffffff", "#ccfcff", "#7ff6ff", "#34c6e0", "#1f7aa8"],
        eye=["#ffffff", "#d8fdff", "#7ff6ff", "#2fb8d0"]),
    "foudre": dict(
        body=["#fff6b8", "#ffd84a", "#eaa422", "#ac6a14", "#5e3610"],
        belly=["#fffbe6", "#fff0b0", "#f0cc6a", "#c09a3e"],
        memb=["#5e70c0", "#3e4c96", "#2a326e", "#1a1f48"],
        horn=["#4c5ca4", "#33407c", "#222a56", "#141a36"],
        claw=["#f6f2ff", "#c4c8e4", "#8288b4"],
        glow=["#ffffff", "#e8f8ff", "#9ad8ff", "#4aa2ff", "#2a5cd8"],
        eye=["#ffffff", "#e8f8ff", "#9ad8ff", "#4aa2ff"]),
    "plante": dict(
        body=["#c4d884", "#86a452", "#567a38", "#36522c", "#1e301e"],
        belly=["#f4f2c4", "#d8d88e", "#a6aa5c", "#6e7438"],
        memb=["#b4f05a", "#6cc23c", "#2f8a2e", "#1a5424"],
        horn=["#d2b282", "#987650", "#644c34", "#3c2c20"],
        claw=["#f2ead2", "#c6b490", "#8a7656"],
        glow=["#ffe6f6", "#ff8cd0", "#e04ca2", "#a42678", "#5e1048"],
        eye=["#ffffff", "#ffefa0", "#ffc23a", "#d27a12"]),
    "eau": dict(
        body=["#5ab4e0", "#2a74b8", "#1a4c8c", "#12305e", "#0a1a38"],
        belly=["#c8fff4", "#7ce8dc", "#3cb8b8", "#20808e"],
        memb=["#8ef0f0", "#4cc4d8", "#2a8ab4", "#1a5a88"],
        horn=["#d6f6ff", "#8cc6e0", "#4c86ac", "#2a5478"],
        claw=["#f2fbff", "#bcdcea", "#7ea6be"],
        glow=["#ffffff", "#ccfff4", "#6cf6e4", "#20c4c4", "#147a96"],
        eye=["#ffffff", "#fff8c0", "#ffe060", "#e8a020"]),
    "tenebres": dict(  # 2.155 : plus sombre (une silhouette menaçante), les cornes d'os jauni
        body=["#4e4476", "#2c2450", "#1c1636", "#110d22", "#080612"],
        belly=["#43375e", "#2c2344", "#1c1630", "#100c1e"],
        memb=["#36264a", "#221632", "#150e22", "#0a0614"],
        horn=["#f2e8cc", "#c8b48e", "#8c7858", "#544632", "#2c2418"],
        claw=["#f2e8cc", "#c8b48e", "#8c7858"],
        glow=["#fff0ff", "#f492ff", "#b850ff", "#7030c0", "#381270"],
        eye=["#ffffff", "#ffd0ff", "#f070ff", "#a830e0"]),
    # Braisard (le dragon de feu mini-boss) : écailles rouge sombre fendues de lave, cornes de bronze
    "braisard": dict(
        body=["#d65a3a", "#a02c22", "#6c1820", "#420e1c", "#230714"],
        belly=["#fffbe2", "#ffe27c", "#ffa83a", "#ff6a1e", "#c83c14"],
        memb=["#fff2a8", "#ffc650", "#ff8a28", "#e0521a", "#9a2a14"],
        horn=["#ffe6b4", "#e4a868", "#ac6a38", "#6e3c22", "#3e2014"],
        claw=["#fff0d8", "#d8b48c", "#946c4c"],
        glow=["#fffbe2", "#ffe27c", "#ffa83a", "#ff6a1e", "#c83c14"],
        eye=["#ffffff", "#fff6b0", "#ffd040", "#ff8a1e"]),
    # montures (apprivoisées : pas d'yeux luisants, de bonnes couleurs franches)
    "m_volant": dict(
        body=["#a8f4ee", "#4ccac8", "#2a8ea4", "#1c5e7c", "#123850"],
        belly=["#fff8e4", "#f4dcae", "#d2b07a", "#9a7a50"],
        memb=["#ffd29a", "#f2a060", "#c86a3a", "#8a4228"],
        horn=["#fff4dc", "#e0c69a", "#a8885c", "#6c5438"],
        claw=["#fff4dc", "#d2bc94", "#94805e"],
        glow=["#ffffff", "#ccfcff", "#7ff6ff", "#34c6e0", "#1f7aa8"],
        eye=["#ffffff", "#e2e0ec", "#b4b0c4"]),
    "m_coureur": dict(
        body=["#ffd8a0", "#f2a456", "#d0702e", "#924420", "#562414"],
        belly=["#fff6e0", "#f6deb0", "#d8b27c", "#a0804e"],
        memb=["#7a5638", "#5a3c26", "#3c2618", "#24160e"],
        horn=["#f4ecdc", "#cbbca0", "#8e7c62", "#5a4c3c"],
        claw=["#f4ecdc", "#cbbca0", "#8e7c62"],
        glow=["#ffffff", "#ccfcff", "#7ff6ff", "#34c6e0", "#1f7aa8"],
        eye=["#ffffff", "#e2e0ec", "#b4b0c4"]),
    "m_grimpeur": dict(
        body=["#e2ff9a", "#a6e05a", "#5eae3c", "#34762e", "#1c4424"],
        belly=["#fffbe0", "#f2eab0", "#cec476", "#968c48"],
        memb=["#ffb6d6", "#f27aac", "#c4487e", "#862a56"],
        horn=["#fff2c6", "#e8c870", "#b08a3a", "#6e5420"],
        claw=["#ffe0ec", "#f2a2c4", "#c26a92"],
        glow=["#ffffff", "#ccfcff", "#7ff6ff", "#34c6e0", "#1f7aa8"],
        eye=["#ffffff", "#e2e0ec", "#b4b0c4"]),
    "m_nageur": dict(
        body=["#b4e8ff", "#64b4f4", "#3a76d2", "#264a9a", "#162a5e"],
        belly=["#fffef0", "#ffeec4", "#f2c88a", "#c09256"],
        memb=["#ffe2a4", "#ffbe5c", "#ec8a2e", "#ae5a1c"],
        horn=["#fff8e6", "#f0d6a4", "#c0a06a", "#806440"],
        claw=["#fff8e6", "#e0c8a0", "#a88c64"],
        glow=["#ffffff", "#ccfcff", "#7ff6ff", "#34c6e0", "#1f7aa8"],
        eye=["#ffffff", "#e2e0ec", "#b4b0c4"]),
}

# communs
TOOTH = mat("dk_tooth", ["#ffffff", "#e2dccc", "#a29a88"], th=[0.66, 0.36])
MAW = mat("dk_maw", ["#7a2638", "#4a1424", "#260a14"], th=[0.6, 0.3])
TONGUE = mat("dk_tongue", ["#ff8a9a", "#d85068"], th=[0.5])
SOCKET = mat("dk_socket", ["#1c1626", "#0e0b16"], th=[0.5])
PUPIL = mat("dk_pupil", ["#2a1c30", "#140c18"], th=[0.5])
EYE_W = mat("dk_eye_w", ["#ffffff", "#e2e0ec", "#b4b0c4"], th=[0.62, 0.3])
GLINT = mat("dk_glint", ["#ffffff"], outline=None)
LEATHER = mat("dk_leather", ["#a8724a", "#7c4e30", "#54321e", "#341e12"], th=[0.8, 0.56, 0.32])
STRAP = mat("dk_strap", ["#c3d0de", "#9fb3c8", "#6c819a"], th=[0.66, 0.36])
CORE = mat("dk_core", ["#e6fffb", "#8ffff0", "#39f0d8", "#1fb8b0"], emissive=True, th=[0.8, 0.55, 0.3])


class Pal:
    """Les matériaux d'un type (noms uniques : `dk_<clé>_<rôle>`)."""

    def __init__(self, key):
        p = TYPES[key]
        self.key = key
        self.hex = p
        n = "dk_%s_" % key
        self.body = mat(n + "body", p["body"], th=[0.9, 0.76, 0.56, 0.34])
        self.far = mat(n + "far", p["body"][1:], th=[0.78, 0.56, 0.32])
        self.belly = mat(n + "belly", p["belly"], th=[0.8, 0.56, 0.32])
        self.belly_far = mat(n + "belly_far", p["belly"][1:], th=[0.62, 0.34])
        self.memb = mat(n + "memb", p["memb"], th=[0.72, 0.5, 0.3])
        self.memb_far = mat(n + "memb_far", p["memb"][1:], th=[0.6, 0.34])
        self.horn = mat(n + "horn", p["horn"], th=[0.84, 0.6, 0.36, 0.2][:len(p["horn"]) - 1])
        self.horn_far = mat(n + "horn_far", p["horn"][1:], th=[0.72, 0.42, 0.2][:len(p["horn"]) - 2])
        self.claw = mat(n + "claw", p["claw"], th=[0.66, 0.36])
        self.glow = mat(n + "glow", p["glow"], emissive=True, outline=None, th=[0.86, 0.68, 0.48, 0.28])
        self.glow_o = mat(n + "glow_o", p["glow"], emissive=True, th=[0.86, 0.68, 0.48, 0.28])
        self.eye = mat(n + "eye", p["eye"], emissive=True, th=[0.86, 0.6, 0.34])
        self.dark = mat(n + "dark", p["body"][2:], th=[0.6, 0.3])  # rayures, taches


PAL = {k: Pal(k) for k in TYPES}


def C3(h):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), 255)


# ------------------------------------------------------------------ géométrie
def lerp2(a, b, t):
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


def polar(c, ang, r):
    return (c[0] + math.cos(ang) * r, c[1] + math.sin(ang) * r)


def frame(origin, ang=0.0, sx=1.0, sy=None):
    """Repère local -> cadre : x vers `ang`, y à 90° (vers le bas quand ang = 0), échelle (sx, sy)."""
    sy = sx if sy is None else sy
    c, s = math.cos(ang), math.sin(ang)

    def L(x, y):
        x, y = x * sx, y * sy
        return (origin[0] + x * c - y * s, origin[1] + x * s + y * c)
    return L


def wave(pts, amp, phase, k=2.4, grow=1.0):
    """Ondule une polyligne perpendiculairement (amplitude croissante vers le bout : `grow`)."""
    out = []
    n = len(pts)
    for i, (x, y) in enumerate(pts):
        a, b = pts[max(0, i - 1)], pts[min(n - 1, i + 1)]
        tx, ty = b[0] - a[0], b[1] - a[1]
        tl = math.hypot(tx, ty) or 1.0
        s = i / max(1, n - 1)
        d = amp * (s ** grow) * math.sin(phase - k * s)
        out.append((x - ty / tl * d, y + tx / tl * d))
    return out


class Head:
    """Repère d'une tête : origine = la charnière de la mâchoire, x vers le museau, y vers le bas ;
    `JL` : le même repère pour la mâchoire inférieure, ouverte de `jaw` (0..1) autour de `hinge`."""

    def __init__(self, origin, ang, scale=1.0, jaw=0.0, hinge=(0.0, 0.0), jaw_max=0.6):
        self.o, self.a, self.s = origin, ang, scale
        self.jaw = jaw
        self.hinge = hinge
        self.ja = jaw * jaw_max

    def L(self, x, y):
        c, s = math.cos(self.a), math.sin(self.a)
        x, y = x * self.s, y * self.s
        return (self.o[0] + x * c - y * s, self.o[1] + x * s + y * c)

    def JL(self, x, y):
        hx, hy = self.hinge
        c, s = math.cos(self.ja), math.sin(self.ja)
        dx, dy = x - hx, y - hy
        return self.L(hx + dx * c - dy * s, hy + dx * s + dy * c)

    def ang(self, da=0.0):
        return self.a + da

    def r(self, v):
        return v * self.s


def gait(step, phase, stride=3.5, lift=3.0):
    """Le pied d'une patte qui marche : (dx, dy) au cycle `step` (None : posé), décalé de `phase`."""
    if step is None:
        return 0.0, 0.0
    a = step + phase
    return stride * math.cos(a), -lift * max(0.0, math.sin(a))


def flap(pts, sh, k):
    """Un battement d'aile vu de profil : les points écrasés verticalement autour de l'épaule `sh`
    (k = 1 : l'aile au repos, 0 : à l'horizontale, < 0 : rabattue sous l'épaule)."""
    kx = 0.82 + 0.18 * abs(k)
    return [(sh[0] + (x - sh[0]) * kx, sh[1] + (y - sh[1]) * k) for (x, y) in pts]


# ------------------------------------------------------------------ pièces
def spike(cv, base, ang, ln, hw, m, curve=0.35, bevel=1.1, base_i=0.58):
    """Une épine courbe (base, angle, longueur, demi-largeur)."""
    c, s = math.cos(ang), math.sin(ang)
    nx, ny = -s, c
    b0 = (base[0] + nx * hw, base[1] + ny * hw)
    b1 = (base[0] - nx * hw, base[1] - ny * hw)
    tip = (base[0] + c * ln, base[1] + s * ln)
    mid = (base[0] + c * ln * 0.55 + nx * hw * curve, base[1] + s * ln * 0.55 + ny * hw * curve)
    cv.tpoly([b0, mid, tip, b1], m, bevel=bevel, base=base_i)
    return tip


def horn(cv, base, ang, ln, w, bend, m, n=8):
    """Une longue corne courbe (coordonnées du cadre) : partie de `ang`, elle tourne de `bend` jusqu'à sa
    pointe ; effilée de `w` (demi-largeur à la base) à une pointe fine. Rend la pointe."""
    pts, radii = [base], [w]
    p, a, step = base, ang, ln / n
    for i in range(1, n + 1):
        a += bend / n
        p = (p[0] + math.cos(a) * step, p[1] + math.sin(a) * step)
        pts.append(p)
        radii.append(0.4 + (w - 0.4) * (1 - i / n) ** 0.75)
    cv.part()
    cv.tchain(pts, radii, m)
    return p


def glow_motes(cv, pts, mats, r=0.7):
    """Des étincelles dessinées sur le canevas (avant le corps : elles restent derrière lui)."""
    cv.part(line=False)
    for k, (x, y) in enumerate(pts):
        cv.tdisc((math.floor(x) + 0.5, math.floor(y) + 0.5), r, mats[k % len(mats)], flat=0.9 - 0.25 * (k % 3))


def finish(creature, cv):
    """Rend le canevas d'une créature ; `creature.fx` (posé par drakonys_sheets) dessine d'abord ses effets
    (souffle, éclat, lueurs) sur le même canevas, sans partie de coup : tout reste dessiné par le canevas."""
    fx = getattr(creature, "fx", None)
    if fx is not None:
        cv.tag = None
        fx(cv)
    return cv.render()


def local(cv, p, a=None):
    """Le point `p` du cadre (et l'angle `a`) dans le repère du canevas posé (l'inverse de `cv.T`) : un effet
    placé à la gueule de l'image se dessine ainsi sur le canevas de la créature, sans tenir compte de sa pose."""
    x, y = p[0] - cv.t_off[0], p[1] - cv.t_off[1]
    cx, cy = cv.t_c
    if cv.t_rot:
        c, s = math.cos(-cv.t_rot), math.sin(-cv.t_rot)
        dx, dy = x - cx, y - cy
        x, y = cx + dx * c - dy * s, cy + dx * s + dy * c
    q = (cx + (x - cx) / cv.t_s[0], cy + (y - cy) / cv.t_s[1])
    return q if a is None else (q, a - cv.t_rot)


def ring_points(c, r0, r1, n, seed):
    rng = np.random.default_rng(seed)
    out = []
    for _ in range(n):
        a = rng.random() * TAU
        d = r0 + (r1 - r0) * rng.random()
        out.append((c[0] + math.cos(a) * d, c[1] + math.sin(a) * d))
    return out


def crystal(cv, base, ang, ln, wd, m, glow=None, g=0.6, facet=True):
    """Cristal à facettes (prisme pointu) ; `glow` : un cœur lumineux le long de son axe."""
    c, s = math.cos(ang), math.sin(ang)
    nx, ny = -s, c

    def P(u, v):
        return (base[0] + c * u + nx * v, base[1] + s * u + ny * v)
    cv.part()
    cv.tpoly([P(0, -wd), P(ln * 0.66, -wd), P(ln, 0), P(ln * 0.66, wd), P(0, wd)], m, bevel=1.1, base=0.6)
    if facet and ln > 5:
        cv.part(line=False)
        side = -1.0 if (nx * -0.6 + ny * -0.8) >= 0 else 1.0  # la facette éclairée (vers le haut à gauche)
        cv.tline(P(1, side * wd * 0.2), P(ln * 0.66, side * wd * 0.2), m, inten=0.97, decal=True)
    if glow is not None and g > 0.05 and ln > 6:
        cv.part(line=False)
        cv.tcapsule(P(ln * 0.3, 0), P(ln * 0.72, 0), 0.5 + 0.4 * g, 0.4, glow, flat=0.3 + 0.5 * min(1.0, g),
                    decal=True)
    return P(ln, 0)


def leaf(cv, base, ang, ln, wd, m, vein=None, curl=0.0, notch=0):
    """Une feuille pointue (nervure centrale ; `notch` : dents sur les bords)."""
    c, s = math.cos(ang), math.sin(ang)
    nx, ny = -s, c

    def P(u, v):
        bend = curl * (u / ln) ** 2 * ln * 0.3
        return (base[0] + c * u + nx * (v + bend), base[1] + s * u + ny * (v + bend))
    top, bot = [], []
    n = 7
    for i in range(1, n):
        t = i / n
        w = wd * math.sin(PI * t ** 0.8) * (1.0 - 0.15 * t)
        dent = (0.8 if (notch and i % 2) else 0.0)
        top.append(P(ln * t, -w - dent))
        bot.append(P(ln * t, w + dent))
    cv.part()
    cv.tpoly([P(0, 0)] + top + [P(ln, 0)] + bot[::-1], m, bevel=1.3, base=0.6)
    if vein is not None:
        cv.part(line=False)
        cv.tline(P(0.5, 0), P(ln * 0.85, 0), vein, inten=0.3, decal=True)
    return P(ln, 0)


def flame(cv, base, ang, ln, wd, pal, ph=0.0, tongues=3, layers=4):
    """Flamme en couches (sombre dehors, blanche au cœur), léchée de `tongues` langues ; sans contour."""
    c, s = math.cos(ang), math.sin(ang)
    nx, ny = -s, c
    ramp = [(0.34, 1.0, 1.0), (0.56, 0.74, 0.82), (0.78, 0.48, 0.62), (0.98, 0.24, 0.4)][:layers]
    for li, (it, wf, lf) in enumerate(ramp):
        pts_top, pts_bot = [], []
        n = 8
        L = ln * lf
        for i in range(n + 1):
            t = i / n
            w = wd * wf * math.sin(min(1.0, (1 - t) * 1.6 + 0.12) * PI / 2) * (0.6 + 0.4 * (1 - t))
            lick = 0.9 * wf * math.sin(ph * 1.7 + i * 1.9 + li)
            pts_top.append((base[0] + c * L * t + nx * (-w - lick), base[1] + s * L * t + ny * (-w - lick)))
            pts_bot.append((base[0] + c * L * t + nx * (w - lick * 0.6), base[1] + s * L * t + ny * (w - lick * 0.6)))
        tips = []
        for k in range(tongues):
            off = (k - (tongues - 1) / 2) * wd * wf * 0.9
            tl = L * (1.08 + 0.12 * math.sin(ph * 2.1 + k * 2.3 + li)) * (1.0 if k == tongues // 2 else 0.86)
            tips.append((base[0] + c * tl + nx * off, base[1] + s * tl + ny * off))
        cv.part(line=False)
        cv.tpoly(pts_top[:-1] + tips + pts_bot[:-1][::-1], pal.glow, flat=it)


def bolt(cv, pts, wd, m, core=None):
    """Éclair en zigzag (une polyligne épaisse à angles vifs ; `core` : le trait blanc au centre)."""
    cv.part()
    for a, b in zip(pts[:-1], pts[1:]):
        cv.tcapsule(a, b, wd, wd * 0.8, m, flat=0.55)
    if core is not None:
        cv.part(line=False)
        for a, b in zip(pts[:-1], pts[1:]):
            cv.tline(a, b, core, inten=1.0, decal=True)


def tube(cv, pts, radii, m, belly=None, ventral=1, belly_from=0.45, scute=3.5, texture=None, stripes=None,
         seam=None, seed=7):
    """Un corps en chaîne (cou, queue, serpent) : la chaîne ombrée, une bande ventrale à écailles
    (`belly`, côté `ventral` = +1 à droite du sens de la chaîne, -1 à gauche), des rayures
    transversales (`stripes` = (matériau, pas, largeur)). Rend (masque, u, vn) des pixels de la chaîne."""
    P = np.array([cv.T(q) for q in pts], np.float32)
    R = np.array([cv._r(r) for r in radii], np.float32)
    cv.part()
    cv.chain([tuple(q) for q in P], list(R), m)
    mask = cv.pid == cv.cur
    seg = np.hypot(*(P[1:] - P[:-1]).T)
    cum = np.concatenate([[0.0], np.cumsum(seg)])
    total = float(cum[-1])
    ns = max(12, int(total * 1.5))
    s = np.linspace(0, total, ns)
    cx, cy, cr = np.interp(s, cum, P[:, 0]), np.interp(s, cum, P[:, 1]), np.interp(s, cum, R)
    tx, ty = np.gradient(cx), np.gradient(cy)
    tl = np.hypot(tx, ty) + 1e-6
    tx, ty = tx / tl, ty / tl
    px, py = cv.coords(mask)
    j = np.concatenate([np.argmin((px[i:i + CHUNK, None] - cx[None, :]) ** 2 + (py[i:i + CHUNK, None] - cy[None, :]) ** 2, axis=1)
                        for i in range(0, len(px), CHUNK)] or [np.zeros(0, np.int64)])
    v = (px - cx[j]) * (-ty[j]) + (py - cy[j]) * tx[j]
    vn = v / np.maximum(cr[j], 1.0) * ventral  # > 0 : côté ventral
    u = s[j]
    if texture:
        _scales(cv, mask, u, vn * float(np.median(cr)), texture, seed, seam)
    if stripes is not None:
        sm, step, w = stripes
        st = (np.mod(u + vn * 1.5, step) < w) & (vn < 0.5)
        sel = np.zeros(mask.shape, bool)
        sel[mask] = st
        it = np.zeros(mask.shape, np.float32)
        it[mask] = cv.inten[mask]
        cv.part(line=False)
        cv.put(sel, it, sm, decal=True)
    if belly is not None:
        band = vn > belly_from
        bm = np.zeros(mask.shape, bool)
        bm[mask] = band
        bi = np.zeros(mask.shape, np.float32)
        lines = np.mod(u, scute) < 1.0 if scute else np.zeros(len(u), bool)
        bi[mask] = np.clip(cv.inten[mask] + 0.1 - np.where(lines, 0.32, 0.0), 0, 1)
        cv.part(line=False)
        cv.put(bm, bi, belly, decal=True)
    return mask, u, vn


def _scales(cv, mask, u, v, size, seed=7, seam=None):
    """Écailles : des cellules de Voronoï sur une grille décalée (coordonnées u, v des pixels de `mask`),
    les joints assombris, chaque écaille un peu plus claire ou sombre, son bord haut éclairé."""
    if not len(u):
        return
    rng = np.random.default_rng(seed)
    u0, u1, v0, v1 = u.min() - size, u.max() + size, v.min() - size, v.max() + size
    pts = []
    for j, vv in enumerate(np.arange(v0, v1, size * 0.8)):
        for uu in np.arange(u0 + (j % 2) * size * 0.5, u1, size):
            pts.append((uu + rng.uniform(-0.25, 0.25) * size, vv + rng.uniform(-0.2, 0.2) * size))
    sd = np.array(pts, np.float32)
    if cv.R == 1:
        d = np.hypot(u[:, None] - sd[None, :, 0], (v[:, None] - sd[None, :, 1]) * 1.15)
        o = np.argsort(d, axis=1)[:, :2]
        r = np.arange(len(u))
        i1 = o[:, 0]
        gap = d[r, o[:, 1]] - d[r, i1]
    else:  # the ×K versions: many more samples, the two nearest seeds found in chunks
        o = np.zeros((len(u), 2), np.int64)
        gap = np.zeros(len(u))
        for a in range(0, len(u), CHUNK):
            d = np.hypot(u[a:a + CHUNK, None] - sd[None, :, 0], (v[a:a + CHUNK, None] - sd[None, :, 1]) * 1.15)
            r = np.arange(len(d))
            o[a:a + CHUNK, 0] = d.argmin(axis=1)
            d1 = d[r, o[a:a + CHUNK, 0]]
            d[r, o[a:a + CHUNK, 0]] = np.inf
            o[a:a + CHUNK, 1] = d.argmin(axis=1)
            gap[a:a + CHUNK] = d[r, o[a:a + CHUNK, 1]] - d1
        i1 = o[:, 0]
    dv = v - sd[i1, 1]
    it = cv.inten[mask]
    jitter = (np.sin(i1 * 12.9898 + seed) * 43758.5453) % 1.0 - 0.5
    it = it + 0.07 * jitter
    it = np.where((gap < 1.0) & (dv > -0.15 * size), it - 0.24, it)   # le joint sous l'écaille
    it = np.where((gap < 1.4) & (dv < -0.25 * size), it + 0.12, it)   # le bord haut, éclairé
    cv.inten[mask] = np.clip(it, 0, 1)
    if seam is not None:  # (matériau, part des joints qui luisent, intensité) : des fentes lumineuses
        sm, prob, si = seam
        i2 = o[:, 1]
        a, b = np.minimum(i1, i2), np.maximum(i1, i2)
        hp = (np.sin(a * 12.9898 + b * 78.233 + seed * 3.1) * 43758.5453) % 1.0
        hot = (gap < 0.9) & (hp > 1.0 - prob)
        sel = np.zeros(mask.shape, bool)
        sel[mask] = hot
        cv.part(line=False)
        cv.put(sel, si, sm, decal=True)


def blob(cv, ells, m, texture=None, origin=(0.0, 0.0), seed=7, seam=None):
    """Un torse : l'union de quelques ellipses (centre, rx, ry, angle) en une pièce ; `texture` :
    la taille des écailles. Rend le masque."""
    cv.part()
    for (c, rx, ry, a) in ells:
        cv.tellipse(c, rx, ry, m, ang=a)
    mask = cv.pid == cv.cur
    if texture:
        px, py = cv.coords(mask)
        _scales(cv, mask, px - origin[0], py - origin[1], texture, seed, seam)
    return mask


def belly_patch(cv, mask, centre, rx, ry, ang, m, scute=3.0, scute_ang=None):
    """La partie claire du ventre sur un torse : l'intérieur d'une ellipse, rayé de plaques."""
    px, py = cv.grid()
    c0 = cv.T(centre)
    a = ang + cv.t_rot
    ca, sa = math.cos(a), math.sin(a)
    dx, dy = px - c0[0], py - c0[1]
    uu = (dx * ca + dy * sa) / cv._r(rx)
    vv = (-dx * sa + dy * ca) / cv._r(ry)
    sel = mask & (uu * uu + vv * vv <= 1.0)
    sa2 = a if scute_ang is None else scute_ang
    t = dx * math.cos(sa2) + dy * math.sin(sa2)
    lines = np.mod(t, scute) < 1.0 if scute else np.zeros(sel.shape, bool)
    it = np.clip(cv.inten + 0.08 - np.where(lines, 0.3, 0.0), 0, 1)
    cv.part(line=False)
    cv.put(sel, it, m, decal=True)
    return sel


def limb(cv, pts, radii, m, texture=None, seam=None):
    """Un membre (cuisse, jambe, bras) : une chaîne effilée, une pièce par segment (contours intérieurs) ;
    `texture` : la taille des écailles."""
    for i in range(len(pts) - 1):
        cv.part()
        cv.tcapsule(pts[i], pts[i + 1], radii[i], radii[i + 1], m)
        if texture:
            mask = cv.pid == cv.cur
            _scales(cv, mask, *cv.coords(mask), texture, 13 + i, seam)


def foot(cv, ankle, ang, m, claw, toes=3, ln=4.0, r=1.6, spread=0.5, curl=0.4, claw_ln=2.6):
    """Un pied ou une main : `toes` doigts en éventail vers `ang`, chacun terminé d'une griffe."""
    cv.part()
    cv.tdisc(ankle, r * 1.6, m)
    tips = []
    for k in range(toes):
        a = ang + (k - (toes - 1) / 2) * spread
        j1 = polar(ankle, a, ln)
        a2 = a + curl
        j2 = polar(j1, a2, claw_ln)
        cv.part()
        cv.tcapsule(ankle, j1, r, r * 0.85, m)
        cv.part()
        cv.tcapsule(j1, j2, r * 0.75, 0.3, claw)
        tips.append(j2)
    return tips


def wing(cv, sh, elbow, wrist, tips, root, memb, bone, claw=None, bone_r=(3.0, 2.4, 1.8), finger_r=(1.6, 0.6),
         scallop=0.18, veins=None, vein_i=0.3, edge=None):
    """Aile de dragon (coordonnées du cadre) : la membrane festonnée entre les doigts, de l'épaule
    `sh` au flanc `root`, ombrée en dégradé ; l'avant-bras et les doigts par-dessus. `edge` : une
    fonction (a, b) -> points intermédiaires du bord de fuite entre deux doigts (sinon un feston).
    Rend le masque de la membrane."""
    pts = [sh, elbow, wrist]
    for j, t in enumerate(tips):
        pts.append(t)
        if j < len(tips) - 1:
            nxt = tips[j + 1]
            if edge is not None:
                pts.extend(edge(t, nxt))
            else:
                m = lerp2(t, nxt, 0.5)
                pts.append(lerp2(m, wrist, scallop))
    last = tips[-1]
    if edge is not None:
        pts.extend(edge(last, root))
    else:
        mid = lerp2(last, root, 0.5)
        pts.append(lerp2(mid, wrist, scallop * 0.8))
    pts.append(root)
    P = [cv.T(q) for q in pts]
    mask = cv.poly_mask(P)
    xs = [q[0] for q in P]
    ys = [q[1] for q in P]
    gx = (cv.px - min(xs)) / max(1.0, max(xs) - min(xs))
    gy = (cv.py - min(ys)) / max(1.0, max(ys) - min(ys))
    inten = 0.74 - 0.32 * (0.35 * gx + 0.65 * gy)
    cv.part()
    cv.put(mask, inten, memb)
    if veins is not None:
        cv.part(line=False)
        for j in range(len(tips) - 1):
            a = lerp2(wrist, tips[j], 0.4)
            b = lerp2(lerp2(tips[j], tips[j + 1], 0.5), wrist, 0.3)
            cv.tline(a, b, veins, inten=vein_i, decal=True)
    cv.part()
    cv.tchain([sh, elbow, wrist], list(bone_r), bone)
    for t in tips:
        cv.part()
        cv.tchain([wrist, lerp2(wrist, t, 0.5), t], [finger_r[0], (finger_r[0] + finger_r[1]) / 2, finger_r[1]], bone)
    if claw is not None:
        cv.part()
        d = math.atan2(wrist[1] - elbow[1], wrist[0] - elbow[0])
        cv.tcapsule(wrist, polar(wrist, d - 0.6, 3.5 * bone_r[2] / 1.8), bone_r[2] * 0.7, 0.4, claw)
    return mask


def fin(cv, base0, base1, tips, memb, ray, ray_r=0.9, scallop=0.25):
    """Nageoire : une membrane de `base0` à `base1` tendue sur des rayons (`tips`, de base0 vers base1)."""
    n = len(tips)
    pts = [base0]
    roots = [lerp2(base0, base1, (k + 0.5) / n) for k in range(n)]
    for k, t in enumerate(tips):
        pts.append(t)
        if k < n - 1:
            m = lerp2(t, tips[k + 1], 0.5)
            r = lerp2(roots[k], roots[k + 1], 0.5)
            pts.append(lerp2(m, r, scallop))
    pts.append(base1)
    P = [cv.T(q) for q in pts]
    mask = cv.poly_mask(P)
    xs = [q[0] for q in P]
    ys = [q[1] for q in P]
    gx = (cv.px - min(xs)) / max(1.0, max(xs) - min(xs))
    gy = (cv.py - min(ys)) / max(1.0, max(ys) - min(ys))
    cv.part()
    cv.put(mask, 0.72 - 0.3 * (0.4 * gx + 0.6 * gy), memb)
    cv.part(line=False)
    for r, t in zip(roots, tips):
        cv.tline(r, lerp2(r, t, 0.92), ray, inten=0.3, decal=True)
    return mask


def eye(cv, c, r, m, ang=0.0, slit=None, fierce=0.0):
    """Œil d'ennemi (lumineux, en amande, paupière basse si `fierce`) ; `slit` : la pupille en fente."""
    cv.part(line=False)
    cv.tellipse(c, r * 1.4, r, m, ang=ang, flat=0.45)
    cv.tellipse(c, r * 0.95, r * 0.6, m, ang=ang, flat=0.72)
    cv.tdisc((c[0] - r * 0.3, c[1] - r * 0.25), max(0.5, r * 0.4), m, flat=0.95)
    if slit is not None:
        cv.tcapsule((c[0] + r * 0.25, c[1] - r * 0.7), (c[0] + r * 0.25, c[1] + r * 0.7), 0.45, 0.45, slit, flat=0.3)
    if fierce > 0:  # la paupière : un trait sombre en biais au-dessus
        a0 = (c[0] - r * 1.6, c[1] - r * (1.0 + 0.3 * fierce))
        a1 = (c[0] + r * 1.5, c[1] - r * (0.3 - 0.4 * fierce))
        cv.tline(a0, a1, SOCKET, inten=0.3, decal=True)


def kind_eye(cv, c, r, look=(0.5, 0.1)):
    """Œil de monture (bienveillant) : blanc rond, grosse pupille, un reflet."""
    cv.part()
    cv.tdisc(c, r, EYE_W, flat=0.75)
    cv.part(line=False)
    pc = (c[0] + look[0] * r * 0.35, c[1] + look[1] * r * 0.35)
    cv.tdisc(pc, r * 0.62, PUPIL, flat=0.4, decal=True)
    cv.tpx((pc[0] - r * 0.35, pc[1] - r * 0.45), GLINT, inten=1.0, decal=True)


def teeth(cv, H, xs, y, ln, down=True, jaw=False, w=0.9):
    """Une rangée de crocs (repère de tête `H`) : pointes vers le bas (mâchoire du haut) ou le haut."""
    f = H.JL if jaw else H.L
    cv.part(line=1)
    for x in xs:
        sgn = 1.0 if down else -1.0
        cv.tpoly([f(x - w, y), f(x + w, y), f(x + 0.2, y + sgn * ln)], TOOTH, flat=0.85)


# ------------------------------------------------------------------ effets (pixels posés sur l'image)
def motes(img, pts, cols):
    """Des étincelles d'un pixel aux points donnés (seulement sur le vide)."""
    h, w = img.shape[:2]
    for k, (x, y) in enumerate(pts):
        x, y = int(x), int(y)
        if 0 <= x < w and 0 <= y < h and img[y, x, 3] == 0:
            img[y, x] = cols[k % len(cols)]
    return img


def ring_motes(img, c, r0, r1, n, cols, seed):
    rng = np.random.default_rng(seed)
    pts = []
    for _ in range(n):
        a = rng.random() * TAU
        d = r0 + (r1 - r0) * rng.random()
        pts.append((c[0] + math.cos(a) * d, c[1] + math.sin(a) * d))
    return motes(img, pts, cols)


# ------------------------------------------------------------------ planches de présentation
def trim(img, margin=1):
    a = img[:, :, 3] > 0
    if not a.any():
        return img
    ys, xs = np.nonzero(a)
    y0, y1 = max(0, ys.min() - margin), min(img.shape[0], ys.max() + 1 + margin)
    x0, x1 = max(0, xs.min() - margin), min(img.shape[1], xs.max() + 1 + margin)
    return img[y0:y1, x0:x1]


BG = (38, 40, 48, 255)


def plate(rows, scale=4, gap=14, pad=12, bg=BG):
    """Planche : `rows` = listes d'images (taille de jeu) ; chacune est rognée à son dessin, agrandie
    ×`scale` au plus proche voisin, posée sur la ligne du bas de sa rangée, bien espacée. Sans texte."""
    from PIL import Image
    tiles = [[np.repeat(np.repeat(trim(im), scale, 0), scale, 1) for im in row] for row in rows]
    gp, pd = gap * scale // 2, pad * scale // 2
    W = max(sum(t.shape[1] for t in row) + gp * (len(row) - 1) for row in tiles) + 2 * pd
    H = sum(max(t.shape[0] for t in row) for row in tiles) + gp * (len(tiles) - 1) + 2 * pd
    out = Image.new("RGBA", (W, H), bg)
    y = pd
    for row in tiles:
        rh = max(t.shape[0] for t in row)
        rw = sum(t.shape[1] for t in row) + gp * (len(row) - 1)
        x = (W - rw) // 2
        for t in row:
            out.alpha_composite(Image.fromarray(t, "RGBA"), (x, y + rh - t.shape[0]))
            x += t.shape[1] + gp
        y += rh + gp
    return out
