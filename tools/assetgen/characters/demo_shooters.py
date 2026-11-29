#!/usr/bin/env python3
"""Four demonstration entities of the « projectiles à comportement » (docs/ENEMY_FORMAT.md § 3.2), as `.cenemy`
packages (enemy.json, animation.json, sprite.png): made here, sprites included, deterministic (no randomness;
the ZIP entries carry a fixed date).

  grenadier               « Grenadier »: lobs grenades that bounce, lie and blow (fuse, bounces), and sticky ones
  lanceur_lames           « Lanceur de lames »: a boomerang blade, and a crown of blades that circle it first
  semeur_mines            « Semeur de mines »: a drone that drops proximity mines and fire comets with a trail
  tourelle_fragmentation  « Tourelle à fragmentation »: shells that slow, hang and burst, bubbles to pop, an orb
                          that bounces off the walls (Nova's blow parries it)

Sheets of 24 × 24 frames, pivot [12, 24], drawn facing right: idle, move (not the turret), telegraph, attack, hurt,
death. They are not the game's: an administrator imports them (ADMINISTRATION › Ennemis › Importer…); the tests
keep a copy (tests/data/enemy_shots/, tests/test_enemy_shots.cpp).

Run from the repository root:
    python3 tools/assetgen/characters/demo_shooters.py [--out DIR]   # default: tests/data/enemy_shots
    python3 tools/assetgen/characters/demo_shooters.py --check        # the copies are the generator's output
"""
import io
import json
import math
import os
import sys
import zipfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

from common.palette import hex_rgba  # noqa: E402
from raster import Canvas, Mat  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
FIXTURES = os.path.join(REPO, "tests", "data", "enemy_shots")
FW = FH = 24
TAU = 2 * math.pi
Hx = hex_rgba
DATE = (2026, 11, 29, 12, 0, 0)

ARMOR = Mat([Hx('#b8cc84'), Hx('#86a052'), Hx('#5a7236'), Hx('#34461f')], name="ds_armor", thresholds=[0.84, 0.6, 0.36])
IRON = Mat([Hx('#aab6c6'), Hx('#717f92'), Hx('#4a5668'), Hx('#2b3342')], name="ds_iron", thresholds=[0.84, 0.6, 0.36])
STEEL = Mat([Hx('#ffffff'), Hx('#d0dbe6'), Hx('#93a4b8'), Hx('#5b6a80')], name="ds_steel", thresholds=[0.84, 0.6, 0.36])
PLUM = Mat([Hx('#d49ae8'), Hx('#9a5cc0'), Hx('#683a90'), Hx('#3e2258')], name="ds_plum", thresholds=[0.84, 0.6, 0.36])
RUST = Mat([Hx('#ffb27a'), Hx('#d0703a'), Hx('#8e4422'), Hx('#572812')], name="ds_rust", thresholds=[0.84, 0.6, 0.36])
VISOR = Mat([Hx('#e6fffb'), Hx('#8ffff0'), Hx('#39f0d8')], emissive=True, outline=None, name="ds_visor", thresholds=[0.75, 0.45])
EYE = Mat([Hx('#ffe0d0'), Hx('#ff4d4d'), Hx('#b01e2a')], emissive=True, outline=None, name="ds_eye", thresholds=[0.75, 0.45])
GLOW = Mat([Hx('#ffffff'), Hx('#fff0b0'), Hx('#ffb347')], emissive=True, outline=None, name="ds_glow", thresholds=[0.7, 0.4])
OLIVE = Mat([Hx('#9fb86a'), Hx('#6d8a42'), Hx('#4a6230')], name="ds_olive", thresholds=[0.72, 0.42])
DARK = Mat([Hx('#3a4252'), Hx('#232a36')], name="ds_dark", thresholds=[0.5])


# ------------------------------------------------------------------ poses

def hurt_tint(img, k):
    """A hit: the sprite whitened (k 0..1)."""
    out = img.copy().astype(np.float32)
    a = out[:, :, 3:4] > 0
    out[:, :, :3] = np.where(a, out[:, :, :3] + (255 - out[:, :, :3]) * k, out[:, :, :3])
    return out.clip(0, 255).astype(np.uint8)


def death_frames(base, n=5):
    """It sinks and breaks up: lower, thinner, pixels gone in a fixed pattern."""
    out = []
    ys, xs = np.mgrid[0:FH, 0:FW]
    for i in range(n):
        k = (i + 1) / n
        img = np.zeros_like(base)
        drop = int(round(k * 6))
        img[drop:, :] = base[:FH - drop, :]
        holes = ((xs * 7 + ys * 13) % 10) < k * 10
        img[holes] = 0
        img = hurt_tint(img, 0.35 * (1 - k))
        out.append(img)
    return out


def grenadier(pose, f):
    """A squat soldier-robot, a helmet with its visor, a backpack of grenades; it throws with its right arm."""
    cv = Canvas(FW, FH)
    bob = [0, 1, 0, -1][f % 4] if pose == "idle" else 0
    step = math.sin(TAU * f / 4) if pose == "move" else 0.0
    # legs
    for k, side in enumerate((-1, 1)):
        cv.part()
        cv.capsule((12.0 + side * 2.5, 17.0), (12.0 + side * 2.5 + step * 2.0 * side, 22.5), 1.6, 1.4, IRON)
    # backpack of grenades (behind, to the left)
    cv.part()
    cv.rect(4, 9 + bob, 9, 17 + bob, IRON)
    for gy in (10, 13):
        cv.part()
        cv.disc((5.5, gy + 1.0 + bob), 1.6, OLIVE)
    # body
    cv.part()
    cv.ellipse((12.0, 13.5 + bob), 5.0, 4.6, ARMOR)
    # helmet and visor
    cv.part()
    cv.ellipse((12.5, 7.5 + bob), 4.4, 3.8, ARMOR)
    cv.part(line=False)
    cv.rect(13, 7 + bob, 17, 9 + bob, VISOR)
    # throwing arm and its grenade
    if pose == "telegraph":
        hand = (13.0 - f * 1.5, 3.0 + bob)  # raised behind the head
    elif pose == "attack":
        hand = (18.0 + f * 1.2, 9.0 + f * 1.5 + bob)  # swung forward
    else:
        hand = (17.0, 15.0 + bob)
    cv.part()
    cv.capsule((14.0, 12.0 + bob), hand, 1.4, 1.2, IRON)
    if pose in ("telegraph", "attack") and not (pose == "attack" and f >= 1):
        cv.part()
        cv.disc(hand, 2.0, OLIVE)
        cv.part(line=False)
        cv.disc((hand[0], hand[1] - 1.8), 0.8, EYE)
    return cv.render()


def lanceur(pose, f):
    """A slim mantis-robot, two blade arms; it throws one in a sweep."""
    cv = Canvas(FW, FH)
    bob = [0, 0, 1, 1][f % 4] if pose == "idle" else 0
    step = math.sin(TAU * f / 4) if pose == "move" else 0.0
    for side in (-1, 1):
        cv.part()
        cv.capsule((11.0 + side * 2.0, 15.0), (11.0 + side * 3.0 + step * 2.5 * side, 22.5), 1.2, 1.0, DARK)
    cv.part()
    cv.capsule((11.0, 15.0 + bob), (12.0, 8.0 + bob), 2.6, 2.2, PLUM)
    cv.part()
    cv.ellipse((13.5, 5.5 + bob), 3.4, 2.6, PLUM)
    cv.part(line=False)
    cv.disc((15.0, 5.0 + bob), 1.0, VISOR)
    if pose == "telegraph":
        tips = [(4.0 - f, 4.0 + bob), (6.0 - f, 2.0 + bob)]
    elif pose == "attack":
        tips = [(20.0 + f, 9.0 + f * 2 + bob), (8.0, 4.0 + bob)]
    else:
        tips = [(19.0, 12.0 + bob), (17.0, 15.0 + bob)]
    for k, tip in enumerate(tips):
        sh = (12.5, 9.5 + bob)
        elbow = ((sh[0] + tip[0]) / 2 + (1.5 if k else -1.5), (sh[1] + tip[1]) / 2 - 2.0)
        cv.part()
        cv.capsule(sh, elbow, 1.0, 0.9, DARK)
        if not (pose == "attack" and k == 0 and f >= 1):
            cv.part()
            cv.chain([elbow, ((elbow[0] + tip[0]) / 2, (elbow[1] + tip[1]) / 2 - 0.8), tip], [1.4, 1.3, 0.4], STEEL)
    return cv.render()


def semeur(pose, f):
    """A round drone, its rotor turning, its red eye; a hatch under it opens to drop a mine."""
    cv = Canvas(FW, FH)
    hover = [0, 1, 1, 0][f % 4]
    cy = 15.0 + hover
    # rotor (turning: its blades shorten and lengthen)
    span = [7.0, 3.0, 7.0, 3.0][f % 4]
    cv.part()
    cv.capsule((12.0 - span, 7.0 + hover), (12.0 + span, 7.0 + hover), 0.9, 0.9, STEEL)
    cv.part()
    cv.rect(11, 7 + hover, 13, 10 + hover, IRON)
    cv.part()
    cv.ellipse((12.0, cy), 7.0, 5.2, RUST)
    cv.part(line=False)
    cv.disc((15.5, cy - 0.5), 1.6, EYE)
    # hatch
    open_ = (pose == "telegraph" and f >= 1) or pose == "attack"
    cv.part()
    if open_:
        cv.rect(8, int(cy + 4), 10, int(cy + 7), IRON)
        cv.rect(14, int(cy + 4), 16, int(cy + 7), IRON)
        if pose == "telegraph" or f == 0:
            cv.part()
            cv.ellipse((12.0, cy + 6.0), 2.6, 2.0, OLIVE)
    else:
        cv.rect(8, int(cy + 4), 16, int(cy + 6), IRON)
    # feet of the frame: it flies, its box's bottom is the pivot (nothing drawn there)
    return cv.render()


def tourelle(pose, f):
    """A turret: a base, a dome, a barrel to the right that glows (telegraph) and recoils (attack)."""
    cv = Canvas(FW, FH)
    cv.part()
    cv.poly([(4.0, 23.5), (20.0, 23.5), (17.0, 17.5), (7.0, 17.5)], IRON)
    recoil = [2.0, 1.0, 0.0][f] if pose == "attack" and f < 3 else 0.0
    cv.part()
    cv.capsule((12.0, 13.0), (21.5 - recoil, 12.0), 1.9, 1.7, STEEL)
    cv.part()
    cv.ellipse((11.5, 14.0), 6.0, 4.8, IRON)
    cv.part(line=False)
    cv.rect(9, 12, 13, 14, VISOR if pose != "telegraph" else EYE)
    if pose == "telegraph" or (pose == "attack" and f == 0):
        cv.part(line=False)
        cv.disc((22.0 - recoil, 12.0), 1.4 + 0.4 * (f % 2), GLOW)
    if pose == "idle" and f % 2 == 1:
        cv.part(line=False)
        cv.disc((11.5, 10.0), 0.8, VISOR)
    return cv.render()


DRAW = {"grenadier": grenadier, "lanceur_lames": lanceur, "semeur_mines": semeur, "tourelle_fragmentation": tourelle}


def sheet(entity, moves):
    draw = DRAW[entity]
    clips = [("idle", 4, 8, True), ("telegraph", 3, 8, False), ("attack", 3, 12, False), ("hurt", 2, 10, False),
             ("death", 5, 9, False)]
    if moves:
        clips.insert(1, ("move", 4, 10, True))
    rows = []
    meta = {}
    for r, (name, n, fps, loop) in enumerate(clips):
        if name == "hurt":
            base = draw("idle", 0)
            frames = [hurt_tint(base, 0.75), hurt_tint(base, 0.3)]
        elif name == "death":
            frames = death_frames(draw("idle", 0), n)
        else:
            frames = [draw(name, i) for i in range(n)]
        rows.append(frames)
        clip = {"row": r, "count": n, "fps": fps, "loop": loop}
        if name == "attack":
            clip["events"] = [{"frame": 0, "name": "hit"}]
        meta[name] = clip
    cols = max(len(fr) for fr in rows)
    img = np.zeros((FH * len(rows), FW * cols, 4), np.uint8)
    for r, frames in enumerate(rows):
        for c, fr in enumerate(frames):
            img[r * FH:(r + 1) * FH, c * FW:(c + 1) * FW] = fr
    anim = {"texture": "sprite.png", "frameWidth": FW, "frameHeight": FH, "pivot": [12, 24], "clips": meta}
    return img, anim


# ------------------------------------------------------------------ definitions

COMMON_POWERS = {"teleport": {"enabled": False, "cooldown": 4, "range": 110}, "defend": {"enabled": False, "duration": 1.2, "cooldown": 3.5},
                 "reinforcements": {"enabled": False, "radius": 220}}


def definitions():
    return [
        {
            "format": "cosmic.enemy", "id": "grenadier", "name": "Grenadier",
            "description": "Il lance des grenades qui rebondissent, se posent et explosent à la fin de leur compte à rebours, "
                           "et d'autres qui collent aux murs. Frappez une grenade pour l'éloigner.",
            "family": "ground", "animation": "animation.json", "size": [14, 20], "hp": 6, "contactDamage": 1, "speed": 34,
            "detectionRange": 260, "attackRange": 240, "loseRange": 380, "movement": "patrol", "reaction": "keepDistance",
            "preferredDistance": 170,
            "attacks": [
                {"id": "grenade", "name": "Grenade", "type": "arc", "damage": 2, "range": 260, "minRange": 40, "telegraph": 0.6,
                 "active": 0.15, "recover": 0.6, "cooldown": 2.6, "projectile": "grenade", "projectileSpeed": 220, "gravity": 520,
                 "projectileRadius": 4.5, "explosionRadius": 40, "knockback": 260, "origin": [5, -18], "fuse": 2.4, "bounces": 3,
                 "bounceSpeed": 0.8, "bounceDamping": 0.45},
                {"id": "grenade_collante", "name": "Grenade collante", "type": "projectile", "damage": 2, "range": 220,
                 "telegraph": 0.7, "active": 0.15, "recover": 0.7, "cooldown": 4.5, "weight": 0.6, "projectile": "sticky_glob",
                 "projectileSpeed": 200, "gravity": 120, "explosionRadius": 34, "origin": [5, -18], "sticky": 2, "fuse": 2.2},
            ],
            "powers": COMMON_POWERS, "rewards": {"score": 220, "drops": [{"type": "energy_orb", "chance": 0.4}]},
            "light": {"color": "#b8cc84", "radius": 34},
        },
        {
            "format": "cosmic.enemy", "id": "lanceur_lames", "name": "Lanceur de lames",
            "description": "Ses lames reviennent à lui : elles blessent à l'aller comme au retour. Sa couronne de lames "
                           "tourne autour de lui avant de fondre sur vous.",
            "family": "fast", "animation": "animation.json", "size": [12, 20], "hp": 5, "contactDamage": 1, "speed": 52,
            "detectionRange": 280, "attackRange": 220, "loseRange": 400, "movement": "patrol", "reaction": "keepDistance",
            "preferredDistance": 150,
            "attacks": [
                {"id": "lame", "name": "Lame boomerang", "type": "projectile", "damage": 1, "range": 230, "telegraph": 0.55,
                 "active": 0.15, "recover": 0.5, "cooldown": 2.2, "projectile": "blade_boomerang", "projectileSpeed": 230,
                 "projectileRadius": 5, "origin": [6, -12], "boomerang": True},
                {"id": "couronne", "name": "Couronne de lames", "type": "projectile", "damage": 1, "range": 200,
                 "telegraph": 0.6, "active": 0.2, "recover": 0.9, "cooldown": 5, "weight": 0.7, "projectile": "blade_boomerang",
                 "projectileSpeed": 210, "count": 3, "projectileRadius": 4.5, "orbitFirst": 1.4, "orbitRadius": 24, "pierce": 1},
            ],
            "powers": COMMON_POWERS, "rewards": {"score": 200, "drops": [{"type": "energy_orb", "chance": 0.4}]},
            "light": {"color": "#d49ae8", "radius": 30},
        },
        {
            "format": "cosmic.enemy", "id": "semeur_mines", "name": "Semeur de mines",
            "description": "Ce drone sème des mines de proximité qui s'arment au sol, et lance des comètes qui "
                           "accélèrent en laissant une traînée de feu.",
            "family": "flying", "animation": "animation.json", "size": [16, 14], "hp": 5, "contactDamage": 1, "speed": 50,
            "flying": True, "detectionRange": 280, "attackRange": 240, "loseRange": 420, "needsLineOfSight": False,
            "movement": "fly", "reaction": "keepDistance", "preferredDistance": 140,
            "attacks": [
                {"id": "mine", "name": "Mine de proximité", "type": "arc", "damage": 2, "range": 240, "telegraph": 0.6,
                 "active": 0.15, "recover": 0.6, "cooldown": 3, "projectile": "mine", "projectileSpeed": 150, "gravity": 420,
                 "projectileRadius": 5, "explosionRadius": 42, "knockback": 260, "origin": [0, -2], "mine": True,
                 "armSeconds": 0.8, "triggerRadius": 34},
                {"id": "comete", "name": "Comète de feu", "type": "projectile", "damage": 1, "range": 260, "telegraph": 0.7,
                 "active": 0.15, "recover": 0.6, "cooldown": 3.6, "weight": 0.8, "projectile": "comet", "projectileSpeed": 60,
                 "origin": [6, -7], "accel": 420, "maxSpeed": 300, "trail": "fire", "trailDuration": 2.4, "trailSpacing": 16,
                 "trailDamage": 1},
            ],
            "powers": COMMON_POWERS, "rewards": {"score": 220, "drops": [{"type": "health_orb", "chance": 0.25}]},
            "light": {"color": "#ff9a5a", "radius": 36},
        },
        {
            "format": "cosmic.enemy", "id": "tourelle_fragmentation", "name": "Tourelle à fragmentation",
            "description": "Ses obus ralentissent, s'arrêtent et éclatent en fragments. Elle souffle aussi des bulles à "
                           "crever, et un orbe qui ricoche : renvoyez-le-lui d'un coup.",
            "family": "turret", "animation": "animation.json", "size": [16, 14], "hp": 10, "contactDamage": 1, "speed": 0,
            "detectionRange": 300, "attackRange": 280, "loseRange": 420, "movement": "stationary", "reaction": "none",
            "attacks": [
                {"id": "obus", "name": "Obus à fragmentation", "type": "projectile", "damage": 1, "range": 280,
                 "telegraph": 0.7, "active": 0.15, "recover": 0.7, "cooldown": 3, "projectile": "wave_orb", "projectileSpeed": 240,
                 "origin": [10, -12], "accel": -260, "split": 6, "splitSpeed": 150, "splitProjectile": "shard_small",
                 "splitDamage": 1},
                {"id": "bulles", "name": "Bulles", "type": "spread", "damage": 1, "range": 240, "telegraph": 0.6,
                 "active": 0.15, "recover": 0.8, "cooldown": 4, "weight": 0.8, "projectile": "bubble", "projectileSpeed": 70,
                 "count": 3, "spread": 16, "lead": 0.3, "projectileRadius": 5.5, "origin": [10, -12], "wave": 14,
                 "waveFrequency": 1.2, "shotHp": 2},
                {"id": "orbe", "name": "Orbe ricochet", "type": "projectile", "damage": 1, "range": 280, "telegraph": 0.6,
                 "active": 0.15, "recover": 0.6, "cooldown": 3.5, "weight": 0.7, "projectile": "wave_orb", "projectileSpeed": 190,
                 "origin": [10, -12], "bounces": 4, "bounceSpeed": 0.95, "bounceOnPlayerAttack": True},
            ],
            "powers": COMMON_POWERS, "rewards": {"score": 260, "drops": [{"type": "energy_orb", "chance": 0.5}]},
            "light": {"color": "#8ffff0", "radius": 34},
        },
    ]


def _png(img):
    buf = io.BytesIO()
    Image.fromarray(img, "RGBA").save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def _json(obj):
    return (json.dumps(obj, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def packages():
    """{id: bytes of its .cenemy}."""
    out = {}
    for d in definitions():
        img, anim = sheet(d["id"], d["movement"] != "stationary")
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
            for name, data in (("enemy.json", _json(d)), ("animation.json", _json(anim)), ("sprite.png", _png(img))):
                info = zipfile.ZipInfo(name, date_time=DATE)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o644 << 16
                z.writestr(info, data)
        out[d["id"]] = buf.getvalue()
    return out


def check():
    errs = []
    a, b = packages(), packages()
    if a != b:
        errs.append("two renders differ (not deterministic)")
    for k, data in a.items():
        path = os.path.join(FIXTURES, k + ".cenemy")
        if not os.path.exists(path):
            errs.append("%s: missing (python3 tools/assetgen/characters/demo_shooters.py)" % path)
        elif open(path, "rb").read() != data:
            errs.append("%s: not the generator's output (regenerate)" % path)
    return errs


def main(argv):
    if argv[:1] == ["--check"]:
        e = check()
        print("\n".join(e) or "OK")
        return 1 if e else 0
    out = argv[argv.index("--out") + 1] if "--out" in argv else FIXTURES
    os.makedirs(out, exist_ok=True)
    for k, data in packages().items():
        path = os.path.join(out, k + ".cenemy")
        with open(path, "wb") as f:
            f.write(data)
        print(path, len(data))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
