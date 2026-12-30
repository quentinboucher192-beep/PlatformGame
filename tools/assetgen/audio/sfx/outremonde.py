"""L'Outremonde (31 décembre): the cry of each region (the open ones, then the four still closed), heard when one of its bosses sees Nova and when it falls (until then
every one of them roared with the campaign's boss_roar). The same build as boss_roar (a growl through moving formants, a sub, a
room), each with the matter of its region over it."""
from sfx.core import sound
from sfx.enemies import _growl
from sfx.kit import *  # noqa: F401,F403
from dsp import chorus  # noqa: E402


def _voice(f, n, rng, f1, f2, rate=30.0, depth=0.55):
    """The growl of boss_roar through two moving formants and a little body."""
    v = _growl(f, n, rng, rate=rate, depth=depth) + 0.6 * _growl(f * 1.5, n, rng, rate * 0.9, 0.5)
    return svf(v, f1, 3.0, 'bp') + 0.6 * svf(v, f2, 4.0, 'bp') + 0.22 * svf(v, 180, 0.8, 'lp')


def _env(n, d):
    return points(n, [(0, 0), (0.12, 0.85), (0.32, 1.0), (d * 0.68, 0.8), (d, 0)])


@sound('roar_racines', -10, 'boss', fade_out=0.3)
def roar_racines(rng):
    """Les Racines suspendues: an old tree's groan, low and slow, its wood creaking under it and its leaves shivering."""
    d = 2.3
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 46), (0.35, 58), (1.5, 50), (d, 36)], 'exp') * (1.0 + 0.03 * np.sin(2 * np.pi * 3.5 * t))
    f1 = points(n, [(0, 380), (0.4, 560), (1.5, 450), (d, 300)], 'exp')
    f2 = points(n, [(0, 760), (0.4, 980), (1.5, 800), (d, 560)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=18.0, depth=0.65)
    creak = svf(crackle(d, rng, rate=24, decay=False), points(n, [(0, 300), (d, 520)], 'exp'), 5.0, 'bp') * env
    leaves = svf(noise(d, rng, 'pink'), 3200, 0.9, 'bp') * (0.5 + 0.5 * np.abs(lfo(n, 13))) * env
    sub = sine(f, n) * env * 0.4
    x = soft_clip(voc * env * 0.9, 2.0) + creak * 0.5 + leaves * 0.25 + sub
    return room(x, rng, t60=1.6, wet=0.25)


@sound('roar_nuages', -10, 'boss', fade_out=0.35)
def roar_nuages(rng):
    """La Mer de nuages: a higher, airy voice carried off by the wind, a long whistle of air riding it."""
    d = 2.2
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 88), (0.3, 104), (1.4, 92), (d, 70)], 'exp') * (1.0 + 0.02 * np.sin(2 * np.pi * 5 * t))
    f1 = points(n, [(0, 620), (0.4, 860), (1.4, 700), (d, 480)], 'exp')
    f2 = points(n, [(0, 1300), (0.4, 1600), (1.4, 1250), (d, 900)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=26.0, depth=0.45)
    wind = svf(noise(d, rng, 'pink'), points(n, [(0, 700), (0.6, 2400), (d, 900)], 'exp'), 1.6, 'bp') * env
    whistle = sine(points(n, [(0, 1180), (0.5, 1420), (d, 1050)], 'exp') * (1.0 + 0.01 * np.sin(2 * np.pi * 6 * t)), n) * env
    sub = sine(f, n) * env * 0.25
    x = soft_clip(voc * env * 0.85, 1.6) + wind * 0.6 + whistle * 0.06 + sub
    return room(x, rng, t60=2.2, wet=0.32, hf=0.6)


@sound('roar_sables', -10, 'boss', fade_out=0.35)
def roar_sables(rng):
    """Les Sables creux: a dry, rasping roar in a hiss of blown sand, grains pattering down after it."""
    d = 2.2
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 64), (0.3, 78), (1.4, 66), (d, 46)], 'exp') * (1.0 + 0.02 * np.sin(2 * np.pi * 4.5 * t))
    f1 = points(n, [(0, 560), (0.4, 800), (1.4, 640), (d, 420)], 'exp')
    f2 = points(n, [(0, 1150), (0.4, 1450), (1.4, 1100), (d, 800)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=40.0, depth=0.7)
    hiss = svf(noise(d, rng), points(n, [(0, 3500), (0.5, 6000), (d, 4200)], 'exp'), 1.2, 'bp') * env
    grains = debris(d, rng, count=70, fmin=2500, fmax=8000, grain=(0.002, 0.01), start=0.5, gravity=False)
    sub = sine(f, n) * env * 0.3
    x = soft_clip(voc * env * 0.9, 2.2) + hiss * 0.35 + grains * 0.25 + sub
    return room(x, rng, t60=1.2, wet=0.18)


@sound('roar_forge', -10, 'boss', fade_out=0.35)
def roar_forge(rng):
    """La Forge noyée: a heavy clang of iron, then a deep roar that boils, steam hissing out at its end."""
    d = 2.3
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 50), (0.3, 62), (1.5, 54), (d, 38)], 'exp') * (1.0 + 0.03 * np.sin(2 * np.pi * 4 * t))
    f1 = points(n, [(0, 430), (0.4, 680), (1.5, 520), (d, 340)], 'exp')
    f2 = points(n, [(0, 880), (0.4, 1120), (1.5, 860), (d, 600)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=24.0, depth=0.6)
    boil = svf(noise(d, rng, 'brown'), 260, 1.5, 'bp') * (0.6 + 0.4 * np.abs(lfo(n, 9))) * env
    clang = bell(180, 1.6, ratio=1.41, index=3.0, decay=0.5, idx_decay=0.06)
    m = ns(0.9)
    steam = svf(noise(0.9, rng), 5200, 0.9, 'hp') * points(m, [(0, 0), (0.15, 1.0), (0.9, 0)])
    sub = sine(f, n) * env * 0.4
    x = soft_clip(voc * env * 0.9, 2.0) + boil * 0.5 + sub
    return room(place([(0.0, clang * 0.35), (0.05, x), (1.3, steam * 0.25)]), rng, t60=1.5, wet=0.22)


@sound('roar_conduits', -10, 'boss', fade_out=0.3)
def roar_conduits(rng):
    """Les Conduits: a groan that rings through pipes (a voice through narrow resonances that sweep), a valve's jets of steam,
    rivets knocking."""
    d = 2.2
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 42), (0.3, 52), (1.4, 46), (d, 34)], 'exp') * (1.0 + 0.02 * np.sin(2 * np.pi * 3 * t))
    f1 = points(n, [(0, 300), (0.4, 520), (1.4, 420), (d, 260)], 'exp')
    f2 = points(n, [(0, 900), (0.4, 1300), (1.4, 1050), (d, 700)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=22.0, depth=0.5)
    pipe = svf(voc, points(n, [(0, 240), (d, 380)], 'exp'), 9.0, 'bp') + svf(voc, points(n, [(0, 720), (d, 1140)], 'exp'), 9.0, 'bp')
    jets = svf(noise(d, rng), 4000, 1.0, 'hp') * np.clip(np.sin(2 * np.pi * 2.2 * t), 0, None) ** 3 * env
    knocks = np.zeros(n)
    for k in range(5):
        p = ns(0.25 + 0.38 * k + rng.uniform(0, 0.08))
        g = thump(240, 120, 0.12, tau=0.01, decay=0.03, click=0.7, rng=rng)
        e = min(n, p + len(g))
        knocks[p:e] += g[:e - p]
    sub = sine(f, n) * env * 0.35
    x = soft_clip((voc * 0.6 + pipe * 0.5) * env, 1.8) + jets * 0.25 + knocks * 0.2 + sub
    return room(x, rng, t60=1.8, wet=0.3, hf=0.5)


@sound('roar_lacs', -10, 'boss', fade_out=0.4)
def roar_lacs(rng):
    """Les Lacs du dessous: a long moan from deep water, rising and falling like a whale's, muffled, bubbles rising after it."""
    d = 2.6
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 70), (0.5, 96), (1.4, 78), (2.0, 104), (d, 66)], 'exp') * (1.0 + 0.015 * np.sin(2 * np.pi * 4 * t))
    f1 = points(n, [(0, 420), (0.6, 640), (2.0, 560), (d, 360)], 'exp')
    f2 = points(n, [(0, 820), (0.6, 1000), (2.0, 900), (d, 640)], 'exp')
    env = points(n, [(0, 0), (0.3, 0.8), (0.6, 1.0), (2.0, 0.85), (d, 0)])
    voc = _voice(f, n, rng, f1, f2, rate=12.0, depth=0.35)
    moan = sine(f * 2, n) + 0.4 * sine(f * 3, n)
    bubbles = np.zeros(n)
    for _ in range(14):
        p = ns(rng.uniform(0.5, d - 0.15))
        m = ns(0.06)
        b = sine(glide(m, rng.uniform(500, 900), rng.uniform(1100, 1800), 0.05), m) * perc(m, 0.002, 0.03)
        e = min(n, p + m)
        bubbles[p:e] += b[:e - p] * rng.uniform(0.4, 1.0)
    sub = sine(f * 0.5, n) * env * 0.35
    x = filt(soft_clip((voc * 0.7 + moan * 0.35) * env, 1.6), lp(2400, 0.7)) + bubbles * 0.18 + sub
    return room(x, rng, t60=2.6, wet=0.38, hf=0.4)


# 31 décembre, the regions still closed: their guardians cried boss_roar too.
@sound('roar_cite', -10, 'boss', fade_out=0.35)
def roar_cite(rng):
    """La Cité des engrenages: a cracked bell strikes, then a voice of brass through ratchets, ticking under it to the end."""
    d = 2.3
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 62), (0.3, 76), (1.5, 66), (d, 48)], 'exp') * (1.0 + 0.02 * np.sin(2 * np.pi * 4 * t))
    f1 = points(n, [(0, 520), (0.4, 760), (1.5, 620), (d, 420)], 'exp')
    f2 = points(n, [(0, 1150), (0.4, 1500), (1.5, 1200), (d, 820)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=20.0, depth=0.5)
    brass = svf(voc, points(n, [(0, 700), (d, 980)], 'exp'), 6.0, 'bp')
    gong = bell(146, 2.0, ratio=2.76, index=2.8, decay=0.7, idx_decay=0.12)  # the cracked bell: an inharmonic ratio
    ticks = np.zeros(n)
    for k in range(int(d / 0.4)):  # the measure of the city: a tick every 0.4 s
        p = ns(0.2 + 0.4 * k)
        g = blip(2400 if k % 2 == 0 else 1800, 0.03)
        e = min(n, p + len(g))
        ticks[p:e] += g[:e - p]
    sub = sine(f, n) * env * 0.35
    x = soft_clip((voc * 0.6 + brass * 0.5) * env, 1.8) + ticks * 0.12 + sub
    return room(place([(0.0, gong * 0.3), (0.06, x)]), rng, t60=1.9, wet=0.28)


@sound('roar_ciel', -10, 'boss', fade_out=0.4)
def roar_ciel(rng):
    """Le Ciel des épaves: a ghost's long call over the wind, the hull of a wreck creaking, sails snapping."""
    d = 2.4
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 74), (0.4, 92), (1.6, 80), (d, 58)], 'exp') * (1.0 + 0.04 * np.sin(2 * np.pi * 2.5 * t))
    f1 = points(n, [(0, 480), (0.5, 700), (1.6, 600), (d, 380)], 'exp')
    f2 = points(n, [(0, 1000), (0.5, 1300), (1.6, 1100), (d, 760)], 'exp')
    env = _env(n, d)
    voc = chorus(_voice(f, n, rng, f1, f2, rate=16.0, depth=0.4), rate=0.8, depth_ms=6.0)  # a voice doubled: the ghost
    wind = svf(noise(d, rng, 'pink'), points(n, [(0, 500), (0.8, 1800), (d, 600)], 'exp'), 1.4, 'bp') * env
    creak = svf(crackle(d, rng, rate=16, decay=False), points(n, [(0, 220), (d, 420)], 'exp'), 6.0, 'bp') * env
    snaps = np.zeros(n)
    for k in range(3):
        p = ns(0.5 + 0.6 * k + rng.uniform(0, 0.1))
        g = svf(noise(0.12, rng), 1400, 1.2, 'bp') * perc(ns(0.12), 0.002, 0.04)
        e = min(n, p + len(g))
        snaps[p:e] += g[:e - p]
    sub = sine(f, n) * env * 0.3
    x = soft_clip(voc * env * 0.85, 1.6) + wind * 0.5 + creak * 0.4 + snaps * 0.3 + sub
    return room(x, rng, t60=2.3, wet=0.34, hf=0.5)


@sound('roar_cristal', -10, 'boss', fade_out=0.4)
def roar_cristal(rng):
    """Les Cavernes de cristal: a voice through glass (narrow ringing resonances), shards chiming as it falls silent."""
    d = 2.3
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 80), (0.3, 98), (1.5, 86), (d, 64)], 'exp') * (1.0 + 0.02 * np.sin(2 * np.pi * 5 * t))
    f1 = points(n, [(0, 600), (0.4, 900), (1.5, 760), (d, 520)], 'exp')
    f2 = points(n, [(0, 1400), (0.4, 1900), (1.5, 1600), (d, 1100)], 'exp')
    env = _env(n, d)
    voc = _voice(f, n, rng, f1, f2, rate=24.0, depth=0.45)
    glass = svf(voc, points(n, [(0, 1700), (d, 2300)], 'exp'), 12.0, 'bp') + svf(voc, points(n, [(0, 3100), (d, 3900)], 'exp'), 12.0, 'bp')
    chimes = sparkle(1.0, rng, count=12, fmin=2600.0, fmax=7000.0, level=0.8)
    sub = sine(f, n) * env * 0.3
    x = soft_clip((voc * 0.6 + glass * 0.4) * env, 1.7) + sub
    return room(place([(0.0, x), (1.3, chimes * 0.25)]), rng, t60=2.4, wet=0.36, hf=0.7)


@sound('roar_coeur', -10, 'boss', fade_out=0.45)
def roar_coeur(rng):
    """Le Cœur de l'Outremonde: two heavy heartbeats, then a deep voice of many throats, and the beat again under it."""
    d = 2.6
    n = ns(d)
    t = np.arange(n) / SR
    f = points(n, [(0, 44), (0.5, 56), (1.7, 48), (d, 34)], 'exp') * (1.0 + 0.02 * np.sin(2 * np.pi * 3 * t))
    f1 = points(n, [(0, 360), (0.6, 560), (1.7, 460), (d, 300)], 'exp')
    f2 = points(n, [(0, 760), (0.6, 1020), (1.7, 860), (d, 560)], 'exp')
    env = points(n, [(0, 0), (0.35, 0.0), (0.55, 0.9), (0.8, 1.0), (d * 0.7, 0.8), (d, 0)])
    voc = _voice(f, n, rng, f1, f2, rate=14.0, depth=0.5) + 0.7 * _voice(f * 1.26, n, rng, f1 * 1.1, f2 * 1.1, rate=13.0, depth=0.5)
    beats = np.zeros(n)
    for p0 in (0.0, 0.22, 1.2, 1.42, 2.1, 2.32):  # lub-dub, three times
        p = ns(p0)
        g = thump(90, 40, 0.22, tau=0.03, decay=0.07, click=0.2, rng=rng)
        e = min(n, p + len(g))
        beats[p:e] += g[:e - p]
    sub = sine(f * 0.5, n) * env * 0.35
    x = soft_clip(voc * env * 0.7, 1.8) + beats * 0.6 + sub
    return room(x, rng, t60=2.2, wet=0.3, hf=0.45)
