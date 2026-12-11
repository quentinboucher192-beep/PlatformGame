#!/usr/bin/env python3
"""Effects of the Forge en Boucle (raid 2 « L'Horloger », docs/HORLOGER.md « La Forge en Boucle »): every effect of its world is
a texture (soft edges, gradients, glints of brass light), never a raw shape drawn by the game (the owner's rule).

* assets/sprites/objects/clockwork/boucle_fx.png (128 × 128 frames, one row, white: tinted by the world's colours by the time
  loop H11, game/gameplay/entities/ClockworkTime.cpp):
  - « coin » (frame 0): a corner of the loop's room, a bracket of soft light along two edges, a clock's ticks along it,
    brightest at its corner (drawn at each corner, mirrored);
  - « voile » (frame 1): the room's veil when the loop turns, its edges glowing inward, a faint inside (stretched over the room);
  - « reflux » (frames 2 to 5): the wave of the turn sweeping the room back to its start, a column of shimmering light with
    soft edges and drifting motes (4 frames).

    python3 tools/assetgen/environment/horloger_forge_fx.py [--check]
Deterministic: the same pixels at each run (--check compares them with the files).
"""
import io
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ASSETS = os.path.join(ROOT, "assets")
B = 128     # the frames
SEED = 60611
WHITE = np.array([255, 255, 255], np.float32)


def grid(size):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32)
    return x + 0.5, y + 0.5


def rgba(colour, alpha):
    """An image from a colour and an alpha field 0..1."""
    h, w = alpha.shape
    out = np.zeros((h, w, 4), np.float32)
    out[..., :3] = np.broadcast_to(colour, (h, w, 3))
    out[..., 3] = np.clip(alpha, 0.0, 1.0) * 255.0
    return out


def to_u8(img):
    return np.clip(np.round(img), 0, 255).astype(np.uint8)


def corner():
    """A bracket of light along the top and left edges, brightest at the corner and fading along its arms; a clock's ticks
    (soft) along each arm."""
    x, y = grid(B)
    arm = B * 0.82
    along_top = np.clip(1.0 - x / arm, 0.0, 1.0) ** 0.8
    along_left = np.clip(1.0 - y / arm, 0.0, 1.0) ** 0.8
    core_top = np.exp(-((y - 6.0) / 2.6) ** 2) * along_top
    core_left = np.exp(-((x - 6.0) / 2.6) ** 2) * along_left
    glow_top = np.exp(-((y - 6.0) / 11.0) ** 2) * along_top * 0.35
    glow_left = np.exp(-((x - 6.0) / 11.0) ** 2) * along_left * 0.35
    ticks = np.zeros_like(x)
    for k in range(1, 6):
        t = 6.0 + k * 17.0
        long_ = 1.0 if k % 3 == 0 else 0.6
        ticks += np.exp(-((x - t) / 1.4) ** 2) * np.exp(-((y - 12.0) / (3.0 * long_)) ** 2) * (y > 6.0) * along_top[0:1, :].repeat(B, 0)
        ticks += np.exp(-((y - t) / 1.4) ** 2) * np.exp(-((x - 12.0) / (3.0 * long_)) ** 2) * (x > 6.0) * along_left[:, 0:1].repeat(B, 1)
    hub = np.exp(-(np.hypot(x - 6.0, y - 6.0) / 7.0) ** 2) * 0.9
    alpha = np.clip(np.maximum(core_top, core_left) * 0.95 + glow_top + glow_left + ticks * 0.6 + hub, 0.0, 1.0)
    return rgba(WHITE, alpha)


def veil():
    """The room's edges glowing inward (a rounded rectangle's inner glow), a faint inside."""
    x, y = grid(B)
    dx = np.minimum(x, B - x) / (B * 0.5)
    dy = np.minimum(y, B - y) / (B * 0.5)
    rim = (1.0 - (1.0 - np.exp(-(dx / 0.16) ** 2)) * (1.0 - np.exp(-(dy / 0.16) ** 2))) * 0.8  # soft corners
    inside = 0.12 + 0.05 * np.cos(np.hypot(x - B / 2, y - B / 2) / B * 2.0 * math.pi * 3.0)
    return rgba(WHITE, np.clip(rim + inside, 0.0, 1.0))


def wave(k):
    """A column of shimmering light (soft across, tall), motes drifting along it with k (of 4); it tiles along y."""
    x, y = grid(B)
    rng = np.random.RandomState(SEED)
    across = np.exp(-((x - B / 2) / (B * 0.16)) ** 2)
    trail = np.exp(-np.clip(x - B / 2, 0.0, None) / (B * 0.22)) * (x > B / 2) * 0.45  # its trail behind it (east: it sweeps west)
    shimmer = 0.88 + 0.07 * np.sin(y / B * 2.0 * math.pi * 2.0 + k * math.pi / 2.0) + 0.05 * np.sin(y / B * 2.0 * math.pi * 5.0 - k * math.pi / 2.0)
    motes = np.zeros_like(x)
    for i in range(14):
        mx = B / 2 + rng.uniform(-0.3, 0.5) * B
        my = (rng.uniform(0, B) - k * B / 4.0) % B
        size = rng.uniform(1.4, 2.8)
        for wrap in (-B, 0.0, B):
            motes += np.exp(-(np.hypot(x - mx, y - my - wrap) / size) ** 2)
    alpha = np.clip(np.maximum(across, trail) * shimmer * 0.85 + np.clip(motes, 0.0, 1.0) * 0.8, 0.0, 1.0)
    return rgba(WHITE, alpha)


def loop_sheet():
    frames = [corner(), veil()] + [wave(k) for k in range(4)]
    img = np.zeros((B, B * len(frames), 4), np.float32)
    for i, f in enumerate(frames):
        img[:, i * B:(i + 1) * B] = f
    return to_u8(img)


def outputs():
    return [("sprites/objects/clockwork/boucle_fx.png", loop_sheet())]


def main():
    check = "--check" in sys.argv
    bad = []
    for rel, data in outputs():
        path = os.path.join(ASSETS, rel)
        if check:
            if not os.path.exists(path) or not np.array_equal(np.array(Image.open(path).convert("RGBA")), data):
                bad.append(rel)
            continue
        buf = io.BytesIO()
        Image.fromarray(data, "RGBA").save(buf, format="PNG", optimize=True)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(buf.getvalue())
        print("wrote assets/%s" % rel)
    if check:
        print("\n".join("%s : pas la sortie du générateur (python3 tools/assetgen/environment/horloger_forge_fx.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
