"""2.240 : les boss de la Mer de nuages, des volants (la région n'a pas de sol : le trou noir va de mur à mur).

outremonde.py appelle arene(R, G) à la place de room_nuages pour chaque salle de SALLES (id de salle -> id du boss), une fois
ses passages réservés et sa balise posée. G est le générateur (G.L, G.T, G.rooms, G.room_nuages...).

Les trois boss (tools/contentgen/outremonde_nuages_boss.py) :
  - eclairaie  : L'Éclairaie, la raie d'orage, plonge sur Nova et laisse des traînées d'éclair ;
  - fileciel   : Le Fileciel, le cerf-volant noir, balaie la salle de son fil (saute-le ou passe dessous) et reste empêtré ;
  - mere_brume : La Mère-Brume, la méduse de brume, se divise en deux, puis en quatre, quand on la frappe.

champions(R, G) pose, dans une salle ordinaire de la région, une créature des Nuages plus forte (« forcePv », « forceCoups »,
que la force de profondeur ne remplace pas) qui garde un coffre (un om_objet) sur son nuage. Elle se dessine après
room_nuages (elle lit R.nuages) : outremonde.py l'appelle juste après peupler_nuages(R) pour les salles de CHAMPIONS.
"""
import random

SALLES = {"r-7_56": "eclairaie", "r4_56": "fileciel", "r-5_58": "mere_brume"}  # trois des grandes salles 2 × 2 de la 2.239

# Ce qui change d'un boss à l'autre : le pas du treillis de nuages (en tuiles), sa largeur, le texte de la victoire.
BOSS = {
    "eclairaie": {"pas": 12, "large": 6, "nom": "L'Éclairaie",
                  "fin": "L'Éclairaie s'éteint dans un dernier grondement. Le ciel s'apaise."},
    "fileciel": {"pas": 11, "large": 6, "nom": "Le Fileciel",
                 "fin": "Le fil du Fileciel se rompt : le cerf-volant noir s'en va avec le vent."},
    "mere_brume": {"pas": 12, "large": 5, "nom": "La Mère-Brume",
                   "fin": "La dernière brume se dissipe : la Mère-Brume n'est plus qu'une rosée."},
}

# Les champions : salle -> (créature, coffre), dans les grandes salles ordinaires de la 2.239.
CHAMPIONS = {"r-1_57": ("tonnebond", "cfer"), "r0_57": ("virebise", "cbois"), "r5_59": ("givron", "cfer")}
FORCE_CHAMPION = 2.5  # leurs PV et leurs coups × 2,5 (EnemySpawnEntity, au plus × 4)

# 1er janvier : six seigneurs du ciel (tools/contentgen/outremonde_nuages_seigneurs.py), dix boss avec le Berger des lunes et
# les trois de la 2.240. Chacun dans une grande salle ordinaire (2 × 2) de la région, de la première vague à la fin de la suite,
# du plus doux au plus dur : salle -> (boss, texte de la victoire). La salle ne change pas (ses nuages, ses éclats, ses
# passages restent où ils étaient) : seigneur() y pose le boss endormi dans le ciel, loin de l'entrée, une zone de combat sur
# toute la salle (aucune porte ne se ferme : on peut ressortir) et un cœur de cristal caché sur un nuage, qu'il montre en
# tombant. Ses créatures ordinaires n'y sont pas posées.
SEIGNEURS = {
    "r4_54": ("cyclonelle", "La Cyclonelle se défait en un dernier tourbillon. Le cœur de cristal qu'elle gardait est à toi."),
    "r-3_159": ("greleur", "Le Grêleur fond en pluie froide. Le cœur de cristal qu'il gardait est à toi."),
    "r6_175": ("embrasee", "L'Embrasée s'éteint comme un soir. Le cœur de cristal qu'elle gardait est à toi."),
    "r-5_198": ("tonnant", "Le Tonnant s'effondre dans un dernier roulement. Le cœur de cristal qu'il gardait est à toi."),
    "r3_211": ("nocturle", "La Nocturle s'efface dans l'aube. Le cœur de cristal qu'elle gardait est à toi."),
    "r7_220": ("serpentarc", "Le Serpentarc se disperse en couleurs. Le cœur de cristal qu'il gardait est à toi."),
}
LUMIERE = {"cyclonelle": "#9fe8e0", "greleur": "#a8d8ff", "embrasee": "#ff8a3c", "tonnant": "#ffe066", "nocturle": "#b48cff",
           "serpentarc": "#ff7cc0"}


def arene(R, G):
    """Le boss dans toute la salle, comme le Berger des lunes (room_bergerie) : le trou noir de mur à mur (seul le puits d'une
    trappe le perce), un nuage devant chaque porte, chaque escalier et la balise (les paliers de room_nuages), et sur le
    trou noir un treillis de nuages, une rangée toutes les 5 tuiles (un saut), chaque rangée décalée d'un demi-pas. Le
    combat se gagne depuis les nuages, par des sauts et le Dash : aucun pouvoir rare n'est demandé. Toutes les portes se
    ferment pendant le combat ; le boss attend au plus loin de la première."""
    L, T = G.L, G.T
    boss_id = SALLES[R.id]
    cfg = BOSS[boss_id]
    puits = G.puits_de(R)
    surs = [(R.X0, R.X0 + 7) if side == "w" else (R.x1 - 7, R.x1) for side, sol in R.doors]
    surs += [(G.trou(R, hx, way)[0], G.trou(R, hx, way)[2]) for hx, way in R.holes]
    if R.balise is not None:
        surs.append((R.balise - 6, R.balise + 10))
    sol = []
    for a, b in sorted((max(R.X0, a), min(R.x1, b)) for a, b in surs):
        if sol and a <= sol[-1][1]:
            sol[-1] = (sol[-1][0], max(sol[-1][1], b))
        else:
            sol.append((a, b))
    G.paliers(R, sol, puits)
    G.trou_noir_plein(R, puits, True)
    R.take(R.X0, R.F - 3, R.x1, R.F)
    portes = [L.door(R.X0 - 2 if side == "w" else R.x1, G.seuil(R, s) - G.DOOR_H, G.DOOR_H, open_=True) for side, s in R.doors]
    if R.doors:
        entree = R.X0 if R.doors[0][0] == "w" else R.x1
        pied = G.seuil(R, R.doors[0][1])
    elif R.holes:
        entree, pied = R.holes[0][0] + G.HOLE_W / 2, R.F - G.LEVE
    else:
        entree, pied = R.X0, R.F - G.LEVE
    milieu = (R.X0 + R.x1) / 2
    step = 1 if entree < milieu else -1  # vers le fond de la salle
    hx = (R.x1 - 16) if step > 0 else (R.X0 + 16)  # où il attend, haut au-dessus du trou noir
    hy = R.F - 16
    boss = L.enemy(boss_id, hx, hy, patrol_tiles=10, face_left=step > 0, dormant=True, boss=True)
    R.take(hx - 6, hy - 8, hx + 6, hy + 6)
    pas, large = cfg["pas"], cfg["large"]
    nuages = []
    for k, y in enumerate(range(R.F - 5, R.Y0 + 6, -5)):
        for x in range(R.X0 + 4 + (k % 2) * (pas // 2), R.x1 - large - 3, pas):
            if R.free(x - 1, y - 3, x + large + 1, y + 1):
                L.oneway(x, x + large, y, G.BRANCH)
                R.take(x - 1, y - 3, x + large + 1, y + 1)
                nuages.append((x, x + large, y))
    R.nuages = nuages
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=",".join(portes), waves=boss, lock=False, music="music/nyxara_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    L.orb("health_orb", min(R.x1 - 3, max(R.X0 + 3, entree + step * 3)), pied - 1.5)
    L.data["objects"][-1]["_keep"] = True  # (levelkit.harden ôte une orbe sur deux : pas celle de l'arène)
    L.event(boss, "bossDefeated", [{"type": "hint", "params": {"text": cfg["fin"], "duration": 4.0}}])
    for i in range(max(2, (R.x1 - R.X0) // 11)):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, "#fff0a0" if boss_id == "eclairaie" else "#c9c2ff", 120, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "star_motes", 1.5)


def champions(R, G):
    """Le champion d'une salle de CHAMPIONS : une créature des Nuages posée sur un nuage immobile, loin des passages, plus
    forte que ses sœurs, et son coffre (om_objet) sur le même nuage, derrière elle. Ses propres tirages : rien d'autre ne
    bouge. Rend le nombre de créatures posées (0 ou 1)."""
    if R.id not in CHAMPIONS:
        return 0
    L, T = G.L, G.T
    kind, coffre = CHAMPIONS[R.id]
    rng = random.Random("outremonde nuages champion " + R.id)
    pris = [o["rect"] for o in L.data["objects"] if o["type"] in ("enemy", "om_objet", "door", "solid")]
    libres = [(x0, x1, y) for x0, x1, y in getattr(R, "nuages", []) if x1 - x0 >= 4 and R.X0 + 8 <= x0 and x1 <= R.x1 - 8
              and not any(x0 * T < x + w and x < x1 * T and (y - 4) * T < yy + h and yy < y * T for x, yy, w, h in pris)]
    if libres:
        x0, x1, y = rng.choice(libres)
    else:  # aucun nuage libre : le sien, dans un coin de ciel libre, à portée de saut d'un autre nuage
        autres = getattr(R, "nuages", [])
        lieux = [(x, y) for y in range(R.F - 6, R.Y0 + 8, -1) for x in range(R.X0 + 9, R.x1 - 15, 2)
                 if R.free(x - 1, y - 6, x + 8, y + 1)
                 and any(abs(y - ny) <= 4 and (abs(x - nx1) <= 7 or abs(nx0 - (x + 7)) <= 7) for nx0, nx1, ny in autres)]
        if not lieux:
            print("%s : pas de place pour le champion (%s)" % (R.id, kind))
            return 0
        x0, y = rng.choice(lieux)
        x1 = x0 + 7
        L.obj("oneway", [x0 * T, y * T, 7 * T, T], "terrain", {"style": G.NUAGE[1]}, oid="%s_champion_nuage" % R.id)
        R.take(x0 - 1, y - 6, x1 + 1, y + 1)
    gauche = rng.random() < 0.5
    cx = (x0 + x1) / 2
    w, h = G.enemy_size(kind)
    L.obj("enemy", [(cx + (1 if gauche else -1)) * T - w / 2, y * T - h, w, h],
          props={"enemy": kind, "faceLeft": not gauche, "patrol": 0, "dormant": False, "boss": False,
                 "forcePv": FORCE_CHAMPION, "forceCoups": FORCE_CHAMPION}, oid="%s_champion" % R.id)
    ox = (x0 + 1) if gauche else (x1 - 1)  # le coffre au bout du nuage, derrière lui
    L.obj("om_objet", [ox * T - 8, y * T - 28, 16, 16], props={"objet": coffre, "n": 1}, oid="%s_champion_coffre" % R.id)
    return 1


def seigneur(R, G):
    """Le seigneur du ciel d'une salle de SEIGNEURS (rend 1, sinon 0 : la salle reçoit alors ses créatures ordinaires). Sans
    tirage : rien d'autre ne bouge. Le boss attend endormi dans le ciel, au plus loin de la première porte de la salle ; la
    zone de combat couvre toute la salle, sans porte (lock=False : la caméra suit Nova de nuage en nuage) ; le cœur de cristal,
    caché, est sur un nuage qui ne bouge pas (R.nuages), loin des passages : le boss tombé le montre (« spawn », que le jeu
    rejoue au chargement pour un gardien déjà battu : Outremonde.cpp)."""
    if R.id not in SEIGNEURS:
        return 0
    L, T = G.L, G.T
    boss_id, fin = SEIGNEURS[R.id]
    if R.doors:
        entree = R.X0 if R.doors[0][0] == "w" else R.x1
    elif R.holes:
        entree = R.holes[0][0] + G.HOLE_W / 2
    else:
        entree = R.X0
    loin = (R.x1 - 14) if entree < (R.X0 + R.x1) / 2 else (R.X0 + 14)
    # Dans le ciel : six tuiles de large, huit de haut libres autour de lui, au plus loin de l'entrée, haut dans la salle.
    lieux = [(x, y) for y in range(R.Y0 + 12, R.F - 8, 2) for x in range(R.X0 + 10, R.x1 - 10, 2) if R.free(x - 3, y - 6, x + 3, y + 2)]
    if not lieux:
        raise SystemExit("%s : pas de ciel libre pour %s" % (R.id, boss_id))
    hx, hy = min(lieux, key=lambda p: (abs(p[0] - loin) + abs(p[1] - (R.Y0 + R.F) / 2) * 0.5, p))
    boss = L.enemy(boss_id, hx, hy, patrol_tiles=10, face_left=hx > entree, dormant=True, boss=True)
    R.take(hx - 3, hy - 6, hx + 3, hy + 2)
    zone = L.combat(R.X0, R.Y0, R.x1, R.F, doors="", waves=boss, lock=False, music="music/nyxara_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False  # « Éliminez tous les ennemis » mentirait : un seul compte
    # Le cœur : sur le nuage immobile le plus proche du boss, assez large, loin des passages et de tout trésor.
    murs = [o["rect"] for o in L.data["objects"] if o["type"] in ("door", "solid", "om_objet", "om_coffre", "heart_container", "shard")]
    def libre(x0, x1, y):
        return not any(x0 * T < x + w and x < x1 * T and (y - 3) * T < yy + h and yy < y * T for x, yy, w, h in murs)
    nuages = [(x0, x1, y) for x0, x1, y in getattr(R, "nuages", []) if x1 - x0 >= 4 and R.X0 + 6 <= x0 and x1 <= R.x1 - 6 and libre(x0, x1, y)]
    milieu = True
    if not nuages:  # tous portent déjà un éclat ou un trésor : le cœur au bord d'un nuage sans porte ni coffre, à côté d'eux
        murs = [o["rect"] for o in L.data["objects"] if o["type"] in ("door", "solid", "om_coffre", "heart_container")]
        nuages = [(x0, x1, y) for x0, x1, y in getattr(R, "nuages", []) if x1 - x0 >= 4 and R.X0 + 6 <= x0 and x1 <= R.x1 - 6 and libre(x0, x1, y)]
        milieu = False
    if not nuages:
        raise SystemExit("%s : pas de nuage libre pour le cœur de %s" % (R.id, boss_id))
    x0, x1, y = min(nuages, key=lambda n: (abs((n[0] + n[1]) / 2 - hx) + abs(n[2] - hy), n))
    coeur = L.heart((x0 + x1) / 2 if milieu else x0 + 1, y - 1.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # le sien, à donner
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": coeur}, {"type": "hint", "params": {"text": fin, "duration": 4.0}}])
    L.light(hx, hy - 3, LUMIERE[boss_id], 110, 0.15)
    L.light((x0 + x1) / 2, y - 2, "#cfe8ff", 60, 0.1)
    return 1
