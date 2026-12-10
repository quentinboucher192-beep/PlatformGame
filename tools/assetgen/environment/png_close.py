"""Comparing a generated image with the one on disk, up to the last bit of a few pixels (2.131).

numpy picks its vector code (AVX2, AVX-512…) by the processor it runs on: a few float results then
differ in their last bit, and a pixel can round one step apart. The machines of the CI change from one
run to the next; a `--check` that wants every byte equal passes on one of them and fails on another
(liquid_visuals.py and story_asterion_victoire.py: 1 or 2 pixels one step apart, without AVX-512).

An image is the generator's output when it has the same size, every channel is within MAX_DELTA of it
and at most one pixel in 2000 (at least 8) differs at all. A real change (a drawing moved, a colour,
a frame) changes far more than that; two renders on the same machine are still compared byte for byte.
"""

import io

import numpy as np
from PIL import Image

MAX_DELTA = 2


def pixels(x):
    """RGBA pixels of a numpy array, PNG bytes or a path."""
    if isinstance(x, np.ndarray):
        return x
    if isinstance(x, (bytes, bytearray)):
        x = io.BytesIO(x)
    with Image.open(x) as im:
        return np.array(im.convert("RGBA"))


def same_pixels(a, b):
    """True when the two images are the same drawing, up to the last bit of a few pixels."""
    a, b = pixels(a), pixels(b)
    if a.shape != b.shape:
        return False
    d = np.abs(a.astype(np.int16) - b.astype(np.int16))
    if d.size == 0:
        return True
    if int(d.max()) > MAX_DELTA:
        return False
    changed = d.any(axis=-1) if d.ndim == 3 else d > 0
    allowed = max(8, (a.shape[0] * a.shape[1]) // 2000)
    return int(changed.sum()) <= allowed
