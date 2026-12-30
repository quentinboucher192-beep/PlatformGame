"""Simulation 56 (« des boss plus durs »): what a blow leaves on Nova, heard when it takes her and with each heart it costs
(game/gameplay/Afflictions.h). The slow and the paralysis keep freeze.wav."""
from sfx.core import sound
from sfx.kit import *  # noqa: F401,F403


@sound('poison_hit', -17, 'player', fade_out=0.08)
def poison_hit(rng):
    """Poisoned: a wet, sour gurgle, three bubbles rising and popping, a low sickly wobble under them."""
    d = 0.55
    n = ns(d)
    t = np.arange(n) / SR
    wobble = sine(points(n, [(0, 120), (d, 80)], 'exp') * (1.0 + 0.12 * np.sin(2 * np.pi * 7 * t)), n) * perc(n, 0.01, 0.25) * 0.45
    goo = svf(noise(d, rng, 'pink'), points(n, [(0, 900), (d, 300)], 'exp'), 3.0, 'bp') * perc(n, 0.005, 0.18) * 0.6
    pops = [(0.06 + 0.11 * k, chirp(500 + 180 * k, 1400 + 260 * k, 0.05, 'sine', decay=0.025) * 0.35) for k in range(3)]
    return place([(0.0, wobble), (0.0, goo)] + pops)


@sound('poison_tick', -21, 'player', fade_out=0.05)
def poison_tick(rng):
    """A heart lost to the poison: one sour bubble and a short sick throb."""
    d = 0.3
    n = ns(d)
    throb = sine(points(n, [(0, 160), (d, 95)], 'exp'), n) * perc(n, 0.004, 0.12) * 0.5
    pop = chirp(420, 1100, 0.05, 'sine', decay=0.02) * 0.35
    return place([(0.0, throb), (0.03, pop)])


@sound('burn_hit', -16, 'player', fade_out=0.1)
def burn_hit(rng):
    """Set alight: a whoomp of flame catching, a hiss and a crackle of embers."""
    d = 0.6
    n = ns(d)
    whoomp = svf(noise(d, rng, 'pink'), points(n, [(0, 300), (0.08, 2200), (d, 700)], 'exp'), 0.9, 'lp') * perc(n, 0.01, 0.22)
    hiss = svf(noise(d, rng, 'white'), 5200, 1.2, 'bp') * perc(n, 0.02, 0.3) * 0.3
    embers = crackle(d, rng, rate=70) * 0.45
    return mix(whoomp * 0.8, hiss, embers)


@sound('burn_tick', -20, 'player', fade_out=0.05)
def burn_tick(rng):
    """A heart lost to the burn: a short sear and two sparks."""
    d = 0.25
    n = ns(d)
    sear = svf(noise(d, rng, 'pink'), 3000, 1.5, 'bp') * perc(n, 0.003, 0.08) * 0.7
    sparks = crackle(d, rng, rate=40) * 0.4
    return mix(sear, sparks)


@sound('burn_out', -19, 'player', fade_out=0.1)
def burn_out(rng):
    """The burn put out by water: a steam hiss that falls away."""
    d = 0.5
    n = ns(d)
    steam = svf(noise(d, rng, 'white'), points(n, [(0, 6500), (d, 2500)], 'exp'), 1.0, 'bp') * perc(n, 0.005, 0.22)
    sizzle = crackle(d, rng, rate=55) * perc(n, 0.002, 0.12) * 0.3
    return mix(steam * 0.7, sizzle)
