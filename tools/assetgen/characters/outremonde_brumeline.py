"""Outremonde, la Mer de nuages (2.240): brumeline0 (56x60), drawn by om_brume.py (the jellyfish of mist at the
scale 0.56): a bell of pale mist, its dome and glint, a frilled rim, two eyes, a heart of dawn, threads of drizzle below. The
Mère-Brume divides into two Brumelines, each into two Brumettes (« deathSpawn », tools/contentgen/outremonde_nuages_boss.py)."""
from om_brume import *  # noqa: F401,F403


class Brumeline(Brume):
    ID = "brumeline"
    W, H = 56, 60
    K, OX, OY, THREADS_N = 0.56, 1, 2, 5
    BOX = (13,8,43,38)


emit(Brumeline, __name__)
