"""La faune du ciel de la Mer de nuages (1er janvier) : les douze créatures de tools/contentgen/outremonde_nuages_faune.py dans les
salles de la région, et les deux rares d'avant (Jumeclair, Givron) plus présentes.

outremonde.py appelle peupler(R, G, nuages, sols, air, ici, debut) à la fin de peupler_nuages, pour chaque salle ordinaire de la région (ni
cachée, ni balise, ni halte, ni arène de boss, ni salle d'un seigneur du ciel). Ses propres tirages (« outremonde nuages faune
<salle> ») : ce qui a été posé avant ne bouge pas, et rien ne se pose à moins de trois tuiles d'une créature déjà là, ni à
moins de 27 tuiles d'une balise (Nova y reparaît : rien ne l'y attend).

  - dans le ciel, 1 à 3 créatures de la faune selon la taille de la salle, chacune à partir de sa distance à l'entrée de la région (FAUNE_DES) ;
  - sept salles sur dix, un Givron de plus sur un nuage resté libre (il ne le quitte jamais) ;
  - trois salles sur cinq, une paire de Jumeclairs de plus de part et d'autre du vide entre deux nuages voisins (leur fil d'éclair
    en travers du saut, 6 à 12 tuiles : il porte à 13).

Toutes volent, sauf le Givron, posé sur son nuage : aucune ne tient debout sur le trou noir.
"""
import random

# La distance à l'entrée de la région (en salles) d'où chaque créature de la faune peut paraître.
FAUNE_DES = {"grelinette": 0, "plumeau": 0, "brisaile": 2, "orageon": 3, "nimbule": 4, "flammeche": 5, "voletine": 6,
             "bulleciel": 7, "tournevent": 8, "arcelet": 10, "ombrelune": 12, "cometelle": 14}

LOIN_BALISE = 27  # tuiles : au-delà de ce qu'une créature voit (390 px), rien n'attaque Nova sur une balise
VEUT = {1: 1, 2: 2, 3: 2}  # par nombre de cases de la salle ; au-delà, 3
_entree = {}


def distance(R, G):
    """Sa distance (en salles, par l'arbre du monde) à la salle la plus proche du Seuil de la région : l'entrée des Nuages."""
    if "nuages" not in _entree:
        _entree["nuages"] = min(G.depth[r] for r in G.rooms if G.region(r) == "nuages" and r in G.depth)
    return G.depth.get(R.id, 0) - _entree["nuages"]


def peupler(R, G, nuages, sols, air, ici, debut):
    """`ici` : les objets de la salle avant peupler_nuages ; `debut` : le nombre d'objets du monde à ce moment-là (ce qui vient
    après, ses créatures, est lu aussi)."""
    L, T = G.L, G.T
    rng = random.Random("outremonde nuages faune " + R.id)
    dp = distance(R, G)
    box = [R.x0 * T, R.y0 * T, R.x1 * T, R.y1 * T]
    deja = [((o["rect"][0] + o["rect"][2] / 2) / T, (o["rect"][1] + o["rect"][3]) / T) for o in ici + L.data["objects"][debut:]
            if o["type"] == "enemy" and box[0] <= o["rect"][0] < box[2] and box[1] <= o["rect"][1] < box[3]]
    if "balises" not in _entree:  # the checkpoints of the world (a creature wakes at 390 px: none within reach of one)
        _entree["balises"] = [((o["rect"][0] + o["rect"][2] / 2) / T, (o["rect"][1] + o["rect"][3]) / T) for o in L.data["objects"]
                              if o["type"] == "checkpoint"]
    balises = [(a, b) for a, b in _entree["balises"] if R.X0 - LOIN_BALISE <= a <= R.x1 + LOIN_BALISE and R.Y0 - LOIN_BALISE <= b <= R.F + LOIN_BALISE]
    seul = lambda x, y: all(abs(x - a) >= 3 or abs(y - b) >= 3 for a, b in deja) and \
        all((x - a) ** 2 + (y - b) ** 2 >= LOIN_BALISE ** 2 for a, b in balises)  # noqa: E731
    poses = 0
    faits = []

    def pose(kind, x, y, patrol, face_left=False):
        """An id of its own (the room, its rank): no other number of the world moves."""
        w, h = G.enemy_size(kind)
        faits.append(L.obj("enemy", [x * T - w / 2, y * T - h, w, h], props={"enemy": kind, "faceLeft": face_left, "patrol": patrol * T,
                                                                             "dormant": False, "boss": False},
                           oid="%s_faune_%d" % (R.id, len(faits))))
        deja.append((x, y))

    # Le Givron, sur un nuage libre : ni celui d'une créature, ni un trop étroit.
    libres = [n for n in nuages if n not in sols and n[1] - n[0] >= 4 and seul((n[0] + n[1]) / 2, n[2])]
    if libres and rng.random() < 0.7:
        x0, x1, y = rng.choice(libres)
        pose("givron", (x0 + x1) / 2, y, 0, rng.random() < 0.5)
        poses += 1
    # La paire de Jumeclairs, de part et d'autre d'un vide de 6 à 12 tuiles, 5 tuiles au-dessus du plus haut des deux nuages.
    if rng.random() < 0.6:
        paires = []
        for (a0, a1, ay), (b0, b1, by) in zip(sorted(nuages), sorted(nuages)[1:]):
            y = min(ay, by) - 5
            if 6 <= b0 - a1 <= 12 and y - 2 > R.Y0 + 3 and R.free(a1 - 1, y - 2, a1 + 2, y + 1) and R.free(b0 - 2, y - 2, b0 + 1, y + 1) \
                    and seul(a1, y) and seul(b0, y):
                paires.append((a1, b0, y))
        if paires:
            a, b, y = rng.choice(paires)
            pose("jumeclair", a, y, 2)
            pose("jumeclair", b, y, 2, True)
            poses += 1
    # La faune, dans le ciel.
    sortes = sorted(k for k, des in FAUNE_DES.items() if des <= dp)
    veut = VEUT.get(R.cases[0] * R.cases[1], 3)
    ciel = [a for a in air if seul(*a)]
    for x, y in rng.sample(ciel, min(len(ciel), veut)):
        if sortes and seul(x, y):
            pose(rng.choice(sortes), x, y, 3, rng.random() < 0.5)
            poses += 1
    return poses
