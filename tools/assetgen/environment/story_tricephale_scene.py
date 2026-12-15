"""The Tricéphale's story as six animated shots (« L'Œuf aux trois cœurs », version 2, 2.155).

Like the other giga bosses' stories (story_stage.py): layers of scenery drawn as animated sheets
(LAYERS: the night, the gorge's walls with their breathing crystals, the mountain in two halves, the
arena of the echoes), sprites playing their clips frame by frame (characters/story_tricephale_sprites.py:
the egg, its shell, its heads alone, the grown Tricéphale; the five dragons and the dragonets are the
game's own sheets), glows and live particles moved by keyframes, a camera, shakes and flashes.  It
writes the scenes into data/stories/tricephale.json (the lines kept as written) and each shot's still.

  1. fall      the egg with three hearts falls like a comet into the darkest gorge; nobody dares near it
  2. echoes    the five dragons come one by one (ember, frost, storm, bramble, abyss), each leaves its echo
  3. hatch     the egg cracks and bursts: three heads, snapping at each other
  4. together  centuries later, the three heads strike together and the mountain splits
  5. arena     it gathers the five violet echoes in its arena
  6. waiting   it waits in the dark, its three throats lighting up one by one

Deterministic (fixed seeds)."""
import math

import numpy as np

import story_stage as S
from story_scenery import Fine, _shade_mask, clouds, dots, fine_pts, floor, front_rocks, grid, lit_edge, mist, peaks, rgb, sky, starfield
from story_stage import K, glow, particles, shade

L = S.Kit("tricephale")
TAU = 2 * math.pi

VIOLET, PINK, GREEN = "#b583ff", "#ff5a8e", "#9dff3a"  # its three heads: crowned, central, serpent
ECHO = "#a894ff"                                       # the echoes' tint (data/enemies/echo_*.json)
NIGHT = ["#04020a", "#080512", "#0e081c", "#160c28", "#201234", "#2c1a40", "#3a224c"]
DUSK = ["#160a26", "#2e1238", "#561a48", "#8a2a52", "#c44a58", "#ee7a5e", "#ffb878"]
DRAGONS = [("braise", "#ff7a2a"), ("givre", "#7ff6ff"), ("orage", "#ffe27c"), ("ronce", "#ff8cd0"), ("abysse", "#6cf6e4")]
E = (480.0, 432.0)  # the egg's foot, on the floor of the gorge


# =================================================================== layers
def walls(w, h, seed, k, n, gap0, gap1, body, rim, deep, lights=0, light_cols=(VIOLET, PINK, GREEN)):
    """The two walls of a gorge (gap0 / gap1: half its width at the bottom / the top), ledged and
    layered, lit on their inner side; crystals breathing near their edges."""
    rng = np.random.default_rng(seed)
    yy, xx = grid(h, w)
    ys = np.arange(h, dtype=np.float32)
    ph = rng.uniform(0, TAU, 6)

    def sides(ys, flipped):
        g = gap1 + (gap0 - gap1) * ys / (h - 1)
        ledge = (np.floor(ys / 23 + ph[0]) % 2) * 6
        xl = w / 2 - g - (9 * np.sin(ys * 0.045 + ph[1]) + 5 * np.sin(ys * 0.13 + ph[2]) + 3 * np.sin(ys * 0.41 + ph[3])) - ledge
        xr = w / 2 + g + (9 * np.sin(ys * 0.05 + ph[4]) + 5 * np.sin(ys * 0.12 + ph[5]) + 3 * np.sin(ys * 0.37 + ph[0])) + flipped(ledge)
        return xl, xr
    xl, xr = sides(ys, lambda le: le[::-1])
    m1 = (np.mgrid[0:h, 0:w][1] < xl[:, None]) | (np.mgrid[0:h, 0:w][1] > xr[:, None])
    if Fine.R != 1:  # the ×K versions: the same walls on the rows of the samples (the ledges mirrored the same way)
        yf = yy[:, 0]
        xl, xr = sides(yf, lambda le: (np.floor((h - 1 - yf) / 23 + ph[0]) % 2) * 6)
    left, right = xx < xl[:, None], xx > xr[:, None]
    out = _shade_mask(left, body, rim, deep, light_dx=1)
    o2 = _shade_mask(right, body, rim, deep, light_dx=-1)
    out[right] = o2[right]
    m = left | right
    strata = 0.5 + 0.5 * np.sin(yy * 0.5 + 3 * np.sin(xx * 0.02 + ph[2]))
    if Fine.R == 1:
        dark = (strata > 0.86) & m & ((xx.astype(int) + yy.astype(int)) % 2 == 0)
        out[dark, :3] = (out[dark, :3] * 0.65).astype(np.uint8)
    else:  # the dithered strata as a steady shade
        dark = (strata > 0.86) & m
        out[dark, :3] = (out[dark, :3] * 0.8).astype(np.uint8)
    a = TAU * k / n
    cs = [rgb(c) for c in light_cols]
    xl1, xr1 = sides(ys, lambda le: le[::-1])
    for i in range(lights):  # a crystal near the inner edge, its light coming and going
        y = int(rng.uniform(h * 0.1, h * 0.95))
        side = i % 2
        x = int(xl1[y] - rng.uniform(2, 14)) if side == 0 else int(xr1[y] + rng.uniform(2, 14))
        lit = 0.5 + 0.5 * math.sin(a * (1 + i % 2) + rng.uniform(0, TAU))
        c = cs[i % len(cs)] * (0.35 + 0.65 * lit)
        for dy in range(-1, 2):
            for dx in range(0, 2):
                if 0 <= y + dy < h and 0 <= x + dx < w and m1[y + dy, x + dx] and (dy == 0 or lit > 0.5):
                    col = np.clip(c + (60 if dy == 0 and lit > 0.8 else 0), 0, 255).astype(np.uint8)
                    if Fine.R != 1:
                        dots(out, [(x + dx, y + dy)], col, 0.62, within=m)
                    else:
                        out[y + dy, x + dx, :3] = col
    return out


SPLIT_SEED = 157


def mountain(w, h, seed, k, n, side, body, rim, deep, glint):
    """One half (0 left, 1 right) of the mountain the three heads split: one peak and its shoulders,
    cut along a jagged line; glints of the setting sun running along its ridges."""
    rng = np.random.default_rng(seed)
    yy, xx = grid(h, w)
    xs = np.arange(w, dtype=np.float32) if Fine.R == 1 else xx[0]
    base, cx = h - 2, w * 0.5
    top = base - (h - 14) * np.clip(1 - np.abs(xs - cx) / (w * 0.5), 0, 1) ** 1.2
    sh = base - (h - 14) * 0.62 * np.clip(1 - np.abs(xs - cx + 62) / 70, 0, 1)
    sh2 = base - (h - 14) * 0.5 * np.clip(1 - np.abs(xs - cx - 70) / 60, 0, 1)
    top = np.minimum(np.minimum(top, sh), sh2) + 4 * np.sin(xs * 0.21 + 1.0) + 3 * np.sin(xs * 0.53) + 2 * np.sin(xs * 1.3)
    mask = yy >= top[None, :]
    ys = np.arange(h, dtype=np.float32)
    zig = np.cumsum(np.random.default_rng(SPLIT_SEED).uniform(-1.2, 1.2, h)) * 0.6
    if Fine.R == 1:
        cut = cx + 3 + 4 * np.sin(ys * 0.11) + zig - zig.mean()
    else:  # the same jagged line, between the rows of the game's sheet
        yf = yy[:, 0]
        cut = cx + 3 + 4 * np.sin(yf * 0.11) + np.interp(yf, ys, zig) - zig.mean()
    half = mask & ((xx < cut[:, None]) if side == 0 else (xx >= cut[:, None]))
    out = _shade_mask(mask, body, rim, deep, light_dx=-1)  # shaded whole: no seam shows before it splits
    out[~half] = 0
    strata = 0.5 + 0.5 * np.sin(yy * 0.6 - xx * 0.25 + 2 * np.sin(xx * 0.05))
    if Fine.R == 1:
        dark = (strata > 0.84) & half & ((xx.astype(int) + yy.astype(int)) % 2 == 0)
        out[dark, :3] = (out[dark, :3] * 0.7).astype(np.uint8)
    else:
        dark = (strata > 0.84) & half
        out[dark, :3] = (out[dark, :3] * 0.85).astype(np.uint8)
    edge = half & (~np.roll(mask, 1, axis=0) if Fine.R == 1 else lit_edge(mask, side=False))
    ys2, xs2 = np.nonzero(edge)
    if Fine.R == 1:
        sel = ((xs2 * 0.37 + ys2 * 0.11 + k * w / (n * 3.0)) % (w / 3.0)) < 3.0
    else:
        sel = ((((xs2 + 0.5) / Fine.R - 0.5) * 0.37 + ((ys2 + 0.5) / Fine.R - 0.5) * 0.11 + k * w / (n * 3.0)) % (w / 3.0)) < 3.0
    out[ys2[sel], xs2[sel], :3] = rgb(glint)
    return out


def arena(w, h, seed, k, n, base, body, rim, deep, rune=ECHO):
    """The Arena of the Echoes: tiers of stone curving round, broken pillars with runes breathing."""
    from PIL import Image, ImageDraw
    rng = np.random.default_rng(seed)
    yy, xx = grid(h, w)
    xs = np.arange(w, dtype=np.float32) if Fine.R == 1 else xx[0]
    mask = np.zeros(yy.shape, bool)
    P = (lambda pts: pts) if Fine.R == 1 else fine_pts
    for j in range(4):  # the tiers, rising at the sides (the ring seen from inside)
        edge = base - 16 - 12 * j - 14 * ((xs - w / 2) / (w / 2)) ** 2 + (np.floor(xs / 9) % 2) * 1
        mask |= yy >= edge[None, :]
    im = Image.fromarray((mask * 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    pillars = []
    x = rng.uniform(10, 40)
    while x < w - 10:
        pw = rng.uniform(12, 18)
        ph_ = rng.uniform(60, 120) * (0.8 + 0.4 * abs(x - w / 2) / (w / 2))
        y0 = base - ph_
        brk = [(x + pw * u, y0 + rng.uniform(-8, 8)) for u in np.linspace(0, 1, 4)]
        d.polygon(P([(x, base)] + brk + [(x + pw, base)]), fill=255)
        d.rectangle(P([(x - 3, y0 + 18), (x + pw + 3, y0 + 22)]) if Fine.R != 1 else [x - 3, y0 + 18, x + pw + 3, y0 + 22],
                    fill=255)  # a ring of stone round it
        pillars.append((x, y0, pw))
        x += pw + rng.uniform(40, 70)
    mask = np.array(im) > 0
    out = _shade_mask(mask, body, rim, deep)
    a = TAU * k / n
    rc = rgb(rune)
    for i, (x, y0, pw) in enumerate(pillars):  # its runes: short glyphs, glowing in turn
        lit = 0.5 + 0.5 * math.sin(a + i * 1.7)
        for j in range(3):
            gx, gy = int(x + pw / 2), int(y0 + 32 + j * 14)
            for q in range(5):
                px, py = gx + (q % 2) * (1 if j % 2 else -1), gy + q
                if Fine.R != 1:
                    dots(out, [(px, py)], np.clip(rc * (0.35 + 0.75 * lit), 0, 255), 0.6, within=mask)
                elif 0 <= py < h and 0 <= px < w and mask[py, px]:
                    out[py, px, :3] = np.clip(rc * (0.35 + 0.75 * lit), 0, 255).astype(np.uint8)
    return out


LAYERS = {
    "ciel_nuit": (560, 300, 6, 3, lambda k, n: sky(560, 300, NIGHT, 1551, k, n)),
    "ciel_soir": (560, 300, 6, 3, lambda k, n: sky(560, 300, DUSK, 1552, k, n)),
    "etoiles": (560, 210, 6, 4, lambda k, n: starfield(560, 210, 420, 1553, k, n, ("#ffffff", "#f0e8ff", "#d8c0ff", "#9a80c8", "#5a4a80"))),
    "nuages": (640, 80, 4, 3, lambda k, n: clouds(640, 80, 1554, k, n, body="#1e1030", lit="#7a4aa8", alpha=160)),
    "nuages_soir": (640, 80, 4, 3, lambda k, n: clouds(640, 80, 1555, k, n, body="#3a1840", lit="#ff8a6a", alpha=180)),
    "gorge_loin": (640, 290, 4, 4, lambda k, n: walls(640, 290, 1556, k, n, 70, 140, "#120c1e", "#3a2860", "#06040a", lights=10)),
    "gorge": (700, 300, 4, 4, lambda k, n: walls(700, 300, 1557, k, n, 120, 200, "#1c1430", "#6a4aa0", "#08050e", lights=18)),
    "pics_loin": (720, 130, 4, 4, lambda k, n: peaks(720, 130, 1558, k, n, 12, 40, 100, 126, "#1c1030", "#5a3a7a", "#0a0614",
                                                     lean=0.15, wfac=(0.2, 0.34), lights=10, light_cols=(VIOLET, "#7a5aa8", "#3a2a58"))),
    "montagne_g": (260, 200, 4, 4, lambda k, n: mountain(260, 200, 1559, k, n, 0, "#26182e", "#c86a6a", "#0c0610", "#ffb878")),
    "montagne_d": (260, 200, 4, 4, lambda k, n: mountain(260, 200, 1559, k, n, 1, "#26182e", "#c86a6a", "#0c0610", "#ffb878")),
    "arene": (800, 170, 4, 4, lambda k, n: arena(800, 170, 1560, k, n, 168, "#1e1630", "#6a5aa0", "#0a0812")),
    "brume": (640, 48, 4, 3, lambda k, n: mist(640, 48, 1561, k, n, col="#8a6ac0", amount=0.45)),
    "sol": (760, 110, 4, 5, lambda k, n: floor(760, 110, 1562, k, n, 14, "#1a1426", "#6a4a9a", "#0a0610", rough=3.0, rocks=14,
                                               specks=70, speck_cols=("#ffffff", "#c8a8ff", "#5a4a7a"))),
    "avant": (900, 120, 4, 4, lambda k, n: front_rocks(900, 120, 1563, k, n, "#06040a", "#2a1a40", "#020104", spark=VIOLET)),
}


def _sp():
    S.chars_path()
    import story_tricephale_sprites as SP
    return SP


def _sprites():
    return _sp().sheets()


# =================================================================== pieces of scenery
def night_sky(seed, stars=0.9, tint=None, dusk=False):
    els = [L.layer("ciel", "ciel_soir" if dusk else "ciel_nuit", 0.03, (-80, -30), tint=tint),
           L.layer("etoiles", "etoiles", 0.08, (-80, -20), drift=(3, 0), repeat=True, alpha=stars, tint=tint)]
    els += L.twinkles(seed, 6 if not dusk else 3, (40, 10, 880, 200))
    els.append(L.layer("nuages", "nuages_soir" if dusk else "nuages", 0.12, (-200, 90), drift=(-7, 0), repeat=True,
                       alpha=0.7, offset=0.3, tint=tint))
    return els


def gorge(seed, tint=None):
    """The darkest gorge of Drakonys: the night between its walls, far and near, mist, its floor."""
    els = night_sky(seed, tint=tint)
    els += [L.layer("gorge_loin", "gorge_loin", 0.3, (-160, -50), tint=tint),
            L.layer("brume", "brume", 0.42, (-160, 330), drift=(10, 0), repeat=True, alpha=0.7, tint=tint),
            L.layer("gorge", "gorge", 0.6, (-220, -70), offset=0.25, tint=tint),
            L.layer("sol", "sol", 1.0, (-280, 400), tint=tint)]
    return els


def arena_set(seed, tint=None):
    els = night_sky(seed, tint=tint)
    els += [L.layer("pics_loin", "pics_loin", 0.25, (-240, 150), tint=tint),
            L.layer("arene", "arene", 0.5, (-320, 150), offset=0.2, tint=tint),
            L.layer("brume", "brume", 0.62, (-160, 360), drift=(10, 0), repeat=True, alpha=0.6, tint=tint),
            L.layer("sol", "sol", 1.0, (-280, 400), tint=tint)]
    return els


def front(tint=None):
    return [L.layer("avant", "avant", 1.35, (-420, 316), tint=tint)]


def hidden_until(t, **first):
    """Keys of an element that pops in at t: alpha 0 before (its first values in `first`)."""
    return [K(0, alpha=0.0, **first), K(max(0.0, t - 0.01), alpha=0.0, ease="step"), K(t, alpha=1.0, ease="step")]


def maw(pos, scale, head, clip="idle", frame=0, flip=False):
    """Where a maw of the grown Tricéphale is on the stage (its sprite at `pos`, `scale`)."""
    SP = _sp()
    mx, my = SP.adult_mouths(clip, frame)[head]
    dx = (mx - SP.ADULT_PIVOT[0]) * S.PIX * scale
    return (pos[0] - dx if flip else pos[0] + dx, pos[1] + (my - SP.ADULT_PIVOT[1]) * S.PIX * scale)


def hearts(center, scale, keys_alpha, radius=40):
    """The three hearts glowing through the egg's shell."""
    SP = _sp()
    out = []
    for j, (col, (hx, hy)) in enumerate(SP.HEART):
        p = (center[0] + hx * S.PIX * scale, center[1] + hy * S.PIX * scale)
        ks = [dict(k) for k in keys_alpha]
        ks[0]["pos"] = [round(p[0], 1), round(p[1], 1)]
        out.append(glow(f"coeur{j + 1}", col, radius * scale, ks, pulse=(0.5, 1.0, j / 3.0)))
    return out


def egg_center(foot, scale):
    return (foot[0], foot[1] - (48 - 29) * S.PIX * scale)


# =================================================================== the six shots
def shot_fall(D):
    """Une nuit, un œuf aux trois cœurs tomba au fond de la gorge la plus noire de Drakonys. Nul n'osa l'approcher."""
    SP = _sp()
    t0, ti = 0.3, 2.6
    u = (math.cos(SP.FALL), math.sin(SP.FALL))
    start = (E[0] + 580 * u[0], E[1] + 580 * u[1])
    c0, c1 = egg_center(start, 1.0), egg_center(E, 1.0)

    def path(a, b, **last):
        return [K(0, pos=a), K(t0, pos=a), K(ti, pos=b, ease="linear", **last)]
    els = gorge(1601)
    els += [glow("comete", "#e0b0ff", 130, path(c0, c1) + [K(ti + 0.3, alpha=0.0, ease="out")], pulse=(0.3, 0.3)),
            L.sprite("traine", "traine", [dict(path(c0, c1)[0], clip="burn", scale=1.7)] + path(c0, c1)[1:] +
                     [K(ti + 0.25, alpha=0.0, ease="out")], blend="add"),
            L.sprite("oeuf_chute", "oeuf", [dict(path(start, E)[0], clip="fall")] + path(start, E)[1:] + [K(ti + 0.02, alpha=0.0, ease="step")])]
    # the impact: a crater of light, stones flung, then the egg beating in the dark
    els += [glow("impact", "#c8a0ff", 280, [K(0, pos=(E[0], E[1] - 20), alpha=0.0), K(ti, alpha=0.0), K(ti + 0.08, alpha=0.9, ease="out"),
                                            K(ti + 1.6, alpha=0.3), K(D, alpha=0.25)], pulse=(0.3, 2.2))]
    rng = np.random.default_rng(1602)
    for i in range(7):
        dx = rng.uniform(70, 200) * (1 if i % 2 else -1)
        hh = rng.uniform(60, 150)
        els.append(L.sprite(f"pierre{i + 1}", "grain", [K(0, pos=E, alpha=0.0, clip="spin", scale=round(rng.uniform(1.0, 1.6), 2)),
                                                      K(ti - 0.01, alpha=0.0, ease="step"), K(ti, alpha=1.0, ease="step"),
                                                      K(ti + 0.35, pos=(E[0] + dx * 0.6, E[1] - hh), ease="out"),
                                                      K(ti + 0.8, pos=(E[0] + dx, E[1] + 4), ease="in")], tint="#8a7aa8"))
    els += hearts(c1, 1.0, [K(0, alpha=0.0), K(ti, alpha=0.0), K(ti + 0.4, alpha=0.6, ease="out")])
    els.append(L.sprite("oeuf", "oeuf", hidden_until(ti, pos=E, clip="pulse"), shadow=shade(64, alpha=0.5)))
    # two dragonets come to look… and flee when it beats
    for i, (kind, x, ta, tf) in enumerate((("givre", 700, 3.6, 5.6), ("ronce", 800, 4.0, 5.75))):
        els.append(L.sprite(f"dragonnet{i + 1}", f"animations/dragonnet_{kind}.json",
                            [K(0, pos=(1080, E[1]), clip="move", flip=True, scale=1.4), K(ta, pos=(1080, E[1])),
                             K(ta + 1.3, pos=(x, E[1]), clip="idle", ease="out"), K(tf, pos=(x, E[1]), clip="move", flip=False),
                             K(min(D, tf + 1.2), pos=(1100, E[1]), ease="in")], shadow=shade(40, alpha=0.4)))
    els += [particles("ciel_vif", "stars", "#e8d8ff", (0, 0, 960, 220), [K(0, alpha=0.5)], depth=0.1),
            particles("poussiere", "dust", "#a890c8", (280, 340, 400, 110), [K(0, alpha=0.0), K(ti, alpha=0.0), K(ti + 0.1, alpha=1.0),
                                                                           K(D, alpha=0.4)]),
            particles("etincelles", "sparks", VIOLET, (400, 320, 160, 110), [K(0, alpha=0.0), K(ti, alpha=0.0), K(ti + 0.3, alpha=0.6)])]
    els += front()
    cam = [K(0, pos=(560, 240), zoom=1.04), K(ti, pos=(500, 320), zoom=1.22), K(D, pos=(480, 350), zoom=1.5)]
    shake = [{"from": ti, "to": ti + 0.7, "amount": 7.0}]
    flash = [{"t": ti, "in": 0.05, "out": 0.6, "color": "#e8c8ff", "alpha": 0.6}]
    return dict(backdrop="#04020a", camera=cam, elements=els, shake=shake, flash=flash, still=2.4)


def shot_echoes(D):
    """Les cinq dragons vinrent tour à tour : braise, givre, orage, ronce et abysse. Chacun y laissa son écho."""
    els = gorge(1611)
    c = egg_center(E, 1.0)
    els += [glow("oeuf_lueur", "#a070ff", 160, [K(0, pos=c, alpha=0.4)], pulse=(0.4, 1.0))]
    els += hearts(c, 1.0, [K(0, alpha=0.6)])
    els.append(L.sprite("oeuf", "oeuf", [K(0, pos=E, clip="pulse")], shadow=shade(64, alpha=0.5)))
    stations = [(270, 434), (700, 434), (350, 438), (620, 438), (190, 440)]
    ghosts = [(250, 330), (720, 322), (360, 250), (610, 244), (480, 186)]
    for i, ((kind, col), st, gp) in enumerate(zip(DRAGONS, stations, ghosts)):
        t0 = 0.2 + 1.35 * i
        ta, tl = t0 + 0.9, t0 + 1.6
        right = st[0] > E[0]
        enter = (1120 if right else -160, st[1])
        anim = f"animations/dragon_{kind}.json"
        els.append(L.sprite(kind, anim, [K(0, pos=enter, clip="move", flip=right, scale=0.55), K(t0, pos=enter),
                                         K(ta, pos=st, clip="summon", ease="out"), K(tl, pos=st, clip="move", flip=not right),
                                         K(min(D, tl + 0.9), pos=enter, ease="in")], shadow=shade(110, alpha=0.45)))
        te = ta + 0.25
        mouth = (st[0] + (-66 if right else 66), st[1] - 100)
        els.append(glow(f"souffle_{kind}", col, 90, [K(0, pos=mouth, alpha=0.0), K(ta, alpha=0.0), K(ta + 0.15, alpha=0.9, ease="out"),
                                                    K(min(D, ta + 0.9), alpha=0.0)]))
        els.append(glow(f"echo_lueur_{kind}", ECHO, 80, [K(0, pos=(st[0], st[1] - 60), alpha=0.0), K(te, alpha=0.0),
                                                        K(te + 0.2, alpha=0.8, ease="out"), K(min(D, te + 0.9), pos=(gp[0], gp[1] - 50), alpha=0.4)],
                        pulse=(0.35, 1.4, 0.2 * i)))
        els.append(L.sprite(f"echo_{kind}", anim, [K(0, pos=st, alpha=0.0, clip="idle", flip=right, scale=0.55, offset=0.2 * i),
                                                   K(te - 0.01, alpha=0.0, ease="step"), K(te, alpha=0.25, ease="step"),
                                                   K(min(D, te + 0.9), pos=gp, alpha=0.6, scale=0.45, ease="out")],
                            blend="add", tint=ECHO, pulse=(0.35, 1.6, 0.2 * i)))
    els += [particles("echos_vifs", "sparks", ECHO, (140, 140, 680, 260), [K(0, alpha=0.3), K(D, alpha=0.8)]),
            particles("poussiere", "dust", "#8a7aa8", (0, 380, 960, 80), [K(0, alpha=0.5)])]
    els += front()
    cam = [K(0, pos=(480, 330), zoom=1.22), K(D, pos=(480, 296), zoom=1.06)]
    return dict(backdrop="#04020a", camera=cam, elements=els, still=6.7)


def shot_hatch(D):
    """L'œuf éclata : il en sortit un dragon à trois têtes, qui se disputaient tout, la proie comme le ciel."""
    th = 2.9
    sc = 1.5
    c = egg_center(E, sc)
    els = gorge(1621)
    els += [glow("fentes", "#f0d8ff", 130, [K(0, pos=c, alpha=0.0), K(0.8, alpha=0.0), K(th - 0.1, alpha=0.7, ease="in"), K(th + 0.6, alpha=0.0)],
                 pulse=(0.5, 0.25)),
            glow("eclosion", "#d0a8ff", 320, [K(0, pos=c, alpha=0.0), K(th, alpha=0.0), K(th + 0.06, alpha=0.7, ease="out"), K(th + 1.6, alpha=0.3),
                                              K(D, alpha=0.25)], pulse=(0.25, 1.8))]
    els += hearts(c, sc, [K(0, alpha=0.6), K(th - 0.3, alpha=0.9), K(th + 0.1, alpha=0.0)], radius=36)
    rock = [K(0, pos=E, clip="pulse", scale=sc), K(0.8, clip="crack", rot=0.0)]
    for j, t in enumerate((1.0, 1.15, 1.3, 1.45, 1.9, 2.05, 2.2, 2.35, 2.6)):
        rock.append(K(t, rot=(5.0 if j % 2 else -5.0) * (1.5 if t > 1.8 else 1.0)))
    rock += [K(2.75, rot=0.0), K(th - 0.01, alpha=1.0), K(th, alpha=0.0, ease="step")]
    els.append(L.sprite("oeuf", "oeuf", rock, shadow=shade(66, alpha=0.5)))
    # the three heads rising from the shell, crying, then snapping at each other
    heads = {"couronnee": (456, 398, True), "centrale": (480, 404, False), "serpent": (506, 400, False)}
    quarrel = {  # (t, clip, rot, flip): the central head bites the crowned one, which bites back; the serpent joins in
        "couronnee": [(th + 1.0, "idle", 5, None), (4.4, "cry", 25, None), (5.0, "snap", -20, False), (5.8, "idle", -5, True),
                      (6.7, "snap", 12, True)],
        "centrale": [(th + 1.0, "idle", -25, None), (4.3, "snap", 15, True), (5.0, "cry", 30, True), (5.9, "snap", -30, False),
                     (6.7, "snap", -55, False)],
        "serpent": [(th + 1.0, "idle", -20, None), (5.6, "snap", 20, True), (6.3, "idle", 30, True), (6.7, "snap", -20, False)],
    }
    rise = {"couronnee": 10, "centrale": -30, "serpent": -30}
    for k, (x, y, flip) in heads.items():
        keys = [K(0, pos=(x, y + 50), scale=0.2, clip="cry", flip=flip, rot=float(rise[k])), K(th, alpha=0.0, ease="step"),
                K(th + 0.02, alpha=1.0, ease="step"), K(th + 0.55, pos=(x, y), scale=0.66, ease="out")]
        for (t, clip, rot, fl) in quarrel[k]:
            kw = dict(clip=clip, rot=float(rot))
            if fl is not None:
                kw["flip"] = fl
            keys.append(K(min(D, t), **kw))
        keys[0]["alpha"] = 0.0
        els.append(L.sprite(k, k, keys))
    for j, (k, col) in enumerate((("couronnee", VIOLET), ("centrale", PINK), ("serpent", GREEN))):
        x, y, flip = heads[k]
        p = (x + (-40 if flip else 40), y - 90)
        els.append(glow(f"lueur_{k}", col, 60, [K(0, pos=p, alpha=0.0), K(th + 0.3, alpha=0.0), K(th + 0.8, alpha=0.55, ease="out")],
                        pulse=(0.4, 0.8, j / 3.0)))
    els.append(L.sprite("coque", "coque", hidden_until(th, pos=E, clip="idle", scale=sc), shadow=shade(66, alpha=0.5)))
    rng = np.random.default_rng(1622)
    for i in range(9):
        dx = rng.uniform(50, 210) * (1 if i % 2 else -1)
        hh = rng.uniform(40, 130)
        els.append(L.sprite(f"eclat{i + 1}", "eclat", [K(0, pos=c, alpha=0.0, clip="spin", scale=round(rng.uniform(1.2, 2.0), 2),
                                                         offset=float(rng.uniform(0, 0.6))),
                                                       K(th - 0.01, alpha=0.0, ease="step"), K(th, alpha=1.0, ease="step"),
                                                       K(th + 0.35, pos=(c[0] + dx * 0.55, c[1] - hh), ease="out"),
                                                       K(th + 0.9, pos=(c[0] + dx, E[1] + rng.uniform(0, 8)), ease="in"),
                                                       K(th + 1.8, alpha=0.0)]))
    els += [particles("etincelles", "sparks", "#e0c0ff", (360, 280, 240, 150), [K(0, alpha=0.2), K(th, alpha=0.2), K(th + 0.1, alpha=1.0),
                                                                              K(D, alpha=0.5)]),
            particles("poussiere", "dust", "#8a7aa8", (300, 390, 360, 60), [K(0, alpha=0.4), K(th + 0.1, alpha=0.9), K(D, alpha=0.4)])]
    els += front()
    cam = [K(0, pos=(480, 360), zoom=1.7), K(th, pos=(480, 352), zoom=1.85, ease="in"), K(th + 0.8, pos=(480, 336), zoom=1.66),
           K(D, pos=(480, 322), zoom=1.58)]
    shake = [{"from": 1.0, "to": 1.45, "amount": 2.0}, {"from": 1.9, "to": 2.4, "amount": 3.0}, {"from": th, "to": th + 0.6, "amount": 7.0},
             {"from": 6.7, "to": 7.1, "amount": 2.0}]
    flash = [{"t": th, "in": 0.05, "out": 0.7, "color": "#f0d8ff", "alpha": 0.55}]
    return dict(backdrop="#04020a", camera=cam, elements=els, shake=shake, flash=flash, still=6.95)


def shot_together(D):
    """Il fallut des siècles. Mais un soir, les trois têtes frappèrent ensemble, et la montagne se fendit."""
    ts, tw, th = 2.2, 3.04, 3.55
    P, sc = (232, 436), 0.72
    M = (440, 40)
    els = night_sky(1631, stars=0.35, dusk=True)
    els += [glow("soleil", "#ff9a6a", 300, [K(0, pos=(780, 300), alpha=0.5)], depth=0.05, pulse=(0.15, 3.0)),
            L.layer("pics_loin", "pics_loin", 0.25, (-240, 170), tint="#d0a0b8"),
            glow("faille", "#ff8ad0", 220, [K(0, pos=(M[0] + 266, 250), alpha=0.0), K(th, alpha=0.0), K(th + 0.3, alpha=0.95, ease="out"),
                                            K(D, alpha=0.75)], depth=0.5, pulse=(0.3, 0.6)),
            L.layer("montagne_g", "montagne_g", 0.5, M, keys=[K(0, pos=M), K(th, pos=M), K(th + 1.4, pos=(M[0] - 34, M[1] + 14), ease="out")]),
            L.layer("montagne_d", "montagne_d", 0.5, M, keys=[K(0, pos=M), K(th, pos=M), K(th + 1.4, pos=(M[0] + 34, M[1] + 10), ease="out")],
                    offset=0.5),
            glow("faille_pied", VIOLET, 140, [K(0, pos=(M[0] + 266, 420), alpha=0.0), K(th, alpha=0.0), K(th + 0.4, alpha=0.7, ease="out")],
                 depth=0.5, pulse=(0.3, 0.9, 0.5))]
    rng = np.random.default_rng(1632)
    for i in range(8):
        x0 = M[0] + 266 + rng.uniform(-30, 30)
        y0 = rng.uniform(110, 300)
        t0 = th + rng.uniform(0.1, 0.9)
        els.append(L.sprite(f"eboulis{i + 1}", "grain", [K(0, pos=(x0, y0), alpha=0.0, clip="spin", scale=round(rng.uniform(1.2, 2.0), 2)),
                                                       K(t0 - 0.01, alpha=0.0, ease="step"), K(t0, alpha=1.0, ease="step"),
                                                       K(min(D, t0 + 1.1), pos=(x0 + rng.uniform(-40, 40), 430), ease="in")],
                            depth=0.5, tint="#7a5a7a"))
    els += [L.layer("brume", "brume", 0.62, (-160, 360), drift=(10, 0), repeat=True, alpha=0.6, tint="#ffb0a0"),
            L.layer("sol", "sol", 1.0, (-280, 400), tint="#e0b0c0")]
    els.append(L.sprite("tricephale", "tricephale", [K(0, pos=P, clip="idle", scale=sc), K(ts, clip="strike")],
                        shadow=shade(260, light=(780, 300), alpha=0.5)))
    for j, (k, col, wave) in enumerate((("couronnee", VIOLET, "violet"), ("centrale", PINK, "rose"), ("serpent", GREEN, "vert"))):
        m0, m1 = maw(P, sc, k), maw(P, sc, k, "strike", 5)
        els.append(glow(f"gueule_{k}", col, 50, [K(0, pos=m0, alpha=0.45), K(ts, pos=m0), K(ts + 0.82, pos=maw(P, sc, k, "strike", 3), alpha=0.9),
                                                 K(tw + 0.04, pos=m1, alpha=1.0, ease="linear"), K(tw + 0.7, pos=maw(P, sc, k, "roar", 0), alpha=0.7)],
                        pulse=(0.35, 0.9, j / 3.0)))
        target = (M[0] + 250 + 10 * j, 200 + 90 * j)
        els.append(L.sprite(f"onde_{k}", "onde", [K(0, pos=m1, alpha=0.0, clip=wave, scale=1.4), K(tw, alpha=0.0, ease="step"),
                                                   K(tw + 0.02, alpha=1.0, ease="step"), K(th, pos=target, scale=2.4, ease="in"),
                                                   K(th + 0.06, alpha=0.0, ease="step")], blend="add"))
    els += [particles("braises", "embers", "#ffb070", (0, 120, 960, 300), [K(0, alpha=0.5)], depth=0.4),
            particles("poussiere", "dust", "#c8a0b0", (540, 120, 340, 320), [K(0, alpha=0.0), K(th, alpha=0.0), K(th + 0.2, alpha=1.0),
                                                                           K(D, alpha=0.6)], depth=0.5),
            particles("etincelles", "sparks", PINK, (600, 150, 220, 280), [K(0, alpha=0.0), K(th, alpha=0.0), K(th + 0.2, alpha=0.9)],
                      depth=0.5)]
    els += front(tint="#c090a8")
    cam = [K(0, pos=(360, 300), zoom=1.32), K(ts, pos=(380, 300), zoom=1.3), K(tw, pos=(470, 290), zoom=1.18),
           K(th + 0.3, pos=(560, 280), zoom=1.12), K(D, pos=(520, 280), zoom=1.06)]
    shake = [{"from": tw, "to": tw + 0.2, "amount": 3.0}, {"from": th, "to": th + 1.0, "amount": 9.0}]
    flash = [{"t": th, "in": 0.06, "out": 0.8, "color": "#ffd0f0", "alpha": 0.7}]
    return dict(backdrop="#160a26", camera=cam, elements=els, shake=shake, flash=flash, still=4.7)


def shot_arena(D):
    """Alors il rassembla dans son arène les échos des cinq dragons, pour que nul défi ne lui échappe."""
    P, sc = (480, 440), 0.6
    els = arena_set(1641)
    els += [glow("arene_lueur", VIOLET, 280, [K(0, pos=(480, 330), alpha=0.3)], pulse=(0.3, 2.0))]
    stations = [(170, 384), (790, 384), (300, 300), (660, 300), (480, 196)]
    starts = [(-160, 140), (1120, 140), (-160, 300), (1120, 300), (480, -140)]
    for i, ((kind, col), st, s0) in enumerate(zip(DRAGONS, stations, starts)):
        ta = 1.0 + 0.7 * i
        right = st[0] > P[0]
        anim = f"animations/dragon_{kind}.json"
        els.append(glow(f"pilier_{kind}", ECHO, 90, [K(0, pos=(st[0], st[1] - 50), alpha=0.0), K(ta + 1.0, alpha=0.0),
                                                     K(ta + 1.3, alpha=0.65, ease="out")], pulse=(0.4, 1.3, 0.2 * i)))
        els.append(L.sprite(f"echo_{kind}", anim, [K(0, pos=s0, clip="idle", flip=right, scale=0.42, alpha=0.0), K(ta, pos=s0, alpha=0.0),
                                                   K(ta + 1.1, pos=st, alpha=0.75, clip="summon", ease="out"), K(ta + 1.9, clip="idle")],
                            blend="add", tint=ECHO, pulse=(0.3, 1.6, 0.2 * i)))
    els.append(L.sprite("tricephale", "tricephale", [K(0, pos=P, clip="idle", scale=sc), K(0.8, clip="roar"), K(2.6, clip="idle"),
                                                     K(6.0, clip="roar")], shadow=shade(220, alpha=0.5)))
    for j, (k, col) in enumerate((("couronnee", VIOLET), ("centrale", PINK), ("serpent", GREEN))):
        els.append(glow(f"gueule_{k}", col, 46, [K(0, pos=maw(P, sc, k), alpha=0.45), K(0.8, pos=maw(P, sc, k, "roar", 0), alpha=0.9),
                                                 K(2.6, pos=maw(P, sc, k), alpha=0.5), K(6.0, pos=maw(P, sc, k, "roar", 0), alpha=0.9)],
                        pulse=(0.35, 1.0, j / 3.0)))
    els += [particles("echos_vifs", "sparks", ECHO, (100, 140, 760, 300), [K(0, alpha=0.3), K(D, alpha=0.8)]),
            particles("poussiere", "dust", "#8a7aa8", (0, 390, 960, 80), [K(0, alpha=0.5)])]
    els += front()
    cam = [K(0, pos=(480, 330), zoom=1.4), K(D, pos=(480, 290), zoom=1.06)]
    shake = [{"from": 0.8, "to": 1.4, "amount": 3.0}]
    return dict(backdrop="#04020a", camera=cam, elements=els, shake=shake, still=6.6)


def shot_waiting(D):
    """Le Tricéphale t'attend dans l'Arène des Échos. Ses trois gueules brillent déjà dans le noir."""
    P, sc, tr = (570, 440), 0.8, 4.8
    dark = "#5a5078"
    els = arena_set(1651, tint=dark)
    for i, (kind, p) in enumerate((("givre", (150, 380)), ("orage", (850, 300)), ("ronce", (240, 250)))):
        els.append(L.sprite(f"echo_{kind}", f"animations/dragon_{kind}.json",
                            [K(0, pos=p, clip="idle", flip=p[0] > P[0], scale=0.4, alpha=0.3, offset=0.3 * i)], depth=0.7,
                            blend="add", tint=ECHO, pulse=(0.5, 1.8, 0.3 * i)))
    els.append(L.sprite("tricephale", "tricephale", [K(0, pos=P, clip="idle", scale=sc, flip=True), K(tr, clip="roar")],
                        tint="#6a6088", shadow=shade(250, alpha=0.5)))
    for j, (k, col) in enumerate((("couronnee", VIOLET), ("centrale", PINK), ("serpent", GREEN))):
        t = 1.2 + 0.8 * j
        m0, m1 = maw(P, sc, k, flip=True), maw(P, sc, k, "roar", 0, flip=True)
        els += [glow(f"gueule_{k}", col, 60, [K(0, pos=m0, alpha=0.0), K(t, alpha=0.0), K(t + 0.4, alpha=0.95, ease="out"), K(tr, pos=m0),
                                              K(tr + 0.2, pos=m1)], pulse=(0.35, 1.1, j / 3.0)),
                glow(f"halo_{k}", col, 170, [K(0, pos=m0, alpha=0.0), K(t, alpha=0.0), K(t + 0.6, alpha=0.3, ease="out"), K(tr, pos=m0),
                                             K(tr + 0.2, pos=m1, alpha=0.4)], pulse=(0.3, 2.2, j / 3.0))]
    els += [particles("braises", "embers", VIOLET, (260, 140, 300, 200), [K(0, alpha=0.0), K(2.8, alpha=0.0), K(3.4, alpha=0.7)]),
            particles("poussiere", "dust", "#5a4a78", (0, 380, 960, 100), [K(0, alpha=0.3)])]
    els += front(tint=dark)
    cam = [K(0, pos=(520, 310), zoom=1.06), K(tr, pos=(470, 290), zoom=1.32), K(D, pos=(460, 285), zoom=1.4)]
    shake = [{"from": tr, "to": tr + 0.8, "amount": 3.0}]
    flash = [{"t": tr, "in": 0.1, "out": 0.6, "color": VIOLET, "alpha": 0.25}]
    return dict(backdrop="#020106", camera=cam, elements=els, shake=shake, flash=flash, still=4.3)


SHOTS = [shot_fall, shot_echoes, shot_hatch, shot_together, shot_arena, shot_waiting]


def generate(review=None):
    """Sprites, layers, the story file and the stills; returns the files written."""
    return S.generate("tricephale", "story_tricephale_scene", SHOTS, _sprites(), LAYERS, review, SOUNDS)


def generate_fine(out, k=4):
    """The ×K versions of its sheets and stills under `out` (the dragons' ×K sheets already there: drakonys_sheets.py
    --scale K --out `out`)."""
    return S.generate_fine("tricephale", SHOTS, _sprites, LAYERS, out, k, sounds=SOUNDS)


# =================================================================== the sounds
from story_stage import amb, sfx  # noqa: E402

ROARS = {"braise": "fireball", "givre": "freeze", "orage": "teleport_in", "ronce": "root_burst", "abysse": "story_bubbles"}


def _snd_fall(D):
    return [amb("story_amb_night", 0.5), sfx("story_launch", 0.5, 0.5, pan=0.5), sfx("story_flame", 1.2, 0.4, pan=0.3),
            sfx("golem_slam", 2.6, 0.9, duck=True), sfx("crumble", 2.75, 0.5), sfx("story_heartbeat", 5.5, 0.6, at=E)]


def _snd_echoes(D):
    out = [amb("story_amb_night", 0.45), sfx("story_heartbeat", 0.1, 0.4, at=E)]
    for i, (kind, _) in enumerate(DRAGONS):
        t0 = 0.2 + 1.35 * i
        pan = 0.6 if i % 2 else -0.6
        out += [sfx("story_wings", t0 + 0.2, 0.35, pan=pan), sfx(ROARS[kind], t0 + 0.95, 0.45, pan=pan),
                sfx("story_soul", t0 + 1.15, 0.4, pan=pan * 0.5)]
    return out


def _snd_hatch(D):
    return [amb("story_amb_cave", 0.45), sfx("story_heartbeat", 0.2, 0.6, at=E), sfx("story_egg_crack", 0.8, 0.6),
            sfx("story_egg_crack", 1.9, 0.7, pitch=0.9), sfx("shell_shatter", 2.9, 0.8, duck=True), sfx("bat_screech", 3.4, 0.4, pitch=1.3),
            sfx("slash", 4.4, 0.35, pan=-0.2), sfx("slash", 5.05, 0.35, pan=-0.3), sfx("bat_screech", 5.6, 0.35, pitch=1.5, pan=0.3),
            sfx("slash", 5.95, 0.35, pan=0.2), sfx("slash", 6.75, 0.5, pitch=0.8)]


def _snd_together(D):
    return [amb("story_amb_night", 0.4), sfx("boss_roar", 2.2, 0.6), sfx("golem_slam", 3.04, 0.7),
            sfx("story_collapse", 3.55, 0.9, duck=True), sfx("crumble", 3.9, 0.6, pan=0.4), sfx("wyrm_roar", 4.6, 0.6)]


def _snd_arena(D):
    return [amb("story_amb_cave", 0.45), sfx("wyrm_roar", 0.8, 0.7, duck=True)] + [
        sfx("story_soul", 1.0 + 0.7 * i + 1.0, 0.45, pan=p) for i, p in enumerate((-0.7, 0.7, -0.4, 0.4, 0.0))] + [
        sfx("boss_roar", 6.0, 0.5)]


def _snd_waiting(D):
    return [amb("story_amb_crypt", 0.4), sfx("story_heartbeat", 0.4, 0.5)] + [
        sfx("story_ignite", 1.2 + 0.8 * j, 0.45, pitch=p) for j, p in enumerate((1.2, 1.0, 0.8))] + [
        sfx("wyrm_roar", 4.8, 0.8, duck=True)]


SOUNDS = {"shot_fall": _snd_fall, "shot_echoes": _snd_echoes, "shot_hatch": _snd_hatch, "shot_together": _snd_together,
          "shot_arena": _snd_arena, "shot_waiting": _snd_waiting}


if __name__ == "__main__":
    import argparse
    ap = argparse.ArgumentParser(description="The ×K versions of the Tricéphale's story (stories.py writes the game's own).")
    ap.add_argument("--scale", type=int, default=4, choices=(2, 4))
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    for p in generate_fine(a.out, a.scale):
        print(p)
