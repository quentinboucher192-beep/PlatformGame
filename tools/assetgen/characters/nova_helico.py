#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheet of Nova's last form, the Hélicoptère (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_helico.py
    python3 tools/assetgen/characters/nova_helico.py --scale 4 --out DIR   # the same sheet 4 times finer (or 2)

sprites/player/nova_helico.png + animations/nova_helico.json: 32x32 frames, pivot [16, 32] — Nova's own frame. 2.235:
no longer a cabin but Nova herself (nova_rig, posed as in nova.py), her helmet crowned with a rotor in the colours of
her suit: a short mast on top of the helmet, a hub that glows the cyan of her core, two blades of the suit's darkest
grey tipped with cyan, drawn at the angle of the frame (they turn) and, turning fast, a faint disc. On the ground she
stands, the rotor idling; lifting, her body leans forward, her arms stretched back, her legs bent, the rotor a blur;
diving, head first. Its own clips (idle, run, fly, jump, fall, dive, land, hurt, death, respawn, victory); every
other clip of Nova's sheet is an alias of one of these rows, so that the game finds a clip whatever her state.

The ×K versions (docs/ASSET_OVERRIDES.md § 8) are the image alone, in DIR/sprites/player/: the same pixels redrawn
finer with rounded stairs (nova_formes.finer), never blurred. No existing image is rewritten by this script but its
own (sprites/player/nova_helico.png, animations/nova_helico.json, at ×1).
"""
import math
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import effects as FX  # noqa: E402
import materials as M  # noqa: E402
import nova_formes  # noqa: E402  (its finer(), at_scale() and write(): the same method as the other forms)
from nova_rig import Pose, Xf, draw  # noqa: E402
from sheet import Sheet  # noqa: E402

FW, FH = 32, 32
TAU = 2 * math.pi
GROUND = 30.0  # the ankle row standing (her boots cover rows 30-31), as nova.py


def helmet(p):
    """Where her helmet is in the frame (its centre) and which way its top points (unit vector), as nova_rig.draw
    places it: the same formulas, then the pose's transform."""
    lean, hip, bob = p.lean, p.hip, p.bob
    up = (math.sin(lean), -math.cos(lean))
    rt = (math.cos(lean), math.sin(lean))
    neck = (hip[0] + rt[0] * 0.4 + up[0] * 6.4, hip[1] + rt[1] * 0.4 + up[1] * 6.4 + bob)
    helm = (neck[0] + up[0] * 5.0 + p.head[0] + rt[0] * 0.3, neck[1] + up[1] * 5.0 + p.head[1])
    X = Xf(p)
    c = X(helm)
    tip = X((helm[0] + up[0], helm[1] + up[1]))
    d = (tip[0] - c[0], tip[1] - c[1])
    n = math.hypot(*d) or 1.0
    return c, (d[0] / n, d[1] / n)


def rotor(img, p, blade, blur=False, stopped=False):
    """Her rotor over the helmet of pose `p`: a mast of two pixels along the helmet's top, the hub, two blades across
    it, their reach the cosine of `blade` (seen edge-on, they turn), a faint disc behind them when they turn fast.
    Drawn over the rig's frame; the new pixels get the rig's outline."""
    from common.palette import CYAN, OUTLINE, SUIT
    before = img[..., 3] == 255
    c, u = helmet(p)
    across = (-u[1], u[0])  # perpendicular to the mast (the blades' line)
    if across[0] < 0:
        across = (-across[0], -across[1])
    top = (c[0] + u[0] * 5.4, c[1] + u[1] * 5.4)

    def put(x, y, col, a=255):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < FW and 0 <= y < FH and (a == 255 or img[y, x, 3] == 0):
            img[y, x] = (col[0], col[1], col[2], a)

    for k in (0.5, 1.5):  # the mast
        put(top[0] + u[0] * k, top[1] + u[1] * k, SUIT[3])
    hub = (top[0] + u[0] * 2.6, top[1] + u[1] * 2.6)
    if blur:  # the disc of the blades turning fast
        for s in range(-10, 11):
            put(hub[0] + across[0] * s, hub[1] + across[1] * s - 0.6, CYAN[0], 80)
    reach = 0.0 if stopped else 9.5 * abs(math.cos(blade))
    if stopped:  # still: one blade across, seen whole
        reach = 9.5
    n = int(math.ceil(reach))
    for s in range(-n, n + 1):
        if abs(s) > reach + 0.01:
            continue
        far = abs(s) / 9.5
        col = CYAN[1] if far > 0.82 else SUIT[3] if far > 0.3 else SUIT[2]
        put(hub[0] + across[0] * s, hub[1] + across[1] * s, col)
    put(hub[0], hub[1], CYAN[1])  # the hub: her core's light
    # Outline: every empty pixel touching a new full one (the faint disc casts none).
    solid = img[..., 3] == 255
    new = solid & ~before
    near = np.zeros_like(new)
    near[1:, :] |= new[:-1, :]
    near[:-1, :] |= new[1:, :]
    near[:, 1:] |= new[:, :-1]
    near[:, :-1] |= new[:, 1:]
    edge = near & (img[..., 3] < 255)
    img[edge] = (OUTLINE[0], OUTLINE[1], OUTLINE[2], 255)
    return img


def frame(p, blade, blur=False, stopped=False):
    return rotor(draw(p), p, blade, blur=blur, stopped=stopped)


SPIN = [i * math.pi / 4 for i in range(4)]  # the rotor's four angles (it looks the same every half turn)


# ------------------------------------------------------------------------------------------------------- poses
def idle_pose(i):
    b = [0, 0, 1, 1][i]
    return Pose(bob=b, scarf_phase=TAU * i / 4, scarf_amp=0.22, scarf_ang=2.9, hand_f=(19.0, 25.0 + b), hand_b=(13.0, 25.0 + b))


RUN_F = [(4, 0), (-1, 0), (-5, -3), (2, -4)]
RUN_BOB = [0, 0, 0, -1]


def run_pose(i):
    """On the ground, pushing ahead under her rotor: Nova's run, the arms a little back."""
    fx, fy = RUN_F[i]
    bx, by = RUN_F[(i + 2) % 4]
    b = RUN_BOB[i]
    s = fx / 5.0
    return Pose(hip=(16.0, 26.0 + b), lean=0.3, foot_f=(16 + fx, GROUND + fy), foot_b=(15 + bx, GROUND + by),
                toe_f=0.5 if fy < 0 else 0.0, toe_b=0.5 if by < 0 else 0.0,
                hand_f=(17.0 - 3.0 * s, 24.0 + b), hand_b=(14.0 + 3.0 * s, 24.0 + b),
                scarf_ang=3.05, scarf_curl=0.0, scarf_amp=0.32, scarf_len=7, scarf_phase=TAU * i / 4)


def fly_pose(i, lean=0.62, lift=0.0):
    """Lifted by her rotor: the body leaned forward, the arms stretched back along it, the legs bent under her, the
    scarf streaming behind. `lift` raises the whole of her (px)."""
    w = [0.0, 0.6, 1.0, 0.6][i]
    return Pose(hip=(15.0, 24.0 - lift), lean=lean, tilt=0.15,
                foot_f=(13.0, 28.5 - lift + w * 0.5), foot_b=(10.5, 27.5 - lift - w * 0.5), toe_f=1.1, toe_b=1.2, knee_f=1, knee_b=1,
                hand_f=(11.5, 20.5 - lift + w * 0.4), hand_b=(10.0, 21.5 - lift - w * 0.4), elbow_f=1, elbow_b=1,
                scarf_ang=3.1, scarf_curl=0.02, scarf_amp=0.3, scarf_len=7, scarf_phase=TAU * i / 4)


def fall_pose(i):
    """Coming down, the rotor slowing her: upright, the legs hanging bent, the arms a little out."""
    w = [0, 1, 0, -1][i]
    return Pose(hip=(16.0, 24.5), lean=0.08, foot_f=(17.5, 29.0), foot_b=(14.0, 29.5), toe_f=0.6, toe_b=0.9, knee_f=1, knee_b=1,
                hand_f=(21.0, 21.5 - 0.5 * w), hand_b=(11.0, 22.0 + 0.5 * w),
                scarf_ang=-2.0, scarf_curl=0.0, scarf_amp=0.35, scarf_len=6, scarf_phase=TAU * i / 4)


def dive_pose(i):
    """Diving: head first, the body tipped far forward, the arms tight back, the legs together behind."""
    w = [0.0, 0.5, 0.0, -0.5][i]
    return Pose(hip=(13.0, 21.0), lean=1.05, tilt=0.35, foot_f=(8.5, 22.5 + w), foot_b=(7.5, 21.0 + w), toe_f=1.6, toe_b=1.7,
                hand_f=(10.5, 24.0), hand_b=(9.0, 23.0), elbow_f=1, elbow_b=1,
                scarf_ang=-2.6, scarf_curl=0.0, scarf_amp=0.28, scarf_len=7, scarf_phase=TAU * i / 4)


ALIASES = {
    "walk": "run", "double_jump": "fly", "wall_slide": "fall", "climb": "fly", "glide": "fall", "swim": "fall",
    "pound_dive": "dive", "grapple_pull": "fly", "air_attack": "fly", "air_attack_up": "fly", "air_attack_down": "fly",
    "slide": "run", "dash": "run", "crouch": "land", "attack": "idle", "attack_up": "idle", "cast": "idle", "interact": "idle",
    "pound_land": "land", "shoot": "idle", "grapple": "idle", "ride": "idle", "ride_cast": "idle", "ride_hurt": "hurt",
}


def build(scale=1):
    sh = Sheet("sprites/player/nova_helico.png", FW, FH, [16, 32])
    sh.add("idle", [frame(idle_pose(i), SPIN[i] * 0.35) for i in range(4)], fps=6)  # the rotor idling
    sh.add("run", [frame(run_pose(i), SPIN[i] * 0.7) for i in range(4)], fps=12)
    sh.add("fly", [frame(fly_pose(i, lift=1.0 if i % 2 else 0.0), SPIN[i], blur=True) for i in range(4)], fps=16)
    sh.add("jump", [frame(fly_pose(i, lean=0.4), SPIN[i], blur=True) for i in range(4)], fps=16)
    sh.add("fall", [frame(fall_pose(i), SPIN[i] * 0.6) for i in range(4)], fps=10)
    sh.add("dive", [frame(dive_pose(i), SPIN[i] * 0.5) for i in range(4)], fps=12)
    land = [
        Pose(hip=(16, 28.5), lean=0.22, foot_f=(19, 30), foot_b=(13, 30), hand_f=(20, 27), hand_b=(11, 26), squash=0.9,
             scarf_ang=-2.0, scarf_curl=0.25),
        Pose(hip=(16, 27.0), lean=0.1, foot_f=(18, 30), foot_b=(14, 30), hand_f=(19, 26), hand_b=(12, 26), squash=0.96,
             scarf_ang=2.4, scarf_curl=0.2, scarf_phase=1.0),
    ]
    sh.add("land", [frame(land[0], SPIN[0]), frame(land[1], SPIN[1] * 0.5)], durations=[0.06, 0.08], loop=False, next="idle")
    hurt = [
        Pose(hip=(15, 26), lean=-0.38, head=(-1, 0), tilt=-0.35, foot_f=(18, 29), foot_b=(13, 30), toe_f=0.4,
             hand_f=(21, 18), hand_b=(10, 19), scarf_ang=0.2, scarf_curl=0.1, scarf_amp=0.3, visor=M.RED_GLOW),
        Pose(hip=(15, 26.5), lean=-0.25, tilt=-0.2, foot_f=(18, 30), foot_b=(13, 30), hand_f=(20, 21), hand_b=(11, 22),
             scarf_ang=1.0, scarf_curl=0.15, scarf_amp=0.3, scarf_phase=1.5),
        Pose(hip=(16, 26.5), lean=-0.08, foot_f=(18, 30), foot_b=(14, 30), hand_f=(19, 24), hand_b=(13, 24),
             scarf_ang=2.2, scarf_curl=0.15, scarf_phase=3.0),
    ]
    hurt_frames = [frame(hurt[0], 0.0, stopped=True), frame(hurt[1], SPIN[1] * 0.3), frame(hurt[2], SPIN[2] * 0.3)]
    hurt_frames[0] = FX.flash(hurt_frames[0], amount=0.35)
    sh.add("hurt", hurt_frames, durations=[0.08, 0.1, 0.12], loop=False)
    down = Pose(hip=(15, 29), lean=0.45, tilt=0.6, head=(0.5, 0.5), foot_f=(20, 30), foot_b=(12, 30), knee_b=1,
                hand_f=(20, 28), hand_b=(12, 28), scarf_ang=2.0, scarf_curl=0.3)
    first = FX.flash(frame(hurt[0], 0.0, stopped=True), amount=0.35)
    base = frame(down, 0.0, stopped=True)
    death = [first, base] + [FX.dissolve(base, t, seed=7, rise=16, drift=3, life=0.5) for t in (0.2, 0.45, 0.7, 0.95)]
    sh.add("death", death, durations=[0.12, 0.12, 0.12, 0.12, 0.12, 0.3], loop=False)
    stand = frame(idle_pose(0), SPIN[0] * 0.35)
    sh.add("respawn", [FX.dissolve(stand, t, seed=11, rise=-14, drift=3, top_first=False, life=0.5) for t in (1.05, 0.8, 0.55, 0.3, 0.1, 0.0)],
           durations=[0.08] * 5 + [0.12], loop=False)
    cheer = [
        Pose(hip=(16, 28), lean=0.15, foot_f=(18, 30), foot_b=(14, 30), hand_f=(18, 27), hand_b=(13, 27), squash=0.93, scarf_ang=2.7),
        Pose(hip=(16, 25.5), foot_f=(17, 29), foot_b=(15, 29.5), toe_f=0.7, toe_b=0.8, knee_f=1, knee_b=1,
             hand_f=(20, 16), hand_b=(12, 19), scarf_ang=1.9, scarf_curl=0.1, scarf_phase=1),
        Pose(hip=(16, 25.5), foot_f=(18, 28.5), foot_b=(14, 29), toe_f=0.5, toe_b=0.6, knee_f=1, knee_b=1,
             hand_f=(23, 12), hand_b=(10, 20), fist=True, scarf_ang=2.3, scarf_phase=2),
        Pose(hip=(16, 25.5), foot_f=(18, 28.5), foot_b=(14, 29), toe_f=0.5, toe_b=0.6, knee_f=1, knee_b=1,
             hand_f=(23, 12), hand_b=(10, 20), fist=True, scarf_ang=-2.6, scarf_curl=0.1, scarf_phase=3),
    ]
    sh.add("victory", [frame(cheer[i], SPIN[i] * 0.5) for i in range(4)], durations=[0.1, 0.1, 0.1, 0.2], loop=False)
    meta = sh.meta()
    for name, row in ALIASES.items():
        clip = dict(meta["clips"][row])
        if name in ("attack", "attack_up", "shoot", "pound_land"):
            clip["loop"], clip["next"] = False, "idle"
        meta["clips"][name] = clip
    if scale > 1:  # the same frames, finer
        Sheet.SCALE = scale
        sh.rows = [(n, [nova_formes.at_scale(f, scale) for f in frames], m) for n, frames, m in sh.rows]
    try:
        nova_formes.write(sh, "animations/nova_helico.json", meta)
    finally:
        Sheet.SCALE = 1
    return sh


def main(argv):
    argv = list(argv)
    scale, out = 1, None
    for opt in ("--scale", "--out"):
        if opt in argv:
            i = argv.index(opt)
            value = argv[i + 1]
            del argv[i:i + 2]
            if opt == "--scale":
                scale = int(value)
            else:
                out = value
    assert scale in (1, 2, 4), "--scale 1, 2 or 4"
    assert scale == 1 or out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    nova_formes.SCALE, nova_formes.OUT = scale, out
    build(scale)
    print("  characters/nova_helico")


if __name__ == "__main__":
    main(sys.argv[1:])
