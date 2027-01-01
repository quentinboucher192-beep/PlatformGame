"""Des créatures plus vives : les créatures ordinaires des régions ouvertes de L'Outremonde (celles dont le bestiaire est
posé dans le monde : les Racines, les Conduits, les Sables, la Forge, les Lacs, la Mer de nuages).

Le joueur : « beaucoup d'entités sont nulles et leurs projectiles ne vont pas assez vite ». Nova court à 150 px/s ; un
tir plus lent, ou qui vise où elle était, s'évite en marchant. Cette passe vient après celle de outremonde_durcir.py (les
tirs ×1,5, l'agressivité, les effets) et ne touche qu'aux fiches (aucune règle du moteur : `lead`, `bursts` existent) :

* des tirs qui obligent à bouger : les tirs droits (projectile, éventail, spirale) jamais sous 240 px/s (× 1,35 sinon),
  les lobs jamais sous 240 (leur vol raccourcit), les pluies et les éruptions au moins × 1,2, les ondes au sol jamais
  sous 200 ; jamais plus de 420 px/s ;
* ils visent où elle sera (`lead`) : les tirs droits et les éventails 0,85, les lobs 1 (le moteur prédit le temps d'un
  tir droit, distance ÷ vitesse : à 240 px/s c'est à peu près le vol d'un lob), les ruées et les bonds 0,5 : courir
  tout droit ne suffit plus, il faut changer de cap ou sauter ; les pluies et les éruptions gardent leur visée (leurs
  impacts se répandent autour d'elle : tous en avant, ils la manqueraient dès qu'elle tourne) ;
* une cadence plus vive : les attaques de loin reviennent plus vite (× 0,8, jamais sous 0,9 s) ; un tir seul part en
  deux salves visées l'une après l'autre (`bursts` 2, 0,35 s) ; un tir qui suit Nova va à 140 px/s (95 à 125 avant) :
  toujours plus lent qu'elle à la course (150), on le sème, mais plus en marchant ;
* les mordeurs qui n'avaient qu'une morsure (20 à 55 px/s : Nova les semait au pas) gagnent un bond qui retombe où elle
  sera (« Bond », un « leap », sur leurs images d'annonce et d'attaque ; ses deux ondes à l'atterrissage), rare (toutes
  les 4 s au plus, poids 0,5) : la morsure reste leur coup ; il faut le voir venir et changer de cap. Une morsure qui
  empoisonne (l'ortille) reste seule : le poison et le ralentissement de sa morsure en appellent d'autres, c'est sa menace.

Chaque attaque reste annoncée : `telegraph` ne change pas. Les créatures qui ne se battent pas (la cupule, le tuteur),
les pièges qui attendent (la fausse orbe, la déguisée), les plantes et les rochers immobiles et la virevolte (qui rebondit)
restent sans bond.

Mesure : tests/test_creature_bench.cpp (COSMIC_CREATURE_BENCH=1), chiffres dans docs/OUTREMONDE.md, « Des créatures plus
vives »."""

OUVERTES = {"racines", "conduits", "sables", "forge", "lacs", "nuages"}
OUVERTES |= {"jardins"}  # 1er janvier : le bestiaire définitif des Jardins à l'envers (prêts à ouvrir)
OUVERTES |= {"cristal"}  # 1er janvier : les Cavernes de cristal, prêtes à ouvrir (leurs vingt créatures)
OUVERTES |= {"coeur"}  # 1er janvier : le Cœur, prêt à ouvrir (ses vingt créatures)
OUVERTES.add("cite")  # la Cité des engrenages, prête à ouvrir : ses vingt créatures aussi vives
SANS_BOND = {"cupule", "tuteur", "perlaguet", "belladone", "virevolte"}
SANS_BOND |= {"refletin"}  # 1er janvier : l'écho de Nova refait son chemin, il ne choisit aucune attaque
# 1er janvier : les tirs qui montent des Jardins à l'envers (la bruine, la bave, l'arrosoir) gardent leur visée : partis à
# l'horizontale, leur gravité à l'envers les porte vers Nova au plafond ; visés vers elle, ils passeraient au-dessus.
MONTANTS_DROITS = {"jardins"}

DROITS = {"projectile", "spread", "spiral"}
GRAVES = {"projectile", "spread", "spiral"}
ONDES = {"ring", "slam"}
DE_LOIN = {"projectile", "spread", "arc", "rain", "spiral", "laser", "eruption", "cloud_shot", "ring"}
BONDS = {"lunge", "charge", "dive", "leap"}
SHOT_MAX = 420.0
GRAVITE_MAX = 3000.0  # les bornes d'une fiche (game/enemies/EnemyPackage.cpp)
HOMING = 140.0  # px/s : Nova court à 150


def _vitesse(t, v):
    if t in DROITS:
        return max(v * 1.35, 240.0)
    if t == "arc":
        return max(v * 1.25, 240.0)
    if t in ("rain", "eruption"):
        return v * 1.2
    if t in ONDES:
        return max(v * 1.2, 200.0)
    return v


def _bond(morsure):
    # Un bond (« leap ») retombe où Nova sera : une ruée au sol, elle, file droit devant (Enemy::beginAttack).
    return {"id": "bond_vise", "name": "Bond", "type": "leap", "damage": morsure.get("damage", 1), "range": 200,
            "telegraph": 0.6, "active": 0.6, "recover": 0.5, "cooldown": 4.0, "weight": 0.5,
            "telegraphAnim": morsure.get("telegraphAnim", "telegraph"), "attackAnim": morsure.get("attackAnim", "attack"),
            "knockback": 150, "leapTime": 0.6, "lead": 0.6, "minRange": 40,
            "projectileSpeed": 220}  # les deux ondes de son atterrissage (Enemy::slam), sur `range`


def vivifier(d):
    """La passe, en place sur la fiche `d` (après outremonde_durcir.durcir) ; toute autre fiche, intacte."""
    if d.get("outremonde") not in OUVERTES or d.get("boss") or d.get("mount") or d["id"] in ("cupule", "tuteur"):
        return d
    attaques = d.get("attacks", [])
    for a in attaques:
        t = a["type"]
        v = a.get("projectileSpeed", 0)
        if v > 0 and a.get("homing", 0) > 0:
            a["projectileSpeed"] = max(v, HOMING)  # toujours plus lent que Nova : on le sème, mais pas en marchant
        elif v > 0 and t in DROITS | ONDES | {"arc", "rain", "eruption"}:
            w = min(_vitesse(t, v), max(v, SHOT_MAX))
            g = a.get("gravity", 0) if t in GRAVES else 0
            if g and abs(g) * (w / v) ** 2 > GRAVITE_MAX:
                w = max(v, v * (GRAVITE_MAX / abs(g)) ** 0.5)  # le chemin gardé : la gravité d'une fiche a ses bornes
            w = round(w)
            if g:
                a["gravity"] = round(g * (w / v) ** 2)  # le même chemin, parcouru plus vite
            a["projectileSpeed"] = w
        montant = a.get("gravity", 0) < 0 and d.get("outremonde") in MONTANTS_DROITS
        if a.get("homing", 0) <= 0 and not montant:
            if t in ("projectile", "spread"):
                a["lead"] = max(a.get("lead", 0.0), 0.85)
            elif t == "arc":
                a["lead"] = 1.0
        if t in BONDS:
            a["lead"] = max(a.get("lead", 0.0), 0.5)
        if t in DE_LOIN:
            a["cooldown"] = round(max(min(a.get("cooldown", 1.5), 0.9), a.get("cooldown", 1.5) * 0.8), 2)
        if t == "projectile" and a.get("count", 1) == 1 and a.get("homing", 0) <= 0 and a.get("bursts", 1) == 1:
            a["bursts"] = 2
            a["burstInterval"] = 0.35
    types = {a["type"] for a in attaques}
    if (types == {"melee"} and d["id"] not in SANS_BOND and d.get("movement") not in ("stationary", "bounce")
            and not d.get("flying") and not any(a.get("poison") for a in attaques)):
        # Avant les attaques qui s'ouvrent plus loin du Seuil (`outremondeDes`) : elles restent les dernières, le bond est là
        # dès le début.
        i = next((k for k, a in enumerate(attaques) if a.get("outremondeDes", 0) > 0), len(attaques))
        d["attacks"] = attaques[:i] + [_bond(attaques[0])] + attaques[i:]
    return d
