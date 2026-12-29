#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheet of Nova's sixth form, the Ressort (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_ressort.py
    python3 tools/assetgen/characters/nova_ressort.py --scale 4 --out DIR   # the same sheet 4 times finer (or 2)

sprites/player/nova_ressort.png + animations/nova_ressort.json: 16x24 frames, pivot [8, 24]. Nova as a spring in the
colours of her suit: a coil of three turns on a foot plate, her helmet on top with its visor facing right, her scarf
under it and its tail flying behind. The coil squashes as she charges and stretches as she leaps. Its own clips (idle,
charge, hop, jump, fall, land, wall, hurt, death, respawn, victory); every other clip of Nova's sheet is an alias of one
of these rows, so that the game finds a clip whatever her state.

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

FW, FH = 16, 24
CX, FLOOR = 7.5, 23.5  # the coil's axis; the row the foot plate rests on
COIL = 10.0            # the coil's height at rest (px)
TURNS = 3


def ressort(squash=1.0, lean=0.0, lift=0, tail=0, flash=False, gone=0.0, glint=0, sparks=0, seed=0):
    """One frame, facing right. `squash`: the coil's height over its rest (0.5: charged, 1.3: stretched), `lean`: px the
    helmet leans forward (negative: back), `lift`: px over the floor, `tail`: the scarf tail's flutter, `flash`: struck,
    `gone` 0..1: how much of it has scattered, `glint`: the visor's shine, `sparks`: motes around."""
    from common.palette import CYAN, OUTLINE, SCARF, SUIT, VISOR
    img = np.zeros((FH, FW, 4), np.uint8)

    def put(x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < FW and 0 <= y < FH:
            img[y, x] = (c[0], c[1], c[2], 255)

    base = FLOOR - lift
    # The foot plate.
    for x in range(int(CX - 4), int(CX + 5)):
        put(x, base, SUIT[2])
        put(x, base - 1, SUIT[1] if x < CX + 2 else SUIT[2])
    # The coil: a helix seen from the side, its back half first (dark), then its front half (lit).
    h = COIL * squash
    bottom = base - 2
    steps = 240
    for front in (False, True):
        for i in range(steps + 1):
            t = i / steps * TURNS * math.tau
            s = math.sin(t)
            if (s > 0) != front:
                continue
            k = i / steps
            x = CX + 3.6 * math.cos(t) + lean * k
            y = bottom - k * h + 1.3 * s
            put(x, y, (SUIT[0] if math.cos(t) < -0.2 else SUIT[1]) if front else SUIT[3])
            if front:  # a strand of two pixels, so that it reads
                put(x, y - 1, SUIT[0] if math.cos(t) < 0.3 else SUIT[1])
    # The helmet: a dome on top of the coil, its visor toward the front.
    hx, top = CX + lean, bottom - h - 1
    for y in range(int(top - 6), int(top + 1)):
        for x in range(FW):
            u, v = (x - hx) / 4.4, (y - top) / 5.4
            if u * u + v * v > 1.0 or y > top:
                continue
            light = -u * 0.5 - v * 0.2
            c = SUIT[0] if light > 0.35 else SUIT[1] if light > -0.1 else SUIT[2]
            if u > 0.15 and -0.85 < v < -0.15:  # the visor
                near = (u - 0.55 - (0.12 if glint else 0)) ** 2 + (v + 0.6) ** 2
                c = VISOR[1] if near < 0.05 else VISOR[0] if u > 0.3 else CYAN[0]
            put(x, y, c)
    # Her scarf, a band under the helmet, and its tail flying behind.
    for x in range(int(hx - 4), int(hx + 5)):
        put(x, top + 1, SCARF[1] if x < hx + 2 else SCARF[0])
    for i in range(4):
        put(hx - 5 - i, top + 1 + (1 if (i + tail) % 3 == 0 else 0) + (i // 2), SCARF[1] if i < 2 else SCARF[0])
    rng = np.random.RandomState(6000 + seed)
    for _ in range(sparks):
        a = rng.rand() * math.tau
        put(CX + math.cos(a) * (6 + rng.rand() * 1.5), base - h * 0.6 - 3 + math.sin(a) * (8 + rng.rand()), VISOR[1] if rng.rand() < 0.5 else CYAN[2])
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
    if gone > 0.0:  # it scatters from the foot, a last light where the visor was
        mask = np.random.RandomState(95).rand(FH, FW)
        fade = (mask + (np.arange(FH)[:, None] / FH) * 0.6) / 1.6
        lost = fade < gone
        glow = lost & (img[..., 3] > 0) & (fade > gone - 0.12)
        img[lost] = 0
        img[glow] = (VISOR[1][0], VISOR[1][1], VISOR[1][2], 255)
    return img


# Nova's clips the Ressort has no drawing of its own for: the row that stands for each.
ALIASES = {
    "walk": "hop", "run": "hop", "double_jump": "jump", "wall_slide": "wall", "climb": "idle", "glide": "fall",
    "pound_dive": "fall", "grapple_pull": "jump", "air_attack": "fall", "air_attack_up": "fall", "air_attack_down": "fall",
    "slide": "hop", "dash": "jump", "crouch": "charge", "attack": "idle", "attack_up": "idle", "cast": "idle", "interact": "idle",
    "pound_land": "land", "shoot": "idle", "grapple": "idle", "ride": "idle", "ride_cast": "idle", "ride_hurt": "hurt",
}


def build(scale=1):
    sh = Sheet("sprites/player/nova_ressort.png", FW, FH, [8, 24])
    sh.add("idle", [ressort(squash=s, tail=i, glint=1 if i == 2 else 0) for i, s in enumerate((1.0, 0.96, 0.93, 0.96))], fps=6)
    sh.add("charge", [ressort(squash=s, lean=-0.5 * i, tail=i) for i, s in enumerate((0.85, 0.7, 0.58, 0.5))], fps=10, loop=False)
    sh.add("hop", [ressort(squash=0.8, lean=0.5), ressort(squash=1.25, lean=1.0, lift=1, tail=1), ressort(squash=1.15, lean=0.5, lift=2, tail=2),
                   ressort(squash=0.9, tail=3, lift=1)], fps=10)
    sh.add("jump", [ressort(squash=1.3, lean=0.5, tail=i) for i in range(2)], fps=8)
    sh.add("fall", [ressort(squash=1.2, lean=-0.5, tail=i + 1) for i in range(2)], fps=8)
    sh.add("land", [ressort(squash=0.6), ressort(squash=0.85, tail=1)], durations=[0.06, 0.08], loop=False, next="idle")
    sh.add("wall", [ressort(squash=0.75, lean=-2.0, tail=0), ressort(squash=1.2, lean=1.0, tail=1)], durations=[0.06, 0.08], loop=False, next="jump")
    sh.add("hurt", [ressort(flash=True, squash=0.8, lean=-1.5), ressort(squash=1.2, lean=1.0), ressort()], durations=[0.08, 0.1, 0.12], loop=False)
    sh.add("death", [ressort(squash=1.0 - 0.08 * i, lean=-0.4 * i, flash=i == 0, gone=i / 5.0) for i in range(6)],
           durations=[0.12, 0.12, 0.12, 0.12, 0.12, 0.3], loop=False)
    sh.add("respawn", [ressort(gone=1.0 - (i + 1) / 6.0) for i in range(6)], durations=[0.08] * 5 + [0.12], loop=False)
    sh.add("victory", [ressort(squash=1.3 if i % 2 else 0.7, lift=1 if i % 2 else 0, glint=i % 2, sparks=3 if i % 2 else 0, seed=i, tail=i)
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
        nova_formes.write(sh, "animations/nova_ressort.json", meta)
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
    print("  characters/nova_ressort")


if __name__ == "__main__":
    main(sys.argv[1:])
