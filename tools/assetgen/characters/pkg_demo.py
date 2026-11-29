"""2.109: the demo entities of the opt-in mechanics (docs/ENEMY_FORMAT.md § 2.3), packaged by
tools/assetgen/enemy_packages.py: each a definition and a sheet drawn here (deterministic: no clock, seeded noise).

  bombillon         « Bombillon »          compte à rebours en chaîne (fuse, chain)
  rebondeur         « Rebondeur »          rebond, tête rebondissante, rage au seuil (bounce, bouncyTop, enrage)
  jumeau_spectral   « Jumeau spectral »    jumeaux liés qui passent en phase (link, phase)
  templier          « Templier »           garde de face, rage au seuil (frontShield, enrage)
  coffre_affame     « Coffre affamé »      mimique qui mange les tirs (disguise, damageMultipliers < 0)
  totem_chaman      « Totem du chaman »    le totem (stationary)
  chaman_cendre     « Chaman de cendre »   protégé par son totem (totem), chef de meute (packLeader)
  ombre_de_nova     « Ombre de Nova »      l'écho de Nova (shadow)
  voleur_eclat      « Voleur d'éclat »     voleur de pouvoir, armure cassable (stealPower, armorPlates)
"""
import math

import numpy as np

import effects as FX
from raster import Mat, TCanvas, put
from sheet import Sheet


def C(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


INK = C("#1c1223")
WHITE = C("#ffffff")
CREAM = C("#fff5e6")
PALE = C("#ffeb96")
GOLD = C("#ffc437")
ORANGE = C("#ff701c")
EMBER = C("#ff4e14")
RED = C("#be2d26")
CYAN = C("#8ffff0")
TEAL = C("#39f0d8")


def mat(name, ramp, th=None, emissive=False, outline=INK):
    return Mat([C(c) for c in ramp], outline=outline, emissive=emissive, thresholds=th, name=name)


def flash(img, amount):
    out = img.copy()
    sel = (img[:, :, 3] > 0) & ~np.all(img[:, :, :3] == np.array(INK[:3], np.uint8), axis=2)
    out[sel, :3] = np.clip(img[sel, :3].astype(np.float32) * (1 - amount) + 255.0 * amount + 0.5, 0, 255).astype(np.uint8)
    return out


def tint(img, color, k):
    out = img.copy()
    sel = (img[:, :, 3] > 0) & ~np.all(img[:, :, :3] == np.array(INK[:3], np.uint8), axis=2)
    c = np.array(color[:3], np.float32)
    out[sel, :3] = np.clip(img[sel, :3].astype(np.float32) * (1 - k) + c * k + 0.5, 0, 255).astype(np.uint8)
    return out


def rim(img, color):
    """A 1-pixel halo around the drawing (a glow before a blow)."""
    out = img.copy()
    a = img[:, :, 3] > 0
    r = np.zeros_like(a)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        r |= np.roll(np.roll(a, dy, 0), dx, 1)
    r &= ~a
    r[0, :] = r[-1, :] = False
    r[:, 0] = r[:, -1] = False
    ys, xs = np.nonzero(r)
    for y, x in zip(ys, xs):
        if (x + y) % 2 == 0:
            out[y, x] = color
    return out


def dissolve(img, t, seed, colors):
    return FX.dissolve(img, t, seed=seed, colors=colors, rise=10, drift=3, top_first=False, edge=0.14, particle_rate=0.5, life=0.6)


def death(base, seed, colors, n=4):
    """A flash, then it breaks into particles, down to an empty frame."""
    return [flash(base, 0.85)] + [dissolve(base, t, seed, colors) for t in np.linspace(0.25, 0.9, n)] + [np.zeros_like(base)]


def sheet_of(fw, fh, pivot, clips):
    """`pivot`: [x, None] puts y under the lowest pixel of its first idle frame (its feet on the ground)."""
    if pivot[1] is None:
        first = clips[0][1][0]
        rows = np.nonzero(first[:, :, 3].any(axis=1))[0]
        pivot = [pivot[0], int(rows.max()) + 1]
    s = Sheet("sprite.png", fw, fh, pivot)
    for name, frames, kw in clips:
        s.add(name, frames, **kw)
    return s


# ======================================================================================== Bombillon (fuse, chain)
B_IRON = mat("bo_iron", ["#7c84a8", "#535a7e", "#363a58", "#20223a"], th=[0.82, 0.58, 0.34])
B_CAP = mat("bo_cap", ["#c3d0de", "#8a96ac", "#59647c"], th=[0.7, 0.4])
B_EYE = mat("bo_eye", ["#fff5e6", "#d8d0e8"], th=[0.5])
B_PUPIL = mat("bo_pupil", ["#1c1223"], outline=None)
B_FOOT = mat("bo_foot", ["#535a7e", "#20223a"], th=[0.5])
B_WICK = mat("bo_wick", ["#c8a06a", "#7a5a3a"], th=[0.5], outline=None)


def bombillon(bob=0.0, step=0.0, squint=0.0, spark=0, lean=0.0):
    cv = TCanvas(32, 32, rot=lean, center=(16.0, 20.0), offset=(0.0, bob))
    cv.part()
    for side, ph in ((-1, 0.0), (1, math.pi)):
        lift = max(0.0, math.sin(step + ph)) * 1.6
        cv.tellipse((16 + side * 4.2, 28.6 - lift), 2.8, 1.6, B_FOOT)
    cv.part()
    cv.tdisc((16.0, 20.0), 8.2, B_IRON)
    cv.tellipse((13.0, 16.6), 2.4, 1.6, B_IRON, flat=0.95, decal=True)
    cv.part()
    cv.tellipse((16.0, 11.8), 3.0, 1.8, B_CAP)
    cv.part(line=False)
    cv.tline((16.5, 10.6), (18.0, 8.0), B_WICK, inten=0.7)
    cv.tline((18.0, 8.0), (19.5, 6.6), B_WICK, inten=0.4)
    cv.part()
    for x in (13.0, 19.0):
        cv.tellipse((x, 20.0), 2.2, 2.6 - 1.6 * squint, B_EYE)
    cv.part(line=False)
    for x in (13.6, 19.6):
        cv.tpx((x, 20.4), B_PUPIL, inten=0.5)
    # angry brows
    cv.tline((10.6, 16.8), (14.2, 18.0), B_PUPIL, inten=0.5, decal=True)
    cv.tline((21.4, 16.8), (17.8, 18.0), B_PUPIL, inten=0.5, decal=True)
    img = cv.render()
    # the spark of its wick
    sx, sy = 20, int(5 + bob)
    if spark >= 0:
        FX.sparkle(img, sx, sy, 1 + spark % 2, CREAM if spark % 2 else PALE, GOLD if spark % 3 else ORANGE)
    return img


def bombillon_package():
    idle = [bombillon(bob=[0, 0, 1, 1][i], spark=i) for i in range(4)]
    walk = [bombillon(bob=[0, -1, 0, -1, 0, -1][i], step=i * math.pi / 3, spark=i, lean=0.06) for i in range(6)]
    hurt = [flash(bombillon(squint=1.0, spark=0, lean=-0.2), 0.85), bombillon(squint=0.6, spark=1, lean=-0.12)]
    die = death(bombillon(squint=1.0, spark=2), 31, [CREAM, PALE, GOLD, ORANGE, EMBER])
    s = sheet_of(32, 32, [16, None], [("idle", idle, dict(fps=8)), ("walk", walk, dict(fps=12)),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "bombillon", "name": "Bombillon",
        "description": "Une petite bombe sur pattes. Dès qu'elle voit Nova, sa mèche s'allume : trois secondes, affichées "
                       "au-dessus d'elle, puis elle explose et allume les autres bombillons autour. Tuée allumée, elle "
                       "explose aussitôt : mieux vaut la frapper avant, ou de loin.",
        "family": "ground", "animation": "animation.json", "size": [16, 16], "hp": 2, "contactDamage": 1, "speed": 34,
        "chaseSpeedMultiplier": 1.6, "detectionRange": 150, "loseRange": 300, "movement": "patrol", "reaction": "chase",
        "fuse": {"seconds": 3, "trigger": "sight", "radius": 56, "damage": 2, "knockback": 300, "effect": "explosion",
                 "sound": "sounds/bomb_explode.wav", "beep": "sounds/timer_tick.wav", "resetOnHit": False,
                 "defuseByKill": False, "chain": True},
        "rewards": {"score": 80, "drops": [{"type": "energy_orb", "chance": 0.3}]},
        "light": {"color": "#ffb347", "radius": 22},
    }
    return d, s


# ============================================================== Rebondeur (bounce, bouncyTop, enrage)
R_JELLY = mat("re_jelly", ["#d8ff9a", "#9dee4c", "#5cb82e", "#2f7a1a"], th=[0.84, 0.6, 0.34])
R_RAGE = mat("re_rage", ["#ffd0a0", "#ff8a4c", "#d2401e", "#7a1e22"], th=[0.84, 0.6, 0.34])
R_PAD = mat("re_pad", ["#ffd0f0", "#ff8ad8", "#d04aa8", "#8a2470"], th=[0.8, 0.55, 0.3])
R_EYE = mat("re_eye", ["#fff5e6"], outline=None)
R_PUP = mat("re_pup", ["#1c1223"], outline=None)


def rebondeur(sx=1.0, sy=1.0, look=0.0, rage=False, blink=False):
    cv = TCanvas(32, 32, center=(16.0, 30.0), scale=(sx, sy))
    body = R_RAGE if rage else R_JELLY
    cv.part()
    cv.tellipse((16.0, 21.0), 9.0, 8.4, body)
    cv.tellipse((12.6, 17.4), 3.0, 2.0, body, flat=0.97, decal=True)
    # its springy pad on top
    cv.part()
    cv.tellipse((16.0, 12.6), 6.2, 2.2, R_PAD)
    cv.tpoly([(13.0, 13.4), (19.0, 13.4), (18.0, 15.0), (14.0, 15.0)], R_PAD)
    cv.part(line=False)
    for x in (13.0, 19.0):
        if blink:
            cv.tline((x - 1.2, 21.0), (x + 1.2, 21.0), R_PUP, inten=0.5, decal=True)
        else:
            cv.tellipse((x, 20.6), 1.7, 2.0, R_EYE, flat=0.6, decal=True)
            cv.tpx((x + look, 21.0), R_PUP, inten=0.5, decal=True)
    if rage:
        cv.tline((11.0, 18.0), (14.4, 19.0), R_PUP, inten=0.5, decal=True)
        cv.tline((21.0, 18.0), (17.6, 19.0), R_PUP, inten=0.5, decal=True)
    return cv.render()


SQUASH = [(1.0, 1.0), (1.12, 0.86), (1.2, 0.78), (1.06, 0.95), (0.9, 1.12), (0.94, 1.06)]


def rebondeur_package():
    idle = [rebondeur(sx=1.0 + 0.04 * math.sin(i * math.pi / 2), sy=1.0 - 0.04 * math.sin(i * math.pi / 2), blink=(i == 3)) for i in range(4)]
    move = [rebondeur(sx=a, sy=b, look=1.0) for a, b in SQUASH]
    rage = [rebondeur(sx=a, sy=b, look=1.0, rage=True) for a, b in SQUASH]
    hurt = [flash(rebondeur(sx=1.2, sy=0.8, blink=True), 0.85), rebondeur(sx=1.1, sy=0.9, blink=True)]
    die = death(rebondeur(sx=1.3, sy=0.7, blink=True), 41, [WHITE, C("#d8ff9a"), C("#9dee4c"), C("#5cb82e")])
    s = sheet_of(32, 32, [16, None], [("idle", idle, dict(fps=6)), ("move", move, dict(fps=12)), ("rage", rage, dict(fps=14)),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "rebondeur", "name": "Rebondeur",
        "description": "Une gelée qui rebondit partout comme une balle, un peu plus vite à chaque rebond. Son coussin "
                       "rose est un tremplin : Nova qui lui tombe sur la tête rebondit très haut au lieu d'être blessée. "
                       "À moitié vidée, elle rougit et accélère.",
        "family": "fast", "animation": "animation.json", "size": [18, 18], "hp": 4, "contactDamage": 1, "speed": 80,
        "flying": True, "movement": "bounce", "reaction": "none", "detectionRange": 200, "needsLineOfSight": False,
        "bounce": {"angle": 50, "gain": 6, "maxSpeed": 150, "bouncyTop": True, "boost": 400},
        "enrage": {"hpRatio": 0.5, "speedMultiplier": 1.3, "tint": "#ffffff", "anim": "rage"},
        "rewards": {"score": 90, "drops": [{"type": "health_orb", "chance": 0.15}]},
        "light": {"color": "#9dee4c", "radius": 20},
        "sounds": {"hurt": "sounds/bounce.wav", "death": "sounds/slime_split.wav", "alert": "sounds/enemy_alert.wav"},
    }
    return d, s


# ============================================================== Jumeau spectral (link, phase)
G_BODY = mat("gh_body", ["#f2eaff", "#c8b4ff", "#9078e0", "#5a40a8"], th=[0.82, 0.58, 0.32])
G_EYE = mat("gh_eye", ["#e6fffb", "#39f0d8"], th=[0.5], emissive=True, outline=None)
G_MOUTH = mat("gh_mouth", ["#2e1b52"], outline=None)


def ghost(wave=0.0, arms=0.0, mouth=0.0, lean=0.0):
    cv = TCanvas(32, 32, rot=lean, center=(16.0, 18.0))
    cv.part()
    # its wispy tail, waving
    pts = [(9.0, 16.0), (23.0, 16.0), (23.4, 22.0)]
    for k in range(5):
        x = 23.0 - k * 3.4
        y = 25.0 + (2.4 if k % 2 == 0 else 0.0) + math.sin(wave + k * 1.3) * 1.2
        pts.append((x, y))
    pts.append((9.0, 22.0))
    cv.tpoly(pts, G_BODY, shade="grad", base=0.6)
    cv.tdisc((16.0, 14.0), 7.6, G_BODY)
    # little arms
    cv.part()
    for side in (-1, 1):
        cv.tcapsule((16 + side * 6.0, 17.0), (16 + side * (9.6 + 1.0 * arms), 18.6 - 5.0 * arms), 1.4, 1.0, G_BODY)
    cv.part(line=False)
    for x in (13.0, 19.0):
        cv.tellipse((x, 13.6), 1.4, 2.0, G_EYE, flat=0.7)
    if mouth > 0.2:
        cv.tellipse((16.0, 18.0), 1.6, 0.6 + 1.4 * mouth, G_MOUTH, flat=0.5)
    return cv.render()


def jumeau_package():
    idle = [ghost(wave=i * math.pi / 2) for i in range(4)]
    move = [ghost(wave=i * math.pi / 2 + 0.5, lean=0.12) for i in range(4)]
    tele = [rim(ghost(wave=i, arms=0.4 + 0.3 * i, mouth=0.3 * i), CYAN) for i in range(3)]
    a = []
    for i in range(4):
        f = ghost(wave=i, arms=1.0 - 0.25 * i, mouth=1.0 - 0.3 * i, lean=-0.06)
        if i < 2:
            FX.burst(f, 16.0, 19.5, 2.6 + i, [WHITE, CYAN, TEAL, C("#9078e0")], seed=5 + i)
        a.append(f)
    hurt = [flash(ghost(wave=0.5, mouth=0.6, lean=-0.2), 0.85), ghost(wave=1.0, mouth=0.4, lean=-0.1)]
    die = death(ghost(wave=0.0, mouth=1.0), 51, [WHITE, C("#e6fffb"), C("#c8b4ff"), C("#9078e0")])
    s = sheet_of(32, 32, [16, None], [("idle", idle, dict(fps=6)), ("move", move, dict(fps=8)),
                                    ("telegraph", tele, dict(durations=[0.12, 0.12, 0.2], loop=False)),
                                    ("attack", a, dict(durations=[0.06, 0.08, 0.1, 0.12], loop=False)),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "jumeau_spectral", "name": "Jumeau spectral",
        "description": "Ils vont par deux, reliés par un fil de lumière qui brûle. Quand l'un tombe, l'autre le relève "
                       "au bout de trois secondes : il faut les abattre presque ensemble. Par moments ils passent en "
                       "phase et les coups les traversent.",
        "family": "flying", "animation": "animation.json", "size": [16, 18], "hp": 3, "contactDamage": 1, "speed": 44,
        "flying": True, "detectionRange": 220, "attackRange": 170, "loseRange": 360, "needsLineOfSight": False,
        "movement": "fly", "reaction": "keepDistance", "preferredDistance": 120,
        "attacks": [{"id": "orbe_spectral", "name": "Orbe spectral", "type": "projectile", "damage": 1, "range": 200,
                     "telegraph": 0.5, "active": 0.15, "recover": 0.6, "cooldown": 2.6, "projectile": "wisp_orb",
                     "projectileSpeed": 140, "origin": [0, -9]}],
        "link": {"reviveSeconds": 3, "beamDamage": 1, "beamColor": "#b48cff", "range": 360},
        "phase": {"phaseSeconds": 1.2, "cycleSeconds": 5, "telegraph": 0.6},
        "rewards": {"score": 120, "drops": [{"type": "energy_orb", "chance": 0.3}]},
        "light": {"color": "#b48cff", "radius": 26},
        "sounds": {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/story_soul.wav", "alert": "sounds/enemy_alert.wav"},
    }
    return d, s


# ============================================================== Templier (frontShield, enrage)
T_STEEL = mat("te_steel", ["#f2f6fa", "#c3d0de", "#8a9cb2", "#56647c"], th=[0.84, 0.6, 0.34])
T_SHIELD = mat("te_shield", ["#5e8ce8", "#3a62c0", "#24408a", "#162a5c"], th=[0.82, 0.56, 0.3])
T_GOLD = mat("te_gold", ["#ffeb96", "#ffc437", "#c8741f"], th=[0.7, 0.4])
T_PLUME = mat("te_plume", ["#ff8a8a", "#e23a3a", "#9a1428"], th=[0.7, 0.4])
T_VISOR = mat("te_visor", ["#1c1223"], outline=None)
T_BLADE = mat("te_blade", ["#ffffff", "#d8e4f0", "#9fb3c8"], th=[0.7, 0.4])


TW, TH, TOX, TOY = 40, 40, 4.0, 6.0  # its frame: room for its sword and its plume


def templier(step=0.0, sword=0.0, bob=0.0, lean=0.0, swing=False, eyes=False):
    """Facing right: its tower shield in front (right), its sword behind it (raised by `sword` 0..1)."""
    cv = TCanvas(TW, TH, rot=lean, center=(16.0, 24.0), offset=(TOX, TOY + bob))
    # legs
    cv.part()
    for side, ph in ((-1, 0.0), (1, math.pi)):
        k = math.sin(step + ph)
        cv.tcapsule((15.0 + side * 2.0, 22.0), (15.0 + side * 2.0 + 2.0 * k, 30.0), 1.8, 1.6, T_STEEL)
    # sword arm, behind
    cv.part()
    a = -0.6 - 2.0 * sword
    hand = (11.0 + 3.0 * math.cos(a), 17.0 + 3.0 * math.sin(a))
    cv.tcapsule((12.0, 15.0), hand, 1.6, 1.3, T_STEEL)
    tip = (hand[0] + 9.0 * math.cos(a - 0.4), hand[1] + 9.0 * math.sin(a - 0.4))
    cv.part()
    cv.tcapsule(hand, tip, 0.9, 0.4, T_BLADE)
    cv.tcapsule((hand[0] - 1.6 * math.sin(a), hand[1] + 1.6 * math.cos(a)), (hand[0] + 1.6 * math.sin(a), hand[1] - 1.6 * math.cos(a)), 0.6, 0.6, T_GOLD)
    # body and helmet
    cv.part()
    cv.tpoly([(10.0, 13.0), (20.0, 13.0), (19.0, 23.0), (11.0, 23.0)], T_STEEL, shade="bevel", base=0.62)
    cv.part()
    cv.tellipse((15.5, 9.4), 4.4, 4.6, T_STEEL)
    cv.part(line=False)
    cv.tline((16.0, 9.0), (19.6, 9.0), T_VISOR, inten=0.5, decal=True)
    if eyes:
        cv.tpx((18.0, 9.0), mat("te_eyes", ["#ff5050"], emissive=True, outline=None), inten=1.0)
        cv.tpx((19.0, 9.0), mat("te_eyes2", ["#ff5050"], emissive=True, outline=None), inten=1.0)
    cv.part()
    cv.tpoly([(13.0, 5.6), (15.0, 3.0), (11.0, 2.4), (9.0, 6.0)], T_PLUME, shade="grad", base=0.55)
    # the tower shield, in front
    cv.part()
    cv.tpoly([(19.0, 9.0), (25.6, 9.6), (25.6, 24.0), (22.2, 27.6), (19.0, 24.0)], T_SHIELD, shade="bevel", base=0.58)
    cv.part(line=False)
    cv.tline((19.6, 9.6), (25.0, 10.0), T_GOLD, inten=0.8, decal=True)
    cv.tline((25.0, 10.2), (25.0, 23.6), T_GOLD, inten=0.6, decal=True)
    cv.tline((22.4, 13.0), (22.4, 22.0), T_GOLD, inten=0.9, decal=True)
    cv.tline((20.4, 16.0), (24.4, 16.0), T_GOLD, inten=0.9, decal=True)
    img = cv.render()
    if swing:
        for k, (x, y) in enumerate(((22, 4), (25, 6), (27, 9), (28, 13), (27, 17))):
            put(img, x + int(TOX), y + int(TOY), CREAM if 1 <= k <= 3 else PALE)
    return img


def templier_package():
    idle = [templier(bob=[0, 0, 1, 1][i]) for i in range(4)]
    walk = [templier(step=i * math.pi / 2, bob=[0, -1, 0, -1][i], lean=0.04) for i in range(4)]
    tele = [rim(templier(sword=0.4 + 0.3 * i, lean=-0.06 * i, eyes=True), GOLD) for i in range(3)]
    att = [templier(sword=1.0, lean=0.05, eyes=True), templier(sword=0.2, lean=0.12, swing=True, eyes=True),
           templier(sword=-0.2, lean=0.1, swing=True, eyes=True), templier(sword=0.0, lean=0.02)]
    rage = [tint(templier(step=i * math.pi / 2, bob=[0, -1, 0, -1][i], lean=0.06, eyes=True), C("#ff6a50"), 0.25) for i in range(4)]
    hurt = [flash(templier(lean=-0.2), 0.85), templier(lean=-0.12)]
    die = death(templier(lean=0.3), 61, [WHITE, C("#d8e4f0"), C("#9fb3c8"), C("#56647c")])
    s = sheet_of(TW, TH, [16 + int(TOX), None], [("idle", idle, dict(fps=5)), ("walk", walk, dict(fps=8)), ("rage", rage, dict(fps=10)),
                                    ("telegraph", tele, dict(durations=[0.15, 0.15, 0.25], loop=False)),
                                    ("attack", att, dict(durations=[0.06, 0.08, 0.1, 0.16], loop=False, events=[(1, "hit")])),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.08, 0.1, 0.1, 0.12, 0.14, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "templier", "name": "Templier",
        "description": "Un chevalier derrière un pavois : les coups venus de face rebondissent sur son bouclier, qu'il "
                       "tourne lentement vers Nova. Il faut le prendre à revers ou frapper d'en haut. Affaibli, il entre "
                       "en rage.",
        "family": "heavy", "animation": "animation.json", "size": [16, 24], "hp": 6, "contactDamage": 1, "speed": 30,
        "chaseSpeedMultiplier": 1.4, "knockbackResist": 0.6, "detectionRange": 180, "attackRange": 26, "loseRange": 320,
        "movement": "patrol", "reaction": "chase",
        "attacks": [{"id": "taille", "name": "Taille", "type": "melee", "damage": 1, "range": 26, "telegraph": 0.55,
                     "active": 0.2, "recover": 0.7, "cooldown": 1.6, "knockback": 220, "sound": "sounds/slash.wav"}],
        "frontShield": {"angle": 120, "turnSpeed": 1.6, "sound": "sounds/shield_block.wav"},
        "enrage": {"hpRatio": 0.35, "speedMultiplier": 1.5, "cooldownMultiplier": 0.6, "anim": "rage"},
        "rewards": {"score": 200, "drops": [{"type": "health_orb", "chance": 0.3}]},
        "light": {"color": "#7aa8ff", "radius": 18},
    }
    return d, s


# ============================================================== Coffre affamé (disguise, absorbs shots)
K_WOOD = mat("co_wood", ["#d8944a", "#a8642c", "#74401e", "#46240e"], th=[0.84, 0.58, 0.32])
K_BAND = mat("co_band", ["#ffeb96", "#ffc437", "#c8741f"], th=[0.7, 0.4])
K_MAW = mat("co_maw", ["#5a1428", "#2e0a16"], th=[0.5], outline=None)
K_TOOTH = mat("co_tooth", ["#fff5e6", "#d8d0c0"], th=[0.5], outline=None)
K_TONGUE = mat("co_tongue", ["#ff8aa8", "#d04a6a"], th=[0.5], outline=None)
K_EYE = mat("co_eye", ["#fff5e6", "#ffc437"], th=[0.6], emissive=True, outline=None)


KW, KH, KOY = 32, 40, 8.0  # its frame: room for its lid wide open


def chest(lid=0.0, bob=0.0, lean=0.0, tongue=0.0):
    """`lid` 0 closed .. 1 wide open (its maw, its teeth)."""
    cv = TCanvas(KW, KH, rot=lean, center=(16.0, 28.0), offset=(0.0, KOY + bob))
    cv.part()
    cv.tpoly([(6.0, 20.0), (26.0, 20.0), (26.0, 30.0), (6.0, 30.0)], K_WOOD, shade="bevel", base=0.6)
    cv.part(line=False)
    cv.tline((6.0, 24.0), (26.0, 24.0), K_BAND, inten=0.7, decal=True)
    cv.tline((15.0, 20.0), (15.0, 30.0), K_BAND, inten=0.8, decal=True)
    cv.tline((17.0, 20.0), (17.0, 30.0), K_BAND, inten=0.8, decal=True)
    # the maw, between the box and its lid
    if lid > 0.05:
        cv.part()
        h = 7.0 * lid
        cv.tpoly([(7.0, 20.0), (25.0, 20.0), (25.0, 20.0 - h), (7.0, 20.0 - h)], K_MAW, flat=0.4)
        cv.part(line=False)
        for k in range(5):
            x = 8.5 + k * 3.6
            cv.tpoly([(x - 1.0, 20.0), (x + 1.0, 20.0), (x, 18.0)], K_TOOTH, flat=0.8)
            cv.tpoly([(x + 0.8, 20.0 - h), (x + 2.8, 20.0 - h), (x + 1.8, 22.0 - h)], K_TOOTH, flat=0.8)
        if tongue > 0.1:
            cv.tellipse((16.0, 20.0 - h * 0.4), 3.0, 1.2 + tongue, K_TONGUE, flat=0.6)
    # its lid, hinged at the back (left), tilted open
    cv.part()
    ang = -0.7 * lid
    hinge = (6.0, 20.0 - 7.0 * lid)
    pts = [(0.0, 0.0), (20.0, 0.0), (20.0, -5.0), (2.0, -7.0)]
    lp = [(hinge[0] + x * math.cos(ang) - y * math.sin(ang), hinge[1] + x * math.sin(ang) + y * math.cos(ang)) for x, y in pts]
    cv.tpoly(lp, K_WOOD, shade="bevel", base=0.7)
    if lid > 0.3:
        cv.part(line=False)
        e1 = (hinge[0] + 8.0 * math.cos(ang) + 3.0 * math.sin(ang), hinge[1] + 8.0 * math.sin(ang) - 3.0 * math.cos(ang))
        e2 = (hinge[0] + 14.0 * math.cos(ang) + 3.0 * math.sin(ang), hinge[1] + 14.0 * math.sin(ang) - 3.0 * math.cos(ang))
        cv.tpx(e1, K_EYE, inten=0.9)
        cv.tpx(e2, K_EYE, inten=0.9)
    return cv.render()


def coffre_package():
    idle = [chest(lid=0.25 + 0.08 * math.sin(i * math.pi / 2), tongue=0.2) for i in range(4)]
    walk = [chest(lid=0.3, bob=[0, -3, -4, -1][i], lean=[0.0, -0.08, 0.0, 0.06][i]) for i in range(4)]
    reveal = [chest(lid=v, tongue=v) for v in (0.0, 0.3, 0.7, 1.0, 0.8)]
    tele = [rim(chest(lid=0.6 + 0.2 * i, tongue=0.8), GOLD) for i in range(3)]
    att = [chest(lid=1.0, tongue=1.0, lean=0.1), chest(lid=0.1, lean=0.16), chest(lid=0.0, lean=0.1), chest(lid=0.4)]
    hurt = [flash(chest(lid=0.5, lean=-0.15), 0.85), chest(lid=0.4, lean=-0.08)]
    die = death(chest(lid=0.9, lean=0.2), 71, [CREAM, PALE, C("#d8944a"), C("#74401e")])
    s = sheet_of(KW, KH, [16, None], [("idle", idle, dict(fps=5)), ("walk", walk, dict(fps=9)),
                                    ("reveal", reveal, dict(durations=[0.08, 0.08, 0.1, 0.25, 0.12], loop=False)),
                                    ("telegraph", tele, dict(durations=[0.12, 0.12, 0.2], loop=False)),
                                    ("attack", att, dict(durations=[0.06, 0.06, 0.12, 0.14], loop=False, events=[(1, "hit")])),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "coffre_affame", "name": "Coffre affamé",
        "description": "Il se fait passer pour un éclat posé au sol. Quand Nova s'approche, il ouvre une gueule pleine de "
                       "dents. Il avale les tirs : les projectiles le soignent, mieux vaut la lame.",
        "family": "ground", "animation": "animation.json", "size": [20, 12], "hp": 5, "contactDamage": 1, "speed": 46,
        "chaseSpeedMultiplier": 1.5, "detectionRange": 200, "attackRange": 24, "loseRange": 320,
        "movement": "idle", "reaction": "chase",
        "attacks": [{"id": "morsure", "name": "Morsure", "type": "lunge", "damage": 1, "range": 60, "minRange": 10,
                     "telegraph": 0.45, "active": 0.3, "recover": 0.7, "cooldown": 1.8, "lungeSpeed": 210, "sound": "sounds/story_devour.wav"}],
        "disguise": {"as": "shard", "revealRange": 44, "anim": "reveal"},
        "damageMultipliers": {"projectile": -1, "charge_shot": -0.5},
        "rewards": {"score": 150, "drops": [{"type": "shard", "chance": 1.0}]},
        "light": {"color": "#ffc437", "radius": 16},
    }
    return d, s


# ============================================================== Totem du chaman / Chaman de cendre (totem, packLeader)
O_STONE = mat("to_stone", ["#b8b0a8", "#8a8078", "#5e5650", "#3a3430"], th=[0.82, 0.56, 0.3])
O_RUNE = mat("to_rune", ["#e4ffb0", "#9dff3a", "#4fbf26"], th=[0.7, 0.4], emissive=True, outline=None)


def totem(glow=0.5, crack=0):
    cv = TCanvas(24, 36, offset=(0.0, 4.0))
    cv.part()
    cv.tpoly([(5.0, 30.0), (19.0, 30.0), (17.6, 8.0), (12.0, 4.0), (6.4, 8.0)], O_STONE, shade="bevel", base=0.6)
    cv.part(line=False)
    # its carved face and runes, glowing
    inten = 0.3 + 0.6 * glow
    cv.tline((9.0, 12.0), (11.0, 12.0), O_RUNE, inten=inten, decal=True)
    cv.tline((13.0, 12.0), (15.0, 12.0), O_RUNE, inten=inten, decal=True)
    cv.tline((10.0, 17.0), (14.0, 17.0), O_RUNE, inten=inten * 0.8, decal=True)
    for y in (21.0, 25.0):
        cv.tline((8.0, y), (16.0, y + 1.0), O_RUNE, inten=inten * 0.7, decal=True)
    for k in range(crack):
        cv.tline((12.0 + k, 6.0 + 4 * k), (9.0 + 2 * k, 14.0 + 5 * k), mat("to_crack", ["#1c1223"], outline=None), inten=0.5, decal=True)
    return cv.render()


def totem_package():
    idle = [totem(glow=0.5 + 0.5 * math.sin(i * math.pi / 2)) for i in range(4)]
    hurt = [flash(totem(glow=1.0, crack=1), 0.85), totem(glow=0.6, crack=1)]
    die = death(totem(glow=0.2, crack=2), 81, [C("#e4ffb0"), C("#b8b0a8"), C("#8a8078"), C("#5e5650")])
    s = sheet_of(24, 36, [12, None], [("idle", idle, dict(fps=4)), ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.08, 0.1, 0.1, 0.12, 0.14, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "totem_chaman", "name": "Totem du chaman",
        "description": "Une pierre gravée de runes vertes. Tant qu'elle tient, son chaman ne peut pas être blessé.",
        "family": "turret", "animation": "animation.json", "size": [14, 26], "hp": 3, "contactDamage": 0, "speed": 0,
        "knockbackResist": 1, "movement": "stationary", "reaction": "none",
        "rewards": {"score": 40, "drops": []},
        "light": {"color": "#9dff3a", "radius": 22},
        "sounds": {"hurt": "sounds/story_stone.wav", "death": "sounds/crumble.wav", "alert": ""},
    }
    return d, s


S_ROBE = mat("ch_robe", ["#ff8a4c", "#d2401e", "#8c2420", "#4e1418"], th=[0.82, 0.56, 0.3])
S_MASK = mat("ch_mask", ["#fff5e6", "#e0d4c0", "#a89880"], th=[0.7, 0.4])
S_STAFF = mat("ch_staff", ["#c8a06a", "#7a5a3a", "#4a3420"], th=[0.7, 0.4])
S_EYE = mat("ch_eye", ["#e4ffb0", "#9dff3a"], th=[0.5], emissive=True, outline=None)
S_EMBER = mat("ch_ember", ["#fff5e6", "#ffc437", "#ff701c"], th=[0.7, 0.4], emissive=True)


SW, SH, SOY = 32, 40, 8.0  # its frame: room for its staff raised


def shaman(step=0.0, staff=0.0, bob=0.0, lean=0.0, glow=0.0):
    cv = TCanvas(SW, SH, rot=lean, center=(16.0, 24.0), offset=(0.0, SOY + bob))
    cv.part()
    sw = 1.2 * math.sin(step)
    cv.tpoly([(10.0 + sw, 30.0), (22.0 - sw, 30.0), (19.0, 13.0), (13.0, 13.0)], S_ROBE, shade="bevel", base=0.6)
    cv.part()
    cv.tellipse((16.0, 11.0), 4.6, 4.2, S_ROBE)  # its hood
    cv.part()
    cv.tellipse((17.4, 11.6), 2.8, 3.0, S_MASK)
    cv.part(line=False)
    cv.tpx((17.0, 11.0), S_EYE, inten=0.6 + 0.4 * glow)
    cv.tpx((19.0, 11.0), S_EYE, inten=0.6 + 0.4 * glow)
    # its staff, raised by `staff`
    cv.part()
    top = (23.0 + 1.0 * staff, 8.0 - 5.0 * staff)
    shown = (top[0], top[1] + SOY + bob)
    cv.tcapsule((22.0, 28.0 - 4.0 * staff), top, 0.8, 0.8, S_STAFF)
    cv.tcapsule((19.0, 18.0), (22.4, 19.0 - 4.0 * staff), 1.3, 1.1, S_ROBE)
    cv.part()
    cv.tdisc(top, 1.8 + 0.8 * glow, S_EMBER)
    img = cv.render()
    if glow > 0.5:
        FX.sparkle(img, int(shown[0]), int(shown[1]) - 3, 1 + int(glow > 0.8), CREAM, GOLD)
    return img


def chaman_package():
    idle = [shaman(bob=[0, 0, 1, 1][i], glow=0.2 * (i % 2)) for i in range(4)]
    walk = [shaman(step=i * math.pi / 2, bob=[0, -1, 0, -1][i], lean=0.04) for i in range(4)]
    tele = [rim(shaman(staff=0.4 + 0.3 * i, glow=0.4 + 0.3 * i, lean=-0.05 * i), GOLD) for i in range(3)]
    att = []
    for i in range(4):
        f = shaman(staff=1.0 - 0.3 * i, glow=1.0 - 0.25 * i, lean=0.06)
        if i < 2:
            FX.burst(f, 25.0, 6.0 + SOY, 3.0 + i, [WHITE, PALE, GOLD, ORANGE], seed=91 + i)
        att.append(f)
    hurt = [flash(shaman(lean=-0.2), 0.85), shaman(lean=-0.12)]
    die = death(shaman(lean=0.25), 95, [CREAM, PALE, GOLD, ORANGE, EMBER])
    s = sheet_of(SW, SH, [16, None], [("idle", idle, dict(fps=5)), ("walk", walk, dict(fps=8)),
                                    ("telegraph", tele, dict(durations=[0.15, 0.15, 0.25], loop=False)),
                                    ("attack", att, dict(durations=[0.06, 0.08, 0.1, 0.14], loop=False)),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "chaman_cendre", "name": "Chaman de cendre",
        "description": "Il dresse son totem près de lui : tant que la pierre tient, rien ne le blesse. Le totem brisé, "
                       "il chancelle. Il mène une bande de voleurs d'éclat : lui tombé, ils s'enfuient.",
        "family": "caster", "animation": "animation.json", "size": [14, 22], "hp": 4, "contactDamage": 1, "speed": 26,
        "detectionRange": 220, "attackRange": 200, "loseRange": 360, "movement": "patrol", "reaction": "keepDistance",
        "preferredDistance": 130,
        "attacks": [{"id": "boule_de_cendre", "name": "Boule de cendre", "type": "arc", "damage": 1, "range": 220,
                     "telegraph": 0.7, "active": 0.15, "recover": 0.7, "cooldown": 2.4, "projectile": "fireball",
                     "projectileSpeed": 170, "gravity": 260, "lead": 0.3, "origin": [8, -24], "sound": "sounds/fireball.wav"}],
        "totem": {"id": "totem_chaman", "offset": [-44, 0], "stun": 2, "beamColor": "#9dff3a"},
        "packLeader": {"packId": "bande_du_chaman", "effect": "flee", "seconds": 5},
        "rewards": {"score": 220, "drops": [{"type": "energy_orb", "chance": 0.5}]},
        "light": {"color": "#9dff3a", "radius": 22},
    }
    return d, s


# ============================================================== Ombre de Nova (shadow)
N_SUIT = mat("nv_suit", ["#e8e0ff", "#b8a8e8", "#8070c0", "#4a3c80"], th=[0.84, 0.58, 0.32])
N_VISOR = mat("nv_visor", ["#e6fffb", "#39f0d8"], th=[0.5], emissive=True, outline=None)
N_SCARF = mat("nv_scarf", ["#d8b0ff", "#9a5aff", "#6a2cc8"], th=[0.7, 0.4])


def nova_shadow(step=0.0, run=0.0, bob=0.0, lean=0.0, arms=0.0):
    cv = TCanvas(32, 32, rot=lean, center=(16.0, 22.0), offset=(0.0, bob))
    cv.part()
    for side, ph in ((-1, 0.0), (1, math.pi)):
        k = math.sin(step + ph) * run
        cv.tcapsule((15.6 + side * 1.4, 21.0), (15.6 + side * 1.4 + 3.0 * k, 29.6 - abs(k) * 0.8), 1.6, 1.4, N_SUIT)
    cv.part()
    cv.tcapsule((15.0, 20.0), (17.0, 13.0), 3.2, 3.4, N_SUIT)
    cv.part()
    cv.tdisc((17.0, 9.0), 4.0, N_SUIT)
    cv.part(line=False)
    cv.tellipse((18.8, 9.0), 2.4, 1.2, N_VISOR, flat=0.7)
    cv.part()
    sw = math.sin(step) * run
    # its scarf, trailing behind its neck (it flutters when it runs)
    cv.tchain([(15.0, 12.6), (12.4, 14.0 + 0.5 * sw), (10.0, 15.6 + 1.0 * sw - 1.6 * run), (8.2, 16.4 + 1.4 * sw - 2.4 * run)], [1.3, 1.1, 0.8, 0.5], N_SCARF)
    cv.part()
    cv.tcapsule((17.0, 14.0), (19.0 + 3.0 * sw * 0.5 + 2.0 * arms, 19.0 - 4.0 * arms), 1.2, 1.0, N_SUIT)
    return cv.render()


def ombre_package():
    idle = [nova_shadow(bob=[0, 0, 1, 1][i]) for i in range(4)]
    move = [nova_shadow(step=i * math.pi / 3, run=1.0, bob=[0, -1, 0, 0, -1, 0][i], lean=0.1) for i in range(6)]
    hurt = [flash(nova_shadow(lean=-0.2, arms=0.6), 0.85), nova_shadow(lean=-0.1)]
    die = death(nova_shadow(lean=0.0), 101, [WHITE, C("#e6fffb"), C("#b8a8e8"), C("#8070c0")])
    s = sheet_of(32, 32, [16, None], [("idle", idle, dict(fps=5)), ("move", move, dict(fps=12)),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "ombre_de_nova", "name": "Ombre de Nova",
        "description": "Une ombre qui refait exactement le chemin de Nova, une seconde et demie derrière elle. S'arrêter, "
                       "c'est se faire rattraper : elle brûle au contact. Un coup la dissipe.",
        "family": "caster", "animation": "animation.json", "size": [12, 22], "hp": 2, "contactDamage": 1, "speed": 0,
        "flying": True, "movement": "stationary", "reaction": "none", "needsLineOfSight": False,
        "shadow": {"delay": 1.5, "destructible": True},
        "rewards": {"score": 120, "drops": []},
        "light": {"color": "#9a5aff", "radius": 20},
        "sounds": {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/recall_warp.wav", "alert": ""},
    }
    return d, s


# ============================================================== Voleur d'éclat (stealPower, armorPlates)
V_SKIN = mat("vo_skin", ["#9ae8c8", "#5cb89a", "#367a6a", "#1e4a44"], th=[0.82, 0.56, 0.3])
V_CLOAK = mat("vo_cloak", ["#6a5a8a", "#4a3c6a", "#2e2448"], th=[0.66, 0.36])
V_SACK = mat("vo_sack", ["#d8b48a", "#a8845a", "#6e5034"], th=[0.7, 0.4])
V_PLATE = mat("vo_plate", ["#e8eef5", "#9fb3c8", "#6c819a"], th=[0.7, 0.4])
V_SHARD = mat("vo_shard", ["#e6fffb", "#8ffff0", "#39f0d8"], th=[0.7, 0.4], emissive=True, outline=None)
V_EYE = mat("vo_eye", ["#ffeb96"], emissive=True, outline=None)


def thief(step=0.0, crouch=0.0, bob=0.0, lean=0.0, reach=0.0):
    cv = TCanvas(32, 32, rot=lean, center=(16.0, 24.0), offset=(0.0, bob + 2.0 * crouch))
    # its sack of stolen shards, behind
    cv.part()
    cv.tdisc((9.6, 18.0), 4.6, V_SACK)
    cv.part(line=False)
    cv.tpx((8.0, 14.6), V_SHARD, inten=0.9)
    cv.tpx((10.0, 14.0), V_SHARD, inten=0.7)
    cv.part()
    for side, ph in ((-1, 0.0), (1, math.pi)):
        k = math.sin(step + ph)
        cv.tcapsule((16.0 + side * 1.6, 22.0), (16.0 + side * 1.6 + 2.6 * k, 29.6), 1.4, 1.2, V_SKIN)
    cv.part()
    cv.tpoly([(12.0, 23.0), (21.0, 23.0), (19.0, 13.0), (13.0, 13.0)], V_CLOAK, shade="grad", base=0.6)
    # its plates: a scrap pauldron and breastplate
    cv.part()
    cv.tellipse((17.0, 16.6), 3.2, 2.2, V_PLATE)
    cv.part()
    cv.tdisc((17.4, 10.4), 4.0, V_SKIN)
    cv.tpoly([(15.0, 7.0), (13.0, 2.6), (17.0, 6.6)], V_SKIN, shade="grad", base=0.5)  # pointed ear
    cv.part(line=False)
    cv.tline((16.6, 9.6), (21.0, 9.6), mat("vo_mask", ["#2e2448"], outline=None), inten=0.5, decal=True)
    cv.tpx((19.0, 9.6), V_EYE, inten=1.0)
    cv.tpx((20.0, 9.6), V_EYE, inten=1.0)
    cv.part()
    cv.tcapsule((18.0, 15.0), (21.0 + 5.0 * reach, 17.0 - 2.0 * reach), 1.2, 1.0, V_SKIN)
    img = cv.render()
    if reach > 0.6:
        FX.sparkle(img, 27, 15, 1, CREAM, TEAL)
    return img


def voleur_package():
    idle = [thief(bob=[0, 0, 1, 1][i]) for i in range(4)]
    walk = [thief(step=i * math.pi / 3, bob=[0, -1, 0, 0, -1, 0][i], lean=0.1) for i in range(6)]
    tele = [rim(thief(crouch=0.4 + 0.3 * i, lean=0.08 * i), TEAL) for i in range(3)]
    att = [thief(reach=0.8, lean=0.2), thief(reach=1.0, lean=0.24), thief(reach=0.6, lean=0.12), thief(reach=0.1)]
    hurt = [flash(thief(lean=-0.2), 0.85), thief(lean=-0.1)]
    die = death(thief(lean=0.2), 111, [WHITE, C("#e6fffb"), C("#8ffff0"), C("#5cb89a")])
    s = sheet_of(32, 32, [16, None], [("idle", idle, dict(fps=6)), ("walk", walk, dict(fps=14)),
                                    ("telegraph", tele, dict(durations=[0.1, 0.1, 0.16], loop=False)),
                                    ("attack", att, dict(durations=[0.06, 0.08, 0.1, 0.12], loop=False, events=[(1, "hit")])),
                                    ("hurt", hurt, dict(durations=[0.08, 0.12], loop=False)),
                                    ("death", die, dict(durations=[0.06, 0.08, 0.08, 0.1, 0.12, 0.2], loop=False))])
    d = {
        "format": "cosmic.enemy", "id": "voleur_eclat", "name": "Voleur d'éclat",
        "description": "Un petit chapardeur cuirassé de ferraille. Son coup prend à Nova un de ses pouvoirs pendant six "
                       "secondes (son icône grisée) ; abattu, il le rend aussitôt. Ses deux plaques cèdent avant lui, "
                       "mais il a le dos nu. Il suit le chaman de cendre : son chef tombé, il s'enfuit.",
        "family": "fast", "animation": "animation.json", "size": [14, 18], "hp": 3, "contactDamage": 1, "speed": 60,
        "chaseSpeedMultiplier": 1.7, "detectionRange": 200, "attackRange": 60, "loseRange": 340,
        "movement": "patrol", "reaction": "chase", "fleeHealthRatio": 0.34,
        "attacks": [{"id": "chapardage", "name": "Chapardage", "type": "lunge", "damage": 1, "range": 70, "minRange": 16,
                     "telegraph": 0.4, "active": 0.3, "recover": 0.5, "cooldown": 2.0, "lungeSpeed": 240, "sound": "sounds/dash.wav"}],
        "stealPower": {"seconds": 6},
        "packId": "bande_du_chaman",
        "armorPlates": {"plates": 2, "plateHp": 1, "weakBack": True},
        "rewards": {"score": 140, "drops": [{"type": "shard", "chance": 0.5}]},
        "light": {"color": "#39f0d8", "radius": 18},
    }
    return d, s


def demo_packages():
    """id -> (definition, sheet), in their order of publication (the totem before its chaman)."""
    out = {}
    for fn in (bombillon_package, rebondeur_package, jumeau_package, templier_package, coffre_package, totem_package,
               chaman_package, ombre_package, voleur_package):
        d, s = fn()
        out[d["id"]] = (d, s)
    return out
