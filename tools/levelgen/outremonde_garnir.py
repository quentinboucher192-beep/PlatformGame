"""La passe qui garnit les salles des Racines (2.209).

Le cahier des charges du joueur (25 décembre) : jamais une salle dont on n'utilise que 20 % ; toujours au moins 80 % ;
jamais que du platforming ; des plateformes qui tournent ; des passages cachés et des niches qu'ouvre un pouvoir (le
bouclier passe le rideau rouge, le téléporteur la barrière violette, le dash le cristal, l'Onde la barrière d'énergie, la
bombe la roche fêlée) ; des blocs qu'on frappe par-dessous et qui font pousser une liane ; la caméra qui recule quand la
salle est grande.

La mesure est celle de l'audit : la part de l'intérieur de la salle (sa coque d'une tuile exceptée) à moins de PORTEE
tuiles d'une chose où jouer (un sol, une plateforme, une créature, un objet ; ni le décor, ni les zones, ni la coque).

garnir() pose, du bas vers le haut, des branches à portée d'un double saut de ce qui porte déjà Nova, là où la salle est
vide, jusqu'à CIBLE ; quelques-unes tournent (orbites) ; avant elles, une niche fermée par un pouvoir et une corniche à
liane. Les créatures sont déjà là (outremonde.py, peupler et les embuscades). Rien ne touche une porte, un trou, une place livrée, ni
(dans une salle d'un type) ce qui fait son épreuve. Ne tire qu'avec son propre hasard : les autres tirages ne bougent pas.
"""

import math

T = 16
PORTEE = 4  # tuiles : ce que Nova atteint d'une surface ou d'une chose (un saut)
CIBLE = 0.85  # vise un peu plus haut : la plupart finissent au-dessus de 80 %
MONTEE = 5  # tuiles : la plus haute marche d'une branche à la suivante (double saut : 6,4)
ECART = 4   # tuiles : le plus grand vide entre deux branches qu'on enchaîne
HORS_JEU = {"light", "sign", "room", "camera_zone", "music_zone", "dark_zone", "parallax", "emitter", "combat_zone",
            "secret_area", "trigger", "damage_zone", "gravity_zone", "door", "decor"}
COUCHES_DECOR = {"decor", "background", "foreground", "bg_decor", "fg_decor"}
PORTENT = {"solid", "oneway", "crumble_platform", "moving_platform", "bounce_pad", "push_block", "carry_block", "hit_block",
           "power_gate", "cracked_wall", "melt_ice", "beat_platform", "vanish_floor", "color_block"}
# Ce qui ferme une niche : ce qu'on trouve déjà dans les Racines (l'Onde, le Dash ; la bombe posée devant la roche fêlée ;
# des briques cassées d'un saut par-dessous). shortcut: ni bouclier ni téléporteur tant qu'aucune de leurs tablettes n'est
# dans le monde (une niche qu'on ne peut pas ouvrir serait une fausse promesse) ; les ajouter ici quand elles y seront.
POUVOIRS = ("wave", "dash", "bombe", "brique")
SOL_SEUL = {"sol_interdit", "la_montee", "trois_grilles", "danger_aux_trousses", "fuyard", "pas_mesure", "voyage_suspendu",
            "arene_changeante", "champion"}  # leur épreuve est dans le vide : on n'y pose rien qui porte Nova


def boite(o):
    x, y, w, h = o["rect"]
    return int(x // T), int(y // T), int(-(-(x + w) // T)), int(-(-(y + h) // T))


class Grille:
    def __init__(self, x0, y0, W, H):
        self.x0, self.y0, self.W, self.H = x0, y0, W, H
        self.v = bytearray(W * H)

    def marque(self, a, b, c, e):
        a, b, c, e = math.floor(a), math.floor(b), math.ceil(c), math.ceil(e)
        a, c = max(a - self.x0, 0), min(c - self.x0, self.W)
        b, e = max(b - self.y0, 0), min(e - self.y0, self.H)
        for y in range(b, e):
            self.v[y * self.W + a:y * self.W + c] = b"\x01" * max(0, c - a)

    def somme(self):
        """La table des sommes : vide(a, b, c, e) et compte(a, b, c, e) en un temps."""
        W, H = self.W, self.H
        s = [0] * ((W + 1) * (H + 1))
        for y in range(H):
            run = 0
            for x in range(W):
                run += self.v[y * W + x]
                s[(y + 1) * (W + 1) + x + 1] = s[y * (W + 1) + x + 1] + run
        self.s = s

    def compte(self, a, b, c, e):
        a, b, c, e = math.floor(a), math.floor(b), math.ceil(c), math.ceil(e)
        a, c = max(a - self.x0, 0), min(c - self.x0, self.W)
        b, e = max(b - self.y0, 0), min(e - self.y0, self.H)
        if a >= c or b >= e:
            return 0
        W1, s = self.W + 1, self.s
        return s[e * W1 + c] - s[b * W1 + c] - s[e * W1 + a] + s[b * W1 + a]


def joue(o, x0, y0, x1, y1):
    """Ce qui compte pour la mesure (la même que l'audit) : ni décor, ni zone, ni la coque de la salle."""
    if o.get("layer") in COUCHES_DECOR or o["type"] in HORS_JEU:
        return False
    if o["type"] == "solid":
        a, b, c, e = boite(o)
        W, H = x1 - x0, y1 - y0
        if a - x0 <= 1 or b - y0 <= 1 or c - x0 >= W - 1 or e - y0 >= H - 1 or (c - a) * (e - b) > W * H * 0.25:
            return False
    return True


def couverture(objets, x0, y0, x1, y1):
    g = Grille(x0, y0, x1 - x0, y1 - y0)
    for o in objets:
        if joue(o, x0, y0, x1, y1):
            a, b, c, e = boite(o)
            g.marque(a - PORTEE, b - PORTEE, c + PORTEE, e + PORTEE)
    W, H = g.W, g.H
    return sum(g.v[y * W + x] for y in range(1, H - 1) for x in range(1, W - 1)) / ((W - 2) * (H - 2)), g


def garnir(salle, objets, poser, hasard, *, reserve=(), trous=(), typee=None, volants=0, serie=None, cachee=None):
    """salle : (x0, y0, x1, y1, X0, Y0, F) en tuiles (la cellule, son intérieur, son sol) ; objets : ce qu'elle tient ;
    poser : les fonctions qui posent (branche, orbite, roche, porte_pouvoir, roche_felee, bombe, brique, eclats, bloc_liane) ;
    reserve : les boîtes (tuiles) où rien ne va (portes, trous, places livrées, calmes) ; trous : les colonnes [a, b) du sol
    qui ne portent pas ; typee : le type de la salle, s'il en a un ; volants : combien de créatures volantes l'étape 5
    peut ajouter (poser["volant"]) ; serie : « rythme », « vague », « tapis », « effrite », « caisse » ou rien, ce que deviennent ses branches
    (l'étape 6) ; cachee : (« liane », « couleur » ou « minuterie », son propre hasard) ou rien, la niche de l'étape 2 bis.
    Rend ce qui a été posé, par sorte, et la mesure avant et après."""
    x0, y0, x1, y1, X0, Y0, F = salle
    W, H = x1 - x0, y1 - y0
    avant, vu = couverture(objets, x0, y0, x1, y1)
    marge = 3 if typee else 2
    pris = Grille(x0, y0, W, H)
    sans = Grille(x0, y0, W, H)  # 2.212 : la même, les créatures par leur seule boîte (l'étape 4)

    def prend(a, b, c, e):
        pris.marque(a, b, c, e)
        sans.marque(a, b, c, e)

    portent = [(F, X0, x1)]  # (rang où Nova se tient, colonnes [a, b)) : le sol d'abord
    for a, b in trous:
        portent = [p for q in portent for p in ((q[0], q[1], min(q[2], a)), (q[0], max(q[1], b), q[2])) if p[2] - p[1] >= 2]
    sols = [(a, b) for _, a, b in portent]  # le sol qui porte (l'étape 6)
    for o in objets:
        if o.get("layer") in COUCHES_DECOR or o["type"] in ("light", "emitter", "decor", "camera_zone", "combat_zone",
                                                              "music_zone", "sign", "trigger", "secret_area", "room"):
            continue
        a, b, c, e = boite(o)
        m = 1 if o["type"] == "enemy" and not typee else marge  # une créature bouge : une tuile autour suffit
        pris.marque(a - m, b - m, c + m, e + m)
        n = 0 if o["type"] == "enemy" else m
        sans.marque(a - n, b - n, c + n, e + n)
        if o["type"] in PORTENT and c - a >= 2 and b > Y0 + 2:
            portent.append((b, a, c))
    for a, b, c, e in reserve:
        prend(a, b, c, e)
    prend(x0, y0, X0 + 1, y1)          # le mur de gauche et la tuile devant
    prend(x1 - 1, y0, x1, y1)          # la tuile devant le mur de droite
    prend(x0, y0, x1, Y0 + 1)          # sous le plafond
    fait = {"branches": 0, "orbites": 0, "niches": 0, "lianes": 0, "volants": 0}
    nouveaux = []
    barreaux = []  # (branche, x, y, w) des étapes 3 et 4 : ce que l'étape 6 change en mécanismes

    def portee(y, a, b):
        return any(2 <= ys - y <= MONTEE and a - sb <= ECART and sa - b <= ECART for ys, sa, sb in portent)

    def mesure():
        return sum(vu.v[y * W + x] for y in range(1, H - 1) for x in range(1, W - 1)) / ((W - 2) * (H - 2))

    vide = typee not in SOL_SEUL  # une salle dont l'épreuve est le vide n'a que sa niche et ses créatures

    # 1. Une niche : fermée sur le côté par un pouvoir (son perron, la porte, 5 tuiles de creux, le fond ; un toit et, en l'air,
    # un plancher de roche ; au sol, contre un mur de la salle seulement : le sol reste un chemin), ou une poche en l'air dont
    # le plancher est de briques, qu'on casse d'un saut par-dessous avant d'y monter (un double saut).
    pouvoir = POUVOIRS[int(hasard.random() * len(POUVOIRS))]
    pris.somme()
    vu.somme()
    for essai in (pouvoir, "dash" if pouvoir == "brique" else "brique"):
        best = None
        if essai == "brique":  # au-dessus de ce qui porte Nova
            for ys, sa, sb in portent:
                if ys - 10 < Y0 + 1:
                    continue
                for x in range(max(sa - 1, X0 + 2), min(sb - 4, x1 - 6) + 1):
                    if pris.compte(x - 1, ys - 10, x + 6, ys - (marge if ys < F else 0)):  # (la marge de son appui exceptée)
                        continue
                    cle = 9 * 15 - vu.compte(x - PORTEE, ys - 9 - PORTEE, x + 5 + PORTEE, ys) + hasard.random()
                    if best is None or cle > best[0]:
                        best = cle, x, x + 5, ys, None
        else:  # au sol contre un mur, ou en l'air, son perron à portée de ce qui porte Nova
            for ys in [F] + list(range(F - 4, Y0 + 8, -1)):
                for a in range(X0 + 2, x1 - 11):
                    for gauche in (True, False):  # la porte à gauche (le perron à gauche), ou à droite
                        b = a + 10
                        if ys == F and not (gauche and b >= x1 - 4 or not gauche and a <= X0 + 3):
                            continue
                        if pris.compte(a, ys - 8, b, ys + 2 * (ys < F)):
                            continue
                        perron = (a, a + 3) if gauche else (b - 3, b)
                        if ys < F and not portee(ys, *perron):
                            continue
                        cle = 15 * 15 - vu.compte(a - PORTEE, ys - 7 - PORTEE, b + PORTEE, ys + PORTEE) + hasard.random() + (ys < F) * 10
                        if best is None or cle > best[0]:
                            best = cle, a, b, ys, gauche
        if best:
            pouvoir = essai
            break
    if best and pouvoir == "brique":
        _, a, b, ys, _ = best
        nouveaux.append(poser["roche"](a, ys - 10, b, ys - 9))          # le toit
        nouveaux.append(poser["roche"](a, ys - 9, a + 1, ys - 4))       # les deux parois
        nouveaux.append(poser["roche"](b - 1, ys - 9, b, ys - 4))
        for x in range(a + 1, b - 1):
            nouveaux.append(poser["brique"](x, ys - 5))                  # le plancher : 3 briques, à frapper par-dessous
        nouveaux.append(poser["eclats"](a + 1.5, ys - 6.5, 3))
        fait["niches"], fait["pouvoir"] = 1, pouvoir
        prend(a - 1, ys - 12, b + 1, ys)
        vu.marque(a - PORTEE, ys - 10 - PORTEE, b + PORTEE, ys)
    elif best:
        _, a, b, ys, gauche = best
        porte = a + 3 if gauche else b - 4
        mur = b - 1 if gauche else a
        boite_ = (a + 3, b) if gauche else (a, b - 3)
        nouveaux.append(poser["roche"](boite_[0], ys - 7, boite_[1], ys - 6))   # le toit
        nouveaux.append(poser["roche"](mur, ys - 6, mur + 1, ys))               # le fond
        if ys < F:
            nouveaux.append(poser["roche"](boite_[0], ys, boite_[1], ys + 1))   # le plancher
            nouveaux.append(poser["branche"](a if gauche else b - 3, ys, 3))     # le perron
        if pouvoir == "bombe":
            nouveaux.append(poser["roche_felee"](porte, ys - 6, ys))
            nouveaux.append(poser["bombe"](porte - 1.5 if gauche else porte + 2.5, ys))  # devant la roche, à portée d'explosion
        else:
            nouveaux.append(poser["porte_pouvoir"](porte, ys - 6, ys, pouvoir))
        nouveaux.append(poser["eclats"](min(porte, mur) + 1.5, ys - 1.5, 3))
        fait["niches"], fait["pouvoir"] = 1, pouvoir
        prend(a - 1, ys - 10, b + 1, ys + 2)
        vu.marque(a - PORTEE, ys - 7 - PORTEE, b + PORTEE, ys + 1 + PORTEE)
        if ys < F:
            portent.append((ys, a, a + 3) if gauche else (ys, b - 3, b))

    # 2. Une corniche à liane : bien trop haute pour un saut (11 tuiles), un bloc frappé par-dessous fait pousser la liane.
    if vide:
        pris.somme()
        best = None
        for ys, sa, sb in portent:
            y = ys - 11
            if y < Y0 + 4:
                continue
            for x in range(max(sa, X0 + 2), min(sb, x1 - 1) - 6):
                if pris.compte(x - 1, y - 3, x + 7, ys - (marge if ys < F else 1)):
                    continue
                cle = hasard.random() + (ys == F) * 2
                if best is None or cle > best[0]:
                    best = cle, x, y, ys
        if best:
            _, x, y, ys = best
            nouveaux.append(poser["branche"](x + 1, y, 5))
            nouveaux.append(poser["bloc_liane"](x, ys - 5, ys - 5 - y))
            nouveaux.append(poser["eclats"](x + 3, y - 1.5, 2))
            fait["lianes"] = 1
            prend(x - 2, y - 4, x + 8, ys)
            vu.marque(x - PORTEE, y - PORTEE, x + 6 + PORTEE, ys)
            portent.append((y, x + 1, x + 6))

    # 2 bis. (2.221) Une niche bien trop haute pour un double saut, qu'on atteint autrement, tirée à part (son propre
    # hasard ; les branches de l'étape 3 se posent ensuite autour d'elle, sans s'en approcher). « liane » : un bloc invisible, trois tuiles au-dessus d'un sol, qu'une tête révèle
    # en le frappant par-dessous ; sa liane monte à la niche, un secret. « couleur » : une marche bleue (éteinte) et une
    # bouche rouge (fermée) ; l'interrupteur de la salle, devant, les inverse ; un autre, dedans, pour ressortir (on n'y
    # reste jamais enfermé). « minuterie » : un levier fait paraître un escalier vert quelques secondes. Seulement sur ce
    # qui ne bouge pas (le sol, la roche, une branche livrée) : un levier ou un interrupteur n'y part pas.
    if cachee and vide:
        premiere, tire = cachee
        stables = [(F, a, b) for a, b in sols] + [(boite(o)[1], boite(o)[0], boite(o)[2]) for o in objets
                                                  if o["type"] in ("solid", "oneway") and o.get("layer") not in COUCHES_DECOR]
        # Ce qui occupe la salle, chaque chose par sa seule boîte, sans les créatures (elles bougent) : « plein » tout,
        # « durs » sans ce qu'on ramasse ni les branches (on les traverse) ; « appuis » : le haut de ce qui porte Nova.
        plein, durs = Grille(x0, y0, W, H), Grille(x0, y0, W, H)
        appuis = []
        for o in objets + [n for n in nouveaux if n]:
            if o.get("layer") in COUCHES_DECOR or o["type"] in ("light", "sign", "room", "camera_zone", "music_zone", "dark_zone",
                                                                  "parallax", "emitter", "combat_zone", "secret_area", "trigger", "decor"):
                continue
            bo = boite(o)
            if o["type"] != "enemy":  # une créature bouge
                plein.marque(*bo)
            if o["type"] not in ("shard", "enemy", "relic", "heart_container", "energy_orb", "health_orb", "oneway"):
                durs.marque(*bo)
            if o["type"] in PORTENT:
                appuis.append(bo)
        for g in (plein, durs):
            for r in list(reserve) + [(x0, y0, X0 + 1, y1), (x1 - 1, y0, x1, y1), (x0, y0, x1, Y0 + 1)]:
                g.marque(*r)
            g.somme()

        # (tuiles) la largeur, la hauteur au-dessus de l'appui, ce que l'appui porte [0, appui) ; puis les pièces, la bouche
        # (la liane, l'interrupteur, le levier) à gauche : colonnes [u0, u1) depuis x, rangs [ys - r1, ys - r0). Ne doit être
        # libre que ce qu'elles prennent et le chemin pour y sauter (zones), pas toute la boîte : la salle a déjà ses
        # branches, qui restent.
        best = None
        for sorte in [premiere] + [k for k in ("couleur", "minuterie", "liane") if k != premiere]:  # la sienne, sinon les plus rares d'abord
            Lw, Hh, appui = {"liane": (10, 17, 4), "couleur": (14, 13, 4), "minuterie": (18, 16, 4)}[sorte]
            # pieces : ce qu'elles prennent (rien d'autre n'y est, une tuile autour) ; chemin : où l'on saute (rien de dur, une
            # branche se traverse) ; contourne : où aucun appui ne doit mener à la niche sans son mécanisme (rangs des appuis)
            pieces = {"liane": [(1, 11, 11, 18), (0, 3, 3, 13)],
                      "couleur": [(3, 7, 3, 5), (6, 15, 6, 14)],
                      "minuterie": [(3, 6, 3, 5), (8, 11, 7, 9), (11, 19, 9, 17)]}[sorte]  # (l'interrupteur, le levier : dans le chemin)
            chemin = {"liane": [(-1, 4, 0, 3)], "couleur": [(-1, 8, 0, 12)], "minuterie": [(-1, 12, 0, 12)]}[sorte]
            contourne = {"liane": (-4, 15, 6, 11), "couleur": None, "minuterie": (6, 24, 5, 10)}[sorte]
            zones = pieces + chemin  # ce que l'étape réserve ensuite
            niche_ = max(pieces, key=lambda z: z[3])
            def cols_(x, miroir, u0, u1):
                return (x + u0, x + u1) if not miroir else (x + Lw - u1, x + Lw - u0)

            def libre(x, miroir, ys, bas):
                for z in pieces:  # une tuile autour de la niche ; une marche peut toucher ce qui l'entoure
                    u0, u1, r0, r1 = z
                    c0, c1 = cols_(x, miroir, u0, u1)
                    m = 1 if z == niche_ else 0
                    if plein.compte(c0 - m, ys - r1 - m, c1 + m, ys - max(r0 - m, bas)):
                        return False
                for u0, u1, r0, r1 in chemin:
                    c0, c1 = cols_(x, miroir, u0, u1)
                    if durs.compte(c0, ys - r1, c1, ys - max(r0, bas)):
                        return False
                if contourne:
                    u0, u1, r0, r1 = contourne
                    c0, c1 = cols_(x, miroir, u0, u1)
                    if any(a < c1 and c > c0 and ys - r1 <= b <= ys - r0 for a, b, c, e in appuis):
                        return False
                return True

            for ys, sa, sb in stables:
                if ys - Hh - 1 < Y0 + 1 or sb - sa < appui:
                    continue
                bas = 1 if ys < F else 0  # (une branche : sa propre tuile)
                for x in range(max(X0 + 3, sa - Lw), min(x1 - 2 - Lw, sb) + 1):
                    for miroir in (False, True):
                        a, b = cols_(x, miroir, 0, appui)
                        if a < sa or b > sb or not libre(x, miroir, ys, bas):
                            continue
                        cle = tire.random() + (ys == F)
                        if best is None or cle > best[0]:
                            best = cle, x, ys, miroir
            if best:
                break
        if best:
            _, x, ys, miroir = best
            col = lambda u0, u1: (x + u0, x + u1) if not miroir else (x + Lw - u1, x + Lw - u0)
            pt = lambda u: x + u if not miroir else x + Lw - u
            roche = lambda u0, u1, r0, r1: nouveaux.append(poser["roche"](*col(u0, u1)[:1], ys - r1, col(u0, u1)[1], ys - r0))
            if sorte == "liane":
                c0, _ = col(1, 2)
                nouveaux.append(poser["bloc_cache"](c0, ys - 4, 8))      # sa liane monte de son haut au plancher (8 tuiles)
                nouveaux.append(poser["branche"](col(2, 9)[0], ys - 12, 7))
                roche(2, 10, 16, 17)                                    # le toit
                roche(9, 10, 11, 16)                                    # le fond
                for i in range(4):
                    nouveaux.append(poser["eclats"](pt(3.5 + i), ys - 13.5, 1))
                nouveaux.append(poser["secret"](*col(2, 9)[:1], ys - 16, col(2, 9)[1], ys - 12, "Une niche cachée dans les racines !"))
            elif sorte == "couleur":
                nouveaux.append(poser["interrupteur"](pt(1), ys))
                nouveaux.append(poser["couleur"](*col(3, 7)[:1], ys - 4, col(3, 7)[1], ys - 3, "blue"))   # la marche
                roche(7, 14, 7, 8)                                      # le plancher
                nouveaux.append(poser["couleur"](*col(7, 8)[:1], ys - 12, col(7, 8)[1], ys - 8, "red"))   # la bouche
                roche(7, 14, 12, 13)                                    # le toit
                roche(13, 14, 8, 12)                                    # le fond
                nouveaux.append(poser["interrupteur"](pt(12), ys - 8))
                for u in (8.5, 9.5, 10.5):
                    nouveaux.append(poser["eclats"](pt(u), ys - 9.5, 1))
            else:
                marches = [poser["passage"](*col(3, 6)[:1], ys - 4, col(3, 6)[1], ys - 3),
                           poser["passage"](*col(8, 11)[:1], ys - 8, col(8, 11)[1], ys - 7)]
                nouveaux += marches
                nouveaux.append(poser["levier"](pt(1), ys, [m["id"] for m in marches], 6.0))
                nouveaux.append(poser["branche"](col(12, 17)[0], ys - 11, 5))
                roche(12, 18, 15, 16)                                   # le toit
                roche(17, 18, 10, 15)                                   # le fond
                for i in range(4):
                    nouveaux.append(poser["eclats"](pt(12.5 + i), ys - 12.5, 1))
            fait[sorte] = fait.get(sorte, 0) + 1
            for u0, u1, r0, r1 in zones:  # ses pièces et son chemin ; autour de la niche, pas de branche qui y mène
                c0, c1 = col(u0, u1)
                m_ = 3 if (u0, u1, r0, r1) == niche_ else 1
                prend(c0 - m_, ys - r1 - m_, c1 + m_, ys - r0)
            vu.marque(x - PORTEE, ys - Hh - PORTEE, x + Lw + PORTEE, ys)
            sans.somme()

    # 3. Les branches, du bas vers le haut, là où la salle est vide, jusqu'à la cible ; la première qui a la place tourne.
    if vide:
        orbites_max = 2 if W * H > 72 * 40 else 1
        for _ in range(80):
            if mesure() >= CIBLE:
                break
            vu.somme()
            pris.somme()
            best = tourne = None
            rx, ry = (3, 2) if hasard.random() < 0.5 else (2, 3)
            for y in range(F - 4, Y0 + 3, -1):
                for w in (5, 6, 8):
                    for x in range(X0 + 2, x1 - w - 1):
                        if pris.compte(x - 1, y - 3, x + w + 1, y + 1) or not portee(y, x, x + w):
                            continue
                        aire = (w + 2 * PORTEE) * (1 + 2 * PORTEE)
                        gain = aire - vu.compte(x - PORTEE, y - PORTEE, x + w + PORTEE, y + 1 + PORTEE)
                        if gain < 10:
                            continue
                        cle = gain - (w == 8) * 6 + hasard.random()
                        if best is None or cle > best[0]:
                            best = cle, x, y, w
                        if w == 6 and fait["orbites"] < orbites_max and (tourne is None or cle > tourne[0]) and \
                                not pris.compte(x - rx - 1, y - ry - 3, x + w + rx + 1, y + ry + 1):
                            tourne = cle, x, y, w
            if not best:
                break
            _, x, y, w = tourne or best
            if tourne:
                nouveaux.append(poser["orbite"](x, y, w, rx * (1 if hasard.random() < 0.5 else -1), ry, hasard.random()))
                fait["orbites"] += 1
                prend(x - rx - 1, y - ry - 3, x + w + rx + 1, y + ry + 2)
                vu.marque(x - rx - PORTEE, y - ry - PORTEE, x + w + rx + PORTEE, y + ry + 1 + PORTEE)
                portent.append((y, x - rx // 2, x + w + rx // 2))
            else:
                nouveaux.append(poser["branche"](x, y, w))
                barreaux.append((nouveaux[-1], x, y, w))
                fait["branches"] += 1
                prend(x - 1, y - 3, x + w + 1, y + 2)
                vu.marque(x - PORTEE, y - PORTEE, x + w + PORTEE, y + 1 + PORTEE)
                portent.append((y, x, x + w))

    # 4. (2.212) Encore sous la cible : des branches au-dessus des créatures (leur boîte seule, sans marge). Là où elles
    # tiennent le bas de la salle, l'étape 3 ne trouvait pas de premier barreau (rien à gagner si bas) et tout le haut
    # restait vide : ici un barreau sans gain compte aussi, le plus haut d'abord, jusqu'à ce que le vide soit à portée.
    # N'est tirée que dans une salle restée sous la cible : les autres ne changent pas d'un octet.
    if vide and mesure() < CIBLE:
        sec = 0
        for _ in range(80):
            if mesure() >= CIBLE or sec > 6:
                break
            vu.somme()
            sans.somme()
            best = None
            for y in range(F - 4, Y0 + 3, -1):
                for w in (5, 6, 8):
                    for x in range(X0 + 2, x1 - w - 1):
                        if sans.compte(x - 1, y - 3, x + w + 1, y + 1) or not portee(y, x, x + w):
                            continue
                        gain = (w + 2 * PORTEE) * (1 + 2 * PORTEE) - vu.compte(x - PORTEE, y - PORTEE, x + w + PORTEE, y + 1 + PORTEE)
                        cle = gain + 2 * (F - y) - (w == 8) * 6 + hasard.random()
                        if best is None or cle > best[0]:
                            best = cle, x, y, w, gain
            if not best:
                break
            _, x, y, w, gain = best
            sec = sec + 1 if gain < 10 else 0
            nouveaux.append(poser["branche"](x, y, w))
            barreaux.append((nouveaux[-1], x, y, w))
            fait["branches"] += 1
            prend(x - 1, y - 3, x + w + 1, y + 2)
            vu.marque(x - PORTEE, y - PORTEE, x + w + PORTEE, y + 1 + PORTEE)
            portent.append((y, x, x + w))

    # 5. (2.212) Toujours sous la cible : ce que la salle ne peut pas porter (une corniche du Triple saut, une cheminée, un
    # trou, ce qui est livré, tout près du sol) laisse un grand vide en l'air. Des créatures volantes y vont, là où il est le
    # plus grand, à trois tuiles de toute autre créature (une vague endormie ne se réveille pas dans une autre), jamais
    # dans ce qui est réservé ; « volants » en donne le nombre (0 : une salle d'un type, une halte, une
    # balise, une dalle à fouler).
    if vide and volants and mesure() < CIBLE:
        betes = Grille(x0, y0, W, H)
        for o in objets:
            if o["type"] == "enemy":
                a, b, c, e = boite(o)
                betes.marque(a - 3, b - 3, c + 3, e + 3)
        for _ in range(volants):
            if mesure() >= CIBLE:
                break
            vu.somme()
            sans.somme()
            betes.somme()
            best = None
            for y in range(Y0 + 4, F - 5):
                for x in range(X0 + 3, x1 - 4):
                    if sans.compte(x - 2, y - 3, x + 3, y + 2) or betes.compte(x - 1, y - 2, x + 2, y + 1):
                        continue
                    gain = (3 + 2 * PORTEE) * (3 + 2 * PORTEE) - vu.compte(x - 1 - PORTEE, y - 2 - PORTEE, x + 2 + PORTEE, y + 1 + PORTEE)
                    cle = gain + hasard.random()
                    if gain >= 40 and (best is None or cle > best[0]):
                        best = cle, x, y
            if not best:
                break
            _, x, y = best
            nouveaux.append(poser["volant"](x, y))
            fait["volants"] += 1
            prend(x - 2, y - 3, x + 3, y + 2)
            betes.marque(x - 4, y - 5, x + 5, y + 4)
            vu.marque(x - 1 - PORTEE, y - 2 - PORTEE, x + 2 + PORTEE, y + 1 + PORTEE)

    # 6. (2.213) Des mécanismes en série plutôt que des branches qui ne font que remplir : dans les salles qu'on lui désigne
    # (serie), toutes les branches des étapes 3 et 4 deviennent le même mécanisme, répété d'un bout à l'autre. « rythme » :
    # des appuis au rythme qu'on traverse par-dessous comme une branche (oneway), allumés 2 s sur 3, la moitié d'un cycle
    # d'écart avec leurs voisins (du bas vers le haut : ce qui s'éteint ici est allumé là) ; « vague » : les mêmes, l'écart
    # suivant leur place d'un mur à l'autre (le temps éteint balaie la salle). « tapis » : un tapis roulant sur chaque
    # branche, d'un sens puis de l'autre, et jusqu'à trois au sol. « effrite » (2.214) : chaque branche cède une demi-seconde
    # après qu'on s'y pose et repousse trois secondes plus tard. Rien de tiré : le hasard des autres salles reste.
    if serie and len(barreaux) >= 3:
        if serie == "vague":
            for o, x, y, w in barreaux:
                o.update(type="beat_platform", layer="gameplay", props={
                    "period": 3.0, "on": 2.0, "offset": round(3.0 * (x + w / 2 - X0) / max(1, x1 - X0), 2), "warn": 0.6,
                    "oneway": True})
        elif serie == "rythme":
            temps = {}
            for o, x, y, w in sorted(barreaux, key=lambda b: (-b[2], b[1])):
                pres = [temps[id(p)] for p, px, py, pw in barreaux if id(p) in temps and abs(py - y) <= MONTEE + 1
                        and px - (x + w) <= ECART and x - (px + pw) <= ECART]
                temps[id(o)] = 1.5 if pres.count(0.0) >= pres.count(1.5) else 0.0
                o.update(type="beat_platform", layer="gameplay",
                         props={"period": 3.0, "on": 2.0, "offset": temps[id(o)], "warn": 0.6, "oneway": True})
        elif serie == "effrite":
            for o, x, y, w in barreaux:
                o.update(type="crumble_platform", layer="gameplay", props={"delay": 0.45, "respawn": 3.0, "oneway": True})
        elif serie == "caisse":
            # 2.216 : la caisse portée, plusieurs fois dans la même salle. Une branche qu'on atteint d'un appui plus bas monte
            # à sept tuiles de cet appui (hors d'un saut, 5, et d'un double saut, 6,4), si aucun autre appui n'y mène ; une
            # caisse (2 × 2) l'attend sur l'appui, le plus loin possible d'elle : la porter près d'elle, Bas + Interagir pour
            # la poser, y monter (deux tuiles), sauter. Le reste de l'échelle, et le sommet de la série, est au-dessus.
            occupe = [(boite(n), id(n)) for n in objets + [n for n in nouveaux if n]
                      if n["type"] not in HORS_JEU and n.get("layer") not in COUCHES_DECOR]
            libre = lambda a, b, c, e, sauf=(): not any(p < c and q < e and r > a and t > b for (p, q, r, t), i in occupe if i not in sauf)
            proche = lambda sa, sb, x, w: sa - ECART <= x + w and x - ECART <= sb
            hauts = 0
            for o, x, y, w in sorted(barreaux, key=lambda b: -b[2]):  # du bas vers le haut
                sous = [(sy, sa, sb) for sy, sa, sb in portent
                        if 0 < sy - y <= MONTEE and proche(sa, sb, x, w) and sb - sa >= 3 and (sy, sa, sb) != (y, x, x + w)]
                if not sous:
                    continue
                sy, sa, sb = min(sous)  # l'appui le plus haut sous elle
                ny = sy - 7
                if ny - 3 <= Y0 or not libre(x - 1, ny - 2, x + w + 1, ny + 1, (id(o),)):
                    continue
                if any(0 < py - ny <= MONTEE + 1 and proche(pa, pb, x, w) for py, pa, pb in portent
                       if (py, pa, pb) not in ((y, x, x + w), (sy, sa, sb))):
                    continue  # un autre appui y mène sans caisse
                # sur l'appui, le plus loin possible de la branche (jusqu'à onze tuiles) : on la porte avant d'y monter
                loin = lambda cx: min(abs(cx + 1 - (x + w / 2)), 11) + hasard.random() * 0.5
                pose = max((cx for cx in range(sa, sb - 1) if libre(cx, sy - 3, cx + 2, sy)), key=loin, default=None)
                if pose is None:
                    continue
                o["rect"][1] = ny * T
                portent[portent.index((y, x, x + w))] = (ny, x, x + w)
                occupe.append(((x - 1, ny - 2, x + w + 1, ny + 1), id(o)))
                # 2.229 : plus de « back » à trois tuiles (lancée plus bas, elle revenait en plein vol) : on la remonte,
                # elle ne revient seule que du fond d'une fosse (dix tuiles, au repos)
                caisse = poser["caisse"](pose, sy)
                nouveaux.append(caisse)
                occupe.append(((pose, sy - 3, pose + 2, sy), id(caisse)))
                hauts += 1
            fait["caisses"] = fait.get("caisses", 0) + hauts
        else:
            for i, (o, x, y, w) in enumerate(barreaux):
                nouveaux.append(poser["tapis"](x, x + w, y, 70 if i % 2 else -70))
            sans.somme()
            n = 0
            for a, b in sols:
                x = a + 2
                while n < 3 and x + 6 <= b - 2:
                    if sans.compte(x, F - 3, x + 6, F):  # rien sur ces six tuiles de sol, ni au-dessus
                        x += 1
                        continue
                    e = x + 6
                    while e < b - 2 and e - x < 10 and not sans.compte(e, F - 3, e + 1, F):
                        e += 1
                    nouveaux.append(poser["tapis"](x, e, F, 60 if n % 2 else -60))
                    n += 1
                    x = e + 4
        fait[serie] = len(barreaux)
        # 2.216 : une série mène quelque part. Sur son barreau le plus haut, trois éclats ; trois tuiles au-dessus, si rien
        # n'y est (Nova y tient debout, 22 px sous 32), un bloc à frapper d'un petit saut qui en rend cinq de plus.
        o, x, y, w = min(barreaux, key=lambda b: (b[2], b[1]))
        bx = x + w // 2
        if y - 3 > Y0 and not any(a < bx + 2 and c > bx - 1 and b < y - 2 and e > y - 5
                                  for a, b, c, e in map(boite, [n for n in objets + [n for n in nouveaux if n]
                                                                if n["type"] not in HORS_JEU and n.get("layer") not in COUCHES_DECOR])):
            nouveaux.append(poser["bloc_eclats"](bx, y - 3, 5))
            fait["sommets"] = fait.get("sommets", 0) + 1
        nouveaux.append(poser["eclats"](x + (w - 3) / 2 + 0.5, y - 1.5, 3))

    apres = couverture(objets + [o for o in nouveaux if o], x0, y0, x1, y1)[0]
    return fait, avant, apres
