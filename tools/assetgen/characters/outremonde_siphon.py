"""Outremonde, les Conduits (2.248, a lord of the place): Le Siphon (128x84, box 56x44), a sewer snail in a shell of cast iron: a
spiral of riveted plates with a drain grate at its heart (where its pilot light glows), a slimy foot of sludge, two stalks with
small gauges for eyes, a round mouth that spits. It sucks, spits poisoned sludge, empties itself to flood the room and whirls.
Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403

SHELL = (54, 46)
MOUTH = (92, 66)


def coquille(turn_=0.0):
    x, y = SHELL
    out = dome(x - 24, y - 22, x + 24, y + 22, FER, "coquille")
    for i, r in enumerate((18, 12, 7)):
        pts = [(x + r * math.cos(a), y + r * 0.92 * math.sin(a)) for a in [turn_ + 2 * math.pi * j / 18 for j in range(19)]]
        out += [Tm(2, FER[3], pts, "coquille : spire"), Tm(1, FER[1], pts[10:16], "coquille : spire")]
    out += rivets([(round(x + 21 * math.cos(turn_ + k)), round(y + 19 * math.sin(turn_ + k))) for k in range(0, 6)], FER[0], "coquille")
    out += [Tm(1, ROUILLE[2], [(x - 18, y + 14), (x - 10, y + 20)], "coquille : rouille")]
    out += coeur_veilleuse((x, y), 3)
    out += [Tm(1, FER[4], [(x - 3, y - 2), (x + 3, y - 2)], "grille"), Tm(1, FER[4], [(x - 3, y + 2), (x + 3, y + 2)], "grille")]
    return out


def pied(stretch=0.0, lift=0.0):
    s = stretch
    out = plaque([(24 - s, 80), (30, 70), (70, 66), (92 + s, 60 - lift), (100 + s, 66 - lift), (96 + s, 76), (80 + s, 80)], BOUE, "pied")
    out += [Tm(1, BOUE[0], [(34, 72), (60, 69), (86 + s, 64 - lift)], "pied : bave")]
    out += [Em(BOUE[3], 26 - s, 78, 98 + s, 82, "pied : semelle")]
    return out


def tete(mouth=0.0, stalk=0.0, lift=0.0, s=0.0):
    mx, my = MOUTH[0] + s, MOUTH[1] - lift
    out = []
    for dx, h in ((-4, 18), (3, 22)):
        top = (mx + dx + 2 + stalk, my - h - stalk)
        out += tuyau([(mx + dx, my - 4), top], 3, BOUE, "pédoncule", reflet=False)
        out += jauge(top, 2, "oeil", aiguille=40 + 20 * stalk, cadre=LAITON)
    out += dome(mx - 6, my - 8, mx + 10, my + 6, BOUE, "museau", eclat=False)
    r = 2 + mouth
    out += [Em(FER[3], mx + 4, my - r, mx + 10, my + r, "bouche"), Em(NUIT[2], mx + 6, my - r + 1, mx + 10, my + r - 1, "bouche : creux")]
    out += goutte((mx + 8, my + r + 3), BOUE, "bave")
    return out


def corps(turn_=0.0, mouth=0.0, stalk=0.0, lift=0.0, stretch=0.0):
    return pied(stretch, lift) + tete(mouth, stalk, lift, stretch) + coquille(turn_)


class Siphon(Conduite):
    ID = "siphon"
    W, H = 128, 84
    BOX = (28, 40, 84, 84)
    MARKS = corps()

    def rangees(self):
        F = self.f
        fr = lambda **kw: F(marks=corps(*(kw.pop(k, 0.0) for k in ("turn_", "mouth", "stalk", "lift", "stretch"))), **kw)  # noqa: E731
        drip = lambda i: goutte((96 + 2 * i, 76), BOUE, "bave")  # noqa: E731
        idle = [fr(stalk=a) for a in (0, 0.5, 1, 1, 0.5, 0)]
        walk = [fr(stretch=s, stalk=0.5, dy=(0 if s else 1)) for s in (0, 2, 4, 4, 2, 0)]
        tele = [fr(lift=2, mouth=1), fr(lift=4, mouth=2, coeur=1), fr(lift=6, mouth=3, coeur=2), fr(lift=6, mouth=3, coeur=2, dx=-1)]
        attack = [fr(stretch=8, mouth=4, lift=2, coeur=2, add=[Tm(1, VAPEUR[0], [(112, 52), (114, 64), (112, 74)], "traînée")]), fr(stretch=10, mouth=3, coeur=1),
                  fr(stretch=6, mouth=2), fr(stretch=2), fr()]
        spit = lambda i: [b for j in range(3) for b in goutte((106 + 4 * j + 3 * i, 60 - 3 * j), BOUE, "crachat")]  # noqa: E731
        tc = [fr(lift=3, mouth=2), fr(lift=5, mouth=4, coeur=1, stalk=1), fr(lift=6, mouth=5, coeur=2, stalk=1), fr(lift=6, mouth=5, coeur=2, stalk=1, dx=-1)]
        crachat = [fr(lift=4, mouth=5, coeur=2, add=spit(0)), fr(lift=3, mouth=4, coeur=1, add=spit(1)), fr(lift=2, mouth=2), fr()]
        tcr = [fr(turn_=0.4, mouth=1), fr(turn_=0.8, mouth=2, coeur=1, add=[drip(0)]), fr(turn_=1.2, mouth=3, coeur=2, add=[drip(0), drip(2)]),
               fr(turn_=1.6, mouth=3, coeur=2, dy=1, add=[drip(1), drip(3)])]
        flot = lambda i: [Em(BOUE[2], 20 - 2 * i, 78, 100 + 2 * i, 84, "flot"), Em(BOUE[1], 30, 79, 60 + 4 * i, 82, "flot")]  # noqa: E731
        crue = [fr(turn_=2.0 + 0.4 * i, mouth=4, coeur=2 if i < 2 else 1, add=flot(i)) for i in range(4)]
        recover = [fr(dy=1, coeur=1), fr(dy=2), fr(dy=1)]
        roar = [fr(), fr(lift=4, stalk=1, mouth=2), fr(lift=8, stalk=2, mouth=5, coeur=2, add=spit(0)), fr(lift=8, stalk=2, mouth=5, coeur=2, add=spit(1)), fr(lift=4, coeur=1), fr()]
        hurt = [fr(dx=-2, coeur="h", stalk=-1, add=miettes(FER[0], [(34, 28), (76, 30)])), fr(dx=-1)]
        black = {("coquille : corps", "coquille : reflet"): FER[3], ("pied : corps",): BOUE[3]}
        death = [fr(dx=-2, coeur="h", stalk=-2), fr(coeur=-1, cols=black, stalk=-3, lift=-2, add=bouffee((54, 20), 5)),
                 fr(coeur=-1, cols=black, stalk=-4, lift=-3, dy=2, add=bouffee((50, 16), 6)), fr(coeur=-2, cols=black, stalk=-4, lift=-3, dy=3, add=flot(1)),
                 fr(coeur=-2, cols=black, stalk=-4, lift=-3, dy=3, add=flot(2)), fr(coeur=-2, cols=black, stalk=-4, lift=-3, dy=3, keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=7),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_crachat", tc, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("crachat", crachat, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_crue", tcr, durations=[0.18, 0.2, 0.22, 0.22]),
            clip("crue", crue, fps=10, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Siphon, __name__)
