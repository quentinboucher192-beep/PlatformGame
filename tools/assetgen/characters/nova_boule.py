#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheet of Nova's third form, the Boule (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_boule.py
    python3 tools/assetgen/characters/nova_boule.py --scale 4 --out DIR   # the same sheet 4 times finer (or 2)

sprites/player/nova_boule.png + animations/nova_boule.json: 20x20 frames, pivot [10, 20]. Nova curled into a ball of
14 px in the colours of her suit: her visor (a patch of light) and her scarf (a band around her) turn with her, so
that the roll reads at any speed; the tail of the scarf flies behind. Its own clips (idle, roll, bounce, fall, land,
hurt, death, respawn, victory); every other clip of Nova's sheet is given as an alias of one of these rows, so that
the game finds a clip whatever her state.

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

FW, FH = 20, 20
R = 7.0            # the ball's radius
CX, FLOOR = 9.5, 19.5  # its centre's column; the row its bottom rests on


def boule(turn=0.0, sx=1.0, sy=1.0, lift=0, tail=0, flash=False, gone=0.0, glint=0, sparks=0, seed=0, still=False):
    """One frame, rolling to the right. `turn`: how far it has turned (radians, clockwise on screen), `sx`, `sy`: its
    squash (1: round), `lift`: px over the floor, `tail`: the scarf tail's flutter, `still`: the tail hangs,
    `flash`: struck, `gone` 0..1: how much of it has scattered, `glint`: the visor's shine, `sparks`: motes around."""
    from common.palette import CYAN, OUTLINE, SCARF, SUIT, VISOR
    img = np.zeros((FH, FW, 4), np.uint8)
    rx, ry = R * sx, R * sy
    cy = FLOOR - ry - lift
    ca, sa = math.cos(turn), math.sin(turn)

    def put(x, y, c):
        if 0 <= x < FW and 0 <= y < FH:
            img[y, x] = (c[0], c[1], c[2], 255)

    # The scarf's tail first (the ball is drawn over its root): behind and above, or hanging at rest.
    root = (CX - rx * 0.55, cy - ry * 0.75)
    for i in range(4):
        if still:
            x, y = root[0] - 1 - i * 0.5, root[1] + i * 0.9 + (1 if (i + tail) % 4 == 3 else 0)
        else:
            x, y = root[0] - 1 - i * 1.2, root[1] - 0.4 + (1 if (i + tail) % 3 == 0 else 0) + i * 0.2
        put(int(round(x)), int(round(y)), SCARF[1] if i < 2 else SCARF[0])
    for y in range(FH):
        for x in range(FW):
            u, v = (x - CX) / rx, (y - cy) / ry
            d = u * u + v * v
            if d > 1.0:
                continue
            # The suit: a sphere lit from the upper left.
            light = -u * 0.55 - v * 0.75 + (1.0 - d) * 0.35
            c = SUIT[0] if light > 0.62 else SUIT[1] if light > 0.18 else SUIT[2] if light > -0.32 else SUIT[3]
            # What turns with her: ball coordinates, turned back.
            lx, ly = (x - CX) * ca + (y - cy) * sa, -(x - CX) * sa + (y - cy) * ca
            if abs(lx + 1.0) <= 1.0 and d < 0.97:  # her scarf, a band across
                c = SCARF[1] if light > 0.0 else SCARF[0]
            if (lx - 3.4) ** 2 + (ly * 0.8) ** 2 <= 4.2:  # her visor, a patch of light toward the front
                near = (lx - 3.4 - 0.6 * (1 if glint else 0)) ** 2 + (ly + 0.8) ** 2
                c = VISOR[1] if near <= 1.2 else VISOR[0] if (lx - 3.4) ** 2 + (ly * 0.8) ** 2 <= 2.6 else CYAN[0]
            put(x, y, c)
    rng = np.random.RandomState(4000 + seed)
    for _ in range(sparks):
        a = rng.rand() * math.tau
        put(int(round(CX + math.cos(a) * (R + 2 + rng.rand()))), int(round(cy + math.sin(a) * (R + 1 + rng.rand()))), VISOR[1] if rng.rand() < 0.5 else CYAN[2])
    if flash:
        solid = img[..., 3] > 0
        img[solid, :3] = (img[solid, :3].astype(int) * 0.35 + np.array([255, 255, 255]) * 0.65).astype(np.uint8)
    # Outline: every empty pixel touching a full one.
    solid = img[..., 3] > 0
    near = np.zeros_like(solid)
    near[1:, :] |= solid[:-1, :]
    near[:-1, :] |= solid[1:, :]
    near[:, 1:] |= solid[:, :-1]
    near[:, :-1] |= solid[:, 1:]
    edge = near & ~solid
    img[edge] = (OUTLINE[0], OUTLINE[1], OUTLINE[2], 255)
    if gone > 0.0:  # it scatters from the top, a last light where the visor was
        mask = np.random.RandomState(91).rand(FH, FW)
        fade = (mask + (np.arange(FH)[:, None] / FH) * 0.6) / 1.6
        lost = fade < gone
        glow = lost & (img[..., 3] > 0) & (fade > gone - 0.12)
        img[lost] = 0
        img[glow] = (VISOR[1][0], VISOR[1][1], VISOR[1][2], 255)
    return img


# Nova's clips the Boule has no drawing of its own for: the row that stands for each.
ALIASES = {
    "walk": "roll", "run": "roll", "jump": "roll", "double_jump": "roll", "wall_slide": "fall", "climb": "idle", "glide": "fall",
    "pound_dive": "fall", "grapple_pull": "roll", "air_attack": "fall", "air_attack_up": "fall", "air_attack_down": "fall",
    "slide": "roll", "dash": "roll", "crouch": "idle", "attack": "idle", "attack_up": "idle", "cast": "idle", "interact": "idle",
    "pound_land": "land", "charge": "idle", "shoot": "idle", "grapple": "idle", "ride": "idle", "ride_cast": "idle",
    "ride_hurt": "hurt",
}


def build(scale=1):
    sh = Sheet("sprites/player/nova_boule.png", FW, FH, [10, 20])
    step = math.tau / 8.0
    sh.add("idle", [boule(turn=-0.5, glint=1 if i == 2 else 0, tail=i, still=True, sy=0.97 if i == 3 else 1.0) for i in range(4)], fps=5)
    sh.add("roll", [boule(turn=-0.5 + i * step, tail=i) for i in range(8)], fps=16)
    sh.add("fall", [boule(turn=-0.5 + i * step * 2, sx=0.95, sy=1.05, tail=i + 1) for i in range(4)], fps=12)
    sh.add("bounce", [boule(turn=-0.5, sx=0.78, sy=1.14, tail=1), boule(turn=-0.9, sx=0.9, sy=1.06, tail=2)], durations=[0.07, 0.07], loop=False, next="roll")
    sh.add("land", [boule(turn=-0.5, sx=1.14, sy=0.8), boule(turn=-0.5, sx=1.05, sy=0.93)], durations=[0.06, 0.08], loop=False, next="idle")
    sh.add("hurt", [boule(turn=-0.2, flash=True, lift=1), boule(turn=-0.8, sx=1.08, sy=0.9), boule(turn=-0.5)], durations=[0.08, 0.1, 0.12], loop=False)
    sh.add("death", [boule(turn=-0.5 - i * 0.4, flash=i == 0, gone=i / 5.0, still=True) for i in range(6)], durations=[0.12, 0.12, 0.12, 0.12, 0.12, 0.3], loop=False)
    sh.add("respawn", [boule(turn=-0.5, gone=1.0 - (i + 1) / 6.0, still=True) for i in range(6)], durations=[0.08] * 5 + [0.12], loop=False)
    sh.add("victory", [boule(turn=-0.5 + i * step * 2, lift=2 if i % 2 else 0, glint=i % 2, sparks=3 if i % 2 else 0, seed=i, tail=i) for i in range(4)],
           durations=[0.1, 0.1, 0.1, 0.2], loop=False)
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
        nova_formes.write(sh, "animations/nova_boule.json", meta)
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
    print("  characters/nova_boule")


if __name__ == "__main__":
    main(sys.argv[1:])
