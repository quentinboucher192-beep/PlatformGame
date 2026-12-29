#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheet of Nova's fifth form, the Poisson (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_poisson.py
    python3 tools/assetgen/characters/nova_poisson.py --scale 4 --out DIR   # the same sheet 4 times finer (or 2)

sprites/player/nova_poisson.png + animations/nova_poisson.json: 24x16 frames, pivot [12, 16]. Nova as a fish of 16 px
in the colours of her suit, facing right: her visor is its face, her scarf a band behind it whose tail streams back
over the body, a fin of the visor's cyan beats behind. Its own clips (idle, swim, hop, fall, land, hurt, death,
respawn, victory); every other clip of Nova's sheet is an alias of one of these rows, so that the game finds a clip
whatever her state.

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

FW, FH = 24, 16
CX, FLOOR = 12.5, 15.5  # the body's centre column; the row its belly rests on
RX, RY = 7.0, 4.2       # the body's half length and half height


def poisson(beat=0.0, bend=0.0, lift=0, tail=0, flash=False, gone=0.0, glint=0, sparks=0, seed=0, gill=0):
    """One frame, swimming to the right. `beat` -1..1: the tail fin's swing (up / down), `bend` -1..1: the body arched
    (nose up / down, a hop), `lift`: px over the floor, `tail`: the scarf tail's flutter, `flash`: struck, `gone` 0..1:
    how much of it has scattered, `glint`: the visor's shine, `sparks`: motes around, `gill`: the gill's opening."""
    from common.palette import CYAN, OUTLINE, SCARF, SUIT, VISOR
    img = np.zeros((FH, FW, 4), np.uint8)
    cy = FLOOR - RY - 0.5 - lift

    def put(x, y, c):
        if 0 <= x < FW and 0 <= y < FH:
            img[y, x] = (c[0], c[1], c[2], 255)

    def arch(x):  # the body's centre line: a bend lifts the nose and the tail alike
        u = (x - CX) / RX
        return cy - bend * 1.6 * u * u * (1 if u > 0 else -1) * 0.5 - bend * 0.8 * u

    # The tail fin first (the body is drawn over its root): a fork behind, swinging.
    root_x = CX - RX + 0.5
    for i in range(5):
        x = root_x - 1 - i
        spread = 0.8 + i * 0.75
        mid = arch(root_x) + beat * (0.4 + i * 0.55)
        for y in range(int(math.floor(mid - spread)), int(math.ceil(mid + spread)) + 1):
            if abs(y - mid) <= spread and not (i >= 3 and abs(y - mid) < spread - 1.4):
                put(int(round(x)), y, CYAN[2] if y < mid else CYAN[1])
    # The back fin: a small sail of cyan over the body.
    for i in range(4):
        x = int(CX) - 2 + i  # four columns side by side, highest in front
        top = arch(x) - RY - (2.4 - i * 0.6) - (0.5 if beat > 0.3 else 0)
        for y in range(int(math.floor(top)), int(math.floor(arch(x) - RY + 1))):
            put(x, y, CYAN[1])
    # The body: an ellipse lit from the upper left, along its arch.
    for y in range(FH):
        for x in range(FW):
            u = (x - CX) / RX
            v = (y - arch(x)) / (RY * (1.0 - 0.18 * max(0.0, -u)))  # thinner toward the tail
            d = u * u + v * v
            if d > 1.0:
                continue
            light = -u * 0.25 - v * 0.85 + (1.0 - d) * 0.3
            c = SUIT[0] if light > 0.55 else SUIT[1] if light > 0.1 else SUIT[2] if light > -0.4 else SUIT[3]
            if -0.32 <= u <= -0.08 and d < 0.97:  # her scarf, a band behind the face
                c = SCARF[1] if v < 0.2 else SCARF[0]
            if u > 0.32 and v < 0.55:  # her visor, the face
                near = (u - 0.62 - (0.08 if glint else 0)) ** 2 * 4 + (v + 0.35) ** 2
                c = VISOR[1] if near <= 0.12 else VISOR[0] if (u > 0.4 and v < 0.35) else CYAN[0]
            if gill and abs(u + 0.02) < 0.06 and abs(v) < 0.45:
                c = SUIT[3]
            put(x, y, c)
    # The scarf's tail: from the band, streaming back over the body.
    root = (CX - RX * 0.2, arch(CX - RX * 0.2) - RY * 0.7)
    for i in range(5):
        x = root[0] - 1 - i * 1.1
        y = root[1] - 0.6 + (1 if (i + tail) % 3 == 0 else 0) + i * 0.15
        put(int(round(x)), int(round(y)), SCARF[1] if i < 2 else SCARF[0])
    rng = np.random.RandomState(5000 + seed)
    for _ in range(sparks):
        a = rng.rand() * math.tau
        put(int(round(CX + math.cos(a) * (RX + 2 + rng.rand()))), int(round(cy + math.sin(a) * (RY + 1.5 + rng.rand()))),
            VISOR[1] if rng.rand() < 0.5 else CYAN[2])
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
    if gone > 0.0:  # it scatters from the tail, a last light where the visor was
        mask = np.random.RandomState(93).rand(FH, FW)
        fade = (mask + (1.0 - np.arange(FW)[None, :] / FW) * 0.6) / 1.6
        lost = fade < gone
        glow = lost & (img[..., 3] > 0) & (fade > gone - 0.12)
        img[lost] = 0
        img[glow] = (VISOR[1][0], VISOR[1][1], VISOR[1][2], 255)
    return img


# Nova's clips the Poisson has no drawing of its own for: the row that stands for each.
ALIASES = {
    "walk": "hop", "run": "hop", "jump": "hop", "double_jump": "hop", "wall_slide": "fall", "climb": "idle", "glide": "fall",
    "pound_dive": "fall", "grapple_pull": "swim", "air_attack": "fall", "air_attack_up": "fall", "air_attack_down": "fall",
    "slide": "hop", "dash": "swim", "crouch": "idle", "attack": "idle", "attack_up": "idle", "cast": "idle", "interact": "idle",
    "pound_land": "land", "charge": "idle", "shoot": "idle", "grapple": "idle", "ride": "idle", "ride_cast": "idle",
    "ride_hurt": "hurt",
}

BEAT = [0.0, 0.7, 1.0, 0.7, 0.0, -0.7, -1.0, -0.7]


def build(scale=1):
    sh = Sheet("sprites/player/nova_poisson.png", FW, FH, [12, 16])
    sh.add("idle", [poisson(beat=BEAT[i * 2] * 0.5, tail=i, glint=1 if i == 2 else 0, gill=i % 2, lift=1 if i in (1, 2) else 0) for i in range(4)], fps=5)
    sh.add("swim", [poisson(beat=BEAT[i], tail=i, lift=1, bend=0.15 * BEAT[(i + 2) % 8]) for i in range(8)], fps=16)
    sh.add("hop", [poisson(bend=0.9, beat=-0.6, tail=0), poisson(bend=0.5, beat=0.4, lift=1, tail=1), poisson(bend=-0.3, beat=0.9, lift=1, tail=2),
                   poisson(bend=-0.7, beat=0.2, tail=3)], fps=10)
    sh.add("fall", [poisson(bend=-0.5, beat=BEAT[i * 2], lift=1, tail=i + 1) for i in range(4)], fps=12)
    sh.add("land", [poisson(bend=0.6, beat=-0.8), poisson(bend=0.2, beat=-0.3)], durations=[0.06, 0.08], loop=False, next="idle")
    sh.add("hurt", [poisson(flash=True, bend=-0.6, lift=1), poisson(bend=0.5, beat=1.0), poisson()], durations=[0.08, 0.1, 0.12], loop=False)
    sh.add("death", [poisson(bend=-0.2 * i, flash=i == 0, gone=i / 5.0) for i in range(6)], durations=[0.12, 0.12, 0.12, 0.12, 0.12, 0.3], loop=False)
    sh.add("respawn", [poisson(gone=1.0 - (i + 1) / 6.0) for i in range(6)], durations=[0.08] * 5 + [0.12], loop=False)
    sh.add("victory", [poisson(bend=0.8 if i % 2 else -0.4, beat=BEAT[i * 2], lift=2 if i % 2 else 0, glint=i % 2, sparks=3 if i % 2 else 0, seed=i, tail=i)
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
        nova_formes.write(sh, "animations/nova_poisson.json", meta)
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
    print("  characters/nova_poisson")


if __name__ == "__main__":
    main(sys.argv[1:])
