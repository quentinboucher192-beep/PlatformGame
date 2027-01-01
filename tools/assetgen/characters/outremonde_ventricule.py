"""Outremonde, le Cœur de l'Outremonde (a lord of the place): Le Ventricule (112x112, box 50x56), a chamber of the heart that
walks: an egg of the stone of flesh, muscled (the flesh shows along the seams of its fibres), two coronary braids wound round it,
two cut vessels for horns on its top (their frayed threads for a crest), the orchid heart in a chamber in its front, and two thick
legs of stone with knees of flesh. It beats twice (it swells twice and the ground beats), strikes twice, leaps and charges head
down, its vessels forward. Drawn by the kits om_kit_coeur and om_kit_coeur_sol."""
from om_kit_coeur_sol import *  # noqa: F401,F403

GROUND = 111
HIPS = ((46, 84), (66, 84))
LIFT = -6                  # the body drawn 6 pixels higher than its marks (its legs show more)
FEET = ((42, GROUND), (70, GROUND))
BACK = [STONE[1], STONE[2], STONE[3], STONE[4], STONE[4]]


def jambe(i, lift=0, crouch=0.0, body=0.0, fx=0):
    """Leg i (0 the far one, 1 the near one): from its hip (which moves with the body) through its knee (pushed out when it
    crouches) to its foot (raised by `lift`, moved by `fx`)."""
    ramp = BACK if i == 0 else STONE
    hx, hy = HIPS[i][0], HIPS[i][1] + body
    fxx, fy = FEET[i][0] + fx, FEET[i][1] - lift
    side = -1 if i == 0 else 1
    kx, ky = (hx + fxx) / 2.0 + side * (3 + 5 * crouch), (hy + fy) / 2.0 - 1
    knee = (round(kx), round(ky))
    name = "jambe%d" % (i + 1)
    out = membre([(hx, hy), knee], 10, ramp, name + " cuisse")
    out += membre([knee, (fxx, fy - 3)], 8, ramp, name + " tibia")
    out += [Em(FLESH[2] if i else FLESH[3], knee[0] - 3, knee[1] - 3, knee[0] + 3, knee[1] + 3, name + " genou"),
            Em(FLESH[1] if i else FLESH[2], knee[0] - 2, knee[1] - 3, knee[0], knee[1] - 1, name + " genou")]
    out += plaque([(fxx - 7, fy), (fxx - 5, fy - 5), (fxx + 5, fy - 5), (fxx + 8, fy - 1), (fxx + 8, fy)], ramp, name + " pied")
    out += [Tm(1, ramp[4], [(fxx - 2, fy - 1), (fxx - 2, fy - 3)], name + " pied : orteil"),
            Tm(1, ramp[4], [(fxx + 3, fy - 1), (fxx + 3, fy - 3)], name + " pied : orteil")]
    return out


def vaisseaux(k=0.0, forward=0.0):
    """The two cut vessels on its top, bent forward (`forward` 0..1 more, the charge), their frayed ends lying (k 0) to bristling."""
    out = []
    for i, (base, mid, tip, w) in enumerate((((48, 54), (44, 42), (50, 35), 8), ((62, 52), (64, 41), (72, 36), 9))):
        tipx = tip[0] + 10 * forward
        tipy = tip[1] + 8 * forward
        midx = mid[0] + 5 * forward
        pts = [base, (round(midx), mid[1] + round(3 * forward)), (round(tipx), round(tipy))]
        name = "vaisseau%d" % (i + 1)
        out += membre(pts, w, STONE if i else BACK, name)
        out += [Em(FLESH[2], tipx - 4, tipy - 3, tipx + 3, tipy + 2, name + " : lèvre"),
                Em(CREUX, tipx - 2, tipy - 2, tipx + 1, tipy + 1, name + " : ouverture")]
        cols = ORDER[4 * i:4 * i + 4]
        out += effilochures([(round(tipx) - 2, round(tipy) - 2), (round(tipx), round(tipy) - 3), (round(tipx) + 2, round(tipy) - 2)], k,
                            lie=150 if i == 0 else 20, up=250 + 25 * i + 40 * forward, ln=8, colours=cols, label="effilochure%d" % (i + 1))
    return out


def corps(crete=0.0, forward=0.0):
    out = masse(31, 47, 81, 97, STONE, "corps")
    out += [Pm(STONE[3], [(44, 92), (68, 92), (58, 101), (54, 101)], "corps : pointe")]
    for pts in ([(38, 60), (36, 72), (40, 86)], [(46, 52), (42, 66), (44, 82), (50, 93)], [(72, 56), (77, 68), (75, 84)]):
        out += couture(pts, FLESH[3], label="corps : fibre")
    out += couture([(58, 50), (56, 62)], FLESH[2], label="corps : fibre")
    out += corde([(40, 52), (46, 60), (50, 72), (52, 86), (56, 97)], 5, ("corail", "corail", "soleil"), "coronaire1", period=4.0)
    out += corde([(76, 58), (70, 64), (68, 76), (72, 90)], 5, ("turquoise", "turquoise", "bleu"), "coronaire2", period=4.0)
    out += chambre((63, 74), 5, "chair")
    out += corde([(32, 78), (44, 84), (56, 86), (68, 84), (80, 78)], 5, ("violet", "blanc", "or"), "ceinture", period=4.0)
    return out


BODY = ("corps", "coronaire1", "coronaire2", "chair", "logement du coeur", "coeur", "point blanc", "ceinture", "vaisseau1",
        "vaisseau2", "effilochure1", "effilochure2")


class Ventricule(Bete):
    ID = "ventricule"
    REGION = "coeur"
    W, H = 112, 112
    BOX = (31, 56, 81, 112)                # x 31..81, y 56..112: pivot [56, 112]
    MARKS = jambe(0) + vaisseaux() + corps() + jambe(1)
    COEUR = HEART_LABELS

    def rangees(self):
        F = self.f

        def fr(crete=0.0, forward=0.0, crouch=0.0, lifts=(0, 0), fxs=(0, 0), body=0.0, s=1.0, lean=0.0, add=(), **kw):
            """crouch: the knees bent (the body down 8 pixels at 1); body: the body moved up (-) or down (+) besides; lean:
            degrees the body leans forward round its hips; s: its swell."""
            dyb = body + 8 * crouch
            marks = jambe(0, lifts[0], crouch, dyb, fxs[0]) + vaisseaux(crete, forward) + corps(crete, forward) + jambe(1, lifts[1], crouch, dyb, fxs[1])
            f = chain(move(0, LIFT), scale((56, 86), s, s), turn((56, 86), lean), move(0, dyb))
            return F(marks=marks, moves=[(BODY, f)], add=list(add), **kw)

        idle = [fr(s=battement(i), coeur=1 if i in (1, 3) else 0, crete=0.1 * (i % 2)) for i in range(6)]
        steps = [((4, 0), (2, -2), -1), ((2, 0), (3, -1), 0), ((0, 0), (0, 0), 0), ((0, 4), (-2, 2), -1), ((0, 2), (-1, 3), 0), ((0, 0), (0, 0), 0)]
        walk = [fr(lifts=l, fxs=f, body=b, lean=3 * math.sin(TAU * i / 6)) for i, (l, f, b) in enumerate(steps)]
        # Double frappe: it rears, then strikes twice with its whole body
        tele = [fr(crete=0.4, coeur=1, lean=-5), fr(crete=0.8, coeur=1, lean=-9, s=1.03), fr(crete=1, coeur=2, lean=-12, s=1.05),
                fr(crete=1, coeur=2, lean=-12, s=1.05, dx=tremble(3, 4))]
        hitfx = lambda: trainee([(86, 60), (96, 68), (98, 80)]) + trainee([(84, 50), (94, 54)])  # noqa: E731
        attack = [fr(crete=1, coeur=2, lean=14, dx=3, add=hitfx()), fr(crete=1, coeur=1, lean=4, dx=1), fr(crete=1, coeur=2, lean=14, dx=3, add=hitfx()),
                  fr(crete=0.6, coeur=1, lean=4, dx=1), fr(crete=0.3)]
        # Bat (the double wave, the systole): it swells twice and the ground beats twice
        tbat = [fr(crete=0.4, coeur=1, s=1.03, crouch=0.2), fr(crete=0.8, coeur=1, s=1.06, crouch=0.35), fr(crete=1, coeur=2, s=1.09, crouch=0.5),
                fr(crete=1, coeur=2, s=1.09, crouch=0.5, dx=tremble(3, 4))]
        waves = lambda k: onde_sol(30, GROUND, -1, k) + onde_sol(82, GROUND, 1, k)  # noqa: E731
        bat = [fr(crete=1, coeur=2, s=0.9, crouch=0.6, add=waves(0)), fr(crete=1, coeur=1, s=1.1, add=waves(6)),
               fr(crete=1, coeur=2, s=0.9, crouch=0.6, add=waves(12) + waves(0)), fr(crete=1, coeur=1, s=1.08, add=waves(6)),
               fr(crete=0.5, s=1.0, add=waves(12))]
        # Bond: it crouches deep, springs, tucks its legs, lands
        tsaut = [fr(crouch=0.4, crete=0.4, coeur=1), fr(crouch=0.7, crete=0.8, coeur=1, s=1.02), fr(crouch=1.0, crete=1, coeur=2, s=1.04),
                 fr(crouch=1.0, crete=1, coeur=2, s=1.04, dx=tremble(3, 4))]
        saut = [fr(crete=1, coeur=2, body=-4, lifts=(2, 2), add=trainee([(40, 96), (40, 104)]) + trainee([(72, 96), (72, 104)])),
                fr(crete=1, coeur=2, body=-10, lifts=(8, 8), fxs=(4, -4), crouch=0.0, dy=-2),
                fr(crete=1, coeur=1, crouch=1.0, s=1.06, add=waves(0) + eclats(STONE[2], [(28, GROUND), (86, GROUND)])),
                fr(crete=0.6, coeur=1, crouch=0.5, add=waves(8)), fr(crete=0.3)]
        # Ruée: head down, its vessels forward, it charges
        tcharge = [fr(crete=0.5, coeur=1, lean=8, forward=0.4, crouch=0.2), fr(crete=0.9, coeur=1, lean=14, forward=0.7, crouch=0.35, fxs=(-2, -2)),
                   fr(crete=1, coeur=2, lean=18, forward=1.0, crouch=0.5, fxs=(-3, -3)),
                   fr(crete=1, coeur=2, lean=18, forward=1.0, crouch=0.5, fxs=(-3, -3), dx=tremble(3, 4))]
        streak = lambda i: trainee([(26, 60 + 3 * i), (16, 60 + 3 * i)]) + trainee([(24, 80 - 2 * i), (12, 80 - 2 * i)]) + [  # noqa: E731
            Em(STONE[3], 20 - 3 * i, 106, 30 - 2 * i, GROUND, "poussière")]
        charge = [fr(crete=1, coeur=2 if i % 2 == 0 else 1, lean=20, forward=1.0, crouch=0.3, lifts=((3, 0), (0, 3))[i % 2],
                     fxs=((4, -4), (-4, 4))[i % 2], body=-1 if i % 2 else 0, add=streak(i % 3)) for i in range(4)]
        recover = [fr(crouch=0.4, coeur=1, lean=4), fr(crouch=0.2, lean=2), fr()]
        roar = [fr(), fr(crete=0.6, lean=-6, s=1.03), fr(crete=1, coeur=2, lean=-12, s=1.08, add=anneau((56, 64), 34, 28, a0=190, a1=350)),
                fr(crete=1, coeur=2, lean=-12, s=1.08, dx=1, add=anneau((56, 64), 40, 33, a0=190, a1=350)), fr(crete=0.6, coeur=1, lean=-5, s=1.03), fr()]
        hurt = [fr(dx=-2, coeur="h", lean=-6, s=0.97, add=eclats(STONE[1], [(32, 56), (80, 58)])), fr(dx=-1, lean=-3)]
        dull = {("corps",): STONE[3], "chair": FLESH[3]}
        half = lambda k: [Moitie((56, 30), (56, 112), -6 * k, -1, about=(48, GROUND), dy=k),  # noqa: E731
                          Moitie((56, 30), (56, 112), 6 * k, about=(64, GROUND), dy=k)]
        crack = fente([(56, 48), (58, 70), (55, 96)], CREUX)
        death = [fr(dx=-2, coeur="h", lean=-6, add=[crack]), fr(coeur=-1, cols=dull, crouch=0.5, add=[crack]),
                 fr(coeur=-2, cols=dull, crouch=1.0, cut=half(1)), fr(coeur=-2, cols=dull, crouch=1.0, cut=half(2)),
                 fr(coeur=-2, cols=dull, crouch=1.0, cut=half(3), keep={"*": 0.5}),
                 self.vide(poussiere(STONE[2], [(34, GROUND), (48, GROUND), (62, GROUND), (76, GROUND)])
                           + [Tm(1, THREADS[n], [(24 + 9 * i, GROUND - 1 + (i % 2)), (30 + 9 * i, GROUND - (i % 2))], "fil") for i, n in enumerate(ORDER)])]
        return [
            clip("idle", idle, durations=[0.3, 0.1, 0.14, 0.1, 0.3, 0.35]),
            clip("walk", walk, fps=7, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.08, 0.05, 0.1, 0.12], events=[(0, "hit"), (2, "hit")]),
            clip("telegraph_bat", tbat, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("bat", bat, durations=[0.08, 0.14, 0.08, 0.14, 0.2], events=[(0, "fire"), (2, "impact")]),
            clip("telegraph_saut", tsaut, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("saut", saut, durations=[0.08, 0.2, 0.1, 0.12, 0.14], events=[(0, "hit"), (2, "impact")]),
            clip("telegraph_charge", tcharge, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("charge", charge, fps=12, loop=True, events=[(0, "hit")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Ventricule, __name__)
