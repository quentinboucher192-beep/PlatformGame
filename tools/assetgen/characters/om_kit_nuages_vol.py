"""Outremonde, la Mer de nuages (1er janvier): the rows of the six lords of the sky (outremonde_cyclonelle.py, _greleur, _embrasee,
_tonnant, _nocturle, _serpentarc), all fliers drawn by om_kit_nuages. Not a creature (its name does not start with outremonde_).

`Volant` is a `Bete` whose subclass says which marks beat (HIGH and LOW: its two wings, or its two fists, or the two halves of
its coils; ROOT, the point they turn round), which trail behind (TAIL, whipped round TAIL_A -> TAIL_B), where its strike comes
from (NOSE) and the colours of its sparks (SPARK) and of its death (DULL, DUST). Its rows are those every one of them needs:

    idle, move        the beat (wings opening and closing round ROOT), the tail whipping
    telegraph, attack what it shoots: the heart swelling, then sparks at its nose (event « fire » on the first frame)
    telegraph_pique   its strike (dive, lunge, blow): wings folded, nose down, the hot marks (HOT) white
    pique             the strike itself, a loop
    recover           it shakes itself
    hurt, death       struck; out, it tips over and fades, a little dust left

A subclass may add its own rows (`extra(self, F)`)."""
from om_kit_nuages import *  # noqa: F401,F403


class Volant(Bete):
    REGION = "nuages"
    HIGH = ()
    LOW = ()
    TAIL = ()
    ROOT = (0, 0)
    TAIL_A, TAIL_B = (0, 0), (0, 0)
    NOSE = (0, 0)
    SPARK = "#ffe066"
    HOT = {}
    DULL = {}
    DUST = ("#8e9cc8", [])
    BEAT = 1.0      # how far the beat goes (1: the wings close by half)
    TILT = 1.0      # how far it tips into a dive

    def sel(self, labels):
        """The labels given and every label of MARKS that starts with one of them then a comma (« aile : haute » also picks
        « aile : haute, reflet »: a selector of the kit picks a label exactly, or by its first word)."""
        return tuple(dict.fromkeys(list(labels) + [m.label for m in self.MARKS for l in labels if m.label.startswith(l + ",")]))

    def beat(self, k):
        k = 1.0 + (k - 1.0) * self.BEAT
        out = []
        if self.HIGH:
            out.append((self.sel(self.HIGH), scale(self.ROOT, 1.0, k)))
        if self.LOW:
            out.append((self.sel(self.LOW), scale(self.ROOT, 1.0, k)))
        return out

    def whip(self, d):
        return [(self.sel(self.TAIL), along(self.TAIL_A, self.TAIL_B, 0, d, 1.4))] if self.TAIL else []

    def extra(self, F):
        return []

    def rangees(self):
        F = self.f
        flap = self.beat
        whip = self.whip
        t = self.TILT
        hot = self.HOT or None
        idle = [F(moves=flap(k) + whip(w), dy=dy) for k, w, dy in
                ((1.0, 0, 0), (0.85, 2, 1), (0.65, 3, 2), (0.85, 1, 1), (1.05, -1, 0), (1.15, -2, -1))]
        move = [F(moves=flap(k) + whip(w), dy=dy, tilt=4 * t) for k, w, dy in ((1.0, -1, 0), (0.7, 2, 2), (0.55, 4, 2), (0.9, 0, 0), (1.15, -3, -1))]
        fold = lambda k: flap(1.0 - 0.55 * k)  # noqa: E731
        tele_p = [F(moves=fold(k) + whip(-2 * k), tilt=10 * k * t, coeur=n, cols=hot if n == 2 else None)
                  for k, n in ((0.3, 1), (0.6, 1), (0.9, 2), (1.0, 2))]
        tele_p[-1] = F(moves=fold(1.0) + whip(-2), tilt=12 * t, coeur=2, cols=hot, dx=1)
        pique = [F(moves=fold(1.0) + whip(-4), tilt=a * t, coeur=2, cols=hot) for a in (22, 28, 30)]
        sparks = lambda r: etincelles(self.SPARK, self.NOSE, r, 5)  # noqa: E731
        tele = [F(moves=flap(1.1), coeur=1), F(moves=flap(1.2), coeur=1, cols=hot), F(moves=flap(1.25), coeur=2, cols=hot),
                F(moves=flap(1.25), coeur=2, cols=hot, dx=tremble(3, 4))]
        attack = [F(moves=flap(0.8), coeur=2, cols=hot, add=sparks(6)), F(moves=flap(0.7), coeur=1, add=sparks(10)), F(moves=flap(0.9))]
        recover = [F(moves=flap(1.0) + whip(1)), F(moves=flap(0.9) + whip(0))]
        hurt = [F(dx=-2, coeur="h", moves=flap(1.2), tilt=-6), F(dx=-1, moves=flap(1.0))]
        dull = self.DULL
        col, pts = self.DUST
        death = [F(dx=-2, coeur="h", tilt=-8, cols=hot), F(coeur=-1, cols=dull, moves=flap(0.6), tilt=10, dy=2),
                 F(coeur=-2, cols=dull, moves=flap(0.4), tilt=22, dy=6),
                 F(coeur=-2, cols=dull, moves=flap(0.3), tilt=34, dy=10, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=flap(0.3), tilt=40, dy=13, keep={"*": 0.3}),
                 self.vide(poussiere(col, pts) + poussiere(self.SPARK, pts[1:2]))]
        return [
            clip("idle", idle, fps=7),
            clip("move", move, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16], events=[(0, "fire")]),
            clip("telegraph_pique", tele_p, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("pique", pique, fps=12, loop=True),
            clip("recover", recover, durations=[0.25, 0.35]),
        ] + self.extra(F) + [
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.18]),
        ]
