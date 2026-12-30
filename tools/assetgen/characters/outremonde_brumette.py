"""Outremonde, la Mer de nuages (2.240): brumette0 (32x36), drawn by om_brume.py (the jellyfish of mist at the
scale 0.33): a bell of pale mist, its dome and glint, a frilled rim, two eyes, a heart of dawn, threads of drizzle below. The
Mère-Brume divides into two Brumelines, each into two Brumettes (« deathSpawn », tools/contentgen/outremonde_nuages_boss.py)."""
from om_brume import *  # noqa: F401,F403


class Brumette(Brume):
    ID = "brumette"
    W, H = 32, 36
    K, OX, OY, THREADS_N = 0.33, 0, 1, 3
    BOX = (8,5,24,21)


emit(Brumette, __name__)
