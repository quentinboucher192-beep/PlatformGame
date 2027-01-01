"""Les neuf boss des Lacs du dessous (quatre champions, cinq seigneurs des lieux) et leurs arènes.

outremonde_lacs.batir appelle arene(R, G) à la place de son dessin pour chaque salle de SALLES (id de salle -> id du boss),
une fois ses passages réservés et sa balise posée (aucune de ces salles n'en a). La salle reste une « salle » : R.lacs
reste vide, peupler n'y pose aucune créature ; le boss est le seul habitant.

Les boss (tools/contentgen/outremonde_lacs_boss.py), les tables de tools/levelgen/outremonde_salles.py (CHAMPION,
CHAMPIONS, SEIGNEURS) donnent leur rang et leur récompense (« coeur » : un cœur de cristal caché qui paraît à la victoire ;
« cle » : une ligne d'éclats cachée qui paraît à la victoire) :
  - les boss de l'eau (torpille_noire, brochet_lame, tourbillonneur, silure_aveugle, meduse_cloche) se battent au-dessus
    et au fond d'un bassin profond de 8 tuiles, de mur à mur entre les paliers des passages ;
  - les autres (crabe_meule, mere_vase, ammonite_reine, geysire) sur un sol sec de calcaire, avec une mare peu profonde
    vers le mur du fond, entre deux berges.
Au-dessus, un treillis de corniches de calcite (une rangée toutes les 4 tuiles, chaque rangée décalée d'un demi-pas) : le
combat se gagne par des sauts et le Dash, aucun pouvoir rare n'est demandé. Toutes les portes se ferment pendant le
combat ; le boss attend au plus loin de la première. Les éclats de la salle d'avant sont reposés sur les corniches, autant
(ÉCLATS : leurs noms libérés passent aux nouveaux, outremonde.py « vacant »).

Aucune règle nouvelle du moteur : des attaques et des effets (poison, brûlure, ralentissement, paralysie) qui existent déjà.
"""
import outremonde_salles

ID = "lacs"
CALCAIRE, CORNICHE = "pale_limestone", "calcite_ledge"
PALE = "#a8d4e0"
EMBRUN = "abyss_motes"

SALLES = {"r-4_93": "torpille_noire", "r3_102": "crabe_meule", "r-5_107": "meduse_cloche", "r-5_112": "brochet_lame",
          "r0_115": "mere_vase", "r3_123": "tourbillonneur", "r6_131": "ammonite_reine", "r1_144": "geysire",
          "r-8_145": "silure_aveugle"}
ECLATS = {"r-4_93": 29, "r3_102": 32, "r-5_107": 36, "r-5_112": 35, "r0_115": 32, "r3_123": 46, "r6_131": 42, "r1_144": 34,
          "r-8_145": 51}  # les éclats qu'elles avaient (2.240) : autant sur les corniches
EAU = {"torpille_noire", "brochet_lame", "tourbillonneur", "silure_aveugle", "meduse_cloche"}
VOLANTS = {"torpille_noire", "brochet_lame", "tourbillonneur", "meduse_cloche"}

FIN = {
    "torpille_noire": "La Torpille noire s'éteint dans un dernier crépitement. L'eau redevient calme.",
    "crabe_meule": "La meule du Crabe-Meule se fend : il recule dans sa fissure et n'en ressort plus.",
    "meduse_cloche": "La Méduse-Cloche sonne une dernière fois, puis se défait en mille filaments pâles.",
    "brochet_lame": "Le Brochet-Lame plonge une dernière fois et ne remonte pas.",
    "mere_vase": "La Mère-Vase s'affaisse et redevient boue. Le fond du lac s'éclaircit.",
    "tourbillonneur": "Le Tourbillonneur ralentit, tourne encore un peu et se disperse en bulles.",
    "ammonite_reine": "La coquille de l'Ammonite-Reine se referme pour de bon. La nacre s'éteint.",
    "geysire": "Le Geysire crache un dernier filet de vapeur, puis la source se tait.",
    "silure_aveugle": "Le Silure aveugle s'enfonce dans la vase du fond. Ses barbillons ne bougent plus.",
}


def _recompense(boss_id):
    """« coeur » ou « cle », et son rang, d'après les tables de outremonde_salles."""
    if outremonde_salles.CHAMPION.get(ID) == boss_id:
        return "coeur"
    for table in (outremonde_salles.CHAMPIONS.get(ID, {}), outremonde_salles.SEIGNEURS.get(ID, {})):
        for e in table.values():
            if e[0] == boss_id:
                return e[3]
    return "coeur"


def _sols(R):
    out = []
    for a, b, c, e in sorted(R.taken):
        if e >= R.F:
            a, c = max(R.X0, a), min(R.x1, c)
            if out and a <= out[-1][1]:
                out[-1] = (out[-1][0], max(out[-1][1], c))
            elif c > a:
                out.append((a, c))
    return out


def _mers(R, sols):
    bords = [R.X0] + [v for ab in sols for v in ab] + [R.x1]
    return [(a, b) for a, b in zip(bords[::2], bords[1::2]) if b > a]


def _recoins(R, G):
    """Les recoins livrés de la salle (outremonde_secrets_livres.txt) et ses mécanismes livrés (outremonde_mecaniques_livres.txt) se reposent après elle, tels qu'ils étaient : leur
    place (leur emprise, et deux tuiles autour comme outremonde_secrets.reserver) est prise avant que l'arène ne se dessine.
    2.249 : le sol de l'ancienne salle n'est plus dessiné ; sous un recoin plus haut que le sol de l'arène, de la roche (jusqu'au
    sol s'il est à trois tuiles ou moins, sinon une tuile), son élan compris : sans elle, la Mini et l'Hélicoptère n'y trouvaient
    plus leur chemin et le coffret de la Géante s'ouvrait par en dessous (Crabe-Meule, r3_102)."""
    import outremonde_secrets
    items = outremonde_secrets._charger().get("salles", {}).get(R.id, [])
    ox, oy = G.SEUIL[0] * G.CW * G.T, G.SEUIL[1] * G.CH * G.T
    livres = [((a + ox) / G.T, (b + oy) / G.T, (a + ox + c) / G.T, (b + oy + d) / G.T)
              for item in items for a, b, c, d in (o["rect"] for o in item["objets"])]
    for item in items:
        x, F, w = item["place"]
        x0, y0, x1, y1 = outremonde_secrets.emprise(item["forme"], x + G.SEUIL[0] * G.CW, F + G.SEUIL[1] * G.CH, w,
                                                     item.get("double"))
        R.take(x0 - 2, y0 - 1, x1 + 2, max(y1, F + G.SEUIL[1] * G.CH) + 1)
        sol = F + G.SEUIL[1] * G.CH
        bas = R.F if R.F - sol <= 3 else sol + 1
        if bas > sol:
            R.take(x0, sol, x1, bas)
        for y in range(sol, bas):  # the rock where nothing delivered already is
            run = None
            for c in range(x0, x1 + 1):
                libre = c < x1 and not any(p < c + 1 and c < r and q < y + 1 and y < t for p, q, r, t in livres)
                if libre and run is None:
                    run = c
                elif not libre and run is not None:
                    G.L.solid(run, y, c, y + 1, CALCAIRE)
                    run = None
        for o in item["objets"]:
            a, b, c, d = o["rect"]
            R.take((a + ox) / G.T - 1, (b + oy) / G.T - 1, (a + ox + c) / G.T + 1, (b + oy + d) / G.T + 1)
    for x0, y0, x1, y1 in outremonde_secrets.mecaniques_livrees(G, R.id):  # the mechanisms delivered (laid after the nooks)
        R.take(x0 - 1, y0 - 1, x1 + 1, y1 + 1)


def arene(R, G):
    L, T = G.L, G.T
    boss_id = SALLES[R.id]
    F = R.F
    eau = boss_id in EAU
    if R.doors:
        entree = R.X0 if R.doors[0][0] == "w" else R.x1
        pied = G.seuil(R, R.doors[0][1])
    elif R.holes:
        entree, pied = R.holes[0][0] + G.HOLE_W / 2, F - 1
    else:
        entree, pied = R.X0, F
    milieu = (R.X0 + R.x1) / 2
    step = 1 if entree < milieu else -1  # vers le fond de la salle
    fond_x = R.x1 if step > 0 else R.X0

    def bloc(x0, y0, x1, y1):
        L.solid(x0, y0, x1, y1, CALCAIRE)
        R.take(x0, y0, x1, y1)

    _recoins(R, G)
    surfaces = []  # (x0, x1, y): les plans d'eau
    for a, b in _mers(R, _sols(R)):
        if eau and b - a >= 14 and not R.free(a, F - 9, b, F):  # un recoin livré dans le bas : un bassin plus court
            libres = [x for x in range(a, b) if R.free(x, F - 9, x + 1, F)]
            bouts, run = [], []
            for x in libres:
                if run and x != run[-1] + 1:
                    bouts.append((run[0], run[-1] + 1))
                    run = []
                run.append(x)
            if run:
                bouts.append((run[0], run[-1] + 1))
            a, b = max(bouts, key=lambda ab: ab[1] - ab[0]) if bouts else (a, a)
        if eau and b - a >= 14:
            prof = 8 if b - a >= 20 else 4
            hs = list(range(4, prof, 4)) + [prof]
            w = 3 if len(hs) > 1 else 2
            for k, h in enumerate(hs):  # des marches de calcaire aux deux bouts : le bassin est tenu sur ses côtés
                bloc(a + w * k, F - h, a + w * k + w, F)
                bloc(b - w * k - w, F - h, b - w * k, F)
            x0, x1 = a + w * len(hs), b - w * len(hs)
            if x1 > x0:
                L.liquid(x0, x1, F - prof, F, "water")
                R.take(x0, F - prof - 1, x1, F)
                surfaces.append((x0, x1, F - prof))
        elif not eau and b - a >= 12 and a <= fond_x - step * 8 <= b:
            # une mare peu profonde vers le mur du fond, tenue par deux berges de calcaire et le sol (le mur n'est pas
            # toujours plein à cet endroit : un passage, une trappe)
            p0, p1 = (b - 8, b - 2) if step > 0 else (a + 2, a + 8)
            if R.free(p0 - 2, F - 3, p1 + 2, F):
                bloc(p0 - 2, F - 3, p0, F)
                bloc(p1, F - 3, p1 + 2, F)
                L.liquid(p0, p1, F - 3, F, "water")
                R.take(p0, F - 4, p1, F)
                surfaces.append((p0, p1, F - 3))
    portes = [L.door(R.X0 - 2 if side == "w" else R.x1, G.seuil(R, s) - G.DOOR_H, G.DOOR_H, open_=True) for side, s in R.doors]
    # le boss, au plus loin de l'entrée : les volants au-dessus de l'eau, les autres sur le sol (ou au fond du bassin)
    hx = fond_x - step * 14
    hy = F - 12 if boss_id in VOLANTS else F
    boss = L.enemy(boss_id, hx, hy, patrol_tiles=10, face_left=step > 0, dormant=True, boss=True)
    w, h = G.enemy_size(boss_id)
    R.take(hx - w / T / 2 - 2, hy - h / T - 2, hx + w / T / 2 + 2, hy)
    # le treillis de corniches, au-dessus de l'eau et du sol
    corniches = []
    haut = min([y for _, _, y in surfaces] + [F])
    for k, y in enumerate(range(F - 4, R.Y0 + 7, -4)):
        if y > haut - 2 and eau:
            continue
        for x in range(R.X0 + 3 + (k % 2) * 9, R.x1 - 9, 18):
            if R.free(x - 1, y - 3, x + 8, y + 1):
                L.oneway(x, x + 7, y, CORNICHE)
                R.take(x - 1, y - 3, x + 8, y + 1)
                corniches.append((x, x + 7, y))
    # les éclats de la salle, reposés sur les corniches, du plus loin au plus près de l'entrée
    reste = ECLATS.get(R.id, 0)
    places = sorted(corniches, key=lambda c: (-abs((c[0] + c[1]) / 2 - entree), c[2]))
    tour = 0
    while reste > 0 and places:
        for x0, x1, y in places:
            if reste <= 0:
                break
            n = min(reste, 3 if tour == 0 else 1)
            if tour == 0:
                G.shards_over(x0 + 1, x1 - 1, y - 1.5, n)
            else:
                L.shard(x0 + 0.5 + (tour % 6), y - 2.5)
            reste -= n
        tour += 1
    import sys
    print("lacs : arène %s (%s), %d corniches, bassins %s, %d éclats à reposer de plus" % (
        R.id, boss_id, len(corniches), [(a, b, y) for a, b, y in surfaces], reste), file=sys.stderr)
    L.combat(R.X0, R.Y0, R.x1, F, doors=",".join(portes), waves=boss, lock=False, music="music/mycelia_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    def place(dx, y):  # près de l'entrée, sur une place libre (pas sur un recoin livré) ; rend (x, y)
        for dy in (0, -2, -4, -6, -8):
            for k in range(0, 40):
                x = min(R.x1 - 3, max(R.X0 + 3, entree + step * (dx + k)))
                if R.free(x - 1.5, y + dy - 1.5, x + 1.5, y + dy + 1.5):
                    R.take(x - 1.5, y + dy - 1.5, x + 1.5, y + dy + 1.5)
                    return x, y + dy
        raise SystemExit("%s : pas de place libre près de l'entrée pour l'arène de %s" % (R.id, boss_id))

    L.orb("health_orb", *place(3, pied - 1.5))
    L.data["objects"][-1]["_keep"] = True  # (levelkit.harden ôte une orbe sur deux : pas celle de l'arène)
    actions = []
    if _recompense(boss_id) == "coeur":
        heart = L.heart(*place(5.5, pied - 2.5))
        L.data["objects"][-1]["props"]["hidden"] = True  # le sien à donner, près de la porte : pris en repartant
        actions.append({"type": "spawn", "target": heart})
    else:
        for i in range(5):
            s = L.shard(*place(5 + 1.5 * i, pied - 2.5))
            L.data["objects"][-1]["props"]["hidden"] = True
            actions.append({"type": "spawn", "target": s})
    actions.append({"type": "hint", "params": {"text": FIN[boss_id], "duration": 4.0}})
    L.event(boss, "bossDefeated", actions)
    for i in range(max(2, (R.x1 - R.X0) // 11)):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 4 + (i % 3) * 6, PALE, 130, 0.12)
    for x0, x1, y in surfaces[:3]:
        L.light((x0 + x1) / 2, y + 1, "#6fb4d0", 90, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, F, EMBRUN, 1.4)


# ------------------------------------------------------------------------------------------------- the new creatures
# 2.241 : les onze créatures nouvelles des Lacs (tools/contentgen/outremonde_lacs_faune.py) prennent, dans les salles
# ordinaires, la place d'une créature déjà tirée de la même allure, sur les mêmes pieds (le centre et le bas de son cadre) :
# aucun autre tirage ne bouge. Ses propres tirages, par salle. Les Tirecoques, Tufarques et Plombelines, trop rares, prennent
# aussi la place d'une sœur là où leurs règles tiennent (docs/OUTREMONDE.md, « Les Lacs du dessous »).
SOL_NEUF = ("vasard", "ecrevine", "grenouve", "limnette", "bouillonne")
AIR_NEUF = ("alevine", "medusette", "lampriole", "anguillette", "nacrelle", "leurrine")
PART_SOL, PART_AIR, PART_TUFARQUE, PART_TIRECOQUE = 0.4, 0.45, 0.8, 0.8


def _change(o, kind, T, face_left=None):
    import levelkit
    x, y, w, h = o["rect"]
    cx, pied = x + w / 2, y + h
    nw, nh = levelkit.enemy_size(kind)
    o["rect"] = [cx - nw / 2, pied - nh, nw, nh]
    o["props"]["enemy"] = kind
    if face_left is not None:
        o["props"]["faceLeft"] = face_left


def nouvelles(R, G, S, debut):
    """Les créatures posées par peupler depuis l'objet `debut` : une part change d'espèce. Rend les comptes par espèce."""
    import random
    T = G.T
    rng = random.Random("lacs nouvelles " + R.id)
    comptes = {}
    tops = S.iles + S.appuis
    for o in G.L.data["objects"][debut:]:
        if o["type"] != "enemy":
            continue
        kind = o["props"].get("enemy")
        x, y, w, h = o["rect"]
        cx, pied = (x + w / 2) / T, (y + h) / T
        top = next(((a, b, c) for a, b, c in tops if a <= cx <= b and abs(c - pied) < 0.01), None)
        tirage = rng.random()  # un tirage par créature, qu'elle change ou non
        choix = rng.randrange(1 << 16)
        neuf = None
        if kind == "buvonde" and top and tirage < PART_TUFARQUE and cx - top[0] >= 130 / T and top[1] - cx >= 1.5 \
                and S.libre(cx - 130 / T, pied - 100 / T - 1, cx + 1.5, pied - 3.2):  # 100 px of ceiling (its own top aside)
            neuf = "tufarque"  # face à droite, 130 px de sommet plat derrière lui (son Souffleau y paraît), 100 px de plafond
            _change(o, neuf, T, face_left=False)
        elif kind in ("affleurine", "souffleau") and top and cx - top[0] >= 190 / T and top[1] - cx >= 190 / T \
                and tirage < PART_TIRECOQUE:
            neuf = "tirecoque"  # 190 px de sommet plat de chaque côté
        elif kind == "affleurine" and tirage < PART_SOL:
            neuf = SOL_NEUF[choix % len(SOL_NEUF)]
        elif kind == "larmiere" and tirage < PART_AIR:
            neuf = AIR_NEUF[choix % len(AIR_NEUF)]
        if neuf and neuf != "tufarque":
            _change(o, neuf, T)
        if neuf:
            comptes[neuf] = comptes.get(neuf, 0) + 1
    return comptes


def abysse(R, G, S):
    """Les salles noyées (2.241) : des Plombelines le long de chaque fond assez long (quatre au plus, pas seulement deux), et
    des bêtes nageuses des Lacs en pleine eau, loin de la balise. Ses propres tirages. Rend le nombre de créatures posées."""
    import random
    rng = random.Random("lacs abysse " + R.id)
    n = 0
    fonds = sorted(S.fond, key=lambda f: f[0] - f[1])
    for x0, x1 in fonds[2:4]:  # les deux premiers sont ceux de peupler
        if x1 - x0 >= 12:
            before = len(G.L.data["objects"])
            G.foe(R, "plombeline", (x0 + x1) / 2, R.F, max(2, (x1 - x0) // 2 - 3))
            n += len(G.L.data["objects"]) > before
    eau = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 6) for y in range(R.Y0 + 6, R.F - 4, 4)
           if S.libre(x - 2, y - 2, x + 2, y + 1)]
    for x, y in rng.sample(eau, min(len(eau), 2 + R.cases[0] * R.cases[1] // 2)):
        before = len(G.L.data["objects"])
        G.foe(R, AIR_NEUF[rng.randrange(len(AIR_NEUF))], x, y, 3)
        n += len(G.L.data["objects"]) > before
    return n
