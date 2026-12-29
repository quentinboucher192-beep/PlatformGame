#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the sheet of Nova's seventh form, the Ombre (docs/OUTREMONDE.md « Les formes de Nova »).

    python3 tools/assetgen/characters/nova_ombre.py
    python3 tools/assetgen/characters/nova_ombre.py --scale 4 --out DIR   # the same sheet 4 times finer (or 2)

sprites/player/nova_ombre.png + animations/nova_ombre.json: Nova's own frames (32x32, pivot hers) as nova.build()
draws them, made her shadow: her suit and her scarf a violet dark by their lightness (SHADE), her outline a deeper
black, her visor a pale lilac that glows (VISOR), the body a little see-through. The same clips, rows and timings as
hers, so that the game plays them with the same code.

The ×K versions (docs/ASSET_OVERRIDES.md § 8) are the image alone, in DIR/sprites/player/: the same pixels redrawn
finer with rounded stairs (nova_formes.finer), never blurred. No existing image is rewritten by this script.
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import nova_formes  # noqa: E402  (its finer(), at_scale() and write(): the same method as the other forms)
from sheet import Sheet  # noqa: E402

OUTLINE = (11, 15, 30)
# Her visor's cyans, lightest first, and the lilacs of the Ombre's.
VISOR = {
    (230, 255, 251): (255, 240, 255),
    (143, 255, 240): (228, 186, 255),
    (57, 240, 216): (186, 124, 250),
    (31, 184, 176): (122, 74, 192),
    (15, 59, 58): (42, 24, 72),
}
# Everything else by its lightness (0..255), darkest first: the violet dark of a shadow.
SHADE = [(0, (16, 12, 30)), (70, (30, 23, 52)), (120, (44, 34, 72)), (170, (60, 47, 94)), (215, (78, 62, 118))]
BODY_ALPHA = 216  # see-through a little (the outline and the visor stay whole)


def shade(frame):
    out = frame.copy()
    solid = frame[..., 3] > 127
    rgb = frame[..., :3].astype(np.int32)
    luma = 0.299 * rgb[..., 0] + 0.587 * rgb[..., 1] + 0.114 * rgb[..., 2]
    for lo, col in SHADE:
        m = solid & (luma >= lo)
        out[m, 0], out[m, 1], out[m, 2] = col
        out[m, 3] = BODY_ALPHA
    for old, new in VISOR.items():
        m = solid & (rgb[..., 0] == old[0]) & (rgb[..., 1] == old[1]) & (rgb[..., 2] == old[2])
        out[m, 0], out[m, 1], out[m, 2] = new
        out[m, 3] = 255
    m = solid & (rgb[..., 0] == OUTLINE[0]) & (rgb[..., 1] == OUTLINE[1]) & (rgb[..., 2] == OUTLINE[2])
    out[m, 0], out[m, 1], out[m, 2] = (8, 5, 16)
    out[m, 3] = 255
    out[~solid] = 0
    return out


class OmbreSheet(Sheet):
    """Nova's sheet as nova.build() fills it, each frame her shadow (shade()): the same clips, rows and timings."""

    def __init__(self, _texture, fw, fh, pivot):
        super().__init__("sprites/player/nova_ombre.png", fw, fh, pivot)

    def add(self, name, frames, **kw):
        return super().add(name, [nova_formes.at_scale(shade(f), nova_formes.SCALE) for f in frames], **kw)

    def save(self, _json_rel):
        nova_formes.write(self, "animations/nova_ombre.json")
        return self


def build():
    import nova
    real = nova.Sheet
    nova.Sheet = OmbreSheet
    Sheet.SCALE = nova_formes.SCALE
    try:
        return nova.build()
    finally:
        nova.Sheet = real
        Sheet.SCALE = 1


def main(argv):
    argv = list(argv)
    for opt in ("--scale", "--out"):
        if opt in argv:
            i = argv.index(opt)
            value = argv[i + 1]
            del argv[i:i + 2]
            if opt == "--scale":
                nova_formes.SCALE = int(value)
            else:
                nova_formes.OUT = value
    assert nova_formes.SCALE in (1, 2, 4), "--scale 1, 2 or 4"
    assert nova_formes.SCALE == 1 or nova_formes.OUT, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    build()
    print("  characters/nova_ombre")


if __name__ == "__main__":
    main(sys.argv[1:])
