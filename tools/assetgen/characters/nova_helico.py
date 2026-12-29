#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheet of Nova's last form, the Hélicoptère géant (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_helico.py
    python3 tools/assetgen/characters/nova_helico.py --scale 4 --out DIR   # the same sheet 4 times finer (or 2)

sprites/player/nova_helico.png + animations/nova_helico.json: 32x24 frames, pivot [16, 24]. Nova as a helicopter in the
colours of her suit: her helmet is the cabin, its visor the windscreen toward the right; a tail boom behind with its
small rotor, two skids under her, her scarf tied round the boom, and the main rotor on its mast, its two blades drawn
at the angle of the frame (they turn). Its own clips (idle, run, fly, jump, fall, land, hurt, death, respawn, victory);
every other clip of Nova's sheet is an alias of one of these rows, so that the game finds a clip whatever her state.

The ×K versions (docs/ASSET_OVERRIDES.md § 8) are the image alone, in DIR/sprites/player/: the same pixels redrawn
finer with rounded stairs (nova_formes.finer), never blurred. No existing image is rewritten by this script.
"""
import math
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import nova_formes  # noqa: E402  (its finer(), at_scale() and write(): the same method as the other forms)
from sheet import Sheet  # noqa: E402

FW, FH = 32, 24
CX, FLOOR = 18.0, 23.5  # the cabin's centre; the row the skids rest on


def helico(blade=0.0, tilt=0.0, lift=0, tail=0, flash=False, gone=0.0, glint=0, sparks=0, seed=0, blur=False):
    """One frame, facing right. `blade`: the main rotor's angle (radians: its two blades seen edge-on, their length the
    cosine), `tilt`: px the nose dips forward (negative: back), `lift`: px over the floor, `tail`: the scarf's flutter,
    `flash`: struck, `gone` 0..1: how much of it has scattered, `glint`: the windscreen's shine, `sparks`: motes around,
    `blur`: the rotor turning fast (a faint disc behind the blades)."""
    from common.palette import CYAN, OUTLINE, SCARF, SUIT, VISOR
    img = np.zeros((FH, FW, 4), np.uint8)

    def put(x, y, c, a=255):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < FW and 0 <= y < FH and (a == 255 or img[y, x, 3] == 0):
            img[y, x] = (c[0], c[1], c[2], a)

    base = FLOOR - lift
    # The skids: two bars under her, each on two struts.
    for x in range(int(CX - 7), int(CX + 7)):
        put(x, base, SUIT[3])
    put(CX + 7, base - 1, SUIT[3])
    for sx in (CX - 4, CX + 3):
        put(sx, base - 1, SUIT[2])
        put(sx + tilt * 0.1, base - 2, SUIT[2])
    # The cabin: her helmet, wider than tall, its windscreen toward the front.
    cy = base - 7.5
    for y in range(int(cy - 6), int(cy + 5)):
        for x in range(int(CX - 8), int(CX + 8)):
            u, v = (x - CX) / 6.8, (y - cy - (x - CX) * tilt * 0.06) / 4.6
            if u * u + v * v > 1.0:
                continue
            light = -u * 0.4 - v * 0.5
            c = SUIT[0] if light > 0.35 else SUIT[1] if light > -0.15 else SUIT[2]
            if u > 0.2 and -0.8 < v < 0.25:  # the windscreen (her visor)
                near = (u - 0.55 - (0.12 if glint else 0)) ** 2 + (v + 0.45) ** 2
                c = VISOR[1] if near < 0.04 else VISOR[0] if u > 0.38 else CYAN[0]
            put(x, y, c)
    # The tail boom, thinning to its fin and its small rotor.
    for i in range(11):
        x = CX - 7 - i
        y = cy - 0.5 - i * 0.22 - tilt * 0.08 * i
        put(x, y, SUIT[1])
        put(x, y + 1, SUIT[2] if i < 8 else SUIT[3])
    fx, fy = CX - 17, cy - 3 - tilt * 0.9
    for d in range(4):
        put(fx, fy + d - 1, SUIT[2])
    k = abs(math.cos(blade * 2.0))  # the small rotor, turning twice as fast
    for d in range(-2, 3):
        if abs(d) <= 2 * k + 0.3:
            put(fx - 1, fy + d, SUIT[3])
    # Her scarf tied round the boom, its tail flying behind.
    for d in range(2):
        put(CX - 9, cy - 1 + d, SCARF[1])
        put(CX - 10, cy - 1 + d, SCARF[0])
    for i in range(4):
        put(CX - 10 - i, cy + 2 + (1 if (i + tail) % 3 == 0 else 0) + i // 2, SCARF[1] if i < 2 else SCARF[0])
    # The mast and the main rotor: two blades edge-on, their length cos(angle) either side (a hub in the middle).
    mx, my = CX + tilt * 0.4, cy - 6
    put(mx, my + 1, SUIT[3])
    put(mx, my, SUIT[2])
    if blur:
        for x in range(int(mx - 13), int(mx + 14)):
            put(x, my - 1, CYAN[3], 70)
    reach = 13.0 * abs(math.cos(blade))
    for x in range(int(round(mx - reach)), int(round(mx + reach)) + 1):
        far = abs(x - mx) / 13.0
        put(x, my - 1, SUIT[0] if far < 0.6 else SUIT[1])
    put(mx, my - 1, SUIT[3])
    rng = np.random.RandomState(7000 + seed)
    for _ in range(sparks):
        a = rng.rand() * math.tau
        put(CX + math.cos(a) * (10 + rng.rand() * 2), cy + math.sin(a) * (7 + rng.rand()), VISOR[1] if rng.rand() < 0.5 else CYAN[2])
    if flash:
        solid = img[..., 3] > 0
        img[solid, :3] = (img[solid, :3].astype(int) * 0.35 + np.array([255, 255, 255]) * 0.65).astype(np.uint8)
    # Outline: every empty pixel touching a full one (the rotor's faint disc casts none).
    solid = img[..., 3] == 255
    near = np.zeros_like(solid)
    near[1:, :] |= solid[:-1, :]
    near[:-1, :] |= solid[1:, :]
    near[:, 1:] |= solid[:, :-1]
    near[:, :-1] |= solid[:, 1:]
    edge = near & ~solid
    img[edge] = (OUTLINE[0], OUTLINE[1], OUTLINE[2], 255)
    if gone > 0.0:  # it scatters from the skids, a last light where the windscreen was
        mask = np.random.RandomState(96).rand(FH, FW)
        fade = (mask + (np.arange(FH)[:, None] / FH) * 0.6) / 1.6
        lost = fade < gone
        glow = lost & (img[..., 3] > 0) & (fade > gone - 0.12)
        img[lost] = 0
        img[glow] = (VISOR[1][0], VISOR[1][1], VISOR[1][2], 255)
    return img


# Nova's clips the Hélico has no drawing of its own for: the row that stands for each.
ALIASES = {
    "walk": "run", "double_jump": "fly", "wall_slide": "fall", "climb": "fly", "glide": "fall", "swim": "fall",
    "pound_dive": "fall", "grapple_pull": "fly", "air_attack": "fly", "air_attack_up": "fly", "air_attack_down": "fly",
    "slide": "run", "dash": "run", "crouch": "land", "attack": "idle", "attack_up": "idle", "cast": "idle", "interact": "idle",
    "pound_land": "land", "shoot": "idle", "grapple": "idle", "ride": "idle", "ride_cast": "idle", "ride_hurt": "hurt",
}

SPIN = [i * math.pi / 4 for i in range(4)]  # the rotor's four angles (it looks the same every half turn)


def build(scale=1):
    sh = Sheet("sprites/player/nova_helico.png", FW, FH, [16, 24])
    sh.add("idle", [helico(blade=SPIN[i] * 0.5, tail=i, glint=1 if i == 2 else 0) for i in range(4)], fps=6)
    sh.add("run", [helico(blade=SPIN[i], tilt=1.5, tail=i) for i in range(4)], fps=12)
    sh.add("fly", [helico(blade=SPIN[i], lift=1 if i % 2 else 0, tail=i, blur=True) for i in range(4)], fps=16)
    sh.add("jump", [helico(blade=SPIN[i], tilt=-0.5, tail=i, blur=True) for i in range(4)], fps=16)
    sh.add("fall", [helico(blade=SPIN[i] * 0.5, tilt=0.5, tail=i + 1) for i in range(4)], fps=8)
    sh.add("land", [helico(blade=SPIN[0], tilt=-1.0), helico(blade=SPIN[1], tail=1)], durations=[0.06, 0.08],
           loop=False, next="idle")
    sh.add("hurt", [helico(flash=True, tilt=-2.0), helico(blade=SPIN[1], tilt=1.0), helico(blade=SPIN[2])], durations=[0.08, 0.1, 0.12], loop=False)
    sh.add("death", [helico(blade=SPIN[i % 4] * 0.3, tilt=-0.5 * i, flash=i == 0, gone=i / 5.0) for i in range(6)],
           durations=[0.12, 0.12, 0.12, 0.12, 0.12, 0.3], loop=False)
    sh.add("respawn", [helico(blade=SPIN[i % 4], gone=1.0 - (i + 1) / 6.0) for i in range(6)], durations=[0.08] * 5 + [0.12], loop=False)
    sh.add("victory", [helico(blade=SPIN[i], lift=2 if i % 2 else 0, glint=i % 2, sparks=3 if i % 2 else 0, seed=i, tail=i, blur=True)
                       for i in range(4)], durations=[0.1, 0.1, 0.1, 0.2], loop=False)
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
