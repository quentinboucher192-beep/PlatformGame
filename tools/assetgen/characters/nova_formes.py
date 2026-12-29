#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheets of Nova's forms (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_formes.py            # every form
    python3 tools/assetgen/characters/nova_formes.py mini       # one of them
    python3 tools/assetgen/characters/nova_formes.py --scale 4 --out DIR   # the same sheets 4 times finer (or 2)

The ×K versions (docs/ASSET_OVERRIDES.md § 8) are the images alone, in DIR/sprites/player/: the frames, pivots and
clips are the ×1's. Mini ×2 is Nova's own frame as nova.py draws it (the detail the half size drops); Mini ×4 and the
Foreuse ×2 / ×4 are those pixels redrawn finer with rounded stairs (finer(): a corner is cut where two neighbours of
a pixel agree against the two others), never blurred.

* Mini — sprites/player/nova_mini.png + animations/nova_mini.json: 16x16 frames, pivot [8, 16], the clips of Nova's
  own sheet (same names, counts and timings: the game plays them with the same code). Each frame is Nova's rig posed
  as in nova.py, then drawn at half size: a 2x2 block gives one pixel, its commonest colour, the suit's colours
  winning over the outline so that the visor, the scarf and the hands stay readable at 12 px.
* Foreuse — sprites/player/nova_foreuse.png + animations/nova_foreuse.json: 24x20 frames, pivot [12, 20]. A small
  tracked machine in the colours of her suit (her visor, her scarf), a drill at the front. Its own clips (idle, walk,
  run, fall, land, hurt, death, respawn, victory, dig); every other clip of Nova's sheet is given as an alias of one
  of these rows, so that the game finds a clip whatever her state.
* Géante — sprites/player/nova_geante.png + animations/nova_geante.json: 64x64 frames, pivot [32, 64]. Nova's own
  frames in the forge's bronze and iron (GEANTE_SUIT; her visor, her scarf and her outline kept), twice as big with
  finer(): the clips of her sheet.
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import sheet as sheet_mod  # noqa: E402
from sheet import Sheet  # noqa: E402


def _luma(c):
    return 0.299 * int(c[0]) + 0.587 * int(c[1]) + 0.114 * int(c[2])


def halve(frame):
    """A 32x32 RGBA frame at half size, as pixel art (no blur): see the module's text."""
    h, w = frame.shape[:2]
    out = np.zeros((h // 2, w // 2, 4), np.uint8)
    for y in range(h // 2):
        for x in range(w // 2):
            block = frame[2 * y:2 * y + 2, 2 * x:2 * x + 2].reshape(4, 4)
            solid = [tuple(int(v) for v in p) for p in block if p[3] > 127]
            if len(solid) < 2:
                continue
            counts = {}
            for p in solid:
                counts[p] = counts.get(p, 0) + 1
            # The commonest colour; between equals the lightest (the suit before its outline).
            best = max(counts.items(), key=lambda kv: (kv[1], _luma(kv[0])))[0]
            out[y, x] = (best[0], best[1], best[2], 255)
    return out


SCALE = 1    # --scale
OUT = None   # --out (the ×K versions are proposed, never installed)


def finer(frame):
    """An RGBA frame twice finer, as pixel art: each pixel gives four, a corner taking the colour of its two neighbours
    when they agree and the two others do not (the stairs of a diagonal become a finer line)."""
    f = frame.copy()
    f[f[..., 3] < 128] = 0
    h, w = f.shape[:2]
    pad = np.zeros((h + 2, w + 2, 4), np.uint8)
    pad[1:-1, 1:-1] = f
    key = (pad[..., 0].astype(np.int64) << 24) | (pad[..., 1].astype(np.int64) << 16) | (pad[..., 2].astype(np.int64) << 8) | pad[..., 3]
    up, down, left, right = key[:-2, 1:-1], key[2:, 1:-1], key[1:-1, :-2], key[1:-1, 2:]
    U, D, L, R = pad[:-2, 1:-1], pad[2:, 1:-1], pad[1:-1, :-2], pad[1:-1, 2:]
    out = np.repeat(np.repeat(f, 2, axis=0), 2, axis=1)
    for dy, dx, m, src in ((0, 0, (left == up) & (left != down) & (up != right), U),
                           (0, 1, (up == right) & (up != left) & (right != down), R),
                           (1, 0, (down == left) & (down != right) & (left != up), L),
                           (1, 1, (right == down) & (right != up) & (down != left), D)):
        out[dy::2, dx::2][m] = src[m]
    return out


def at_scale(frame, k):
    """A ×1 frame at ×k (1, 2 or 4)."""
    while k > 1:
        frame, k = finer(frame), k // 2
    return frame


def write(sh, json_rel, meta=None):
    """The sheet where it goes: installed with its clips (×1), or its image alone under OUT (×K)."""
    if SCALE == 1:
        sheet_mod.save_png(sh.image(), sh.texture)
        sheet_mod.save_json(meta or sh.meta(), json_rel)
        return
    path = os.path.join(OUT, sh.texture)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    from PIL import Image
    Image.fromarray(sh.image(), "RGBA").save(path, optimize=True)
    print(f"  ×{SCALE}: {path}")


class MiniSheet(Sheet):
    """Nova's sheet as nova.build() fills it, each frame halved."""

    def __init__(self, _texture, fw, fh, pivot):
        super().__init__("sprites/player/nova_mini.png", fw // 2, fh // 2, [pivot[0] // 2, pivot[1] // 2])

    def add(self, name, frames, **kw):
        # ×1: half of Nova's frame; ×2: her frame itself; ×4: her frame, finer.
        return super().add(name, [halve(f) if SCALE == 1 else at_scale(f, SCALE // 2) for f in frames], **kw)

    def save(self, _json_rel):
        write(self, "animations/nova_mini.json")
        return self


def build_mini():
    import nova
    real = nova.Sheet
    nova.Sheet = MiniSheet
    Sheet.SCALE = SCALE
    try:
        return nova.build()
    finally:
        nova.Sheet = real
        Sheet.SCALE = 1


# ------------------------------------------------------------------------------------------------------- Foreuse
FW, FH = 24, 20


def _px(img, x, y, c):
    if 0 <= x < FW and 0 <= y < FH:
        img[y, x] = (c[0], c[1], c[2], 255)


def foreuse(tread=0, spin=0, bob=0, scarf=0, sparks=0, flash=False, gone=0.0, seed=0, hang=0):
    """One frame, facing right. `tread`: the links' shift, `spin`: the drill's turn, `bob`: the hull's height,
    `sparks`: crumbs thrown at the drill's tip, `flash`: struck, `gone` 0..1: how much of it has fallen apart,
    `hang`: the tracks drop under the hull (in the air)."""
    from common.palette import AMBER, CYAN, OUTLINE, SCARF, STONE, SUIT, VISOR
    img = np.zeros((FH, FW, 4), np.uint8)
    ty = 16 + hang
    # Tracks: a rounded belt, links that move, three wheels.
    for y in range(ty, ty + 4):
        if y >= FH:
            continue
        for x in range(3, 19):
            if (y in (ty, ty + 3)) and x in (3, 18):
                continue
            edge = y in (ty, ty + 3) or x in (3, 18)
            c = STONE[1]
            if edge:
                c = STONE[3] if (x + (tread if y == ty else -tread)) % 4 == 0 else STONE[0]
            _px(img, x, y, c)
    for wx in (5, 10, 15):
        _px(img, wx + (tread % 2), min(FH - 1, ty + 1), STONE[4])
        _px(img, wx + 1 - (tread % 2), min(FH - 1, ty + 2), STONE[2])
    # Hull: a dome in the suit's ramp, light from above.
    top = 9 + bob
    rows = [(7, 14), (5, 16), (4, 17), (4, 17), (4, 17), (4, 17), (5, 17)]
    for i, (x0, x1) in enumerate(rows):
        y = top + i
        for x in range(x0, x1 + 1):
            c = SUIT[0] if i == 0 else SUIT[1] if i < 3 else SUIT[2] if i < 5 else SUIT[3]
            if x == x0 and i > 0:
                c = SUIT[3]
            _px(img, x, y, c)
    # Her visor (a strip of light toward the drill) and a rivet line.
    for x in range(11, 16):
        _px(img, x, top + 2, VISOR[1] if x in (12, 13) else VISOR[0])
        _px(img, x, top + 3, VISOR[0] if x != 15 else CYAN[0])
    for x in (6, 9):
        _px(img, x, top + 5, STONE[3])
    # Her scarf, a small flag behind.
    for i in range(4):
        _px(img, 4 - i, top + (1 if (i + scarf) % 3 else 0) + (i // 3), SCARF[1] if i < 2 else SCARF[0])
    # The drill: a cone, its thread turning.
    heights = [(7, 18), (5, 19), (5, 20), (3, 21), (1, 22)]
    cy = top + 4
    for h, x in heights:
        for k in range(h):
            y = cy - h // 2 + k
            band = (x * 2 + k + spin) % 4
            _px(img, x, y, AMBER[2] if band == 0 else AMBER[1] if band == 1 else AMBER[0] if band == 2 else STONE[3])
    rng = np.random.RandomState(1000 + seed)
    for _ in range(sparks):
        _px(img, 20 + rng.randint(0, 4), cy - 4 + rng.randint(0, 9), AMBER[2] if rng.rand() < 0.5 else (158, 104, 58))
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
    if gone > 0.0:  # it falls apart from the top, a last light where the visor was
        mask = np.random.RandomState(77).rand(FH, FW)
        fade = (mask + (np.arange(FH)[:, None] / FH) * 0.6) / 1.6
        lost = fade < gone
        glow = lost & (img[..., 3] > 0) & (fade > gone - 0.12)
        img[lost] = 0
        img[glow] = (VISOR[1][0], VISOR[1][1], VISOR[1][2], 255)
    return img


# Nova's clips the Foreuse has no drawing of its own for: the row that stands for each.
FOREUSE_ALIASES = {
    "jump": "fall", "double_jump": "fall", "wall_slide": "fall", "climb": "fall", "glide": "fall", "pound_dive": "fall",
    "grapple_pull": "fall", "air_attack": "fall", "air_attack_up": "fall", "air_attack_down": "fall",
    "slide": "run", "dash": "run", "crouch": "idle", "attack": "idle", "attack_up": "idle", "cast": "idle",
    "interact": "idle", "pound_land": "land", "charge": "idle", "shoot": "idle", "grapple": "idle", "ride": "idle",
    "ride_cast": "idle", "ride_hurt": "hurt",
}


def build_foreuse():
    sh = Sheet("sprites/player/nova_foreuse.png", FW, FH, [12, 20])
    sh.add("idle", [foreuse(spin=i // 2, bob=1 if i == 3 else 0, scarf=i // 2) for i in range(4)], fps=6)
    sh.add("walk", [foreuse(tread=i, spin=i, scarf=i) for i in range(4)], fps=8)
    sh.add("run", [foreuse(tread=i, spin=i * 2, bob=i % 2, scarf=i) for i in range(4)], fps=12)
    sh.add("fall", [foreuse(spin=i, bob=-1, hang=1, scarf=i + 1) for i in range(2)], fps=10)
    sh.add("land", [foreuse(bob=1), foreuse()], durations=[0.06, 0.08], loop=False, next="idle")
    sh.add("hurt", [foreuse(flash=True, bob=-1), foreuse(bob=1), foreuse()], durations=[0.08, 0.1, 0.12], loop=False)
    sh.add("death", [foreuse(flash=i == 0, gone=i / 5.0) for i in range(6)], durations=[0.12, 0.12, 0.12, 0.12, 0.12, 0.3], loop=False)
    sh.add("respawn", [foreuse(gone=1.0 - (i + 1) / 6.0) for i in range(6)], durations=[0.08] * 5 + [0.12], loop=False)
    sh.add("victory", [foreuse(spin=i * 2, bob=-1 if i % 2 else 0, scarf=i, sparks=2 if i % 2 else 0, seed=i) for i in range(4)],
           durations=[0.1, 0.1, 0.1, 0.2], loop=False)
    sh.add("dig", [foreuse(tread=i, spin=i * 3, bob=i % 2, scarf=i, sparks=4, seed=10 + i) for i in range(4)], fps=20)
    meta = sh.meta()
    for name, row in FOREUSE_ALIASES.items():
        clip = dict(meta["clips"][row])
        if name in ("attack", "attack_up", "shoot", "pound_land"):
            clip["loop"], clip["next"] = False, "idle"
        meta["clips"][name] = clip
    if SCALE > 1:  # the same frames, finer
        Sheet.SCALE = SCALE
        sh.rows = [(n, [at_scale(f, SCALE) for f in frames], m) for n, frames, m in sh.rows]
    try:
        write(sh, "animations/nova_foreuse.json", meta)
    finally:
        Sheet.SCALE = 1
    return sh


# ------------------------------------------------------------------------------------------------------- Géante
# Her suit's greys made the bronze and iron of the forge (Le Fondeur gives her); her visor, her scarf and her outline
# stay hers, so that she is still Nova, twice as big.
GEANTE_SUIT = {
    (232, 238, 245): (222, 198, 160),
    (195, 208, 222): (188, 152, 110),
    (159, 179, 200): (150, 114, 80),
    (125, 151, 168): (124, 92, 66),
    (108, 129, 154): (104, 78, 58),
    (87, 114, 134): (84, 62, 48),
    (59, 84, 102): (60, 44, 36),
}


def forge(frame):
    out = frame.copy()
    for old, new in GEANTE_SUIT.items():
        m = (frame[..., 0] == old[0]) & (frame[..., 1] == old[1]) & (frame[..., 2] == old[2]) & (frame[..., 3] > 127)
        out[m, 0], out[m, 1], out[m, 2] = new
    return out


class GeanteSheet(Sheet):
    """Nova's sheet as nova.build() fills it, each frame in the forge's colours and twice as big (finer(), never
    blurred): the same clips, rows and timings as hers, so that the game plays them with the same code."""

    def __init__(self, _texture, fw, fh, pivot):
        super().__init__("sprites/player/nova_geante.png", fw * 2, fh * 2, [pivot[0] * 2, pivot[1] * 2])

    def add(self, name, frames, **kw):
        # ×1: her frame twice as big; ×2 and ×4: finer again.
        return super().add(name, [at_scale(finer(forge(f)), SCALE) for f in frames], **kw)

    def save(self, _json_rel):
        write(self, "animations/nova_geante.json")
        return self


def build_geante():
    import nova
    real = nova.Sheet
    nova.Sheet = GeanteSheet
    Sheet.SCALE = SCALE
    try:
        return nova.build()
    finally:
        nova.Sheet = real
        Sheet.SCALE = 1


FORMES = {"mini": build_mini, "foreuse": build_foreuse, "geante": build_geante}


def main(argv):
    global SCALE, OUT
    argv = list(argv)
    for opt in ("--scale", "--out"):
        if opt in argv:
            i = argv.index(opt)
            value = argv[i + 1]
            del argv[i:i + 2]
            if opt == "--scale":
                SCALE = int(value)
            else:
                OUT = value
    assert SCALE in (1, 2, 4), "--scale 1, 2 or 4"
    assert SCALE == 1 or OUT, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    for name, fn in FORMES.items():
        if argv and name not in argv:
            continue
        fn()
        print(f"  characters/nova_formes: {name}")


if __name__ == "__main__":
    main(sys.argv[1:])
