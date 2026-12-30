"""Outremonde, la Mer de nuages (2.240): mere brume0 (96x100), drawn by om_brume.py (the jellyfish of mist at the
scale 1.0): a bell of pale mist, its dome and glint, a frilled rim, two eyes, a heart of dawn, threads of drizzle below. The
Mère-Brume divides into two Brumelines, each into two Brumettes (« deathSpawn », tools/contentgen/outremonde_nuages_boss.py)."""
from om_brume import *  # noqa: F401,F403


class MereBrume(Brume):
    ID = "mere_brume"
    W, H = 96, 100
    K, OX, OY, THREADS_N = 1.0, 0, 0, 5
    BOX = (20,10,76,66)


emit(MereBrume, __name__)
