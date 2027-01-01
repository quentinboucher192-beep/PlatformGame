#!/usr/bin/env python3
"""Le bestiaire de l'Outremonde, le monde caché (docs/OUTREMONDE.md) : ses créatures (data/enemies/*.json).

Première région, « Les Racines suspendues » (`"outremonde": "racines"`) : huit créatures et leur gardienne,
L'Aïeule-Racine. Leurs planches viennent de tools/assetgen/characters/outremonde_<id>.py, les parties de coup de
la gardienne de tools/assetgen/hitparts.py (profil « rig », RIGS « aieule_racine »), leurs tirs (samare, bulle_seve,
aigrette, pousse) de animations/outremonde_projectiles.json.

Quatre attaques propres à la région, chacune montrée par une créature puis reprise par la gardienne :
pluie_samares (samarelle), bulles_de_seve (lumignon), aigrette (akene), pousses (marcotte).

Deuxième région, « Les Conduits » (`"outremonde": "conduits"`) : huit créatures et leur gardien, Le Ver des conduits
(RIGS « ver_conduits »), leurs tirs (rivet, bille, tortillon, ecrou, goutte, colonne) de
animations/outremonde_projectiles_conduits.json. Les attaques propres à la région : grande_aspiration (avaloir),
grand_souffle (cornevent, repris par le gardien : contre_courant), bille_folle (grenaillon), ronde_d_ecrous (girovanne,
repris : manege_de_vannes), coup_de_cymbale (cymbalune), rideau_de_vapeur (lichevent, repris : purge).

Troisième région, « Les Sables creux » (`"outremonde": "sables"`) : huit créatures et leur gardienne, La Reine des
sables (RIGS « reine_sables »), leurs tirs (note_sel, motte_lourde, jet_sable, bouffee, petale_gypse, jarre,
filet_sable) de animations/outremonde_projectiles_sables.json. Les attaques propres à la région : notes_de_sel (crissel),
motte_lourde (enlisard, reprise par la gardienne : poignee_de_mottes), sillage_enfoui (sillonnier, repris :
grand_sillage), trait_d_ambre (gouttambre), mirages (voilesel, repris : cour_des_reflets), bouffee_de_poudre (fumerose,
reprise : jarres_de_poussiere) ; et la portejarre, dont l'urne brisée libère deux Bêchons.

Quatrième région, « La Forge noyée » (`"outremonde": "forge"`) : huit créatures et leur gardien, Le Fondeur (RIGS
« fondeur »), leurs tirs (goutte_fonte, etincelle_fer, larme_scorie, creuset_plein, limaille) de
animations/outremonde_projectiles_forge.json. Les mécaniques propres à la région : la rage au premier coup (lingotin),
pincee_d_etincelles (tenaillon), le creuset-bouclier (creusard), bascule_de_fonte (gueusard), le sol qui repousse
(roulebande), flaque_de_scorie (coulaile), le vol d'un pouvoir (croquepalan), demoulage (lingotiere, qui fait des
lingotins) ; et le trait qui rebondit du gardien (trait_de_scorie).

Cinquième région, « Les Lacs du dessous » (`"outremonde": "lacs"`) : huit créatures et leur gardien, Le Léviathan pâle
(RIGS « leviathan_pale »), leurs tirs (bulle_fond, larme_blanche, bulle_berceuse, perle_caverne, embrun_pale,
lait_de_lune) de animations/outremonde_projectiles_lacs.json. Les mécaniques propres à la région : la fausse orbe
(perlaguet), l'abri entre deux bulles (souffleau, repris par le gardien : lait_de_lune, et retourné : souffle_du_fond), le
souffle gardé par un autre (tufarque, dont le totem est un souffleau), les quatre lames (tirecoque), la pâleur qui laisse
passer les coups (affleurine, reprise par le gardien), la meute étourdie quand sa meneuse tombe (bercelame) et l'Onde qui
soigne (buvonde). La meute, `packId` « lacs » : perlaguet, souffleau, tirecoque et affleurine, eux seuls. Aucune bête de la
meute n'est posée endormie dans un monde où vit une bercelame : sa mort la réveillerait (docs/OUTREMONDE.md).

Huitième région, « Les Jardins à l'envers » (`"outremonde": "jardins"`) : huit créatures et leur gardien, Le Jardinier
renversé, leurs tirs (goutte_montante, petale, graine_lourde, eclat_graine) de animations/outremonde_projectiles_jardins.json.
Tout y tombe vers le haut : la pluie qui monte (bruinelle, reprise par le gardien : arrosoir_renverse et averse_montante,
des gouttes à gravité négative), la fleur-ressort dont la tête relance Nova (ressorelle), la lame de pétales d'un liseron
pendu au plafond (fauchette), la coquille qui roule contre les murs (limaconne), les réticules de pollen (pollinaire), les
graines qui prennent racine en mines (pendeloque, reprises : graines_minees), le treillage qui enferme (treillade, repris :
treillage) et la racine qui court sous le sol (courtiliere). Ses règles sont toutes déjà dans le moteur.

Sixième région, « La Cité des engrenages » (`"outremonde": "cite"`) : huit créatures et leur gardienne, L'Horloge sans
aiguilles (RIGS « horloge_sans_aiguilles »), leurs tirs (tintement, grelot_sourd, picot_tournant, timbre_fele,
dent_de_compte, treizieme_coup) de animations/outremonde_projectiles_cite.json. Tout bat la mesure : un temps vaut 0,4 s
et chaque annonce dure deux temps (quatre pour le treizième coup). Les mécaniques employées : le remontage en quatre
crans (rigodon), le heurtoir à trois temps (ostinet, appelé par la gardienne : ostinet.json s'écrit avant), la barrière
de péage (octrave), l'onde au sol (pavane), l'aller et le retour (sarabande), le tic et le tac (syncope), l'alerte qui
réveille la rue (tocsine), la figure à deux lignes (quadrille). Aucune règle de simulation ne change.

Septième région, « Le Ciel des épaves » (`"outremonde": "ciel"`) : huit créatures et leur gardien, L'Amiral fantôme (parties
« regions » : son cœur-lanterne au milieu de la poitrine), leurs tirs (boulet, tonnelet, feu_follet, rafale, ancre, mitraille,
boulet_rame) de animations/outremonde_projectiles_ciel.json. Une branche facultative des hauteurs, des épaves suspendues dans le
vent, où Nova arrive avec l'Hélicoptère et ne trouve aucun pouvoir de combat neuf : les créatures s'y prennent avec ce qu'elle
a déjà. Les mécaniques, toutes tournées vers le vide et le vent : la téléportation à côté de Nova (moussaillon), le boulet qui
rebondit sur le pont (canonnet), l'aura qui attire vers elle (ancrelle, `pullAura` > 0), la rafale qui repousse (voilure, repris
par le gardien : vent_arriere), la flamme qui passe et revient (lanterneau, `phase`, et son feu follet qui suit), le rayon qui
balaie le pont (vigie, `laser` et `sweepDegrees`), le tonnelet à mèche (poudrin, `fuse`) et la gaffe qui tire Nova vers elle
(gaffeline, `vortex`, puis une ruée). Elles restent hors du monde tant que la région n'a pas ses salles.

Neuvième région bâtie, « L'Archipel des lunes » (`"outremonde": "archipel"`) : ses huit créatures et sa gardienne, La
Fileuse d'orbites, dans leur propre module (tools/contentgen/outremonde_archipel.py, écrit à la fin de main).
Dernière région, « Le Cœur de l'Outremonde » (`"outremonde": "coeur"`) : huit créatures et leur gardien, Le Cœur lui-même
(RIGS « coeur_lui_meme »), leurs tirs (fil_coeur, perle_huit, goutte_coeur) de animations/outremonde_projectiles_coeur.json.
Des nœuds des huit fils autour d'un cœur qui bat : rien de neuf à apprendre, tout est noué. L'écho de Nova (`shadow`) y sert pour
la première fois dans le monde caché (redite, que le gardien appelle aussi) ; la bobinelle défaite donne deux nouettes.

Septième région préparée, « Les Cavernes de cristal » (`"outremonde": "cristal"`) : huit créatures et leur gardien, Le Prisme
(RIGS « le_prisme »), son tir (eclat_prisme) de animations/outremonde_projectiles_cristal.json. Les mécaniques propres à la
région : le reflet qui refait le chemin de Nova (refletin, « shadow », jamais livré avant), la géode qui éclate au premier coup
et fait éclater ses voisines (geodine, « fuse » au coup), la bille de quartz sur laquelle on rebondit (ricochelle), la lentille
qui tire un rayon d'un mur à l'autre (lentillard), le rayon qui rebondit (prismouche), l'aura de plasma qui attire vers un cœur
brûlant (plasmide), le pas de lumière qui passe derrière Nova (clignotin) et la druse que les tirs soignent (drusard).

Les gardiens gardent trois phases : à huit, ce serait un giga-boss (game/content/BossStories.h).
Run from the repository root:  python3 tools/contentgen/outremonde.py
"""
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, DATA, enemy, phase  # noqa: E402
import outremonde_nuages_boss  # noqa: E402  (2.240: the bosses of the Mer de nuages, their own module)
import outremonde_lacs_boss  # noqa: E402  (2.248: the nine bosses of the Lacs du dessous, their own module)
import outremonde_lacs_faune  # noqa: E402  (2.248: the eleven creatures more of the Lacs du dessous)
import outremonde_cite_boss  # noqa: E402  (the nine bosses more of the Cité des engrenages, their own module)
import outremonde_cite_faune  # noqa: E402  (the twelve creatures more of the Cité des engrenages)
import outremonde_nuages_seigneurs  # noqa: E402  (1er janvier : six seigneurs du ciel de plus aux Nuages)
import outremonde_nuages_faune  # noqa: E402  (1er janvier : douze créatures de plus aux Nuages)
from outremonde_durcir import durcir  # noqa: E402  (30 décembre : les créatures ordinaires, plus dangereuses)
import outremonde_boss_durs  # noqa: E402  (simulation 57 : les gardiens et champions, bien plus durs)
import outremonde_conduits_boss  # noqa: E402  (2.248 : les neuf boss de plus des Conduits, leur module)
import outremonde_jardins_boss  # noqa: E402  (1er janvier : les neuf boss de plus des Jardins à l'envers, leur module)
import outremonde_jardins_faune  # noqa: E402  (1er janvier : les douze créatures de plus des Jardins à l'envers)
import outremonde_conduits_faune  # noqa: E402  (2.249 : les douze créatures de plus des Conduits, leur module)
import outremonde_forge_boss  # noqa: E402  (les quatre champions et les cinq seigneurs de la Forge noyée)
import outremonde_forge_creatures  # noqa: E402  (ses onze créatures ordinaires de la seconde vague)
import outremonde_cristal_boss  # noqa: E402  (1er janvier : les quatre champions et les cinq seigneurs des Cavernes de cristal)
import outremonde_cristal_creatures  # noqa: E402  (1er janvier : ses douze créatures ordinaires de la seconde vague)
import outremonde_sables_boss  # noqa: E402  (1er janvier : les neuf autres boss des Sables creux)
import outremonde_ciel_boss  # noqa: E402  (1er janvier : les neuf autres boss du Ciel des épaves)
import outremonde_ciel_faune  # noqa: E402  (ses douze créatures de la seconde vague ; ses créatures plus vives)
import outremonde_sables_creatures  # noqa: E402  (1er janvier : douze créatures de plus aux Sables creux)
import outremonde_galeries_boss  # noqa: E402  (1er janvier : les neuf autres boss des Galeries de poussière)
import outremonde_galeries_faune  # noqa: E402  (1er janvier : douze créatures de plus aux Galeries de poussière)

AMBER, PINK, GREEN = "#ffc24a", "#ff7cc0", "#7cf0a8"  # la sève, la fleur, la canopée
PILOT, PATINA, COPPER = "#6fc4ff", "#7fd0bd", "#ffc08a"  # la veilleuse, le vert-de-gris, le cuivre chaud
FULGURITE, SALT, SAND = "#08f0e2", "#e8f6ee", "#ffd69a"  # le cœur de verre, le sel pâle, le sable
SLAG, SLAG_HOT, SLAG_WHITE = "#a6ff1f", "#d4ff4a", "#f2ffd0"  # la scorie de verre, de plus en plus chaude
CORAL, CORAL_PALE, CORAL_WHITE = "#ff9a8c", "#ffb3a6", "#ffcfc6"  # le cœur corail, de plus en plus pâle
SKY = "#ffe066"  # l'éclair des Nuages
ORCHID, ORCHID_PALE, ORCHID_WHITE = "#e070ff", "#f0b0ff", "#fbe8ff"  # le cœur orchidée du Cœur, de plus en plus clair
FOLLET, FOLLET_PALE, FOLLET_WHITE = "#5ff0d8", "#9ff2e0", "#e4fff8"  # le feu follet des épaves, de plus en plus pâle
QUARTZ, QUARTZ_HOT, PLASMA = "#7ff8ff", "#e6fcff", "#f24fc8"  # le cristal des Cavernes, son éclat blanc, le plasma
J_ORCHID, J_ORCHID_HOT, J_ORCHID_WHITE = "#e07cff", "#f0a8ff", "#fbe4ff"  # le cœur orchidée des Jardins, de plus en plus clair
DEW = "#9ff0ff"  # la rosée qui monte


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def health(chance):
    return {"type": "health_orb", "chance": chance}


def sounds(death="enemy_death", alert="enemy_alert", hurt="enemy_hurt"):
    return {"hurt": f"sounds/{hurt}.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


# Les tirs des Racines : ce qui ne change pas d'un tireur à l'autre.
SPIT = dict(sound="sounds/spore_spit.wav")
SAMARE = dict(projectile="samare", gravity=0, projectileRadius=5, warningEffect="eruption_warning_spore",
              hitEffect="spores", **SPIT)
BULLE = dict(projectile="bulle_seve", hitEffect="splash_water", **SPIT)
AIGRETTE = dict(projectile="aigrette", gravity=0, projectileRadius=5, hitEffect="spores", **SPIT)
POUSSE = dict(projectile="pousse", warningEffect="eruption_warning_spore", eruptionEffect="crumble_debris",
              hitEffect="slam_dust")

# Ceux des Conduits.
JET = dict(color="#cfe0ff", beamTexture="frost")
RIVET = dict(projectile="rivet", projectileRadius=4, hitEffect="block_sparks")
TORTILLON = dict(projectile="tortillon", projectileRadius=5, hitEffect="steam_puff")
ECROU = dict(projectile="ecrou", sound="sounds/inhale.wav")

# Ceux des Sables creux.
MOTTE = dict(projectile="motte_lourde", projectileRadius=5, slow=0.5, hitEffect="burrow_dirt",
             sound="sounds/slime_split.wav")
GEYSER = dict(projectile="jet_sable", projectileRadius=6, warningEffect="shockwave_dust", eruptionEffect="burrow_dirt",
              hitEffect="burrow_dirt")

# Ceux de la Forge noyée.
PLUIE = dict(warningEffect="eruption_warning_fire", hitEffect="fire_burst")

# Ceux des Lacs du dessous.
BULLES = dict(projectile="bulle_fond", gravity=4, warningEffect="eruption_warning_spore", eruptionEffect="splash_water",
              hitEffect="splash_water")


# ====================================================================== les racines suspendues
def racines():
    souchard = enemy(
        "souchard", "Souchard",
        "Une vieille souche qui marche : elle se cache derrière son bras d'écorce et frappe le sol pour lancer une "
        "onde.",
        "heavy", [26, 30], 8,
        [_atk("coup_de_souche", "Coup de souche", "slam", 2, 84, 0.85, 0.3, 1.0, 2.8, *CLASSIC, projectileSpeed=150,
              knockback=220)],
        movement="guard", speed=20, chase=1.3, knockback=0.9, detect=150, attack_range=60, lose=240,
        mult={"ground_pound": 2.0, "impulse": 1.5, "wave": 0.5}, score=320, drops=[health(0.5), energy(0.5)],
        light=AMBER, radius=40, sounds=sounds(death="thorn_wall"))
    souchard["powers"]["defend"] = {"enabled": True, "duration": 1.4, "cooldown": 3.0}
    # Pousses et pluie naissent près de Nova, pas du tireur : marcotte et samarelle doivent la voir (los), sinon elles
    # la frappent dans la salle voisine.
    return [
        # La radicelle d'abord : la gardienne l'invoque.
        enemy("radicelle", "Radicelle",
              "Un bulbe sur trois radicelles, coiffé de deux feuilles : il trottine vers toi et pince.",
              "ground", [12, 10], 2,
              [_atk("pincement", "Pincement", "melee", 1, 20, 0.4, 0.15, 0.45, 1.3, *CLASSIC, knockback=150)],
              speed=30, chase=1.8, knockback=0, detect=120, attack_range=20, lose=220, score=90, drops=[energy(0.2)],
              light=AMBER, radius=22),
        enemy("bogue", "Bogue",
              "Une bogue hérissée qui se referme et roule droit devant elle ; elle reste sonnée quand elle heurte un "
              "mur.",
              "ground", [14, 14], 3,
              [_atk("roulade", "Roulade", "charge", 1, 90, 0.6, 0.9, 0.9, 2.6, *CLASSIC, minRange=26, lungeSpeed=180,
                    knockback=200)],
              speed=24, chase=1.5, knockback=0.2, detect=130, attack_range=90, lose=240, score=120, drops=[energy(0.3)],
              light=AMBER, radius=22),
        souchard,
        enemy("marcotte", "Marcotte",
              "Une racine arquée qui avance comme une chenille : elle plonge la tête dans le sol et fait jaillir des "
              "pousses sous tes pieds.",
              "caster", [26, 18], 4,
              [_atk("pousses", "Pousses vives", "eruption", 1, 140, 0.8, 0.3, 0.7, 3.0, *CLASSIC, minRange=30,
                    projectileSpeed=150, gravity=205, count=3, spread=28, lead=0.18, projectileRadius=5, knockback=170,
                    **POUSSE)],
              reaction="keepDistance", speed=30, chase=1.0, knockback=0.3, detect=190, attack_range=140, lose=256,
              score=190, drops=[energy(0.4)], light=AMBER, radius=30, sounds=sounds(alert="burrow")),
        enemy("akene", "Akène",
              "Une haute tige coiffée d'une aigrette : elle souffle une graine qui te suit lentement, longtemps.",
              "caster", [12, 44], 4,
              [_atk("aigrette", "Aigrette chercheuse", "projectile", 1, 190, 0.8, 0.2, 0.7, 3.2, *CLASSIC, minRange=36,
                    projectileSpeed=45, count=1, spread=0, homing=3.2, homingTime=2.6, origin=[6, -40], knockback=150,
                    **AIGRETTE)],
              reaction="keepDistance", speed=34, chase=1.0, knockback=0, detect=200, attack_range=190, lose=256,
              preferred=130, mult={"wave": 1.5}, score=200, drops=[energy(0.4)], light=PINK, radius=34),
        enemy("samarelle", "Samarelle",
              "Une samare vivante qui tournoie sous la voûte et sème un lent rideau de graines ailées.",
              "flying", [14, 12], 3,
              [_atk("pluie_samares", "Pluie de samares", "rain", 1, 130, 0.7, 0.3, 0.7, 3.4, *CLASSIC,
                    projectileSpeed=55, count=3, spread=28, lead=0.26, rainHeight=48, knockback=140, **SAMARE)],
              flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.2, knockback=0, detect=190,
              attack_range=130, lose=256, preferred=84, score=150, drops=[energy(0.3)], light=PINK, radius=26),
        enemy("phyllie", "Phyllie",
              "Un insecte-feuille aux ailes roses : il se replie en fléchette, pique, puis reste étourdi un instant.",
              "flying", [14, 10], 2,
              [_atk("pique_feuille", "Piqué-feuille", "lunge", 1, 120, 0.5, 0.5, 0.9, 2.2, *CLASSIC, minRange=30,
                    lungeSpeed=250, knockback=170)],
              flying=True, movement="fly", speed=58, chase=1.6, knockback=0, detect=170, attack_range=120, lose=256,
              score=130, drops=[energy(0.3)], light=PINK, radius=22, sounds=sounds(alert="bat_screech"), los=False),
        # Gravité négative : ses bulles montent de plus en plus vite (une cheminée au-dessus de la plante).
        enemy("lumignon", "Lumignon",
              "Une plante-urne pleine de sève lumineuse : ses bulles montent de plus en plus vite et traversent les "
              "branches.",
              "turret", [14, 24], 4,
              [_atk("bulles_de_seve", "Bulles de sève", "projectile", 1, 240, 0.75, 0.25, 0.6, 2.6, *CLASSIC,
                    projectileSpeed=24, gravity=-16, count=3, spread=22, projectileRadius=5, origin=[2, -32],
                    knockback=140, **BULLE)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=240, attack_range=240,
              lose=256, mult={"melee": 1.5}, score=170, drops=[energy(0.4), health(0.15)], light=AMBER, radius=44,
              sounds=sounds(death="slime_split"), los=False),
    ]


# ====================================================================== les ronces des racines (2.223.0)
DRUPE = dict(projectile="drupe", projectileRadius=4, hitEffect="spores", **SPIT)


def ronces():
    """Trois ronces, plus loin du Seuil que les premières créatures (le générateur les pose à partir de l'âge 1)."""
    return [
        enemy("ronceau", "Ronceau",
              "Un roncier bas qui rampe sur ses nœuds : il retient une longue canne épineuse et te fouette avec.",
              "ground", [22, 16], 5,
              [_atk("fouet_de_ronce", "Fouet de ronce", "melee", 1, 52, 0.6, 0.2, 0.6, 2.4, *CLASSIC, knockback=190)],
              speed=22, chase=1.5, knockback=0.4, detect=150, attack_range=52, lose=240, score=210,
              drops=[energy(0.4)], light=PINK, radius=30, sounds=sounds(death="thorn_wall")),
        enemy("epinette", "Épinette",
              "Un bulbe hérissé d'épines pâles : il sautille, puis plante ses épines dans le sol et les fait jaillir "
              "sous tes pieds.",
              "caster", [14, 14], 3,
              [_atk("epines_du_sol", "Épines du sol", "eruption", 1, 130, 0.8, 0.3, 0.7, 3.0, *CLASSIC, minRange=24,
                    projectileSpeed=150, gravity=205, count=1, spread=0, lead=0.2, projectileRadius=5, knockback=170,
                    **POUSSE)],
              reaction="keepDistance", speed=34, chase=1.2, knockback=0.2, detect=180, attack_range=130, lose=256,
              preferred=96, score=180, drops=[energy(0.4)], light=PINK, radius=26,
              sounds=sounds(alert="burrow")),
        enemy("murelle", "Mûrelle",
              "Une fleur de ronce qui flotte sous la voûte : elle secoue ses mûres et les fait pleuvoir sur toi.",
              "flying", [14, 14], 3,
              [_atk("grele_de_mures", "Grêle de mûres", "rain", 1, 130, 0.7, 0.3, 0.7, 3.4, *CLASSIC,
                    projectileSpeed=60, count=2, spread=22, lead=0.24, rainHeight=52, knockback=140,
                    warningEffect="eruption_warning_spore", **DRUPE)],
              flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.2, knockback=0, detect=190,
              attack_range=130, lose=256, preferred=84, score=170, drops=[energy(0.3), health(0.1)], light=PINK,
              radius=26),
    ]


# ====================================================================== les racines, troisième vague (2.225)
LIGULE = dict(projectile="ligule", gravity=0, projectileRadius=4, hitEffect="spores", **SPIT)
# 31 décembre : chaque créature des Racines a son propre tir (outremonde_projectiles_racines_tirs.py), et non plus le pollen de la campagne.
POLLEN = dict(projectile="pelote_pollen", hitEffect="spores", **SPIT)


def racines_troisieme():
    """Douze créatures de plus, qui prennent plus loin du Seuil la place de celles d'avant (le générateur les pose :
    tools/levelgen/outremonde.py, NOUVELLES)."""
    return [
        enemy("glandin", "Glandin",
              "Un gland monté sur deux pieds de racine : il sautille sur place, puis bondit droit sur toi.",
              "ground", [12, 12], 3,
              [_atk("saut_de_gland", "Saut de gland", "leap", 1, 110, 0.6, 0.6, 0.6, 3.2, *CLASSIC, minRange=30,
                    lead=0.5, leapTime=0.7, knockback=180)],
              movement="hop", hop=200, speed=40, chase=1.3, knockback=0.3, detect=170, attack_range=110, lose=250,
              score=170, drops=[energy(0.4)], light=AMBER, radius=26),
        enemy("strobile", "Strobile",
              "Un cône de pin roulé serré : il roule au sol, s'arrête et lance ses écailles en éventail.",
              "ground", [14, 16], 4,
              [_atk("ecailles_en_eventail", "Écailles en éventail", "spread", 1, 150, 0.7, 0.2, 0.7, 3.0, *CLASSIC,
                    minRange=24, projectileSpeed=120, count=3, spread=24, knockback=150, **LIGULE)],
              speed=46, chase=1.4, knockback=0.4, detect=180, attack_range=150, lose=256, score=190,
              drops=[energy(0.4)], light=AMBER, radius=26, sounds=sounds(death="thorn_wall")),
        enemy("crosselle", "Crosselle",
              "Une jeune fougère sur sa souche : elle garde sa place et déroule sa crosse comme un fouet, à bout de bras.",
              "heavy", [16, 28], 5,
              [_atk("crosse_depliee", "Crosse dépliée", "melee", 1, 72, 0.7, 0.25, 0.7, 2.8, *CLASSIC, knockback=260)],
              movement="guard", speed=20, chase=1.0, knockback=0.6, detect=150, attack_range=72, lose=220, score=220,
              drops=[energy(0.5), health(0.1)], light=GREEN, radius=30),
        enemy("chardonne", "Chardonne",
              "Un chardon qui marche sur ses racines : il garde ses distances et tire une épine droite et rapide.",
              "caster", [14, 30], 4,
              [_atk("epine_de_chardon", "Épine de chardon", "projectile", 1, 190, 0.6, 0.2, 0.6, 2.6, *CLASSIC,
                    minRange=24, projectileSpeed=170, count=1, spread=0, origin=[0, -24], knockback=150, **AIGRETTE)],
              reaction="keepDistance", speed=30, chase=1.1, knockback=0.3, detect=200, attack_range=190, lose=270,
              preferred=110, score=200, drops=[energy(0.4)], light=PINK, radius=28),
        enemy("morillon", "Morillon",
              "Une morille sur son pied pâle : elle garde sa place et souffle ses spores en trois arcs.",
              "caster", [16, 22], 4,
              [_atk("spores_du_morillon", "Spores du morillon", "arc", 1, 170, 0.8, 0.3, 0.7, 3.2, *CLASSIC,
                    minRange=24, projectileSpeed=150, count=3, spread=20, gravity=380, projectileRadius=5,
                    origin=[0, -20], knockback=140, **dict(POLLEN, projectile="spore_morille"))],
              movement="guard", reaction="keepDistance", speed=0, chase=1.0, knockback=0.4, detect=190,
              attack_range=170, lose=250, preferred=100, score=190, drops=[energy(0.4)], light=PINK, radius=28),
        enemy("tracante", "Traçante",
              "Une couronne de racines nouées autour d'un cœur d'ambre : elle s'enfonce, et une racine sort sous tes "
              "pieds et te suit au sol.",
              "heavy", [20, 16], 5,
              [_atk("racine_tracante", "Racine traçante", "tracker", 1, 220, 0.8, 0.2, 0.6, 4.0, *CLASSIC,
                    projectile="root_spike", projectileSpeed=90, duration=2.2, radius=12, height=36,
                    hitEffect="eruption_spore", knockback=200)],
              movement="guard", speed=0, chase=1.0, knockback=0.7, detect=220, attack_range=220, lose=280, score=230,
              drops=[energy(0.5), health(0.1)], light=AMBER, radius=30, sounds=sounds(alert="burrow")),
        enemy("vesseloup", "Vesseloup",
              "Une vesse-de-loup posée sur la mousse : elle ne bouge jamais, mais s'écrase et souffle un anneau de "
              "spores tout autour d'elle, avec une seule ouverture.",
              "turret", [18, 16], 6,
              [_atk("bouffee_de_spores", "Bouffée de spores", "ring", 1, 110, 0.95, 1.15, 0.9, 4.0, *CLASSIC,
                    projectileSpeed=90, radius=110, spread=88, knockback=160, projectile="spore_vesse")],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1.0, detect=150,
              attack_range=110, lose=220, score=210, drops=[energy(0.5)], light=PINK, radius=28),
        enemy("rossolis", "Rossolis",
              "Un rossolis aux feuilles frangées de perles de glu : il inspire et t'attire, puis referme ses feuilles "
              "sur qui s'approche.",
              "turret", [16, 24], 5,
              [_atk("glu_du_rossolis", "Glu du rossolis", "vortex", 1, 150, 0.9, 0.2, 0.9, 6.0, *CLASSIC,
                    pull=70, duration=1.8, knockback=200),
               _atk("feuilles_collantes", "Feuilles collantes", "melee", 1, 40, 0.5, 0.2, 0.6, 2.0, *CLASSIC,
                    knockback=230)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1.0, detect=170,
              attack_range=150, lose=230, score=230, drops=[energy(0.5), health(0.1)], light=GREEN, radius=30),
        enemy("lucelle", "Lucelle",
              "Une luciole des racines profondes : elle plane, vise, puis crache un grain de pollen lumineux.",
              "flying", [12, 10], 2,
              [_atk("grain_de_lueur", "Grain de lueur", "projectile", 1, 170, 0.6, 0.2, 0.6, 2.6, *CLASSIC,
                    minRange=24, projectileSpeed=130, count=1, spread=0, projectileRadius=4, knockback=120, **dict(POLLEN, projectile="lueur_lucelle"))],
              flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.3, knockback=0, detect=200,
              attack_range=170, lose=260, preferred=96, score=160, drops=[energy(0.3)], light=AMBER, radius=34),
        enemy("cetoine", "Cétoine",
              "Une cétoine à la carapace verte et luisante : elle plane, puis fonce tête la première sur toi.",
              "flying", [16, 12], 4,
              [_atk("coup_de_cetoine", "Coup de cétoine", "lunge", 1, 120, 0.6, 0.35, 0.7, 3.0, *CLASSIC,
                    lungeSpeed=260, minRange=0, knockback=220)],
              flying=True, movement="fly", speed=48, chase=1.4, knockback=0.2, detect=190, attack_range=120, lose=250,
              score=190, drops=[energy(0.4)], light=GREEN, radius=26),
        enemy("eventaille", "Éventaille",
              "Une feuille dorée en éventail qui dérive sous la voûte : elle bat fort et te repousse.",
              "flying", [18, 12], 3,
              [_atk("coup_d_eventail", "Coup d'éventail", "gust", 1, 160, 0.9, 2.0, 0.9, 4.4, *CLASSIC, pull=90,
                    duration=2.0, burstInterval=0.7, count=1, spread=8, projectileSpeed=60, knockback=140,
                    projectile="aigrette")],
              flying=True, movement="fly", reaction="keepDistance", speed=40, chase=1.0, knockback=0, detect=200,
              attack_range=160, lose=250, preferred=100, score=190, drops=[energy(0.4)], light=AMBER, radius=30),
        enemy("pollinelle", "Pollinelle",
              "Une boule de duvet doré qui flotte sur quatre pétales : elle lève une couronne de pollen qui tourne "
              "autour d'elle.",
              "flying", [14, 14], 3,
              [_atk("couronne_de_pollen", "Couronne de pollen", "orbit", 1, 80, 0.8, 3.0, 0.9, 3.6, *CLASSIC, count=3,
                    spread=115, radius=48, duration=3.0, projectileRadius=5, knockback=150, projectile="grain_pollinelle")],
              flying=True, movement="fly", speed=46, chase=1.2, knockback=0, detect=190, attack_range=80, lose=250,
              score=180, drops=[energy(0.3), health(0.1)], light=PINK, radius=30),
    ]


def racines_quatrieme():
    """2.227 : dix créatures de plus, chacune avec une règle que les Racines n'avaient pas encore (un tir qui éclate, un
    coup qui ralentit, un piqué, un tir qui suit, un jet, une glu qui colle, un tir qui ondule, une bogue qui rebondit, une
    garde de face, une bête qui devient intangible). Le générateur les pose comme la troisième vague (NOUVELLES)."""
    phase = {"cycleSeconds": 5.0, "phaseSeconds": 1.5, "telegraph": 0.5}
    brumille = enemy("brumille", "Brumille",
                     "Une brume de spores roses qui flotte en boule : par moments elle devient intangible, et lance ses "
                     "spores en spirale autour d'elle.",
                     "flying", [14, 14], 3,
                     [_atk("spirale_de_spores", "Spirale de spores", "spiral", 1, 120, 0.8, 0.2, 0.6, 4.6, *CLASSIC,
                           projectile="spore_brumille", projectileSpeed=80, arms=3, spread=14, burstInterval=0.3, duration=1.5,
                           projectileRadius=4, knockback=130)],
                     flying=True, movement="fly", speed=34, chase=1.2, knockback=0, detect=180, attack_range=120,
                     lose=240, score=200, drops=[energy(0.4)], light=PINK, radius=30)
    brumille["phase"] = phase
    ecussonne = enemy("ecussonne", "Écussonne",
                      "Une punaise à l'écusson vert : sa carapace arrête tous les coups venus de face. Passe derrière "
                      "elle ou saute par-dessus.",
                      "ground", [16, 10], 4,
                      [_atk("coup_d_ecusson", "Coup d'écusson", "lunge", 1, 90, 0.6, 0.35, 0.7, 3.0, *CLASSIC,
                            lungeSpeed=220, minRange=0, knockback=220)],
                      speed=36, chase=1.3, knockback=0.6, detect=170, attack_range=90, lose=250, score=230,
                      drops=[energy(0.5), health(0.1)], light=AMBER, radius=26)
    ecussonne["frontShield"] = {"angle": 110, "turnSpeed": 1.6}
    return [
        enemy("gousset", "Gousset",
              "Une cosse de pois sur trois pattes de racine : elle lance une gousse qui éclate en trois pois là où elle "
              "tombe.",
              "ground", [16, 12], 3,
              [_atk("gousse_eclatee", "Gousse éclatée", "arc", 1, 170, 0.7, 0.2, 0.7, 3.2, *CLASSIC, minRange=24,
                    projectileSpeed=150, count=1, spread=0, gravity=380, origin=[0, -10], split=3, splitSpread=40, splitSpeed=110, splitProjectile="drupe", knockback=140, **DRUPE)],
              speed=40, chase=1.3, knockback=0.3, detect=180, attack_range=170, lose=256, score=180,
              drops=[energy(0.4)], light=GREEN, radius=26),
        enemy("ortille", "Ortille",
              "Une touffe d'ortie qui marche sur ses racines : sa piqûre brûle et te ralentit un moment.",
              "ground", [12, 16], 3,
              [_atk("piqure_d_ortie", "Piqûre d'ortie", "melee", 1, 40, 0.5, 0.25, 0.6, 2.4, *CLASSIC, slow=0.55,
                    slowDuration=1.5, knockback=150)],
              speed=44, chase=1.4, knockback=0.3, detect=160, attack_range=40, lose=240, score=170,
              drops=[energy(0.4)], light=GREEN, radius=24),
        enemy("libelline", "Libelline",
              "Une libellule des racines aux ailes de verre : elle trace une ligne vers toi puis pique le long de "
              "cette ligne et remonte.",
              "flying", [18, 8], 3,
              [_atk("pique_de_libelline", "Piqué de libelline", "dive", 1, 110, 0.8, 0.2, 0.5, 3.2, *CLASSIC,
                    lungeSpeed=360, count=1, radius=60, lead=0, knockback=180)],
              flying=True, movement="fly", speed=60, chase=1.4, knockback=0, detect=210, attack_range=110, lose=270,
              score=190, drops=[energy(0.4)], light=GREEN, radius=28),
        enemy("bourdonne", "Bourdonne",
              "Un bourdon tout rond poudré de pollen : il te tourne autour et lance une pelote de pollen qui te suit.",
              "flying", [14, 12], 4,
              [_atk("pelote_de_pollen", "Pelote de pollen", "projectile", 1, 170, 0.7, 0.2, 0.6, 3.0, *CLASSIC,
                    minRange=24, projectileSpeed=95, count=1, spread=0, homing=1.6, projectileRadius=5,
                    knockback=130, **dict(POLLEN, projectile="pelote_pollen"))],
              flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.2, knockback=0.1, detect=200,
              attack_range=170, lose=260, preferred=100, score=200, drops=[energy(0.4), health(0.1)], light=AMBER,
              radius=30),
        enemy("resinelle", "Résinelle",
              "Un nœud de pin collé au sol : il ne bouge jamais, mais crache un jet de résine brûlante droit devant lui.",
              "turret", [14, 14], 6,
              [_atk("jet_de_resine", "Jet de résine", "laser", 1, 80, 0.7, 0.5, 0.8, 2.8, *CLASSIC, laserLength=80,
                    sweepDegrees=0, origin=[8, -8], beamWidth=8, color="#e08a2c", knockback=170)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1.0, detect=150,
              attack_range=80, lose=220, score=220, drops=[energy(0.5)], light=AMBER, radius=28,
              sounds=sounds(alert="burrow")),
        enemy("lierrette", "Lierrette",
              "Un brin de lierre aux baies sombres : il garde sa place et lance des baies de glu qui collent aux murs "
              "un moment avant de tomber.",
              "caster", [12, 22], 4,
              [_atk("baie_de_glu", "Baie de glu", "projectile", 1, 180, 0.7, 0.2, 0.7, 3.0, *CLASSIC, minRange=24,
                    projectileSpeed=140, count=1, spread=0, sticky=2.5, origin=[0, -18], knockback=140, **BULLE)],
              movement="guard", reaction="keepDistance", speed=0, chase=1.0, knockback=0.4, detect=190,
              attack_range=180, lose=260, preferred=110, score=200, drops=[energy(0.4)], light=PINK, radius=28),
        enemy("meandrine", "Méandrine",
              "Une crosse de fougère roulée qui dérive sous la voûte : ses graines ondulent en vol, de haut en bas.",
              "flying", [14, 10], 3,
              [_atk("graine_ondoyante", "Graine ondoyante", "projectile", 1, 190, 0.7, 0.2, 0.6, 2.8, *CLASSIC,
                    minRange=24, projectileSpeed=110, count=1, spread=0, wave=14, waveFrequency=1.6,
                    knockback=130, **AIGRETTE)],
              flying=True, movement="fly", reaction="keepDistance", speed=40, chase=1.1, knockback=0, detect=210,
              attack_range=190, lose=260, preferred=110, score=180, drops=[energy(0.4)], light=GREEN, radius=30),
        enemy("bardane", "Bardane",
              "Une tête de bardane hérissée de crochets, sur ses deux grandes feuilles : elle lance ses capitules, qui "
              "rebondissent au sol.",
              "ground", [14, 14], 4,
              [_atk("capitule_rebondissant", "Capitule rebondissant", "arc", 1, 170, 0.7, 0.2, 0.7, 3.2, *CLASSIC,
                    minRange=24, projectileSpeed=150, count=1, spread=0, gravity=420, bounces=3, bounceSpeed=0.8, bounceDamping=0.35, origin=[0, -12], knockback=150, **DRUPE)],
              speed=38, chase=1.3, knockback=0.4, detect=180, attack_range=170, lose=256, score=200,
              drops=[energy(0.4)], light=PINK, radius=26, sounds=sounds(death="thorn_wall")),
        ecussonne,
        brumille,
    ]



def racines_cinquieme():
    """2.231 : dix créatures de plus (cinquante aux Racines), chacune avec une règle du moteur que les Racines n'avaient
    pas encore : une mèche (fuse), une mimique (disguise), le rebond (movement bounce), la division (deathSpawn), une aura
    qui attire (pullAura), la rage au seuil (enrage), l'œuf (egg), le vol d'un pouvoir (stealPower), la téléportation
    et l'alerte des voisines (powers). Le générateur les pose comme la quatrième vague (NOUVELLES)."""
    impatiente = enemy("impatiente", "Impatiente",
                       "Une cosse d'impatiente sur deux radicelles : dès qu'elle te voit, elle s'allume et éclate trois "
                       "secondes plus tard. Frappe-la avant : abattue, elle n'éclate pas.",
                       "ground", [12, 14], 2,
                       [_atk("coup_de_cosse", "Coup de cosse", "melee", 1, 26, 0.5, 0.2, 0.5, 2.2, *CLASSIC,
                             knockback=150)],
                       speed=50, chase=1.6, knockback=0.2, detect=170, attack_range=26, lose=250, score=170,
                       drops=[energy(0.4)], light=PINK, radius=24)
    impatiente["fuse"] = {"seconds": 3, "trigger": "sight", "radius": 44, "damage": 1, "knockback": 260,
                          "chain": True, "defuseByKill": True}
    belladone = enemy("belladone", "Belladone",
                      "Une baie noire posée sur deux feuilles, toute pareille à une orbe de vie : approche, et elle "
                      "se dresse pour mordre.",
                      "ground", [12, 12], 3,
                      [_atk("morsure_de_belladone", "Morsure de belladone", "lunge", 1, 64, 0.45, 0.3, 0.6, 2.6,
                            *CLASSIC, lungeSpeed=240, minRange=0, knockback=180)],
                      speed=42, chase=1.4, knockback=0.3, detect=170, attack_range=64, lose=250, score=190,
                      drops=[energy(0.4), health(0.2)], light=PINK, radius=22)
    belladone["disguise"] = {"as": "health_orb", "revealRange": 44, "anim": "reveal"}
    virevolte = enemy("virevolte", "Virevolte",
                      "Une boule d'herbes sèches que les courants d'air font rouler : elle rebondit partout, de plus "
                      "en plus vite. Tombe sur sa tête, elle te relance vers le haut.",
                      "fast", [14, 14], 3,
                      [_atk("epines_tournoyantes", "Épines tournoyantes", "melee", 1, 24, 0.35, 0.2, 0.4, 2.0,
                            *CLASSIC, knockback=170)],
                      movement="bounce", reaction="none", speed=80, chase=1.0, knockback=0.2, detect=160,
                      attack_range=24, lose=240, score=190, drops=[energy(0.4)], light=AMBER, radius=24)
    virevolte["bounce"] = {"angle": 50, "gain": 6, "maxSpeed": 150, "bouncyTop": True, "boost": 420}
    bulbille = enemy("bulbille", "Bulbille",
                     "Un bulbe ventru couvert de petits bulbes : il te les lance, et à sa mort deux Radicelles "
                     "sortent de terre à sa place.",
                     "ground", [16, 14], 4,
                     [_atk("bulbille_lancee", "Bulbille lancée", "arc", 1, 160, 0.7, 0.2, 0.7, 3.0, *CLASSIC,
                           minRange=24, projectileSpeed=140, count=1, spread=0, gravity=400, origin=[0, -10],
                           knockback=140, **DRUPE)],
                     speed=30, chase=1.2, knockback=0.5, detect=180, attack_range=160, lose=250, score=210,
                     drops=[energy(0.5)], light=AMBER, radius=26)
    bulbille["deathSpawn"] = {"id": "radicelle", "count": 2}
    nepenthe = enemy("nepenthe", "Népenthe",
                     "Une urne de népenthe sur sa tige : elle t'aspire doucement vers sa bouche, qui brûle. Cours "
                     "pour lui échapper.",
                     "turret", [14, 22], 5,
                     [_atk("levre_gluante", "Lèvre gluante", "melee", 1, 30, 0.5, 0.25, 0.6, 2.4, *CLASSIC,
                           knockback=160)],
                     movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1.0, detect=150,
                     attack_range=30, lose=220, score=220, drops=[energy(0.5)], light=GREEN, radius=30)
    nepenthe["pullAura"] = {"radius": 110, "strength": 50, "coreRadius": 14, "coreDamage": 1}
    guepine = enemy("guepine", "Guêpine",
                    "Une guêpe des racines au dard d'ambre : blessée de moitié, elle entre en rage, plus vive et "
                    "plus souvent sur toi.",
                    "flying", [14, 10], 3,
                    [_atk("dard_de_guepine", "Dard de guêpine", "dive", 1, 100, 0.7, 0.2, 0.5, 3.0, *CLASSIC,
                          lungeSpeed=320, count=1, radius=50, lead=0, knockback=170)],
                    flying=True, movement="fly", speed=56, chase=1.4, knockback=0, detect=210, attack_range=100,
                    lose=270, score=210, drops=[energy(0.4)], light=AMBER, radius=26)
    guepine["enrage"] = {"hpRatio": 0.5, "speedMultiplier": 1.6, "cooldownMultiplier": 0.5, "damageMultiplier": 1.0,
                         "tint": "#ff9080", "anim": "rage"}
    noyelle = enemy("noyelle", "Noyelle",
                    "Un fruit tombé qui roule vers toi : abattu, il laisse son noyau. Brise-le vite, sinon il germe "
                    "en une Noyelle furieuse.",
                    "ground", [12, 12], 3,
                    [_atk("coup_de_noyau", "Coup de noyau", "lunge", 1, 70, 0.5, 0.3, 0.6, 2.8, *CLASSIC,
                          lungeSpeed=220, minRange=0, knockback=180)],
                    speed=40, chase=1.4, knockback=0.3, detect=170, attack_range=70, lose=250, score=200,
                    drops=[energy(0.4)], light=AMBER, radius=22)
    noyelle["egg"] = {"hatchSeconds": 5, "hp": 2, "anim": "egg", "size": [10, 10],
                      "rage": {"hp": 4, "speedMultiplier": 1.4, "cooldownMultiplier": 0.6, "scaleMultiplier": 1.15,
                               "light": {"color": AMBER, "radius": 34}, "score": 260, "anim": "rage"}}
    cuscute = enemy("cuscute", "Cuscute",
                    "Une liane orange sans racines qui vit des autres : son fouet te prend un pouvoir quelques "
                    "secondes. Abats-la, il te revient aussitôt.",
                    "ground", [16, 10], 3,
                    [_atk("fouet_de_cuscute", "Fouet de cuscute", "melee", 1, 44, 0.55, 0.25, 0.6, 2.8, *CLASSIC,
                          knockback=140)],
                    speed=38, chase=1.3, knockback=0.3, detect=170, attack_range=44, lose=250, score=210,
                    drops=[energy(0.5)], light=AMBER, radius=24)
    cuscute["stealPower"] = {"seconds": 6}
    drageonne = enemy("drageonne", "Drageonne",
                      "Un rejet de racine qui file sous la terre : il disparaît et ressort ailleurs, tout près de toi.",
                      "ground", [12, 16], 3,
                      [_atk("coup_de_rejet", "Coup de rejet", "melee", 1, 30, 0.5, 0.25, 0.6, 2.4, *CLASSIC,
                            knockback=170)],
                      speed=36, chase=1.3, knockback=0.4, detect=180, attack_range=30, lose=260, score=200,
                      drops=[energy(0.4)], light=GREEN, radius=24)
    drageonne["powers"]["teleport"] = {"enabled": True, "cooldown": 3.5, "range": 110}
    grillonne = enemy("grillonne", "Grillonne",
                      "Un grillon des racines qui stridule dès qu'il te voit : toutes les créatures d'alentour "
                      "accourent.",
                      "ground", [16, 10], 3,
                      [_atk("coup_de_patte", "Coup de patte", "lunge", 1, 80, 0.5, 0.3, 0.6, 2.8, *CLASSIC,
                            lungeSpeed=260, minRange=0, knockback=190)],
                      speed=46, chase=1.4, knockback=0.3, detect=200, attack_range=80, lose=260, score=190,
                      drops=[energy(0.4)], light=GREEN, radius=24)
    grillonne["powers"]["reinforcements"] = {"enabled": True, "radius": 240}
    return [impatiente, belladone, virevolte, bulbille, nepenthe, guepine, noyelle, cuscute, drageonne, grillonne]


# ====================================================================== les racines, seconde vague (2.201.0)
def racines_roles():
    """La seconde vague « à rôle » des Racines : ses fiches sont dans
    tools/assetgen/characters/atelier_outremonde/racines_roles/fiches/ (ligne « DÉFINITION »), reprises telles quelles.
    Un fichier cité (summonId, totem.id) vient avant celui qui le cite. Le Baliveau est dans sa forme de repli : pas de
    packLeader (la fuite de la meute demande une règle du moteur, _monde.md G.1), et radicelle et bogue n'ont pas de
    packId. Ombelle, couvain d'ombre et Épervière ne sont pas livrés : aucune salle ne les pose encore."""
    return [{"format": "cosmic.enemy", **d} for d in [  # the format first, as enemy() writes it
        {'id': 'couvain',
         'name': 'Couvain',
         'description': "Un éventail de bois creusé d'alvéoles : tant qu'il tient au sol, il relâche des Phyllies.",
         'family': 'turret',
         'animation': 'animations/couvain.json',
         'size': [30, 30],
         'hp': 12,
         'contactDamage': 0,
         'speed': 0,
         'chaseSpeedMultiplier': 1.0,
         'knockbackResist': 1,
         'detectionRange': 320,
         'attackRange': 320,
         'loseRange': 340,
         'needsLineOfSight': True,
         'movement': 'stationary',
         'reaction': 'none',
         'hopVelocity': 0,
         'attacks': [{'id': 'envol_de_nymphes',
                      'name': 'Envol de nymphes',
                      'type': 'summon',
                      'damage': 0,
                      'range': 320,
                      'telegraph': 1.0,
                      'active': 0.4,
                      'recover': 0.7,
                      'cooldown': 4.5,
                      'telegraphAnim': 'telegraph',
                      'attackAnim': 'summon',
                      'summonId': 'phyllie',
                      'summonCount': 2,
                      'maxSummoned': 3}],
         'damageMultipliers': {'wave': 0.5},
         'rewards': {'score': 300, 'drops': [{'type': 'energy_orb', 'chance': 0.8}, {'type': 'health_orb', 'chance': 0.4}]},
         'light': {'color': '#ffc24a', 'radius': 48},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/shell_shatter.wav', 'alert': 'sounds/enemy_alert.wav'}},
        {'id': 'tuteur',
         'name': 'Tuteur',
         'description': 'Trois perches liées, une goutte de sève verte dessous. Il ne bouge pas, ne frappe pas : il tient '
                        'celles qui se battent.',
         'family': 'turret',
         'animation': 'animations/tuteur.json',
         'size': [20, 46],
         'hp': 6,
         'contactDamage': 0,
         'speed': 0,
         'chaseSpeedMultiplier': 1.0,
         'knockbackResist': 1,
         'detectionRange': 16,
         'attackRange': 0,
         'loseRange': 32,
         'needsLineOfSight': True,
         'movement': 'stationary',
         'reaction': 'none',
         'hopVelocity': 0,
         'rewards': {'score': 220, 'drops': [{'type': 'energy_orb', 'chance': 0.6}, {'type': 'health_orb', 'chance': 0.2}]},
         'light': {'color': '#7cf0a8', 'radius': 56},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/shell_shatter.wav', 'alert': 'sounds/story_stone.wav'}},
        {'id': 'volubile',
         'name': 'Volubile',
         'description': 'Une liane nouée sur elle-même, deux cornets roses au bout. Rien ne la blesse tant que son tuteur la '
                        'tient par un fil.',
         'family': 'caster',
         'animation': 'animations/volubile.json',
         'size': [18, 18],
         'hp': 3,
         'contactDamage': 1,
         'speed': 24,
         'chaseSpeedMultiplier': 1.0,
         'knockbackResist': 0.2,
         'detectionRange': 180,
         'attackRange': 150,
         'loseRange': 240,
         'needsLineOfSight': True,
         'movement': 'guard',
         'reaction': 'keepDistance',
         'preferredDistance': 90,
         'hopVelocity': 0,
         'attacks': [{'id': 'volute',
                      'name': 'Volute',
                      'type': 'spread',
                      'damage': 1,
                      'range': 150,
                      'telegraph': 0.75,
                      'active': 0.2,
                      'recover': 0.7,
                      'cooldown': 2.8,
                      'telegraphAnim': 'telegraph',
                      'attackAnim': 'attack',
                      'minRange': 24,
                      'projectile': 'volute',
                      'projectileSpeed': 56,
                      'gravity': 0,
                      'count': 1,
                      'spread': 0,
                      'origin': [20, -20],
                      'projectileRadius': 4,
                      'knockback': 140,
                      'hitEffect': 'spores',
                      'sound': 'sounds/spore_spit.wav'}],
         'rewards': {'score': 180, 'drops': [{'type': 'energy_orb', 'chance': 0.4}]},
         'light': {'color': '#ff7cc0', 'radius': 28},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/enemy_death.wav', 'alert': 'sounds/enemy_alert.wav'},
         'totem': {'id': 'tuteur', 'offset': [-64, 0], 'stun': 3.0, 'beamColor': '#7cf0a8'}},
        {'id': 'baliveau',
         'name': 'Baliveau',
         'description': 'Un jeune fût qui porte trois fanions de feuilles : il tire par-dessus celles qui avancent devant '
                        'lui.',
         'family': 'caster',
         'animation': 'animations/baliveau.json',
         'size': [14, 40],
         'hp': 5,
         'contactDamage': 1,
         'speed': 30,
         'chaseSpeedMultiplier': 1.0,
         'knockbackResist': 0.3,
         'detectionRange': 300,
         'attackRange': 110,
         'loseRange': 320,
         'needsLineOfSight': True,
         'movement': 'guard',
         'reaction': 'keepDistance',
         'preferredDistance': 84,
         'hopVelocity': 0,
         'attacks': [{'id': 'jet_de_drupe',
                      'name': 'Jet de drupe',
                      'type': 'arc',
                      'damage': 1,
                      'range': 110,
                      'telegraph': 0.7,
                      'active': 0.2,
                      'recover': 0.8,
                      'cooldown': 3.0,
                      'telegraphAnim': 'telegraph',
                      'attackAnim': 'attack',
                      'minRange': 48,
                      'projectileSpeed': 120,
                      'gravity': 500,
                      'origin': [17, -22],
                      'knockback': 140,
                      'projectile': 'drupe',
                      'projectileRadius': 4,
                      'hitEffect': 'spores',
                      'sound': 'sounds/spore_spit.wav'}],
         'damageMultipliers': {'wave': 0.5},
         'rewards': {'score': 260, 'drops': [{'type': 'energy_orb', 'chance': 0.6}, {'type': 'health_orb', 'chance': 0.3}]},
         'light': {'color': '#ffc24a', 'radius': 40},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/thorn_wall.wav', 'alert': 'sounds/enemy_alert.wav'}},
        {'id': 'greffon',
         'name': 'Greffon',
         'description': 'Une branche greffée sur une autre. Ils vont par deux, liés par un fil de sève : celui qui reste '
                        'relève celui qui tombe.',
         'family': 'ground',
         'animation': 'animations/greffon.json',
         'size': [14, 26],
         'hp': 3,
         'contactDamage': 1,
         'speed': 30,
         'knockbackResist': 0.1,
         'detectionRange': 150,
         'attackRange': 60,
         'loseRange': 240,
         'needsLineOfSight': True,
         'movement': 'patrol',
         'reaction': 'chase',
         'hopVelocity': 0,
         'attacks': [{'id': 'bond_greffe',
                      'name': 'Bond greffé',
                      'type': 'lunge',
                      'damage': 1,
                      'range': 60,
                      'telegraph': 0.55,
                      'active': 0.4,
                      'recover': 0.8,
                      'cooldown': 2.4,
                      'telegraphAnim': 'telegraph',
                      'attackAnim': 'attack',
                      'lungeSpeed': 170,
                      'knockback': 160}],
         'rewards': {'score': 140, 'drops': [{'type': 'energy_orb', 'chance': 0.3}, {'type': 'health_orb', 'chance': 0.1}]},
         'light': {'color': '#ffc24a', 'radius': 26},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/enemy_death.wav', 'alert': 'sounds/enemy_alert.wav'},
         'link': {'reviveSeconds': 5, 'beamDamage': 0, 'beamColor': '#ffc24a', 'range': 240}},
        {'id': 'cupule',
         'name': 'Cupule',
         'description': "Une coupe d'écorce sur un ressort de vrille, un noyau brillant dedans. Elle ne se bat pas : elle "
                        'bondit loin de toi.',
         'family': 'fast',
         'animation': 'animations/cupule.json',
         'size': [12, 20],
         'hp': 3,
         'contactDamage': 0,
         'speed': 88,
         'knockbackResist': 0,
         'detectionRange': 150,
         'attackRange': 0,
         'loseRange': 200,
         'needsLineOfSight': True,
         'movement': 'hop',
         'reaction': 'none',
         'fleeHealthRatio': 1.0,
         'hopVelocity': 250,
         'damageMultipliers': {'projectile': 0, 'wave': 0, 'explosion': 0, 'charge_shot': 0.5, 'impulse': 0},
         'rewards': {'score': 400, 'drops': [{'type': 'energy_orb', 'chance': 1.0}, {'type': 'health_orb', 'chance': 0.5}]},
         'light': {'color': '#ffc24a', 'radius': 40},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/shell_shatter.wav', 'alert': 'sounds/enemy_alert.wav'},
         'fleeMaxDistance': 300},
        {'id': 'aubier',
         'name': 'Aubier',
         'description': "Trois bardeaux d'écorce devant, le bois tendre derrière. Il te fait toujours face, sauf quand il "
                        'frappe.',
         'family': 'heavy',
         'animation': 'animations/aubier.json',
         'size': [20, 30],
         'hp': 4,
         'contactDamage': 1,
         'speed': 26,
         'chaseSpeedMultiplier': 1.3,
         'knockbackResist': 0.9,
         'detectionRange': 140,
         'attackRange': 40,
         'loseRange': 240,
         'needsLineOfSight': True,
         'movement': 'guard',
         'reaction': 'chase',
         'hopVelocity': 0,
         'attacks': [{'id': 'coup_de_bardeau',
                      'name': 'Coup de bardeau',
                      'type': 'melee',
                      'damage': 1,
                      'range': 40,
                      'telegraph': 0.8,
                      'active': 0.25,
                      'recover': 1.1,
                      'cooldown': 2.4,
                      'telegraphAnim': 'telegraph',
                      'attackAnim': 'attack',
                      'knockback': 200}],
         'damageMultipliers': {'projectile': 0, 'wave': 0, 'explosion': 0},
         'rewards': {'score': 340, 'drops': [{'type': 'energy_orb', 'chance': 0.6}, {'type': 'health_orb', 'chance': 0.4}]},
         'light': {'color': '#ffc24a', 'radius': 30},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/thorn_wall.wav', 'alert': 'sounds/enemy_alert.wav'},
         'armorPlates': {'plates': 3, 'plateHp': 3, 'weakBack': True}},
        {'id': 'ecorce',
         'name': "L'Écorcé",
         # 2.227 : plus de plaques ni d'immunité aux tirs ; la carapace des leviers suffit (« même à nu, rien ne le touchait »).
         'description': 'Un grand fût sans écorce, qui pousse la sienne devant lui comme une porte. Un levier tiré '
                        'l\'ouvre : alors tout le blesse, les coups de près plus encore.',
         'family': 'miniboss',
         'animation': 'animations/ecorce.json',
         'size': [56, 60],
         'hp': 30,
         'contactDamage': 1,
         'speed': 44,
         'chaseSpeedMultiplier': 1.2,
         'knockbackResist': 1,
         'detectionRange': 360,
         'attackRange': 110,
         'loseRange': 2000,
         'needsLineOfSight': False,
         'movement': 'guard',
         'reaction': 'chase',
         'preferredDistance': 150,
         'hopVelocity': 0,
         'attacks': [{'id': 'belier_d_ecorce',
                      'name': "Bélier d'écorce",
                      'type': 'charge',
                      'damage': 2,
                      'range': 420,
                      'telegraph': 0.85,
                      'active': 0.7,
                      'recover': 1.6,
                      'cooldown': 3.6,
                      'telegraphAnim': 'telegraph_belier',
                      'attackAnim': 'belier',
                      'minRange': 90,
                      'lungeSpeed': 190,
                      'knockback': 240},
                     {'id': 'porte_claquee',
                      'name': 'Porte claquée',
                      'type': 'slam',
                      'damage': 1,
                      'range': 300,
                      'telegraph': 0.9,
                      'active': 0.3,
                      'recover': 1.2,
                      'cooldown': 2.8,
                      'telegraphAnim': 'telegraph_claque',
                      'attackAnim': 'claque',
                      'projectileSpeed': 170,
                      'knockback': 200},
                     {'id': 'bourriche_de_drupes',
                      'name': 'Bourriche de drupes',
                      'type': 'arc',
                      'damage': 1,
                      'range': 640,
                      'telegraph': 0.8,
                      'active': 0.25,
                      'recover': 0.8,
                      'cooldown': 3.0,
                      'telegraphAnim': 'telegraph_bourriche',
                      'attackAnim': 'bourriche',
                      'minRange': 0,
                      'projectileSpeed': 150,
                      'gravity': 500,
                      'count': 3,
                      'spread': 40,
                      'lead': 0.5,
                      'origin': [20, -66],
                      'knockback': 150,
                      'projectile': 'drupe',
                      'projectileRadius': 4,
                      'hitEffect': 'spores',
                      'sound': 'sounds/spore_spit.wav'},
                     {'id': 'racines_debout',
                      'name': 'Racines debout',
                      'type': 'eruption',
                      'damage': 1,
                      'range': 640,
                      'telegraph': 0.95,
                      'active': 0.3,
                      'recover': 1.0,
                      'cooldown': 4.6,
                      'telegraphAnim': 'telegraph_racines',
                      'attackAnim': 'racines',
                      'minRange': 40,
                      'projectileSpeed': 300,
                      'gravity': 700,
                      'count': 5,
                      'spread': 60,
                      'lead': 0.6,
                      'projectileRadius': 6,
                      'knockback': 180,
                      'projectile': 'pousse',
                      'warningEffect': 'eruption_warning_spore',
                      'eruptionEffect': 'crumble_debris',
                      'hitEffect': 'slam_dust'}],
         'damageMultipliers': {'melee': 1.5},
         'rewards': {'score': 2500, 'drops': [{'type': 'energy_orb', 'chance': 1.0}, {'type': 'health_orb', 'chance': 1.0}]},
         'light': {'color': '#ffc24a', 'radius': 90},
         'sounds': {'hurt': 'sounds/enemy_hurt.wav', 'death': 'sounds/boss_roar.wav', 'alert': 'sounds/boss_roar.wav'},
         'boss': {'title': "L'ÉCORCÉ, PORTE DE BOIS MORT",
                  'barColor': '#ffc24a',
                  'enrageTime': 70,
                  'phases': [{'name': 'Porte close',
                              'hpThreshold': 1.0,
                              'attacks': ['belier_d_ecorce', 'porte_claquee', 'bourriche_de_drupes'],
                              'speedMultiplier': 1.0,
                              'cooldownMultiplier': 1.0,
                              'combo': 1,
                              'telegraphMultiplier': 1.0,
                              'lightColor': '#ffc24a'},
                             {'name': 'Bois vif',
                              'hpThreshold': 0.5,
                              'attacks': ['belier_d_ecorce', 'porte_claquee', 'bourriche_de_drupes', 'racines_debout'],
                              'speedMultiplier': 1.15,
                              'cooldownMultiplier': 0.9,
                              'combo': 1,
                              'telegraphMultiplier': 1.15,
                              'enterText': "L'Écorcé plante ses racines : le sol se soulève !",
                              'lightColor': '#ff7cc0'}]},
         'bossKind': 'champion'},
    ]]

# ====================================================================== la gardienne
def aieule_racine():
    attacks = [
        _atk("frappe_racine", "Frappe-racine", "slam", 2, 130, 0.75, 0.3, 0.7, 3.0, "telegraph_frappe", "frappe",
             projectileSpeed=190, knockback=240),
        _atk("pousses", "Pousses vives", "eruption", 1, 620, 0.85, 0.3, 0.55, 3.4, "telegraph_pousses", "pousses",
             projectileSpeed=155, gravity=200, count=5, spread=34, lead=0.7, projectileRadius=6, knockback=200,
             **POUSSE),
        _atk("pluie_samares", "Pluie de samares", "rain", 1, 640, 0.8, 0.3, 0.5, 3.6, *CLASSIC, projectileSpeed=70,
             count=7, spread=42, lead=0.8, rainHeight=100, knockback=150, **SAMARE),
        _atk("bulles_de_seve", "Bulles de sève", "spread", 1, 420, 0.7, 0.25, 0.5, 2.8, "telegraph_coeur", "coeur",
             projectileSpeed=110, gravity=-30, count=3, spread=10, projectileRadius=6, origin=[30, -14], knockback=170,
             **BULLE),
        _atk("arrachement", "Arrachement", "leap", 2, 560, 0.6, 1.6, 0.6, 5.0, "telegraph_bond", "bond", minRange=60,
             projectileSpeed=200, lead=0.9, leapTime=0.8, knockback=260),
        _atk("eclosion", "Éclosion", "summon", 0, 900, 0.9, 0.4, 0.8, 11, "telegraph", "summon", summonId="radicelle",
             summonCount=2, maxSummoned=4),
        _atk("nuee_aigrettes", "Nuée d'aigrettes", "projectile", 1, 400, 0.9, 0.3, 0.7, 8.0, *CLASSIC, minRange=60,
             projectileSpeed=70, count=3, spread=35, homing=2.4, homingTime=3.5, origin=[18, -100], knockback=150,
             **AIGRETTE),
    ]
    first = ["frappe_racine", "pousses", "pluie_samares", "bulles_de_seve"]
    second = first + ["arrachement", "eclosion"]
    # Not « la Mère-Racine »: that is Mycélia (data/enemies/mycelia.json). Her elder, deeper down.
    d = enemy("aieule_racine", "L'Aïeule-Racine",
              "Le plus vieil arbre de l'Outremonde : elle dort sous son manteau de feuilles, et toute la forêt pendue "
              "pousse de sa sève.",
              "miniboss", [58, 66], 60, attacks, movement="guard", speed=40, chase=1.2, contact=2, knockback=1,
              detect=360, attack_range=150, lose=2000, preferred=150, mult={"charge_shot": 1.2, "wave": 1.2},
              score=5000, drops=[health(1.0), energy(1.0)], light=AMBER, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "L'AÏEULE-RACINE, CŒUR DE SÈVE", "barColor": AMBER, "enrageTime": 75, "phases": [
        phase("Sève dormante", 1.0, first, lightColor=GREEN),
        # Le moteur raccourcit déjà les annonces par la vitesse de la phase : telegraphMultiplier reste à 1.
        phase("Floraison", 0.66, second, 1.1, 0.9, "L'Aïeule-Racine fleurit : ses rejetons sortent de terre !",
              summon=True, lightColor=PINK),
        phase("Sève ardente", 0.33, second + ["nuee_aigrettes"], 1.2, 0.8, "La sève de l'Aïeule-Racine s'embrase !",
              combo=2, lightColor=AMBER),
    ]}
    # De face, le cœur et la tête ; dans son dos, le manteau de feuilles est un blindage.
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "tête": {"role": "weak", "damage": 2},
        "corps": {"role": "normal", "damage": 1},
        "bras": {"role": "normal", "damage": 1, "hurtDuring": ["frappe_racine"]},
        "racines": {"role": "normal", "damage": 1}, "feuilles": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== les conduits
def conduits():
    # Le courant, le vent et l'anneau traversent les murs : avaloir, cornevent et cymbalune doivent voir Nova (los, le
    # défaut), sinon ils la prennent dans la salle voisine.
    return [
        enemy("fuitard", "Fuitard",
              "Une bête-tuyau au joint mal serré : elle rampe dans les conduits les plus étroits et siffle un court "
              "jet de vapeur droit sur toi.",
              "ground", [16, 11], 3,
              [_atk("jet_de_fuite", "Jet de fuite", "laser", 1, 60, 0.65, 0.55, 0.75, 2.2, *CLASSIC, laserLength=64,
                    sweepDegrees=0, origin=[13, -6], beamWidth=10, knockback=170, **JET)],
              speed=26, chase=1.6, knockback=0, detect=130, attack_range=58, lose=220, score=100, drops=[energy(0.3)],
              light=PILOT, radius=22),
        # lead 0 : anticipés, ses rivets porteraient à plus d'une salle (256 px).
        enemy("rivetin", "Rivetin",
              "Une puce au corps de rivet : elle saute de bride en bride et lance deux rivets en cloche.",
              "ground", [12, 12], 2,
              [_atk("jet_de_rivets", "Jet de rivets", "arc", 1, 96, 0.6, 0.2, 0.6, 2.4, *CLASSIC, minRange=20,
                    projectileSpeed=120, gravity=520, count=2, spread=38, lead=0, origin=[2, -11], knockback=140,
                    sound="sounds/enemy_shoot.wav", **RIVET)],
              movement="hop", speed=46, chase=1.3, knockback=0, detect=140, attack_range=92, lose=220, hop=210,
              score=90, drops=[energy(0.3)], light=PILOT, radius=20),
        enemy("avaloir", "Avaloir",
              "Tapi dans la bouche d'un tuyau, il ouvre son pavillon et avale l'air : cours à contre-courant, ou il "
              "claque sur toi.",
              "heavy", [30, 28], 9,
              [_atk("grande_aspiration", "Grande aspiration", "vortex", 1, 150, 0.8, 2.0, 1.1, 4.5, *CLASSIC,
                    minRange=36, pull=92, duration=2.0, knockback=230),
               _atk("claquement", "Claquement de pavillon", "melee", 2, 30, 0.5, 0.15, 0.9, 1.8, "telegraph_claque",
                    "claque", knockback=230)],
              movement="guard", reaction="guardZone", speed=18, chase=1.0, knockback=0.85, detect=165,
              attack_range=145, lose=240, mult={"impulse": 1.5, "wave": 0.5}, score=340,
              drops=[health(0.5), energy(0.5)], light=PILOT, radius=42, sounds=sounds(death="shell_shatter")),
        # knockback 0.8 : sous 0.75 un coup l'étourdirait sans arrêter son vent.
        enemy("cornevent", "Cornevent",
              "Une outre de cuir et de cuivre coiffée de trois bourdons : son souffle te repousse et charrie des "
              "tortillons de vapeur.",
              "caster", [26, 28], 7,
              [_atk("grand_souffle", "Grand souffle", "gust", 1, 175, 0.9, 2.2, 0.9, 4.4, *CLASSIC, pull=95,
                    duration=2.2, burstInterval=0.7, count=1, spread=8, projectileSpeed=60, knockback=150,
                    **TORTILLON)],
              reaction="keepDistance", speed=24, chase=1.0, knockback=0.8, detect=200, attack_range=170, lose=250,
              preferred=105, mult={"charge_shot": 1.5}, score=320, drops=[health(0.3), energy(0.6)], light=PILOT,
              radius=40, sounds=sounds(death="explosion")),
        enemy("grenaillon", "Grenaillon",
              "Un long cloporte de fer qui garde les conduits bas : il crache une bille d'acier qui ricoche jusqu'à "
              "toi.",
              "ground", [20, 12], 5,
              [_atk("bille_folle", "Bille folle", "projectile", 1, 150, 0.7, 0.2, 0.6, 2.8, *CLASSIC, minRange=24,
                    projectile="bille", projectileSpeed=58, gravity=420, bounces=6, count=1, spread=0,
                    projectileRadius=4, origin=[13, -9], knockback=160, hitEffect="block_sparks",
                    sound="sounds/enemy_shoot.wav"),
               _atk("ruade", "Ruade", "melee", 1, 22, 0.4, 0.15, 0.6, 1.6, "telegraph_ruade", "ruade", knockback=210)],
              reaction="keepDistance", speed=30, chase=1.0, knockback=0.5, detect=180, attack_range=145, lose=240,
              preferred=84, mult={"charge_shot": 1.5, "melee": 0.75}, score=260, drops=[energy(0.5), health(0.2)],
              light=PILOT, radius=26, sounds=sounds(hurt="shield_block")),
        enemy("girovanne", "Girovanne",
              "Un volant de vanne vivant : il tourne sur lui-même et fait danser trois écrous autour de lui.",
              "flying", [16, 16], 4,
              [_atk("ronde_d_ecrous", "Ronde d'écrous", "orbit", 1, 88, 0.8, 3.0, 0.9, 3.4, *CLASSIC, count=3,
                    spread=115, radius=64, duration=3.0, projectileRadius=5, knockback=160, **ECROU)],
              flying=True, movement="fly", speed=52, chase=1.2, knockback=0, detect=190, attack_range=80, lose=250,
              score=170, drops=[energy(0.3)], light=PILOT, radius=30),
        enemy("cymbalune", "Cymbalune",
              "Deux disques de laiton qui planent l'un contre l'autre : quand ils se choquent, l'onde ne laisse qu'une "
              "ouverture.",
              "flying", [22, 10], 4,
              [_atk("coup_de_cymbale", "Coup de cymbale", "ring", 1, 108, 0.95, 1.15, 0.9, 3.8, *CLASSIC,
                    projectileSpeed=95, radius=120, spread=88, knockback=170)],
              flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.0, knockback=0, detect=190,
              attack_range=104, lose=250, preferred=76, mult={"wave": 1.5}, score=190, drops=[energy(0.3)],
              light=PILOT, radius=30),
        # Balayage négatif : le jet part au ras du sol et monte (celui du gardien aussi).
        enemy("lichevent", "Lichévent",
              "Un lichen qui a pris racine dans une soupape : fixe et patient, il lève son jet de vapeur comme un "
              "rideau.",
              "turret", [18, 20], 5,
              [_atk("rideau_de_vapeur", "Rideau de vapeur", "laser", 1, 126, 0.9, 0.9, 0.9, 2.8, *CLASSIC,
                    laserLength=136, sweepDegrees=-50, origin=[5, -19], beamWidth=12, knockback=170, **JET)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=200, attack_range=122,
              lose=250, mult={"melee": 1.5}, score=180, drops=[energy(0.4), health(0.15)], light=PILOT, radius=44,
              sounds=sounds(death="slime_split")),
    ]


# ====================================================================== le gardien
def ver_conduits():
    attacks = [
        _atk("coup_de_tariere", "Coup de tarière", "charge", 2, 260, 0.8, 0.85, 0.8, 3.4, "telegraph_tariere",
             "tariere", minRange=76, lungeSpeed=260, knockback=260),
        _atk("purge", "Purge du collecteur", "laser", 1, 300, 0.85, 0.9, 0.6, 3.6, "telegraph_purge", "purge",
             laserLength=300, sweepDegrees=-44, origin=[62, -24], beamWidth=18, knockback=190, **JET),
        _atk("bombes_de_condensat", "Bombes de condensat", "arc", 1, 460, 0.75, 0.3, 0.5, 2.8, *CLASSIC,
             projectile="goutte", projectileSpeed=190, gravity=520, count=3, spread=45, lead=0.8, projectileRadius=6,
             origin=[0, -70], knockback=170, hitEffect="splash_water", sound="sounds/spore_spit.wav"),
        _atk("soupapes_du_sol", "Soupapes du sol", "eruption", 1, 620, 0.85, 0.3, 0.55, 3.4, "telegraph_soupapes",
             "soupapes", projectile="colonne", projectileSpeed=230, gravity=430, count=3, spread=40, lead=0.8,
             projectileRadius=6, knockback=190, warningEffect="eruption_warning_ice", eruptionEffect="steam_burst",
             hitEffect="steam_puff"),
        _atk("grande_vrille", "Grande vrille", "spiral", 1, 420, 0.9, 1.8, 0.7, 4.8, "telegraph_vrille", "vrille",
             projectileSpeed=95, arms=3, spread=17, burstInterval=0.16, duration=1.8, knockback=150, **RIVET),
        _atk("contre_courant", "Contre-courant", "gust", 1, 420, 0.9, 2.2, 0.7, 5.2, "telegraph_souffle", "souffle",
             pull=95, duration=2.2, burstInterval=0.6, count=2, spread=14, projectileSpeed=120, knockback=160,
             **TORTILLON),
        _atk("manege_de_vannes", "Manège d'écrous", "orbit", 2, 170, 0.9, 3.0, 0.7, 5.2, "telegraph_vrille", "vrille",
             count=4, spread=80, radius=126, duration=3.0, projectileRadius=8, knockback=200, **ECROU),
    ]
    first = ["coup_de_tariere", "purge", "bombes_de_condensat", "soupapes_du_sol"]
    second = first + ["grande_vrille", "contre_courant"]
    d = enemy("ver_conduits", "Le Ver des conduits",
              "Le plus vieux locataire des tuyaux : chacun de ses anneaux est un raccord avalé, et sa tarière a creusé "
              "tous les passages.",
              "miniboss", [120, 44], 70, attacks, movement="guard", speed=46, chase=1.2, contact=2, knockback=1,
              detect=360, attack_range=170, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=6000, drops=[health(1.0), energy(1.0)], light=PILOT, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE VER DES CONDUITS, SOUFFLE DU GRAND COLLECTEUR", "barColor": PILOT, "enrageTime": 75,
                 "phases": [
        phase("Basse pression", 1.0, first, lightColor=PILOT),
        # Le moteur divise l'annonce par la vitesse de la phase : un telegraphMultiplier égal garde la durée du clip.
        phase("Pression montante", 0.66, second, 1.15, 0.88, "Les brides du Ver sifflent : la pression monte !",
              telegraph=1.15, lightColor=PATINA),
        phase("Surpression", 0.33, second + ["manege_de_vannes"], 1.25, 0.78,
              "Le Ver est chauffé à blanc : tout le conduit tremble !", combo=2, telegraph=1.25, lightColor=COPPER),
    ]}
    # Le cœur, un tambour de verre au sommet de l'arche, s'atteint par le dessus ; les brides sont un blindage.
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": {"role": "normal", "damage": 1},
        "tête": {"role": "normal", "damage": 1, "hurtDuring": ["coup_de_tariere"]},
        "queue": {"role": "normal", "damage": 1}, "cheminées": {"role": "normal", "damage": 1},
        "anneaux": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== les sables creux
def sables():
    # Le terrier demande cette hauteur : le moteur pose la boîte centrée sur le milieu de Nova (11 px du sol) et cherche
    # le sol à 1,5 px sous elle ; plus basse que 19 px, il ne plongerait jamais.
    bechon = enemy(
        "bechon", "Bêchon",
        "Une petite pelle vivante : elle plonge sous le sable, ressort près de là où tu étais et abat sa pelletée sur "
        "qui n'a pas bougé.",
        "ground", [16, 21], 2,
        [_atk("pelletee", "Pelletée", "melee", 1, 18, 0.45, 0.15, 0.5, 1.4, *CLASSIC, knockback=150,
              sound="sounds/burrow.wav")],
        speed=34, chase=1.6, knockback=0, detect=130, attack_range=18, lose=220, score=90, drops=[energy(0.2)],
        light=FULGURITE, radius=18)
    bechon["powers"]["teleport"] = {"enabled": True, "cooldown": 3.2, "range": 56}
    portejarre = enemy(
        "portejarre", "Portejarre",
        "Elle porte sur le dos une urne des salles ensevelies ; et l'urne n'est pas vide.",
        "heavy", [22, 24], 5,
        [_atk("coup_de_panse", "Coup de panse", "melee", 2, 28, 0.6, 0.15, 0.9, 1.9, *CLASSIC, knockback=220,
              sound="sounds/shield_block.wav")],
        movement="guard", speed=22, chase=1.3, knockback=0.8, detect=150, attack_range=28, lose=230,
        mult={"impulse": 1.5}, score=220, drops=[energy(0.4), health(0.3)], light=FULGURITE, radius=28,
        sounds=sounds(hurt="shield_block", death="shell_shatter"))
    portejarre["deathSpawn"] = {"id": "bechon", "count": 2}
    return [
        # Le bêchon d'abord : la portejarre le libère.
        bechon,
        enemy("crissel", "Crissel",
              "Une harpe de sel sur trois échasses : elle crisse, et ses notes flottent vers toi à hauteur de tête.",
              "ground", [14, 28], 3,
              [_atk("notes_de_sel", "Notes de sel", "spread", 1, 150, 0.75, 0.2, 0.7, 3.6, *CLASSIC, minRange=30,
                    projectile="note_sel", projectileSpeed=58, gravity=0, count=1, spread=0, bursts=3,
                    burstInterval=0.45, projectileRadius=4, origin=[9, -20], knockback=140, hitEffect="rock_shatter",
                    **SPIT)],
              reaction="keepDistance", speed=26, chase=1.0, knockback=0, detect=190, attack_range=150, lose=250,
              preferred=100, score=120, drops=[energy(0.3)], light=FULGURITE, radius=24),
        portejarre,
        enemy("enlisard", "Enlisard",
              "Une nappe de sable mouvant qui a appris à chasser : sa motte t'alourdit, puis elle se referme.",
              "heavy", [36, 14], 7,
              [_atk("motte_lourde", "Motte lourde", "arc", 1, 100, 0.65, 0.25, 1.05, 4.6, "telegraph_motte", "motte",
                    minRange=40, weight=2.0, projectileSpeed=130, gravity=480, count=1, spread=0, lead=0,
                    origin=[3, -15], knockback=90, slowDuration=2.6, **MOTTE),
               _atk("engloutissement", "Engloutissement", "lunge", 2, 80, 0.7, 0.45, 0.9, 2.4, "telegraph_bond", "bond",
                    lungeSpeed=230, knockback=220, sound="sounds/inhale.wav")],
              movement="guard", speed=24, chase=1.4, knockback=0.8, detect=170, attack_range=96, lose=240,
              mult={"ground_pound": 1.5}, score=300, drops=[health(0.4), energy(0.4)], light=FULGURITE, radius=34),
        # Il avance toujours, derrière son sillon. minRange : plus près, le moteur centrerait un nombre pair de geysers
        # sur Nova, à l'abri entre deux.
        enemy("sillonnier", "Sillonnier",
              "Un soc sur quatre échasses : il laboure le sable d'un coup, et un sillon de geysers court jusqu'à toi.",
              "caster", [26, 34], 6,
              [_atk("sillage_enfoui", "Sillage enfoui", "eruption", 1, 132, 0.7, 0.3, 0.8, 3.4, *CLASSIC, minRange=52,
                    projectileSpeed=170, gravity=560, count=6, spread=28, stagger=0.16, lead=0, knockback=170,
                    **GEYSER)],
              speed=26, chase=1.0, knockback=0.3, detect=190, attack_range=20, lose=250, mult={"charge_shot": 1.5},
              score=280, drops=[energy(0.5), health(0.2)], light=FULGURITE, radius=34),
        enemy("gouttambre", "Gouttambre",
              "Une goutte d'ambre qui vole, un fossile pour prunelle : son rayon brûle l'endroit où tu étais.",
              "flying", [18, 20], 4,
              [_atk("trait_d_ambre", "Trait d'ambre", "laser", 1, 130, 0.8, 0.9, 0.8, 3.0, *CLASSIC, laserLength=170,
                    sweepDegrees=0, origin=[11, -9], color="#ffbf4d", beamTexture="star", beamWidth=12,
                    knockback=160)],
              flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.0, knockback=0, detect=190,
              attack_range=126, lose=250, preferred=88, mult={"wave": 1.5}, score=180, drops=[energy(0.3)],
              light=FULGURITE, radius=30),
        # Ses doubles naissent à 170 px de part et d'autre : à poser dans des salles d'au moins 24 tuiles de large.
        enemy("voilesel", "Voilesel",
              "Un voile de sel qui danse dans l'air chaud : il se montre en trois endroits, et n'est qu'à un seul.",
              "caster", [16, 22], 4,
              [_atk("mirages", "Mirages", "mirror", 0, 150, 0.8, 0.3, 0.4, 9.0, "telegraph_mirage", "mirage",
                    weight=3.0, duration=5.0, projectile="note_sel", count=1),
               _atk("chute_de_voile", "Chute de voile", "lunge", 1, 84, 0.6, 0.35, 0.8, 1.6, *CLASSIC, lungeSpeed=190,
                    knockback=150, sound="sounds/bat_screech.wav")],
              flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.0, knockback=0, detect=180,
              attack_range=84, lose=250, preferred=66, mult={"wave": 1.5}, score=240,
              drops=[energy(0.4), health(0.2)], light=FULGURITE, radius=30),
        enemy("fumerose", "Fumerose",
              "Une rose des sables enracinée dans les dalles : ses pétales crachent une poudre qui reste en l'air et "
              "brûle les yeux.",
              "turret", [22, 20], 5,
              [_atk("bouffee_de_poudre", "Bouffée de poudre", "cloud_shot", 1, 110, 0.65, 0.25, 0.7, 3.2, *CLASSIC,
                    projectile="bouffee", projectileSpeed=120, gravity=420, count=1, spread=0, lead=0, radius=34,
                    duration=2.6, look="ash", projectileRadius=6, origin=[5, -20], knockback=150,
                    hitEffect="burrow_dirt", **SPIT)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=170, attack_range=108,
              lose=250, mult={"melee": 1.5}, score=190, drops=[energy(0.4), health(0.15)], light=FULGURITE, radius=40,
              sounds=sounds(hurt="shield_block", death="shell_shatter")),
    ]


# ====================================================================== la gardienne des sables
def reine_sables():
    # Deux attaques sans clips à elles : les jarres prennent ceux des mottes, la cour des reflets ceux de la couronne
    # (jamais dans la même phase) ; la voûte percée finit sur « strates », sa robe retombe et ébranle le plafond.
    mottes, couronne = ("telegraph_mottes", "mottes"), ("telegraph_couronne", "couronne")
    attacks = [
        _atk("retombee_de_strates", "Retombée de strates", "slam", 2, 130, 0.8, 0.3, 0.7, 3.2, "telegraph_strates",
             "strates", projectileSpeed=160, knockback=250),
        _atk("poignee_de_mottes", "Poignée de mottes", "arc", 1, 400, 0.75, 0.3, 0.5, 3.0, *mottes, minRange=130,
             weight=1.3, projectileSpeed=190, gravity=520, count=5, spread=36, lead=0.8, origin=[34, -58],
             knockback=120, slowDuration=1.6, **MOTTE),
        _atk("couronne_effeuillee", "Couronne effeuillée", "spread", 1, 380, 0.75, 0.3, 0.55, 3.2, *couronne,
             minRange=140, projectile="petale_gypse", projectileSpeed=165, gravity=0, count=4, spread=18, lead=0.7,
             projectileRadius=5, origin=[22, -62], knockback=160, hitEffect="rock_shatter",
             sound="sounds/shell_shatter.wav"),
        # Un nombre impair : de près, la ligne est centrée sur Nova et un geyser tombe sur elle.
        _atk("grand_sillage", "Grand sillage", "eruption", 1, 620, 0.85, 0.3, 0.55, 3.6, "telegraph_sillage", "sillage",
             projectileSpeed=190, gravity=560, count=15, spread=30, stagger=0.07, lead=0.8, knockback=190, **GEYSER),
        _atk("emergence", "Émergence", "blink", 2, 620, 0.85, 0.4, 1.2, 5.2, "telegraph_emergence", "emergence",
             minRange=100, radius=50, knockback=240, projectile="note_sel", sound="sounds/burrow.wav"),
        _atk("cour_des_reflets", "Cour des reflets", "mirror", 0, 900, 0.75, 0.3, 0.4, 12.0, *couronne, duration=6.0,
             projectile="note_sel", count=1),
        _atk("jarres_de_poussiere", "Jarres de poussière", "cloud_shot", 1, 460, 0.75, 0.3, 0.6, 5.0, *mottes,
             projectile="jarre", projectileSpeed=180, gravity=460, count=3, spread=140, lead=0.6, radius=38,
             duration=3.2, look="ash", projectileRadius=7, origin=[34, -58], knockback=160, hitEffect="rock_shatter",
             sound="sounds/shell_shatter.wav"),
        _atk("voute_percee", "Voûte percée", "rain", 1, 640, 0.85, 0.3, 0.6, 4.4, "telegraph_voute", "strates",
             minRange=240, projectile="filet_sable", projectileSpeed=70, gravity=240, count=6, spread=38, stagger=0.12,
             lead=0.8, rainHeight=120, projectileRadius=5, knockback=150, warningEffect="shockwave_dust",
             hitEffect="burrow_dirt", sound="sounds/burrow.wav"),
    ]
    d = enemy("reine_sables", "La Reine des sables",
              "Elle porte les strates du désert en guise de robe, et son cœur luit dans le verre de sa taille.",
              "miniboss", [84, 72], 80, attacks, movement="guard", speed=40, chase=1.2, contact=2, knockback=1,
              detect=360, attack_range=150, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=6000, drops=[health(1.0), energy(1.0)], light=FULGURITE, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    # Ni mottes ni couronne avec les doubles : copiées depuis trois endroits, elles n'auraient plus de réponse sûre.
    d["boss"] = {"title": "LA REINE DES SABLES, SOUVERAINE SOUS LES DUNES", "barColor": "#d9925a", "enrageTime": 75,
                 "phases": [
        phase("Sable dormant", 1.0,
              ["retombee_de_strates", "poignee_de_mottes", "couronne_effeuillee", "grand_sillage"],
              lightColor=FULGURITE),
        phase("Palais des reflets", 0.66,
              ["retombee_de_strates", "grand_sillage", "emergence", "cour_des_reflets"], 1.12, 0.86,
              "La Reine des sables se dédouble : une seule n'est pas transparente !", telegraph=1.12, lightColor=SALT),
        phase("La voûte s'écoule", 0.33,
              ["retombee_de_strates", "grand_sillage", "couronne_effeuillee", "emergence", "jarres_de_poussiere",
               "voute_percee"], 1.22, 0.76, "La voûte se fend : si tu t'éloignes, le désert te tombe dessus !",
              combo=2, telegraph=1.22, lightColor=SAND),
    ]}
    # Le cœur, dans le verre de sa taille, s'atteint d'un saut. Aucun blindage : ses doubles se battent par les mêmes
    # parties, et un seul coup doit en briser un, où qu'il porte.
    normal = {"role": "normal", "damage": 1}
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": dict(normal), "tête": dict(normal), "robe": dict(normal),
        "lames": dict(normal), "pétales": dict(normal)}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== la forge noyée
def forge():
    # hpRatio 0.67 : le premier coup (2 PV sur 3) suffit à le mettre en rage.
    lingotin = enemy(
        "lingotin", "Lingotin",
        "Un lingot à peine démoulé, tiède et trottinant. Un coup le met en rage : finis ce que tu commences.",
        "ground", [20, 14], 3,
        [_atk("coup_de_chaud", "Coup de chaud", "melee", 1, 22, 0.5, 0.16, 0.5, 1.6, *CLASSIC, knockback=150,
              sound="sounds/fireball.wav")],
        speed=32, chase=1.3, knockback=0, detect=120, attack_range=22, lose=200, preferred=60, score=90,
        drops=[energy(0.2)], light=SLAG, radius=18)
    lingotin["enrage"] = {"hpRatio": 0.67, "speedMultiplier": 1.9, "cooldownMultiplier": 0.3, "damageMultiplier": 1.0,
                          "tint": "#ffcaa8", "anim": "rage"}
    # movement idle : le bouclier réécrit son regard à chaque pas et annulerait les demi-tours d'une patrouille.
    creusard = enemy(
        "creusard", "Creusard",
        "Il pousse un creuset plus grand que lui et le tourne toujours vers toi. Rien ne le perce de face, pas même un "
        "tir chargé ou une Impulsion : saute par-dessus, mais bas.",
        "heavy", [30, 28], 6,
        [_atk("versee", "Versée", "melee", 2, 34, 0.6, 0.2, 0.8, 2.4, *CLASSIC, knockback=220,
              sound="sounds/slime_split.wav")],
        movement="idle", speed=30, chase=1.0, knockback=0.8, detect=160, attack_range=34, lose=240, preferred=60,
        score=200, drops=[energy(0.35)], light=SLAG, radius=24)
    creusard["frontShield"] = {"angle": 150, "turnSpeed": 1.4, "sound": "sounds/shield_block.wav"}
    # Force négative : l'aura repousse (elle traverse les murs : à poser à l'écart des salles voisines).
    roulebande = enemy(
        "roulebande", "Roulebande",
        "Un tapis roulant qui a pris vie : autour de lui, le sol lui-même te repousse. Cours, et ne lâche pas.",
        "robot", [40, 26], 6,
        [_atk("belier_de_bande", "Bélier de bande", "melee", 1, 58, 0.7, 0.2, 0.9, 1.6, *CLASSIC, knockback=320,
              sound="sounds/story_tock.wav")],
        speed=18, chase=1.0, knockback=1, detect=170, attack_range=58, lose=250, preferred=60, score=210,
        drops=[energy(0.35)], light=SLAG, radius=24)
    roulebande["pullAura"] = {"radius": 80, "strength": -140}
    croquepalan = enemy(
        "croquepalan", "Croquepalan",
        "Un palan sauvage au bout de sa chaîne cassée. S'il te touche, il repart avec un de tes pouvoirs.",
        "flying", [20, 34], 3,
        [_atk("croc_de_levage", "Croc de levage", "dive", 1, 96, 0.8, 0.2, 0.5, 3.0, *CLASSIC, lungeSpeed=400, count=1,
              radius=60, lead=0, knockback=180, sound="sounds/lever.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=80, chase=1.0, knockback=0.8, detect=180,
        attack_range=96, lose=250, preferred=80, score=180, drops=[energy(0.3)], light=SLAG, radius=24)
    croquepalan["stealPower"] = {"seconds": 8}
    return [
        # Le lingotin d'abord : la lingotière l'invoque.
        lingotin,
        # lead 0 : l'éventail part toujours à l'horizontale, ses étincelles retombent toujours aux mêmes distances.
        enemy("tenaillon", "Tenaillon",
              "Une paire de tenailles qui marche sur ses branches. Ses étincelles retombent toujours aux mêmes "
              "endroits.",
              "ground", [16, 28], 3,
              [_atk("pincee_d_etincelles", "Pincée d'étincelles", "spread", 1, 104, 0.7, 0.75, 0.5, 2.4, *CLASSIC,
                    projectile="limaille", projectileSpeed=215, gravity=460, count=2, spread=130, lead=0, bursts=3,
                    burstInterval=0.35, projectileRadius=4, origin=[4, -32], knockback=120, hitEffect="hit_spark",
                    sound="sounds/story_tick.wav")],
              reaction="keepDistance", speed=30, chase=1.0, knockback=0, detect=170, attack_range=104, lose=240,
              preferred=88, score=110, drops=[energy(0.25)], light=SLAG, radius=22),
        creusard,
        # lungeSpeed sous 140 : au-delà, la place prévue de Nova ne passe plus derrière lui et la feinte ne marche plus.
        enemy("gueusard", "Gueusard",
              "Un bloc de fonte sur un seul tendon replié. Il bascule du côté où ton élan t'emporte : à toi de choisir "
              "lequel.",
              "heavy", [32, 34], 8,
              [_atk("bascule_de_fonte", "Bascule de fonte", "lunge", 2, 60, 0.75, 0.45, 0.9, 2.4, *CLASSIC,
                    lungeSpeed=120, lead=1.0, knockback=240, sound="sounds/story_stone.wav")],
              speed=16, chase=1.0, contact=2, knockback=0.9, detect=150, attack_range=56, lose=230, preferred=60,
              score=230, drops=[energy(0.4)], light=SLAG, radius=26),
        roulebande,
        # Son versement : le moteur joue « special » lui-même, et teinte la nappe de la couleur de sa lumière.
        enemy("coulaile", "Coulaile",
              "Une poche de coulée volante : elle se pose où tu étais, puis verse sa scorie du côté où tu t'es sauvée.",
              "flying", [24, 22], 4,
              [_atk("flaque_de_scorie", "Flaque de scorie", "perch", 1, 150, 0.8, 1.2, 0.5, 3.4, "telegraph", "special",
                    lungeSpeed=300, lead=0, radius=64, height=18, duration=2.2, knockback=160,
                    sound="sounds/lava_rise.wav")],
              flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.1, knockback=0.8, detect=190,
              attack_range=150, lose=260, preferred=90, score=190, drops=[energy(0.3)], light=SLAG, radius=26),
        croquepalan,
        enemy("lingotiere", "Lingotière",
              "Un moule vivant, pris dans sa croûte. Tant qu'elle bat, elle démoule un Lingotin après l'autre.",
              "turret", [36, 44], 7,
              [_atk("demoulage", "Démoulage", "summon", 0, 170, 0.8, 0.4, 0.7, 4.0, "telegraph", "summon",
                    summonId="lingotin", summonCount=1, maxSummoned=2, sound="sounds/shell_shatter.wav")],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=190, attack_range=170,
              lose=260, preferred=0, score=240, drops=[energy(0.4)], light=SLAG, radius=30),
    ]


# ====================================================================== le gardien de la forge
def fondeur():
    # Deux attaques sans clips à elles : les creusets renversés finissent sur « vagues » (il verse aux mêmes instants),
    # la dernière coulée reprend ceux de l'égouttée. Une cloud_shot fait viser Nova à tous ses éventails : à deux
    # étincelles, les éclats l'encadrent ; une troisième partirait droit sur elle.
    egouttee = ("telegraph_egouttee", "egouttee")
    attacks = [
        _atk("coup_de_balancier", "Coup de balancier", "melee", 2, 58, 0.85, 0.25, 0.65, 2.6, "telegraph_balancier",
             "balancier", knockback=300, sound="sounds/golem_slam.wav"),
        _atk("vagues_de_fonte", "Vagues de fonte", "arc", 1, 700, 0.8, 0.85, 0.55, 3.0, "telegraph_vagues", "vagues",
             minRange=110, projectile="goutte_fonte", projectileSpeed=210, gravity=560, count=3, spread=90, bursts=2,
             burstInterval=0.8, lead=0, projectileRadius=5, origin=[56, -82], knockback=130, hitEffect="fire_burst",
             sound="sounds/spore_spit.wav"),
        _atk("eclats_du_joug", "Éclats du joug", "spread", 1, 360, 0.75, 0.75, 0.55, 2.8, "telegraph_eclats",
             "secousse", projectile="etincelle_fer", projectileSpeed=300, gravity=0, count=2, spread=24, bursts=3,
             burstInterval=0.3, lead=0, projectileRadius=5, origin=[10, -84], knockback=140, hitEffect="hit_spark",
             sound="sounds/shield_block.wav"),
        # spread 50 et attack_range 140 vont ensemble : à sa place d'arrêt, la file reste centrée sur Nova.
        _atk("egouttee", "Égouttée", "rain", 1, 620, 0.85, 2.25, 0.5, 3.2, *egouttee, projectile="larme_scorie",
             projectileSpeed=200, gravity=900, count=11, spread=50, stagger=0.2, rainHeight=110, lead=0.5,
             projectileRadius=5, knockback=130, sound="sounds/slime_split.wav", **PLUIE),
        _atk("trait_de_scorie", "Trait de scorie", "prism", 2, 520, 1.0, 0.6, 0.6, 4.2, "telegraph_trait", "trait",
             laserLength=420, bounces=2, arms=0, beamTexture="flame", beamWidth=14, color="#ff9a3a", origin=[7, -49],
             knockback=220, sound="sounds/supernova.wav"),
        # radius 22 et minRange 130 : plus larges ou plus près, les flaques ferment le coin et n'ont plus de réponse.
        _atk("creusets_renverses", "Creusets renversés", "cloud_shot", 2, 440, 1.0, 0.85, 0.7, 3.1,
             "telegraph_creusets", "vagues", minRange=130, projectile="creuset_plein", projectileSpeed=210, gravity=480,
             count=1, spread=40, bursts=2, burstInterval=0.8, lead=0, radius=22, duration=2.4, projectileRadius=7,
             origin=[56, -82], knockback=150, hitEffect="fire_burst", sound="sounds/lava_rise.wav"),
        _atk("derniere_coulee", "Dernière coulée", "rain", 1, 2000, 1.2, 0.6, 0.6, 6.0, *egouttee,
             projectile="goutte_fonte", projectileSpeed=60, gravity=260, count=7, spread=66, stagger=0, rainHeight=110,
             lead=0, projectileRadius=6, knockback=160, sound="sounds/lava_rise.wav", **PLUIE),
    ]
    d = enemy("fondeur", "Le Fondeur",
              "Il porte la dernière coulée depuis que la forge s'est noyée, et le joug a fini par pousser dans ses "
              "épaules.",
              "miniboss", [72, 84], 90, attacks, movement="guard", speed=44, chase=1.25, contact=2, knockback=1,
              detect=360, attack_range=140, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=6500, drops=[health(1.0), energy(1.0)], light=SLAG, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE FONDEUR, SOUS LE JOUG DE LA FORGE NOYÉE", "barColor": "#ff5f3d", "enrageTime": 75,
                 "finalAttacks": ["derniere_coulee"],
                 "finalText": "Le Fondeur vide tout ce qu'il portait : glisse-toi entre les gouttes !",
                 "phases": [
        phase("Le vieux joug", 1.0, ["coup_de_balancier", "vagues_de_fonte", "eclats_du_joug", "egouttee"],
              lightColor=SLAG),
        phase("Les scories montent", 0.66,
              ["coup_de_balancier", "egouttee", "trait_de_scorie", "creusets_renverses"], 1.1, 0.86,
              "Le Fondeur renverse ses scories : le trait rebondit, les creusets laissent une flaque !",
              telegraph=1.1, lightColor=SLAG_HOT),
        phase("Le joug se fend", 0.33,
              ["coup_de_balancier", "vagues_de_fonte", "eclats_du_joug", "egouttee", "trait_de_scorie",
               "creusets_renverses"], 1.2, 0.68, "Le joug se fend : le Fondeur frappe coup sur coup !",
              combo=2, telegraph=1.2, lightColor=SLAG_WHITE),
    ]}
    # Le cœur, sous la bosse, se prend de face, d'un petit saut sous le creuset avant ; les creusets sont un blindage.
    normal = {"role": "normal", "damage": 1}
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": dict(normal), "tête": dict(normal), "joug": dict(normal),
        "manteau": dict(normal), "bras": dict(normal), "chaînes": dict(normal),
        "creusets": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== les lacs du dessous
def lacs():
    perlaguet = enemy(
        "perlaguet", "Perlaguet",
        "Il attend sous l'eau noire, brillant comme une orbe tombée. Sauf que celle-ci se referme.",
        "ground", [14, 12], 3,
        [_atk("claquement_d_ecrin", "Claquement d'écrin", "melee", 1, 20, 0.45, 0.16, 0.6, 1.6, *CLASSIC, knockback=150,
              sound="sounds/shell_shatter.wav")],
        speed=44, chase=1.2, knockback=0, detect=90, attack_range=20, lose=170, preferred=60, score=100,
        drops=[energy(1.0)], light=CORAL, radius=18)
    perlaguet["disguise"] = {"as": "energy_orb", "revealRange": 64, "anim": "reveal"}
    # Deux bulles, un nombre pair exprès : l'abri au milieu est la réponse. wave 0.5 : une seule Onde à travers le
    # tufarque ne coupe pas son souffle de loin.
    souffleau = enemy(
        "souffleau", "Souffleau",
        "Il descend de la surface avec une seule bulle d'air sur le dos, et la partage à contrecœur.",
        "ground", [14, 16], 2,
        [_atk("chapelet_d_air", "Chapelet d'air", "eruption", 1, 110, 0.5, 0.3, 0.5, 2.8, *CLASSIC, projectileSpeed=45,
              count=2, spread=60, lead=0, projectileRadius=5, knockback=120, **BULLES, **SPIT)],
        reaction="keepDistance", speed=44, chase=1.0, contact=0, knockback=0, detect=150, attack_range=110, lose=230,
        preferred=90, mult={"wave": 0.5}, score=100, drops=[energy(0.25)], light=CORAL, radius=20)
    # Une porte : elle ne quitte jamais sa place. offset négatif : le souffleau naît derrière elle.
    tufarque = enemy(
        "tufarque", "Tufarque",
        "Il retient son souffle depuis cent ans. Ce n'est pas lui qui respire : c'est le petit, derrière.",
        "heavy", [40, 36], 7,
        [_atk("rideau_de_tuf", "Tombée de rideau", "melee", 2, 54, 0.8, 0.2, 0.9, 1.8, *CLASSIC, knockback=240,
              sound="sounds/golem_slam.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=170, attack_range=54, lose=250,
        preferred=0, score=240, drops=[energy(0.4)], light=CORAL, radius=30)
    tufarque["totem"] = {"id": "souffleau", "offset": [-84, 0], "stun": 2.6, "beamColor": CORAL}
    # recover 1.1 : la charge finie dans un mur, le moteur la fait durer 1,8 fois plus ; c'est la leçon du mur.
    tirecoque = enemy(
        "tirecoque", "Tirecoque",
        "Sa coque a poussé d'un seul côté. Elle s'écaille à chaque coup, petit ou grand.",
        "heavy", [34, 24], 2,
        [_atk("halage", "Halage", "charge", 1, 66, 0.75, 1.2, 1.1, 1.1, *CLASSIC, lungeSpeed=220, knockback=230,
              sound="sounds/story_stone.wav")],
        speed=30, chase=1.1, knockback=0.9, detect=160, attack_range=66, lose=240, preferred=60, score=210,
        drops=[energy(0.35)], light=CORAL, radius=24)
    tirecoque["armorPlates"] = {"plates": 4, "plateHp": 1, "weakBack": False}
    affleurine = enemy(
        "affleurine", "Affleurine",
        "Elle affleure, puis elle n'est plus tout à fait là. Attends qu'elle revienne.",
        "ground", [26, 18], 6,
        [_atk("frolement_bleme", "Frôlement blême", "melee", 1, 34, 0.6, 0.2, 0.6, 1.6, *CLASSIC, knockback=170, slow=0.6,
              slowDuration=1.0, sound="sounds/slime_split.wav")],
        speed=48, chase=1.2, knockback=0.8, detect=170, attack_range=34, lose=250, preferred=60, score=200,
        drops=[energy(0.35)], light=CORAL, radius=22)
    affleurine["phase"] = {"phaseSeconds": 2.2, "cycleSeconds": 4.4, "telegraph": 0.6}
    bercelame = enemy(
        "bercelame", "Bercelame",
        "Elle bat la mesure de sa troupe. Quand elle s'arrête, sa troupe s'arrête avec elle, un instant.",
        "flying", [24, 14], 3,
        [_atk("bulle_berceuse", "Bulle berceuse", "projectile", 1, 150, 0.8, 0.2, 0.6, 3.6, *CLASSIC,
              projectile="bulle_berceuse", projectileSpeed=48, gravity=0, count=1, spread=0, lead=0, homing=0.6,
              homingTime=1.5, origin=[0, 4], projectileRadius=6, slow=0.55, slowDuration=1.4, knockback=100,
              hitEffect="ice_burst", sound="sounds/enemy_shoot.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=56, chase=1.0, knockback=0.3, detect=190,
        attack_range=150, lose=260, preferred=100, score=190, drops=[energy(0.3)], light=CORAL, radius=26)
    bercelame["packLeader"] = {"packId": "lacs", "effect": "stun", "seconds": 2.5}
    buvonde = enemy(
        "buvonde", "Buvonde",
        "Elle boit tout ce qui ondule. Quand elle est pleine, elle rend.",
        "turret", [24, 24], 6,
        [_atk("trop_plein", "Trop-plein", "slam", 1, 120, 0.75, 0.3, 0.6, 2.4, *CLASSIC, projectileSpeed=110,
              knockback=190)],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=170, attack_range=120, lose=250,
        preferred=0, mult={"wave": -1}, score=220, drops=[energy(0.4)], light=CORAL, radius=26)
    for d in (perlaguet, souffleau, tirecoque, affleurine):
        d["packId"] = "lacs"
    return [
        perlaguet,
        # Le souffleau avant le tufarque : il est son totem.
        souffleau, tufarque, tirecoque, affleurine, bercelame,
        # origin : le ventre, pas la pointe dessinée ([8, 19]) : partir plus bas changerait la chute des larmes.
        enemy("larmiere", "Larmière",
              "Une voûte s'est décrochée et n'a jamais fini de tomber. Elle égrène ses larmes sur ce qui s'arrête.",
              "flying", [20, 24], 3,
              [_atk("egrenage", "Égrenage", "arc", 1, 60, 0.5, 0.4, 0.7, 2.6, *CLASSIC, projectile="larme_blanche",
                    projectileSpeed=260, gravity=240, count=1, spread=0, lead=0, bursts=5, burstInterval=0.08,
                    origin=[0, -2], projectileRadius=4, knockback=110, hitEffect="splash_water",
                    sound="sounds/story_tick.wav")],
              flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.0, knockback=0.3, detect=190,
              attack_range=60, lose=260, preferred=45, score=190, drops=[energy(0.3)], light=CORAL, radius=24),
        buvonde,
    ]


# ====================================================================== la mer de nuages
def nuages():
    """Sixième région, « La Mer de nuages » (2.236) : ses trois premières créatures. Leurs règles neuves : le tir qui revient
    (virebise, « boomerang »), le vol au-dessus de Nova (piqueciel, réaction « above », des piqués en chaîne) et l'onde qui
    court dans toute la salle et paralyse qui est au sol (tonnebond : « quake », « stun »)."""
    virebise = enemy(
        "virebise", "Virebise",
        "Un bouchon de nuage qui lance son croissant de vent. Le croissant revient toujours : ne te retourne pas trop tôt.",
        "ground", [20, 24], 4,
        [_atk("bise", "Croissant de bise", "projectile", 1, 190, 0.6, 0.2, 0.6, 2.4, *CLASSIC, projectile="bise",
              projectileSpeed=170, gravity=0, count=1, spread=0, lead=0, boomerang=True, origin=[4, -26],
              projectileRadius=6, knockback=140, hitEffect="hit_spark", sound="sounds/boomerang_throw.wav")],
        reaction="keepDistance", speed=42, chase=1.0, knockback=0.4, detect=220, attack_range=190, lose=290,
        preferred=120, score=200, drops=[energy(0.35)], light=SKY, radius=24)
    # count 3 : trois piqués d'affilée, puis il remonte. lead 0 : droit sur elle, d'au-dessus.
    piqueciel = enemy(
        "piqueciel", "Piqueciel",
        "Il se pose au-dessus de toi, ailes ouvertes, puis tombe droit dessus. Et remonte. Et recommence.",
        "flying", [20, 18], 3,
        [_atk("pique_d_orage", "Piqué d'orage", "dive", 1, 230, 0.55, 0.2, 0.6, 2.2, *CLASSIC, lungeSpeed=430, count=3,
              radius=70, lead=0, burstInterval=0.45, knockback=170)],
        flying=True, movement="fly", reaction="above", speed=70, chase=1.3, knockback=0.2, detect=240,
        attack_range=230, lose=300, preferred=150, score=220, drops=[energy(0.35)], light=SKY, radius=26)
    # quake : à l'atterrissage, toute la salle tremble ; qui est au sol est touché et paralysé 1,5 s. Saute au bon moment.
    tonnebond = enemy(
        "tonnebond", "Tonnebond",
        "Un crapaud d'orage. Quand il retombe, le tonnerre court par terre dans toute la salle : sois en l'air à ce moment-là.",
        "heavy", [28, 22], 7,
        [_atk("coup_de_tonnerre", "Coup de tonnerre", "leap", 1, 260, 0.8, 0.3, 0.9, 3.4, *CLASSIC, leapTime=0.9,
              projectileSpeed=170, knockback=180, quake=True, stun=1.5, sound="sounds/golem_slam.wav")],
        speed=34, chase=1.1, knockback=0.8, detect=240, attack_range=260, lose=320, preferred=80, score=260,
        drops=[energy(0.45)], light=SKY, radius=28)
    return [virebise, piqueciel, tonnebond]


def nuages_ciel():
    """La Mer de nuages, suite : cinq créatures de plus, à la règle de la région (aucun sol : sous les nuages, le trou noir).
    Quatre volent ; la cinquième, le Givron, ne quitte jamais son nuage (stationary, knockback 1 : rien ne l'en pousse, il
    tomberait dans le trou noir). Leurs règles, déjà dans le moteur mais neuves dans l'Outremonde, et toutes tournées vers le
    vide : la colonne de foudre annoncée (zebrelle, « sunbeam »), le cercle qui alourdit les sauts (alourdine, « hex »), le fil
    d'éclair qui barre le passage entre deux nuages (jumeclair, « link » qui blesse), les marques qui crèvent le nuage sous
    Nova (crevenue, « glyph ») et le givre sur les nuages, où l'on glisse vers le bord (givron, « frost_floor »)."""
    # count 1 : une seule colonne, sur elle (lead 0.5 : là où elle va) ; burstInterval : la marque tient 0,7 s avant la foudre.
    # Du haut de la salle jusqu'au trou noir : les nuages ne l'arrêtent pas.
    zebrelle = enemy(
        "zebrelle", "Zébrelle",
        "Une hirondelle d'orage qui trace d'un cri une colonne dans le ciel. La foudre tombe dedans juste après : sors-en.",
        "flying", [18, 16], 3,
        [_atk("trait_de_foudre", "Trait de foudre", "sunbeam", 1, 260, 0.8, 0.5, 0.6, 3.2, *CLASSIC, count=1, lead=0.5,
              burstInterval=0.7, radius=14, duration=0.3, knockback=130)],
        flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.1, knockback=0.3, detect=260,
        attack_range=260, lose=320, preferred=150, score=210, drops=[energy(0.35)], light=SKY, radius=26, los=False)
    # La malédiction du moteur (« hex ») : restée dans le cercle quand il se ferme, Nova saute 0,7 fois moins haut 4 s ;
    # de nuage en nuage, c'est le saut qui manque. Le cercle ne la suit pas : un pas, un saut et elle en sort.
    alourdine = enemy(
        "alourdine", "Alourdine",
        "Une méduse de brume grise. Elle referme autour de toi un cercle de signes violets : restes-y, et tes sauts "
        "retombent court.",
        "flying", [20, 20], 4,
        [_atk("cercle_pesant", "Cercle pesant", "hex", 0, 220, 0.7, 1.2, 0.6, 5.0, *CLASSIC, radius=56, curse=0.7,
              duration=4, lead=0.4)],
        flying=True, movement="fly", reaction="keepDistance", speed=40, chase=1.0, knockback=0.4, detect=240,
        attack_range=220, lose=300, preferred=120, score=200, drops=[energy(0.35)], light=SKY, radius=26, los=False)
    # Ils vont par deux (« link ») : leur fil d'éclair blesse et rejette (180) ; posés de part et d'autre d'un vide, il barre
    # le saut. L'un abattu, l'autre le relève en 4 s : abattre les deux à la suite.
    jumeclair = enemy(
        "jumeclair", "Jumeclair",
        "Deux petites boules d'orage qui ne se quittent pas : un fil d'éclair court entre elles. Celle qui reste relève l'autre.",
        "flying", [14, 14], 2,
        [_atk("bourrade", "Bourrade", "lunge", 1, 80, 0.55, 0.3, 0.7, 2.6, *CLASSIC, lungeSpeed=200, knockback=140)],
        flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.1, knockback=0.5, detect=220,
        attack_range=80, lose=300, preferred=90, score=150, drops=[energy(0.25)], light=SKY, radius=22)
    jumeclair["link"] = {"reviveSeconds": 4, "beamDamage": 1, "beamColor": SKY, "range": 220}
    # Trois marques sur le nuage où elle se tient, jamais au-dessus du vide (« glyph ») : armées après 0,5 s, une marque
    # crève quand Nova y pose le pied, toutes au bout de 2,5 s. Rester n'est pas une réponse : changer de nuage.
    crevenue = enemy(
        "crevenue", "Crèvenue",
        "Un oiseau de grêle au bec de glace. Il pique ton nuage de trois marques, et le nuage crève là où elles sont.",
        "flying", [18, 16], 3,
        [_atk("grele_marquee", "Grêle marquée", "glyph", 1, 240, 0.7, 0.4, 0.7, 4.2, *CLASSIC, count=3, spread=30, radius=14,
              height=40, burstInterval=0.5, stagger=0.1, duration=2.5, knockback=150)],
        flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.1, knockback=0.3, detect=240,
        attack_range=240, lose=300, preferred=130, score=210, drops=[energy(0.35)], light=SKY, radius=24, los=False)
    # Le seul qui ne vole pas : il ne quitte jamais son nuage (stationary) et rien ne l'en pousse (knockback 1). Son givre
    # (« frost_floor ») prend les nuages autour de lui et au-dessus pour 4,5 s : on y glisse, et le bord mène au trou noir.
    givron = enemy(
        "givron", "Givron",
        "Une boule de givre assise sur son nuage, qui ne le quitte jamais. Quand elle souffle, tous les nuages autour "
        "gèlent : on y glisse jusqu'au bord.",
        "ground", [22, 18], 5,
        [_atk("haleine_de_givre", "Haleine de givre", "frost_floor", 0, 300, 0.9, 0.5, 0.8, 7.5, *CLASSIC, grip=0.15,
              duration=4.5)],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=260, attack_range=300, lose=340,
        preferred=0, score=230, drops=[energy(0.4)], light=SKY, radius=26, los=False)
    return [zebrelle, alourdine, jumeclair, crevenue, givron]


# ====================================================================== le gardien des nuages
NIGHT, MOON, MOONLESS = "#8fa8ff", "#e8f0ff", "#4a5a9a"  # la brume de nuit, la lanterne-lune, la nuit sans lune
LUNE = dict(projectile="lune_pleine", gravity=0, hitEffect="ice_burst", sound="sounds/boomerang_throw.wav")
ETOILE = dict(projectile="etoile", gravity=0, projectileRadius=5, warningEffect="eruption_warning_spore",
              hitEffect="hit_spark", sound="sounds/spore_spit.wav")


def agnelune():
    """Le troupeau du Berger des lunes (2.237) : une petite lune laineuse qui vole doucement vers Nova et vient s'y
    frotter ; trois coups la crèvent."""
    return enemy(
        "agnelune", "Agnelune",
        "Une petite lune laineuse du troupeau du Berger. Elle vient se frotter à toi, comme un agneau : ça brûle.",
        "flying", [12, 12], 3,
        # Elle plane au-dessus de Nova, puis vient doucement se frotter à elle (une ruée lente, annoncée).
        [_atk("frottement", "Frottement de laine", "lunge", 1, 70, 0.6, 0.35, 0.7, 2.2, "move", "move", lungeSpeed=140,
              knockback=110)],
        flying=True, movement="fly", reaction="chase", speed=34, chase=1.0, contact=1, knockback=0.6, detect=320,
        attack_range=70, lose=900, preferred=40, score=60, drops=[energy(0.25)], light=MOON, radius=22, los=False)


def berger_des_lunes():
    """Le gardien de la Mer de nuages (2.237) : il plane au-dessus de la mer d'orage et mène son troupeau d'agnelunes.
    Nova n'a pas encore l'Hélicoptère (c'est ce qu'il garde) : tout se gagne à pied, de nuage en nuage.

    Sa mécanique : « les lunes renvoyées ». Sa Lune lancée revient (boomerang) ; un coup ou l'onde de Nova la pare
    (bounceOnPlayerAttack) et la lui renvoie : touché, il est étourdi 2,5 s (stunShooter) et sa lanterne, qu'on ne peut
    pas frapper le reste du temps (whileStunned), est à découvert (× 2). Tout s'annonce ; rien n'est inévitable depuis
    un nuage : les étoiles tombent en file sans toucher la place de Nova (stagger 0, nombre pair), la Lune pleine est
    lente et se brise au-dessus d'elle, la Ronde tourne autour de lui avant de partir."""
    attacks = [
        # Près de lui : la crosse balaie (la houlette blesse pendant ce coup, hurtDuring).
        _atk("houlette", "Coup de houlette", "melee", 2, 80, 0.7, 0.3, 0.7, 2.8, "telegraph_houlette", "houlette",
             knockback=240),
        # La mécanique signature : elle va jusqu'à sa portée et revient ; parée, elle l'étourdit.
        _atk("lune_lancee", "Lune lancée", "projectile", 1, 240, 0.75, 0.25, 0.6, 3.2, "telegraph_lancer", "lancer",
             weight=2.0, projectileSpeed=150, count=1, spread=0, lead=0, boomerang=True, bounceOnPlayerAttack=True,
             stunShooter=2.5, projectileRadius=8, origin=[16, -40], knockback=160, **LUNE),
        # Trois agnelunes tournent autour de lui 1,4 s, puis partent chacune vers Nova (l'anneau s'ouvre).
        _atk("ronde_du_troupeau", "Ronde du troupeau", "spread", 1, 420, 0.8, 0.3, 0.6, 5.0, "telegraph_ronde", "ronde",
             projectile="agnelune", projectileSpeed=95, gravity=0, count=3, spread=0, orbitFirst=1.4, orbitRadius=46,
             projectileRadius=6, knockback=140, hitEffect="hit_spark", sound="sounds/inhale.wav"),
        _atk("sifflet", "Sifflet", "summon", 0, 900, 0.9, 0.4, 0.8, 11, "telegraph", "sifflet", summonId="agnelune",
             summonCount=2, maxSummoned=4, sound="sounds/boss_roar.wav"),
        # Quatre étoiles en file autour de Nova, aucune sur elle (à 40 px de part et d'autre, les écarts du moteur compris :
        # ±6 à la cible, ±4 au départ, ±11 de dérive pendant la chute) : ne pas bouger.
        _atk("pluie_d_etoiles", "Pluie d'étoiles", "rain", 1, 640, 0.85, 0.3, 0.5, 3.6, "telegraph_pluie", "pluie",
             projectileSpeed=110, count=4, spread=80, stagger=0, lead=0.6, rainHeight=110, knockback=140, **ETOILE),
        # Grande, lente : elle se brise au-dessus de Nova en six éclats, tout autour.
        _atk("lune_pleine", "Lune pleine", "projectile", 1, 520, 0.95, 0.3, 0.7, 6.0, "telegraph_lancer", "lancer",
             projectileSpeed=70, count=1, spread=0, lead=0.3, projectileRadius=12, origin=[16, -40], split=6,
             splitSpeed=120, splitProjectile="eclat_lune", knockback=180, **{**LUNE, "hitEffect": "crystal_shatter"}),
    ]
    first = ["houlette", "lune_lancee", "ronde_du_troupeau"]
    second = first + ["sifflet"]
    third = second + ["pluie_d_etoiles", "lune_pleine"]
    # 2.237: speed 100 (46 left a perched player untouched for 2 × 20 s: tests/test_bosses.cpp, campers punished).
    d = enemy("berger_des_lunes", "Le Berger des lunes",
              "Un grand berger de brume de nuit, le masque en croissant, la cape pleine d'étoiles. Il mène ses lunes "
              "au-dessus de l'orage, et la lanterne de sa houlette ne s'éteint jamais.",
              "miniboss", [56, 80], 72, attacks, flying=True, movement="fly", reaction="keepDistance", speed=100,
              chase=1.2, contact=2, knockback=1, detect=420, attack_range=240, lose=2400, preferred=130,
              mult={"charge_shot": 1.2, "wave": 1.2}, score=7000, drops=[health(1.0), energy(1.0)], light=MOON,
              radius=120, sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE BERGER DES LUNES, GARDIEN DES NUAGES", "barColor": NIGHT, "enrageTime": 75, "phases": [
        phase("Le troupeau", 1.0, first, lightColor=MOON),
        phase("La transhumance", 0.66, second, 1.1, 0.9, "Le Berger des lunes siffle : son troupeau accourt !",
              summon=True, lightColor=NIGHT),
        phase("La nuit sans lune", 0.33, third, 1.2, 0.8,
              "La nuit tombe sans lune : les étoiles se décrochent ! Renvoie-lui sa lune.", lightColor=MOONLESS),
    ]}
    # Le masque et la lanterne sont ses points faibles ; la lanterne ne se frappe qu'étourdi. La cape est un blindage.
    d["parts"] = {"profile": "rig", "roles": {
        "masque": {"role": "weak", "damage": 2},
        "lanterne": {"role": "weak", "damage": 2, "whileStunned": True},
        "corps": {"role": "normal", "damage": 1},
        "cape": {"role": "armour", "damage": 0.5},
        "houlette": {"role": "normal", "damage": 1, "hurtDuring": ["houlette"]}}}
    d["partsFromVersion"] = 17
    return d



# ====================================================================== les jardins à l'envers
# Ceux des Jardins : la goutte qui monte (gravité négative : elle part, puis remonte), la graine qui prend racine.
MONTE = dict(projectile="goutte_montante", projectileRadius=4, hitEffect="splash_water", sound="sounds/spore_spit.wav")
GRAINE = dict(projectile="graine_lourde", projectileRadius=5, mine=True, armSeconds=0.6, triggerRadius=26,
              hitEffect="spores", sound="sounds/spore_spit.wav")


def jardins():
    """Huitième région, « Les Jardins à l'envers » : un jardin qui a poussé du plafond, où la pluie remonte. Chaque créature
    porte une tige au sommet (elle a poussé d'en haut), une goutte de rosée qui monte au-dessus d'elle et un cœur orchidée."""
    # gravity négative : l'éventail part à l'horizontale puis remonte ; lead 0, il ne vise pas.
    bruinelle = enemy(
        "bruinelle", "Bruinelle",
        "Une pousse qui pleure à l'envers : ses gouttes partent devant elle, puis remontent. De loin, elles passent "
        "au-dessus de toi ; au plafond, elles viennent te chercher.",
        "ground", [16, 20], 3,
        [_atk("bruine_montante", "Bruine montante", "spread", 1, 150, 0.6, 0.2, 0.6, 2.4, *CLASSIC, projectileSpeed=130,
              gravity=-320, count=3, spread=22, lead=0, origin=[6, -14], knockback=120, **MONTE)],
        reaction="keepDistance", speed=30, chase=1.0, knockback=0.3, detect=190, attack_range=150, lose=260,
        preferred=100, score=110, drops=[energy(0.25)], light=DEW, radius=20)
    # bouncyTop : sa corolle est un ressort ; boost 640, assez pour gagner une corniche haute ou le plafond d'une zone renversée.
    ressorelle = enemy(
        "ressorelle", "Ressorelle",
        "Une fleur-ressort qui sautille. Saute-lui sur la tête : elle te relance très haut. Mieux vaut la garder en vie.",
        "ground", [18, 22], 4,
        [_atk("bond_de_ressort", "Bond de ressort", "leap", 1, 120, 0.6, 0.3, 0.7, 2.6, *CLASSIC, leapTime=0.6,
              knockback=150, sound="sounds/bounce.wav")],
        movement="hop", hop=260, speed=40, chase=1.1, knockback=0.5, detect=180, attack_range=120, lose=260,
        preferred=60, score=120, drops=[energy(0.3)], light=J_ORCHID, radius=20)
    ressorelle["bounce"] = {"angle": 60, "gain": 0, "maxSpeed": 0, "bouncyTop": True, "boost": 640}
    # Elle pend du plafond (vol immobile) ; sa lame traverse la salle, basse ou haute.
    fauchette = enemy(
        "fauchette", "Fauchette",
        "Un liseron pendu par la tige. Il lance une lame de pétales à travers toute la salle : basse, saute ; haute, "
        "reste au sol.",
        "turret", [20, 30], 4,
        [_atk("lame_de_petales", "Lame de pétales", "sweep", 1, 260, 0.9, 0.4, 0.6, 4.2, *CLASSIC, count=1,
              projectile="petale", projectileSpeed=240, height=26, projectileRadius=5, burstInterval=1.1,
              knockback=180, hitEffect="spores", sound="sounds/spore_spit.wav")],
        flying=True, movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=260,
        attack_range=260, lose=340, preferred=0, score=170, drops=[energy(0.3)], light=J_ORCHID, radius=24, los=False)
    # La carapace : blindée pendant le roulement (armor 0,35), étourdie et fragile ensuite (vulnerability 1,5).
    limaconne = enemy(
        "limaconne", "Limaçonne",
        "Un escargot des jardins renversés. Il rentre dans sa coquille et roule en rebondissant sur les murs : attends "
        "qu'il s'arrête, sonné, pour frapper.",
        "heavy", [26, 20], 6,
        [_atk("coquille_roulante", "Coquille roulante", "shell", 2, 260, 0.8, 0.3, 0.5, 4.5, *CLASSIC, lungeSpeed=300,
              bounces=1, duration=1.0, vulnerability=1.5, armor=0.35, knockback=240, sound="sounds/dash.wav")],
        speed=14, chase=1.0, knockback=0.9, detect=200, attack_range=260, lose=300, preferred=80, score=210,
        drops=[energy(0.4)], light=J_ORCHID, radius=22)
    # Deux réticules de pollen la suivent, puis se figent : une graine tombe sur chacun. Bouger suffit.
    pollinaire = enemy(
        "pollinaire", "Pollinaire",
        "Une abeille qui butine la tête en bas. Elle pose sur toi des cercles de pollen qui te suivent, puis se figent : "
        "ne reste pas dessous.",
        "flying", [20, 18], 3,
        [_atk("pollen_marque", "Pollen marqué", "missile", 1, 240, 0.7, 0.3, 0.6, 4.0, *CLASSIC, count=2,
              burstInterval=0.9, stagger=0.35, duration=0.8, radius=26, knockback=160)],
        flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.1, knockback=0.5, detect=240,
        attack_range=240, lose=300, preferred=130, score=180, drops=[energy(0.3)], light=J_ORCHID, radius=24)
    # Les graines tombent et prennent racine : une mine armée en 0,6 s, qui éclate quand Nova passe dessus.
    pendeloque = enemy(
        "pendeloque", "Pendeloque",
        "Un fruit pendu au plafond. Il lâche ses graines lourdes, qui prennent racine là où elles tombent : ne marche "
        "pas sur les pousses.",
        "turret", [18, 26], 4,
        [_atk("graines_lourdes", "Graines lourdes", "arc", 1, 200, 0.7, 0.3, 0.6, 3.4, *CLASSIC, projectileSpeed=150,
              gravity=520, count=2, spread=40, lead=0, origin=[0, 8], knockback=140, **GRAINE)],
        flying=True, movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=230,
        attack_range=200, lose=300, preferred=0, score=150, drops=[energy(0.3)], light=DEW, radius=22, los=False)
    # La cage : deux murs de treillage autour de Nova, des pétales tombent entre eux.
    treillade = enemy(
        "treillade", "Treillade",
        "Un treillage vivant. Il fait pousser deux murs autour de toi et y laisse tomber ses pétales : sors avant "
        "qu'ils se ferment.",
        "turret", [28, 34], 6,
        [_atk("treillis", "Treillis", "cage", 1, 220, 1.0, 0.3, 0.8, 7.0, *CLASSIC, duration=2.6,
              sound="sounds/spore_spit.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=230, attack_range=220,
        lose=300, preferred=0, score=220, drops=[energy(0.4)], light=J_ORCHID, radius=26)
    # Une bosse court sous le sol jusqu'à Nova, puis une racine jaillit : changer de place.
    courtiliere = enemy(
        "courtiliere", "Courtilière",
        "Une taupe-grillon qui creuse sous les plates-bandes. Une bosse court sous tes pieds, puis une racine jaillit : "
        "ne reste pas là où la bosse s'arrête.",
        "ground", [22, 14], 4,
        [_atk("racine_courante", "Racine courante", "tracker", 1, 300, 0.7, 0.2, 0.6, 3.6, *CLASSIC,
              projectile="root_spike", projectileSpeed=150, duration=2.2, hitEffect="burrow_dirt", knockback=200,
              sound="sounds/spore_spit.wav")],
        speed=34, chase=1.2, knockback=0.4, detect=220, attack_range=300, lose=320, preferred=120, score=170,
        drops=[energy(0.3)], light=DEW, radius=20)
    # La bruinelle d'abord : le gardien l'invoque.
    return [bruinelle, ressorelle, fauchette, limaconne, pollinaire, pendeloque, treillade, courtiliere]


# ====================================================================== le gardien des jardins
def jardinier_renverse():
    """Le gardien des Jardins à l'envers : un vieux jardinier qui marche au plafond depuis si longtemps qu'il pend de ses
    racines. Il plane (vol) et garde ses distances ; son arrosoir verse vers le haut.

    Sa mécanique, « l'arène qui bascule » : à sa deuxième phase, la salle de son antre inverse sa gravité (une zone de
    gravité inversée allumée par l'événement « bossPhase », posée par tools/levelgen/outremonde_jardins.py) ; Nova se bat
    alors au plafond, sous la pluie qui monte. Tout s'annonce : les gouttes partent à l'horizontale et remontent, les graines
    tombent avant de s'armer, l'anneau d'épines a toujours son ouverture."""
    attacks = [
        _atk("coup_de_secateur", "Coup de sécateur", "melee", 2, 70, 0.7, 0.25, 0.7, 2.6, *CLASSIC, knockback=260,
             sound="sounds/golem_slam.wav"),
        # Cinq gouttes en éventail, qui remontent : de près, ne pas sauter ; au plafond, s'écarter de leur montée.
        _atk("arrosoir_renverse", "Arrosoir renversé", "spread", 1, 320, 0.8, 0.3, 0.6, 3.0, *CLASSIC, count=5,
             spread=16, projectileSpeed=170, gravity=-300, lead=0.5, bursts=2, burstInterval=0.6, origin=[18, -10],
             knockback=130, **MONTE),
        # Trois graines en cloche, qui deviennent des mines : ne pas marcher sur les pousses.
        _atk("graines_minees", "Graines minées", "arc", 1, 360, 0.8, 0.3, 0.7, 4.0, *CLASSIC, count=3, spread=50,
             projectileSpeed=200, gravity=520, lead=0.4, origin=[0, 10], knockback=150, **GRAINE),
        _atk("semis", "Semis", "summon", 0, 900, 0.9, 0.4, 0.8, 11, *CLASSIC, summonId="bruinelle", summonCount=2,
             maxSummoned=3, sound="sounds/boss_roar.wav"),
        _atk("treillage", "Treillage", "cage", 1, 420, 1.0, 0.3, 0.8, 8.0, *CLASSIC, duration=2.8,
             sound="sounds/spore_spit.wav"),
        _atk("couronne_d_epines", "Couronne d'épines", "ring", 1, 460, 0.9, 0.3, 0.7, 5.5, *CLASSIC, count=18,
             projectile="petale", projectileSpeed=150, projectileRadius=5, knockback=150, hitEffect="spores"),
        # Son dernier souffle : un grand éventail qui remonte d'un coup, à l'horizontale (lead 0).
        _atk("averse_montante", "Averse montante", "spread", 1, 2000, 1.2, 0.5, 0.6, 6.0, *CLASSIC, count=9,
             spread=14, projectileSpeed=150, gravity=-260, lead=0, origin=[18, -10], knockback=150, **MONTE),
    ]
    # 2.240 : il garde ses distances (preferred 140), son sécateur ne part que si l'on vient à lui ; le treillage
    # dès la première phase lui donne trois attaques à distance, comme ses voisins volants.
    first = ["coup_de_secateur", "arrosoir_renverse", "graines_minees", "treillage"]
    second = ["coup_de_secateur", "arrosoir_renverse", "semis", "treillage"]
    third = second + ["graines_minees", "couronne_d_epines"]
    d = enemy("jardinier_renverse", "Le Jardinier renversé",
              "Un vieux jardinier qui a tant marché au plafond qu'il en pend par les racines. Son arrosoir verse vers le "
              "haut, et son sécateur n'a jamais rien laissé dépasser.",
              "miniboss", [48, 72], 84, attacks, flying=True, movement="fly", reaction="keepDistance", speed=90,
              chase=1.2, contact=2, knockback=1, detect=420, attack_range=200, lose=2400, preferred=140,
              mult={"charge_shot": 1.2, "impulse": 1.2}, score=7000, drops=[health(1.0), energy(1.0)], light=J_ORCHID,
              radius=120, sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE JARDINIER RENVERSÉ, GARDIEN DES JARDINS À L'ENVERS", "barColor": "#c46cff", "enrageTime": 75,
                 "finalAttacks": ["averse_montante"],
                 "finalText": "Le Jardinier renverse son dernier arrosoir : la pluie remonte de partout !",
                 "phases": [
        phase("Le potager suspendu", 1.0, first, lightColor=J_ORCHID),
        phase("L'arène bascule", 0.66, second, 1.1, 0.88,
              "Le Jardinier retourne son jardin : la salle bascule, tu tombes vers le haut !", lightColor=J_ORCHID_HOT),
        phase("La grande taille", 0.33, third, 1.2, 0.72, "Le Jardinier taille tout ce qui dépasse !", combo=2,
              telegraph=1.15, lightColor=J_ORCHID_WHITE),
    ]}
    return d


# ====================================================================== le gardien des lacs
def leviathan_pale():
    # stagger 0 : la file est centrée sur Nova. Cinq bulles, dont une sur elle : un pas ; quatre gouttes, aucune sur elle :
    # ne pas bouger. attack_range 140 fixe sa place d'arrêt (98 px) : minRange 110 des perles et range 110 des embruns en
    # dépendent.
    attacks = [
        _atk("lame_de_fond", "Lame de fond", "slam", 2, 140, 0.8, 0.3, 0.7, 3.0, "telegraph_lame", "lame",
             projectileSpeed=150, knockback=250),
        _atk("souffle_du_fond", "Souffle du fond", "eruption", 1, 640, 0.8, 0.3, 0.5, 2.9, "telegraph_souffle", "souffle",
             projectileSpeed=80, count=5, spread=56, stagger=0, lead=0.5, projectileRadius=6, knockback=140,
             sound="sounds/inhale.wav", **BULLES),
        _atk("perles_de_caverne", "Perles de caverne", "arc", 1, 640, 0.75, 0.3, 0.5, 2.5, "telegraph_crete", "crete",
             minRange=110, projectile="perle_caverne", projectileSpeed=200, gravity=500, count=3, spread=66, lead=0.7,
             projectileRadius=6, origin=[14, -96], knockback=150, hitEffect="rock_shatter",
             sound="sounds/shell_shatter.wav"),
        # Gravité négative : les embruns rasent le sol, puis se relèvent.
        _atk("embruns_pales", "Embruns pâles", "spread", 1, 110, 0.75, 0.35, 0.55, 2.8, "telegraph_embruns", "embruns",
             weight=2.0, projectile="embrun_pale", projectileSpeed=170, gravity=-200, count=2, spread=10, bursts=2,
             burstInterval=0.3, lead=0, projectileRadius=5, origin=[40, -12], knockback=140, hitEffect="ice_burst",
             sound="sounds/ice_shatter.wav"),
        _atk("lait_de_lune", "Lait de lune", "rain", 1, 660, 0.8, 0.3, 0.5, 3.4, "telegraph_lait", "lait",
             projectile="lait_de_lune", projectileSpeed=60, gravity=120, count=4, spread=64, stagger=0, rainHeight=70,
             lead=0.6, projectileRadius=5, slow=0.6, slowDuration=1.4, knockback=100, warningEffect="shockwave_dust",
             hitEffect="splash_water", sound="sounds/slime_split.wav"),
        _atk("verglas_de_fond", "Verglas de fond", "frost_floor", 0, 900, 0.8, 0.3, 0.4, 8.0, "telegraph_verglas",
             "verglas", grip=0.35, duration=2.5, sound="sounds/freeze.wav"),
    ]
    d = enemy("leviathan_pale", "Le Léviathan pâle",
              "Personne ne l'a jamais vu entier. On a vu l'eau se lever, et un cœur battre dedans.",
              "miniboss", [74, 80], 100, attacks, movement="guard", speed=42, chase=1.25, contact=2, knockback=1,
              detect=360, attack_range=140, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=7000, drops=[health(1.0), energy(1.0)], light=CORAL, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    # Comme l'affleurine : par moments ce n'est plus que de l'eau, les coups le traversent et il ne blesse plus au contact.
    d["phase"] = {"phaseSeconds": 1.6, "cycleSeconds": 10, "telegraph": 0.8}
    d["boss"] = {"title": "LE LÉVIATHAN PÂLE, CELUI QU'ON DEVINE SOUS LES LACS", "barColor": CORAL, "enrageTime": 75,
                 "phases": [
        phase("La nappe immobile", 1.0, ["lame_de_fond", "souffle_du_fond", "perles_de_caverne", "embruns_pales"],
              lightColor=CORAL),
        phase("Le lait des grottes", 0.66, ["lame_de_fond", "souffle_du_fond", "perles_de_caverne", "lait_de_lune"], 1.1,
              0.8, "Le lait des grottes se met à tomber : reste entre les gouttes !", telegraph=1.1,
              lightColor=CORAL_PALE),
        phase("Le gel du fond", 0.33,
              ["lame_de_fond", "souffle_du_fond", "perles_de_caverne", "embruns_pales", "lait_de_lune",
               "verglas_de_fond"], 1.2, 0.6,
              "Le sol se couvre de verglas : le Léviathan pâle frappe deux coups de suite ! Décide tôt, "
              "bouge peu.", combo=2, telegraph=1.2, lightColor=CORAL_WHITE),
    ]}
    # Le cœur bat bas, au front de la vague : l'épée l'atteint de 51 à 58 px de son centre. Le pied est un blindage.
    normal = {"role": "normal", "damage": 1}
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": dict(normal), "crête": dict(normal), "draperies": dict(normal),
        "pied": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== la cité des engrenages
AMETHYST, AMETHYST_PALE, AMETHYST_WHITE = "#ea5cff", "#f07cff", "#f6a8ff"  # le cœur double, de plus en plus pâle
TIMBRE = dict(projectileSpeed=400, gravity=900, lead=0, projectileRadius=6, knockback=150, hitEffect="charge_spark")


def cite():
    """Sixième région, « La Cité des engrenages » : huit bêtes de mobilier de rue qui battent chacune sa mesure (un temps =
    0,4 s). Les fiches de conception : tools/assetgen/characters/atelier_outremonde/cite/fiches/<id>.md."""
    # knockback 0 : un coup le fait chanceler et annule le remontage ; ses quatre clics sont dans la planche.
    rigodon = enemy(
        "rigodon", "Rigodon",
        "Quatre crans, pas un de plus. Il compte tout haut, et toi, tu as jusqu'à trois.",
        "ground", [20, 14], 3,
        [_atk("quatre_crans", "Quatre crans", "lunge", 1, 90, 1.6, 0.4, 0.8, 1.2, *CLASSIC, lungeSpeed=300, lead=0,
              knockback=160, sound="sounds/lever.wav")],
        speed=40, chase=1.0, contact=1, knockback=0, detect=150, attack_range=90, lose=230, preferred=70, score=100,
        drops=[energy(0.25)], light=AMETHYST, radius=20)
    # contactDamage 0 : seul le heurtoir compte (le gardien l'appelle : il ne devait pas devenir un mur).
    ostinet = enemy(
        "ostinet", "Ostinet",
        "Toc. Toc. Toc. Il frappe à une porte qui n'est plus là, et tu es devant.",
        "ground", [14, 22], 3,
        [_atk("petit_coup_tetu", "Petit coup têtu", "melee", 1, 32, 0.4, 0.2, 0.2, 0.6, *CLASSIC, knockback=150,
              sound="sounds/story_tock.wav")],
        speed=48, chase=1.0, contact=0, knockback=1.0, detect=140, attack_range=44, lose=220, preferred=30, score=110,
        drops=[energy(0.25)], light=AMETHYST, radius=20)
    # Il garde sa borne (guardZone) et ne se retourne pas pendant l'annonce : son dos est libre.
    octrave = enemy(
        "octrave", "Octrave",
        "La barrière se lève, la barrière retombe. Le péage est toujours le même : deux cœurs.",
        "heavy", [22, 22], 6,
        [_atk("bras_de_peage", "Bras de péage", "melee", 2, 84, 1.2, 0.6, 0.8, 1.0, *CLASSIC, knockback=220,
              sound="sounds/lever.wav")],
        reaction="guardZone", speed=34, chase=1.0, contact=1, knockback=0.8, detect=170, attack_range=84, lose=250,
        preferred=60, score=180, drops=[energy(0.4)], light=AMETHYST, radius=26)
    # Aucune pause : le repos fait partie de la mesure (0,8 + 0,4 + 0,4).
    pavane = enemy(
        "pavane", "Pavane",
        "Elle pave la rue depuis toujours. La rue est finie ; elle, non.",
        "heavy", [20, 30], 7,
        [_atk("coup_de_pave", "Coup de pavé", "slam", 1, 100, 0.8, 0.4, 0.4, 0.4, *CLASSIC, projectileSpeed=120,
              knockback=170)],
        speed=40, chase=1.0, contact=1, knockback=1.0, detect=180, attack_range=130, lose=260, preferred=60, score=190,
        drops=[energy(0.45)], light=AMETHYST, radius=26)
    # weight 0,01 au retour : quand les deux sont prêtes elle va d'abord ; les délais les font ensuite alterner.
    sarabande = enemy(
        "sarabande", "Sarabande",
        "Elle va, elle revient. Elle n'a jamais su faire autre chose, et tu es au milieu.",
        "heavy", [30, 24], 5,
        [_atk("elle_va", "Elle va", "charge", 1, 130, 0.8, 0.6, 0.2, 2.2, "telegraph_va", "attack", lungeSpeed=180,
              knockback=200, sound="sounds/lever.wav"),
         _atk("elle_revient", "Elle revient", "charge", 1, 130, 0.4, 0.6, 1.4, 2.2, "telegraph_vient", "attack",
              weight=0.01, lungeSpeed=180, knockback=200, sound="sounds/lever.wav")],
        speed=30, chase=1.0, contact=1, knockback=1.0, detect=190, attack_range=130, lose=270, preferred=60, score=200,
        drops=[energy(0.45)], light=AMETHYST, radius=26)
    # Au tic un grelot sur ta place, au tac deux à côté : deux gestes opposés, lus sur l'annonce.
    syncope = enemy(
        "syncope", "Syncope",
        "Au tic, elle vise ta place. Au tac, elle vise à côté. Ne te trompe pas de pied.",
        "flying", [14, 18], 2,
        [_atk("temps_fort", "Temps fort", "arc", 1, 115, 0.4, 0.4, 0.4, 1.2, "telegraph_tic", "attack",
              projectile="grelot_sourd", count=1, spread=0, bursts=1, origin=[0, 0], sound="sounds/story_tick.wav",
              **TIMBRE),
         _atk("temps_faible", "Temps faible", "arc", 1, 115, 0.4, 0.4, 0.8, 1.2, "telegraph_tac", "attack",
              projectile="grelot_sourd", count=2, spread=60, bursts=1, origin=[0, 0], sound="sounds/story_tock.wav",
              **TIMBRE)],
        flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.0, contact=0, knockback=0, detect=190,
        attack_range=115, lose=270, preferred=80, score=150, drops=[energy(0.35)], light=AMETHYST, radius=22)
    # Elle prévient tout ce qui est au repos à 130 px (renforts : l'alerte, pas un appel) ; lead 0,01 : un éventail sans
    # aucune avance partirait toujours à l'horizontale.
    tocsine = enemy(
        "tocsine", "Tocsine",
        "Elle n'a rien contre toi. Elle le dit seulement à tout le monde.",
        "flying", [16, 18], 2,
        [_atk("trois_tintements", "Trois tintements", "spread", 1, 130, 0.8, 0.4, 0.8, 2.4, *CLASSIC,
              projectile="tintement", projectileSpeed=55, gravity=0, count=3, spread=40, lead=0.01, origin=[0, -2],
              projectileRadius=5, knockback=110, hitEffect="charge_spark", sound="sounds/story_gong.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.0, contact=0, knockback=0.3, detect=130,
        attack_range=130, lose=240, preferred=110, score=150, drops=[energy(0.35)], light=AMETHYST, radius=24,
        sounds=sounds(alert="mech_alarm"))
    tocsine["powers"]["reinforcements"] = {"enabled": True, "radius": 130}
    # Une ligne couchée, une ligne debout, tous les deux temps.
    quadrille = enemy(
        "quadrille", "Quadrille",
        "Deux bras à plat, deux bras debout. Entre quand ils sont debout.",
        "turret", [20, 24], 5,
        [_atk("chasse_croise", "Chassé-croisé", "spiral", 1, 120, 0.8, 3.0, 1.0, 1.0, *CLASSIC, duration=3.0, arms=2,
              spread=90, burstInterval=0.8, projectile="picot_tournant", projectileSpeed=55, projectileRadius=4.5,
              knockback=130, hitEffect="charge_spark", sound="sounds/story_tick.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, contact=1, knockback=1.0, detect=170,
        attack_range=120, lose=240, preferred=0, score=170, drops=[energy(0.4)], light=AMETHYST, radius=24)
    # L'ostinet avant le gardien : il est son appel.
    return [rigodon, ostinet, octrave, pavane, sarabande, syncope, tocsine, quadrille]


def horloge_sans_aiguilles():
    # attack_range 150 fixe sa place d'arrêt (105 px) : les réponses dos au mur de la fiche en dépendent. Le range d'un
    # slam et d'un leap est aussi la longueur de ses ondes ; count 3 et spread 70 de la volée donnent la danse.
    attacks = [
        _atk("l_heure_pile", "L'heure pile", "slam", 2, 180, 0.8, 0.4, 0.25, 2.0, "telegraph_pile", "pile",
             projectileSpeed=150, knockback=250),
        _atk("volee_felee", "Volée fêlée", "arc", 1, 240, 0.8, 1.25, 0.25, 1.8, "telegraph_volee", "volee",
             projectile="timbre_fele", count=3, spread=70, bursts=4, burstInterval=0.4, origin=[8, -100],
             sound="sounds/story_gong.wav", **TIMBRE),
        # duration 1,1 et non 1,2 : à 1,2 le moteur ajoute un quatrième rang.
        _atk("roue_de_compte", "Roue de compte", "spiral", 1, 440, 0.8, 1.1, 0.3, 2.0, "telegraph_roue", "roue",
             duration=1.1, arms=4, spread=45, burstInterval=0.4, projectile="dent_de_compte", projectileSpeed=110,
             projectileRadius=5, knockback=150, hitEffect="charge_spark", sound="sounds/lever.wav"),
        _atk("petites_heures", "Les petites heures", "summon", 0, 900, 0.8, 0.4, 0.4, 9.0, "telegraph_appel", "summon",
             summonId="ostinet", summonCount=1, maxSummoned=2, sound="sounds/story_gong.wav"),
        _atk("saut_de_l_heure", "Saut de l'heure", "leap", 2, 320, 0.8, 0.4, 0.25, 2.8, "telegraph_saut", "saut",
             minRange=110, projectileSpeed=160, lead=0.6, leapTime=0.8, knockback=250),
        _atk("minute_volee", "La minute volée", "well", 1, 640, 0.8, 2.4, 0.4, 7.0, "telegraph_minute", "minute",
             pull=80, radius=20, duration=2.4, knockback=200),
        _atk("treizieme_coup", "Le treizième coup", "projectile", 2, 900, 1.6, 0.4, 0.4, 5.6, "telegraph_treize", "treize",
             minRange=90, projectile="treizieme_coup", projectileSpeed=95, count=1, spread=0, gravity=0, homing=0.9,
             homingTime=3.2, lead=0, projectileRadius=7, origin=[8, -100], knockback=230, hitEffect="projectile_burst",
             sound="sounds/supernova.wav"),
    ]
    d = enemy("horloge_sans_aiguilles", "L'Horloge sans aiguilles",
              "La ville a oublié l'heure qu'il est. Elle, non : elle la frappe.",
              "miniboss", [80, 76], 110, attacks, movement="guard", speed=52, chase=1.25, contact=2, knockback=1,
              detect=360, attack_range=150, lose=2000, preferred=100, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=7500, drops=[health(1.0), energy(1.0)], light=AMETHYST, radius=110,
              sounds=sounds(death="boss_roar", alert="story_gong"), los=False)
    # telegraphMultiplier = speedMultiplier : l'annonce garde ses deux temps d'un bout à l'autre, seul le silence raccourcit.
    d["boss"] = {"title": "L'HORLOGE SANS AIGUILLES, CELLE QU'ON COMPTE", "barColor": AMETHYST, "enrageTime": 75,
                 "phases": [
        phase("Le quart", 1.0, ["l_heure_pile", "volee_felee", "roue_de_compte", "saut_de_l_heure"], lightColor=AMETHYST),
        phase("La demie", 0.66, ["l_heure_pile", "volee_felee", "roue_de_compte", "saut_de_l_heure", "petites_heures"],
              1.1, 0.8, "L'horloge sonne la demie, et ses petites heures se réveillent !", telegraph=1.1,
              lightColor=AMETHYST_PALE),
        phase("L'heure pleine", 0.33,
              ["l_heure_pile", "volee_felee", "saut_de_l_heure", "petites_heures", "minute_volee", "treizieme_coup"],
              1.2, 0.72, "L'heure pleine ! L'Horloge sans aiguilles frappe deux fois de suite, et il y aura un "
              "treizième coup.", combo=2, telegraph=1.2, lightColor=AMETHYST_WHITE),
    ]}
    # Le cœur, dans le globe : de 48 à 56 px de son centre, en sautant. Les marteaux et les poids sont un blindage.
    normal = {"role": "normal", "damage": 1}
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "verre": dict(normal), "arche": dict(normal), "socle": dict(normal),
        "marteaux": {"role": "armour", "damage": 0.5}, "poids": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== les cavernes de cristal
ECLAT = dict(projectile="eclat_prisme", gravity=0, projectileRadius=4, hitEffect="crystal_shatter",
             sound="sounds/ice_shatter.wav")


def cristal():
    """Septième région préparée (2.24x), « Les Cavernes de cristal » : huit créatures, chacune une règle de la région. Elles
    restent hors du monde tant que la région n'est pas ouverte (tools/levelgen/outremonde_cristal.py, OUVERTE)."""
    # Écho de Nova : il refait le chemin de Nova 1,3 s derrière elle ; son attaque ne sert que dans les éditeurs (l'écho ne
    # choisit rien), son contact blesse.
    refletin = enemy(
        "refletin", "Reflétin",
        "Un éclat de miroir qui a gardé ton reflet. Il refait ton chemin, une seconde derrière toi : ne reviens pas sur tes pas.",
        "ground", [14, 22], 2,
        [_atk("coup_de_miroir", "Coup de miroir", "melee", 1, 22, 0.5, 0.16, 0.5, 1.8, *CLASSIC, knockback=150,
              sound="sounds/ice_shatter.wav")],
        speed=60, chase=1.0, knockback=0, detect=160, attack_range=22, lose=240, preferred=40, score=110,
        drops=[energy(0.25)], light=QUARTZ, radius=18)
    refletin["shadow"] = {"delay": 1.3, "destructible": True}
    # La mèche au premier coup, en chaîne : la frapper, c'est reculer ; une géode qui éclate fait éclater ses voisines.
    geodine = enemy(
        "geodine", "Géodine",
        "Une géode qui marche sur ses pointes. Au premier coup elle se fend, et trois secondes plus tard elle éclate, avec "
        "toutes ses sœurs autour.",
        "ground", [22, 18], 4,
        [_atk("ecornure", "Écornure", "melee", 1, 26, 0.6, 0.2, 0.6, 2.2, *CLASSIC, knockback=160,
              sound="sounds/shell_shatter.wav")],
        speed=18, chase=1.0, knockback=0.5, detect=150, attack_range=26, lose=220, preferred=40, score=150,
        drops=[energy(0.3)], light=QUARTZ, radius=22)
    geodine["fuse"] = {"seconds": 3, "trigger": "hit", "radius": 56, "damage": 2, "knockback": 280, "chain": True,
                       "effect": "crystal_shatter", "sound": "sounds/ice_shatter.wav"}
    # Une balle de quartz : Nova qui lui tombe sur la tête rebondit haut (les corniches des salles l'attendent).
    ricochelle = enemy(
        "ricochelle", "Ricochelle",
        "Une bille de quartz qui ne s'arrête jamais. Sur ses flancs elle coupe ; sur sa tête, elle te renvoie très haut.",
        "fast", [14, 14], 3,
        [_atk("arete_vive", "Arête vive", "melee", 1, 24, 0.35, 0.2, 0.4, 2.0, *CLASSIC, knockback=170,
              sound="sounds/ice_shatter.wav")],
        movement="bounce", speed=96, chase=1.0, knockback=0.3, detect=160, attack_range=24, lose=240, preferred=40,
        score=140, drops=[energy(0.25)], light=QUARTZ, radius=18)
    ricochelle["bounce"] = {"angle": 55, "gain": 6, "maxSpeed": 160, "bouncyTop": True, "boost": 480}
    # Le rayon part à 15 px du sol : on le saute, ou l'on s'accroupit derrière un rebord.
    lentillard = enemy(
        "lentillard", "Lentillard",
        "Une lentille enchâssée dans la roche. Elle rassemble la lumière de la caverne, puis la rend d'un seul trait.",
        "turret", [24, 26], 5,
        [_atk("trait_de_lentille", "Trait de lentille", "laser", 1, 300, 1.0, 0.8, 0.8, 3.2, *CLASSIC, laserLength=300,
              sweepDegrees=0, origin=[9, -15], color=QUARTZ, beamTexture="prism", beamWidth=10, knockback=170,
              sound="sounds/laser_fire.wav", telegraphSound="sounds/laser_charge.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=300, attack_range=300, lose=340,
        preferred=0, score=200, drops=[energy(0.35)], light=QUARTZ, radius=26)
    # Un seul rebond : le trait part vers le sol devant Nova et remonte sur elle ; son trajet se montre avant.
    prismouche = enemy(
        "prismouche", "Prismouche",
        "Une mouche dont les ailes sont deux prismes. Elle plie la lumière et la renvoie contre les murs.",
        "flying", [18, 14], 3,
        [_atk("rayon_plie", "Rayon plié", "prism", 1, 220, 0.9, 0.5, 0.6, 3.4, *CLASSIC, laserLength=260, bounces=1,
              arms=0, beamTexture="prism", beamWidth=8, color="#ff9be6", origin=[5, -7], knockback=150,
              sound="sounds/prism.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=58, chase=1.0, knockback=0.4, detect=200,
        attack_range=220, lose=280, preferred=110, score=180, drops=[energy(0.3)], light="#ff9be6", radius=24)
    # L'aura attire (70 px/s, moins vite qu'on ne court) vers un cœur qui brûle (16 px) ; son onde repousse.
    plasmide = enemy(
        "plasmide", "Plasmide",
        "Une bulle de plasma qui flotte entre les cristaux. Elle t'attire doucement vers son cœur : ne t'arrête pas près "
        "d'elle.",
        "flying", [20, 20], 4,
        [_atk("onde_de_plasma", "Onde de plasma", "ring", 1, 100, 0.9, 1.0, 0.9, 3.8, *CLASSIC, projectileSpeed=90,
              radius=100, spread=80, knockback=190, sound="sounds/prism.wav")],
        flying=True, movement="fly", reaction="chase", speed=30, chase=1.0, knockback=0.6, detect=180,
        attack_range=100, lose=260, preferred=60, score=190, drops=[energy(0.35)], light=PLASMA, radius=30)
    plasmide["pullAura"] = {"radius": 110, "strength": 70, "coreRadius": 16, "coreDamage": 1}
    return [
        refletin, geodine, ricochelle, lentillard, prismouche, plasmide,
        # Le pas de lumière l'amène à côté de Nova (radius 44) : il réapparaît, puis frappe ; se retourner à temps.
        enemy("clignotin", "Clignotin",
              "Un petit veilleur de cristal qui ne marche presque jamais : il s'éteint ici et se rallume à côté de toi.",
              "ground", [16, 20], 3,
              [_atk("pas_de_lumiere", "Pas de lumière", "blink", 1, 240, 0.8, 0.4, 1.0, 4.2, *CLASSIC, minRange=70,
                    radius=44, knockback=200, projectile="eclat_prisme", sound="sounds/teleport_in.wav"),
               _atk("taille_vive", "Taille vive", "melee", 1, 26, 0.45, 0.18, 0.5, 1.8, *CLASSIC, knockback=170,
                    sound="sounds/ice_shatter.wav")],
              speed=24, chase=1.0, knockback=0.2, detect=200, attack_range=240, lose=280, preferred=40, score=170,
              drops=[energy(0.3)], light=QUARTZ, radius=22),
        # Absorbeur : les tirs, l'Onde et le Tir chargé le soignent ; l'épée et le Dash le fendent.
        enemy("drusard", "Drusard",
              "Une druse lourde qui boit la lumière : tes tirs le soignent. L'épée, elle, le fend.",
              "heavy", [34, 30], 8,
              [_atk("eboulis", "Éboulis", "slam", 2, 90, 0.85, 0.3, 0.9, 3.0, *CLASSIC, projectileSpeed=130,
                    knockback=230)],
              speed=22, chase=1.1, contact=2, knockback=0.9, detect=170, attack_range=90, lose=250, preferred=50,
              mult={"projectile": -1, "wave": -1, "charge_shot": -1}, score=240, drops=[energy(0.4)], light=QUARTZ,
              radius=28),
    ]


# ====================================================================== le gardien des cavernes de cristal
def le_prisme():
    # attack_range 140 comme les deux gardiens d'avant : il s'arrête à 98 px de Nova, d'où le coup de facette se recule.
    attacks = [
        _atk("coup_de_facette", "Coup de facette", "melee", 2, 60, 0.85, 0.25, 0.65, 2.6, "telegraph_facette", "facette",
             knockback=300, sound="sounds/shell_shatter.wav"),
        _atk("rayon_brise", "Rayon brisé", "prism", 2, 520, 1.0, 0.6, 0.6, 4.0, "telegraph_rayon", "rayon",
             laserLength=480, bounces=2, arms=0, beamTexture="prism", beamWidth=14, color=QUARTZ, origin=[0, -58],
             knockback=220, sound="sounds/prism.wav"),
        _atk("eclats_de_facette", "Éclats de facette", "spread", 1, 380, 0.75, 0.6, 0.55, 2.8, "telegraph_eclats",
             "eclats", projectileSpeed=200, count=3, spread=26, bursts=2, burstInterval=0.35, lead=0, origin=[24, -62],
             knockback=140, **ECLAT),
        _atk("pluie_d_eclats", "Pluie d'éclats", "rain", 1, 1200, 0.85, 1.8, 0.5, 3.0, "telegraph_pluie", "pluie",
             projectileSpeed=180, count=9, spread=48, stagger=0.15, rainHeight=110, lead=0.5, knockback=130,
             warningEffect="eruption_warning_ice", **ECLAT),
        _atk("pas_de_lumiere", "Pas de lumière", "blink", 2, 620, 0.85, 0.4, 1.2, 5.0, "telegraph_pas", "pas",
             minRange=110, radius=56, knockback=240, projectile="eclat_prisme", sound="sounds/teleport_in.wav"),
        # Balayage de 80° : il part du sol devant lui et monte ; sous le rayon, à plat, on attend qu'il passe.
        _atk("faisceau_tournant", "Faisceau tournant", "laser", 2, 360, 1.1, 1.2, 0.8, 4.4, "telegraph_rayon", "rayon",
             laserLength=360, sweepDegrees=80, origin=[0, -58], color="#ff9be6", beamTexture="plasma", beamWidth=12,
             knockback=200, sound="sounds/laser_fire.wav", telegraphSound="sounds/laser_charge.wav"),
        _atk("reflets", "Reflets", "mirror", 0, 900, 0.75, 0.3, 0.4, 12.0, "telegraph_pas", "pas", duration=6.0,
             projectile="eclat_prisme", count=1),
        _atk("couronne_prismatique", "Couronne prismatique", "ring", 1, 160, 1.0, 1.2, 0.8, 4.0, "telegraph_couronne",
             "couronne", projectileSpeed=110, radius=150, spread=90, knockback=190, sound="sounds/prism.wav"),
    ]
    d = enemy("le_prisme", "Le Prisme",
              "La première lumière tombée au fond du monde s'est prise dans un cristal, et le cristal s'est mis à penser. Il "
              "la garde, et la plie contre qui s'approche.",
              "miniboss", [56, 84], 96, attacks, movement="guard", speed=44, chase=1.25, contact=2, knockback=1,
              detect=360, attack_range=140, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=7500, drops=[health(1.0), energy(1.0)], light=QUARTZ, radius=120,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE PRISME, LA LUMIÈRE CAPTIVE DES CAVERNES", "barColor": "#4fc8d8", "enrageTime": 75,
                 "phases": [
        phase("La lumière captive", 1.0, ["coup_de_facette", "rayon_brise", "eclats_de_facette", "pluie_d_eclats"],
              lightColor=QUARTZ),
        phase("Les reflets", 0.66,
              ["coup_de_facette", "rayon_brise", "faisceau_tournant", "reflets", "pas_de_lumiere"], 1.1, 0.86,
              "Le Prisme se dédouble : un seul des reflets est vrai, et son rayon balaie la caverne !",
              telegraph=1.1, lightColor="#ff9be6"),
        phase("Le cristal se fend", 0.33,
              ["coup_de_facette", "rayon_brise", "eclats_de_facette", "pluie_d_eclats", "faisceau_tournant",
               "pas_de_lumiere", "couronne_prismatique"], 1.2, 0.7,
              "Le cristal se fend : le Prisme frappe coup sur coup ! Garde ta place, et lis ses rayons.",
              combo=2, telegraph=1.2, lightColor=QUARTZ_HOT),
    ]}
    # Le cœur, au milieu des facettes, se prend de face ; les facettes du bas sont un blindage.
    normal = {"role": "normal", "damage": 1}
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": dict(normal), "couronne": dict(normal),
        "facettes": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# 2.222 : plus loin du Seuil, chaque créature des Racines qui attaque gagne une attaque plus forte, la même bête qui
# frappe plus large (mêmes poses, mêmes tirs) : « outremondeDes » est le palier de distance (20 salles chacun, 2 : à 40
# salles, 3 : à 60) dès lequel elle s'en sert (Enemy::keepAttacks). Le site peut en choisir d'autres, palier par palier
# (Admin › Config › Créatures selon la distance).
def _plus_loin(base, **k):
    a = dict(base)
    a.update(k)
    return a


def racines_seigneurs():
    """2.232 : cinq boss de plus aux Racines (dix avec le gardien et les quatre champions), ceux du type de salle « Le
    seigneur des lieux » : chacun joue d'une règle de boss que le moteur sait déjà (la cage, la crue, le puits, les doubles
    et la fonte, la charge et le bond), dans une arène taillée pour elle. Comme les champions : `bossKind` champion, deux
    phases, le vif de L'Écorcé (2 500 points)."""
    def seigneur(id, name, title, desc, size, hp, attacks, phases, light, **kw):
        d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=360, lose=2000,
                  score=2500, drops=[health(1.0), energy(1.0)], light=light, radius=90, los=False, **kw)
        d["boss"] = {"title": title, "barColor": light, "enrageTime": 70, "phases": phases}
        d["bossKind"] = "champion"
        return d

    ronciere = seigneur(
        "ronciere", "La Roncière", "LA RONCIÈRE, CŒUR DU RONCIER",
        "Un roncier qui a pris racine dans toute une salle : il t'enferme entre deux murs de ronces, puis fouette ce "
        "qu'il tient.", [48, 40], 36,
        [_atk("fouet_de_ronces", "Fouet de ronces", "melee", 2, 60, 0.6, 0.25, 0.8, 2.6, *CLASSIC, knockback=240),
         _atk("volee_d_epines", "Volée d'épines", "spread", 1, 620, 0.7, 0.25, 0.6, 2.8, "telegraph_volee", "volee",
              projectile="epine_ronce", projectileSpeed=230, count=5, spread=50, projectileRadius=4, origin=[14, -26],
              knockback=150, hitEffect="spores"),
         _atk("cage_de_ronces", "Cage de ronces", "cage", 1, 900, 0.9, 0.2, 0.7, 7.5, "telegraph_cage", "cage",
              duration=3.6, radius=110, height=120, knockback=200, projectile="epine_ronce", projectileSpeed=120,
              burstInterval=0.4),
         _atk("ronce_tracante", "Ronce traçante", "tracker", 1, 640, 0.8, 0.2, 0.6, 4.5, "telegraph_tracante",
              "tracante", projectile="root_spike", projectileSpeed=110, duration=2.6, radius=12, height=40,
              hitEffect="eruption_spore", knockback=200)],
        [phase("Ronce close", 1.0, ["fouet_de_ronces", "volee_d_epines", "cage_de_ronces"], lightColor=GREEN),
         phase("Ronces folles", 0.5, ["fouet_de_ronces", "volee_d_epines", "cage_de_ronces", "ronce_tracante"], 1.15, 0.9,
               "La Roncière se hérisse : ses ronces courent sous la terre !", lightColor=PINK)],
        PINK, movement="guard", speed=50, chase=1.2, attack_range=140, preferred=120, mult={"charge_shot": 1.3},
        sounds=sounds(death="boss_roar", alert="boss_roar"))
    grand_gui = seigneur(
        "grand_gui", "Le Grand Gui", "LE GRAND GUI, BOULE DES HAUTES BRANCHES",
        "Une boule de gui grosse comme une hutte, pendue à rien : ses baies gluantes collent aux pieds, et son cœur "
        "attire tout ce qui passe.", [44, 40], 36,
        [_atk("pluie_de_baies", "Pluie de baies", "rain", 1, 1100, 0.7, 0.3, 0.5, 1.6, *CLASSIC, projectileSpeed=120,
              count=5, spread=40, lead=0.8, rainHeight=100, knockback=150, projectile="baie_gui", gravity=0,
              projectileRadius=5, slow=0.5, slowDuration=1.0, warningEffect="eruption_warning_spore", hitEffect="spores",
              **SPIT),
         _atk("couronne_de_gui", "Couronne de gui", "orbit", 1, 90, 0.8, 2.0, 0.9, 2.4, "telegraph_couronne",
              "couronne", count=4, spread=115, radius=56, duration=2.0, projectileRadius=5, knockback=150,
              projectile="baie_gui"),
         _atk("graine_collante", "Graine collante", "projectile", 1, 400, 0.8, 0.3, 0.7, 5.0, "telegraph_graine",
              "graine", minRange=40, projectileSpeed=80, count=2, spread=30, homing=2.2, homingTime=3.0, origin=[0, 14],
              knockback=140, projectile="baie_gui", projectileRadius=5, slow=0.5, slowDuration=1.0,
              hitEffect="spores", **SPIT),
         _atk("baies_gluantes", "Baies gluantes", "well", 1, 520, 0.9, 0.2, 0.7, 3.5, "telegraph_baies", "baies",
              pull=80, radius=22, duration=3.5, knockback=220)],
        [phase("Gui pendu", 1.0, ["pluie_de_baies", "couronne_de_gui", "baies_gluantes"], lightColor=GREEN),
         phase("Gui mûr", 0.5, ["pluie_de_baies", "couronne_de_gui", "baies_gluantes", "graine_collante"], 1.1, 0.9,
               "Le Grand Gui mûrit : ses graines te cherchent !", lightColor="#f2ffd0")],
        "#f2ffd0", flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.1, attack_range=240,
        preferred=110, mult={"wave": 1.3}, sounds=sounds(death="slime_split", alert="boss_roar"))
    pleure_seve = seigneur(
        "pleure_seve", "Le Pleure-Sève", "LE PLEURE-SÈVE, CELUI QUI SANGLOTE",
        "Un vieux tronc fendu qui pleure de la sève acide : quand il sanglote, toute la salle s'en remplit. Grimpe et "
        "attends qu'elle redescende.", [50, 56], 38,
        [_atk("coup_de_tronc", "Coup de tronc", "slam", 2, 140, 0.8, 0.3, 0.9, 3.0, *CLASSIC, projectileSpeed=180,
              knockback=240),
         _atk("larmes_de_seve", "Larmes de sève", "rain", 1, 1100, 0.8, 0.3, 0.5, 3.6, "telegraph_larmes", "larmes",
              projectileSpeed=80, count=5, spread=50, lead=0.6, rainHeight=110, knockback=150, **BULLE),
         _atk("crue_de_seve", "Crue de sève", "flood", 1, 2000, 1.1, 0.5, 0.6, 11.0, "telegraph_crue", "crue",
              duration=3.5, height=56, look="acid"),
         _atk("onde_de_resine", "Onde de résine", "ring", 1, 140, 0.95, 1.15, 0.9, 4.5, "telegraph_onde", "onde",
              projectileSpeed=100, radius=140, spread=88, knockback=170, projectile="bulle_seve")],
        [phase("Sève lente", 1.0, ["coup_de_tronc", "larmes_de_seve", "crue_de_seve"], lightColor=AMBER),
         phase("Sanglots", 0.5, ["coup_de_tronc", "larmes_de_seve", "crue_de_seve", "onde_de_resine"], 1.15, 0.9,
               "Le Pleure-Sève sanglote : sa résine roule en ondes !", lightColor=GREEN)],
        AMBER, movement="guard", speed=30, chase=1.2, attack_range=150, preferred=130, mult={"melee": 1.3},
        sounds=sounds(death="boss_roar", alert="boss_roar"))
    coprin = seigneur(
        "coprin", "Le Coprin", "LE COPRIN, CHAPEAU D'ENCRE",
        "Un grand champignon dont le chapeau fond en encre : il se défait pour reparaître ailleurs, et laisse derrière "
        "lui des coprins qui lui ressemblent.", [36, 48], 34,
        [_atk("nuage_d_encre", "Nuage d'encre", "cloud_shot", 1, 560, 0.65, 0.25, 0.7, 2.0, *CLASSIC,
              projectile="encre", projectileSpeed=260, gravity=420, count=1, spread=0, lead=0.7, radius=40,
              duration=3.0, look="ink", projectileRadius=6, origin=[6, -36], knockback=150, hitEffect="spores", **SPIT),
         _atk("spirale_d_encre", "Spirale d'encre", "spiral", 1, 160, 0.8, 0.2, 0.6, 2.8, "telegraph_spirale",
              "spirale", projectile="goutte_encre", projectileSpeed=80, arms=3, spread=14, burstInterval=0.3, duration=1.8,
              projectileRadius=4, knockback=130),
         _atk("fonte_d_encre", "Fonte d'encre", "blink", 2, 620, 0.85, 0.4, 1.2, 4.0, "telegraph_fonte", "fonte",
              minRange=100, radius=50, knockback=240, projectile="goutte_encre", sound="sounds/burrow.wav"),
         _atk("coprins_jumeaux", "Coprins jumeaux", "mirror", 0, 900, 0.75, 0.3, 0.4, 12.0, "telegraph_jumeaux",
              "jumeaux", duration=6.0, projectile="goutte_encre", count=1)],
        [phase("Chapeau clos", 1.0, ["nuage_d_encre", "spirale_d_encre", "fonte_d_encre"], lightColor="#b9a8ff"),
         phase("Encre vive", 0.5, ["nuage_d_encre", "spirale_d_encre", "fonte_d_encre", "coprins_jumeaux"], 1.1, 0.9,
               "Le Coprin se dédouble : lequel est le vrai ?", lightColor=PINK)],
        "#b9a8ff", movement="guard", reaction="keepDistance", speed=30, chase=1.1, attack_range=200, preferred=120,
        mult={"charge_shot": 1.2, "wave": 1.2}, sounds=sounds(death="slime_split", alert="boss_roar"))
    lucane = seigneur(
        "lucane", "Le Lucane", "LE LUCANE, CORNES DE CERF",
        "Un lucane plus grand qu'un chariot, cuirassé de noyer : il charge tête basse, s'envole lourdement pour "
        "retomber sur toi, et son vrombissement te repousse.", [56, 40], 38,
        [_atk("coup_de_pince", "Coup de pince", "melee", 2, 50, 0.6, 0.25, 0.8, 2.4, *CLASSIC, knockback=250),
         _atk("ruee_des_mandibules", "Ruée des mandibules", "charge", 2, 420, 0.85, 0.7, 1.6, 3.6, "telegraph_ruee",
              "ruee", minRange=90, lungeSpeed=210, knockback=260),
         _atk("envol_lourd", "Envol lourd", "leap", 2, 560, 0.6, 1.6, 0.6, 5.0, "telegraph_envol", "envol",
              minRange=60, projectileSpeed=200, lead=0.9, leapTime=0.8, knockback=260),
         _atk("vrombissement", "Vrombissement", "gust", 1, 200, 0.9, 2.0, 0.9, 5.0, "telegraph_vrombissement",
              "vrombissement", pull=110, duration=2.0, burstInterval=0.7, count=1, spread=8, projectileSpeed=60,
              knockback=150, projectile="souffle_elytre")],
        [phase("Tête basse", 1.0, ["coup_de_pince", "ruee_des_mandibules", "envol_lourd"], lightColor=AMBER),
         phase("Élytres ouverts", 0.5, ["coup_de_pince", "ruee_des_mandibules", "envol_lourd", "vrombissement"], 1.15,
               0.9, "Le Lucane ouvre ses élytres : il vrombit !", lightColor=PINK)],
        AMBER, movement="guard", speed=34, chase=1.3, attack_range=160, preferred=140, mult={"charge_shot": 1.3},
        sounds=sounds(death="boss_roar", alert="boss_roar"))
    return [ronciere, grand_gui, pleure_seve, coprin, lucane]


# 31 décembre : le cri de chaque région ouverte (tools/assetgen/audio/sfx/outremonde.py), à la place du rugissement de la
# campagne, quand un de ses boss voit Nova et quand il tombe. Un son n'est pas une règle : la simulation ne change pas.
CRIS = {r: "sounds/roar_%s.wav" % r for r in ("racines", "nuages", "sables", "forge", "conduits", "lacs",
                                             "cite", "ciel", "cristal", "coeur")}  # et (31 décembre) les régions encore fermées


def cri_de_region(d, region):
    if d.get("family") != "miniboss" or region not in CRIS:
        return
    for k in ("alert", "death"):
        if d.get("sounds", {}).get(k) == "sounds/boss_roar.wav":
            d["sounds"][k] = CRIS[region]


def racines_plus_loin(d):
    first = d["attacks"][0] if d.get("attacks") else None
    more = {
        "akene": lambda a: _plus_loin(a, id="volee_aigrettes", name="Volée d'aigrettes", count=3, spread=24, homing=2.4,
                                      cooldown=4.6, outremondeDes=2),
        "aubier": lambda a: _plus_loin(a, id="charge_de_bardeau", name="Charge de bardeau", type="charge", range=84,
                                       minRange=24, lungeSpeed=150, active=0.7, cooldown=3.6, outremondeDes=2),
        "baliveau": lambda a: _plus_loin(a, id="grappe_de_drupes", name="Grappe de drupes", count=3, spread=18,
                                         cooldown=4.2, outremondeDes=2),
        "bogue": lambda a: _plus_loin(a, id="roulade_furieuse", name="Roulade furieuse", range=130, lungeSpeed=240,
                                      active=1.1, cooldown=3.8, outremondeDes=3),
        "couvain": lambda a: _plus_loin(a, id="grand_envol", name="Grand envol", summonCount=3, maxSummoned=4,
                                        cooldown=7.0, telegraph=1.2, outremondeDes=3),
        "greffon": lambda a: _plus_loin(a, id="grand_bond_greffe", name="Grand bond greffé", range=96,
                                        lungeSpeed=230, cooldown=3.4, outremondeDes=2),
        "lumignon": lambda a: _plus_loin(a, id="chapelet_de_seve", name="Chapelet de sève", count=5, spread=40,
                                         cooldown=4.0, outremondeDes=2),
        "marcotte": lambda a: _plus_loin(a, id="taillis", name="Taillis", count=5, spread=24, cooldown=4.2,
                                         outremondeDes=3),
        "phyllie": lambda a: _plus_loin(a, id="pique_tournoyant", name="Piqué tournoyant", range=160, lungeSpeed=300,
                                        cooldown=3.0, outremondeDes=2),
        "radicelle": lambda a: _plus_loin(a, id="pincee_enracinee", name="Pincée enracinée", range=24, slow=0.5,
                                          slowDuration=1.2, cooldown=2.4, outremondeDes=2),
        "samarelle": lambda a: _plus_loin(a, id="averse_de_samares", name="Averse de samares", count=5, spread=40,
                                          cooldown=4.6, outremondeDes=3),
        "souchard": lambda a: _plus_loin(a, id="souche_tremblante", name="Souche tremblante", range=120, telegraph=1.0,
                                         cooldown=4.0, outremondeDes=3),
        "volubile": lambda a: _plus_loin(a, id="volutes_en_eventail", name="Volutes en éventail", count=3, spread=30,
                                         cooldown=3.8, outremondeDes=2),
        # Les ronces (2.223) : le Ronceau change d'arme plus loin, ses ronces jaillissent du sol sur toute sa portée.
        "ronceau": lambda a: dict(_atk("ronces_du_sol", "Ronces du sol", "eruption", 1, 120, 1.0, 0.3, 0.8, 4.2, *CLASSIC,
                                       minRange=30, projectileSpeed=150, gravity=205, count=3, spread=30, lead=0.18,
                                       projectileRadius=5, knockback=180, **POUSSE), outremondeDes=3),
        "epinette": lambda a: _plus_loin(a, id="haie_d_epines", name="Haie d'épines", count=4, spread=26, cooldown=4.0,
                                         outremondeDes=2),
        "murelle": lambda a: _plus_loin(a, id="averse_de_mures", name="Averse de mûres", count=5, spread=40, cooldown=4.4,
                                        outremondeDes=3),
        # La troisième vague (2.225).
        "glandin": lambda a: _plus_loin(a, id="grand_saut_de_gland", name="Grand saut de gland", range=200,
                                        cooldown=3.6, outremondeDes=2),
        "strobile": lambda a: _plus_loin(a, id="pluie_d_ecailles", name="Pluie d'écailles", count=5, spread=44,
                                         cooldown=3.8, outremondeDes=2),
        "crosselle": lambda a: _plus_loin(a, id="crosse_deployee", name="Crosse déployée", range=104, cooldown=3.4,
                                          outremondeDes=2),
        "chardonne": lambda a: _plus_loin(a, id="eventail_d_epines", name="Éventail d'épines", type="spread", count=3,
                                          spread=22, cooldown=3.4, outremondeDes=2),
        "morillon": lambda a: _plus_loin(a, id="nuage_du_morillon", name="Nuage du morillon", count=5, spread=30,
                                         cooldown=4.0, outremondeDes=3),
        "tracante": lambda a: _plus_loin(a, id="racine_affamee", name="Racine affamée", projectileSpeed=130,
                                         cooldown=3.0, outremondeDes=2),
        "vesseloup": lambda a: _plus_loin(a, id="grande_bouffee", name="Grande bouffée", radius=160,
                                          projectileSpeed=110, cooldown=4.6, outremondeDes=3),
        "rossolis": lambda a: _plus_loin(a, id="glu_tenace", name="Glu tenace", pull=110, duration=2.2, cooldown=6.5,
                                         outremondeDes=3),
        "lucelle": lambda a: _plus_loin(a, id="trois_lueurs", name="Trois lueurs", type="spread", count=3, spread=20,
                                        cooldown=3.2, outremondeDes=2),
        "cetoine": lambda a: _plus_loin(a, id="charge_de_cetoine", name="Charge de cétoine", range=180, lungeSpeed=320,
                                        cooldown=3.4, outremondeDes=2),
        "eventaille": lambda a: _plus_loin(a, id="bourrasque", name="Bourrasque", pull=130, duration=2.6,
                                           cooldown=5.0, outremondeDes=2),
        "pollinelle": lambda a: _plus_loin(a, id="couronne_pleine", name="Couronne pleine", count=4, cooldown=4.0,
                                           outremondeDes=2),
        # 2.227, la quatrième vague
        "gousset": lambda a: _plus_loin(a, id="gousse_pleine", name="Gousse pleine", split=5, splitSpread=30,
                                        cooldown=3.6, outremondeDes=2),
        "ortille": lambda a: _plus_loin(a, id="ortie_brulante", name="Ortie brûlante", range=56, slow=0.4,
                                        slowDuration=2.2, cooldown=2.8, outremondeDes=2),
        "libelline": lambda a: _plus_loin(a, id="pique_eclair", name="Piqué éclair", range=150, lungeSpeed=480,
                                          cooldown=2.8, outremondeDes=2),
        "bourdonne": lambda a: _plus_loin(a, id="trois_pelotes", name="Trois pelotes", count=3, spread=30,
                                          cooldown=3.8, outremondeDes=2),
        "resinelle": lambda a: _plus_loin(a, id="jet_balaye", name="Jet balayé", range=110, laserLength=110,
                                          sweepDegrees=50, cooldown=3.4, outremondeDes=3),
        "lierrette": lambda a: _plus_loin(a, id="grappe_de_glu", name="Grappe de glu", count=3, spread=18,
                                          cooldown=3.8, outremondeDes=2),
        "meandrine": lambda a: _plus_loin(a, id="double_meandre", name="Double méandre", count=2, spread=16,
                                          wave=20, cooldown=3.4, outremondeDes=2),
        "bardane": lambda a: _plus_loin(a, id="capitules_en_grappe", name="Capitules en grappe", count=3,
                                        spread=20, cooldown=3.8, outremondeDes=2),
        "ecussonne": lambda a: _plus_loin(a, id="charge_d_ecusson", name="Charge d'écusson", range=140,
                                          lungeSpeed=300, cooldown=3.4, outremondeDes=2),
        "brumille": lambda a: _plus_loin(a, id="spirale_epaisse", name="Spirale épaisse", arms=5, duration=2.0,
                                         cooldown=5.0, outremondeDes=3),
        # 2.231, la cinquième vague
        "impatiente": lambda a: _plus_loin(a, id="cosse_tendue", name="Cosse tendue", range=36, cooldown=1.8,
                                           outremondeDes=2),
        "belladone": lambda a: _plus_loin(a, id="bond_de_belladone", name="Bond de belladone", range=100,
                                          lungeSpeed=300, cooldown=2.4, outremondeDes=2),
        "virevolte": lambda a: _plus_loin(a, id="epines_folles", name="Épines folles", range=34, cooldown=1.6,
                                          outremondeDes=2),
        "bulbille": lambda a: _plus_loin(a, id="trois_bulbilles", name="Trois bulbilles", count=3, spread=24,
                                         cooldown=3.6, outremondeDes=2),
        "nepenthe": lambda a: _plus_loin(a, id="grande_levre", name="Grande lèvre", range=42, cooldown=2.0,
                                         outremondeDes=3),
        "guepine": lambda a: _plus_loin(a, id="pique_furieux", name="Piqué furieux", range=140, lungeSpeed=400,
                                        cooldown=2.6, outremondeDes=2),
        "noyelle": lambda a: _plus_loin(a, id="roulade_de_noyau", name="Roulade de noyau", range=100,
                                        lungeSpeed=280, cooldown=2.6, outremondeDes=2),
        "cuscute": lambda a: _plus_loin(a, id="fouet_tendu", name="Fouet tendu", range=60, cooldown=2.4,
                                        outremondeDes=2),
        "drageonne": lambda a: _plus_loin(a, id="rejet_soudain", name="Rejet soudain", range=40, cooldown=2.0,
                                          outremondeDes=3),
        "grillonne": lambda a: _plus_loin(a, id="grand_coup_de_patte", name="Grand coup de patte", range=120,
                                          lungeSpeed=320, cooldown=2.6, outremondeDes=2),
    }.get(d["id"])
    if first and more:
        d["attacks"].append(more(first))
    return d


# ====================================================================== les galeries de poussière
DUST, DUST_PALE, DUST_DARK = "#c4b49a", "#e6dccb", "#7a6c5c"  # la poussière, la soie, la poussière tassée
LUEUR, LUEUR_PALE, LUEUR_NOIRE = "#c8d0ff", "#eef0ff", "#5a5c8c"  # la lueur froide des bêtes du noir
FLOCON = dict(projectile="flocon", gravity=0, projectileRadius=5, hitEffect="slam_dust", sound="sounds/story_puff.wav")
FIL_SOIE = dict(projectile="fil", projectileRadius=4, hitEffect="slam_dust", sound="sounds/story_thread.wav")


def galeries():
    """Septième région, « Les Galeries de poussière » (`"outremonde": "galeries"`) : huit créatures du noir, faites de
    poussière, de soie et de lueurs, et leur gardien, Le Tisseur de poussière. Leurs tirs (flocon, fil, ecaille, lueur) :
    animations/outremonde_projectiles_galeries.json. Chacune a sa règle, déjà dans le moteur, tournée vers le noir : la
    poussière qui colle (poudrille, « slow »), la cage de soie (fileuse, « cage »), les lueurs perdues (leurrette,
    « mirror » : des doubles, un seul est vrai), le chant qu'on entend avant de voir (stridule, « ring » qui paralyse), celle
    qui te suit (suivante, « blink » : elle reparaît derrière toi), la boule qui ne craint que ce qui tombe d'en haut (roulecendre, « charge »
    et ses multiplicateurs), la couronne
    d'écailles (phalenuit, « orbit ») et le cocon qui éclot en fileuse s'il n'est pas brisé à temps (cocondre, « egg »).
    Dans le noir, tout ce qui chasse Nova suit d'abord le Leurre holographique (la tablette de la région)."""
    # La poussière colle : sa morsure ralentit un moment. Elle sautille (hop) : on la voit venir, même dans le noir.
    poudrille = enemy(
        "poudrille", "Poudrille",
        "Une pelote de poussière qui sautille sur six pattes de fil. Sa morsure colle : on en repart plus lentement.",
        "ground", [14, 12], 3,
        [_atk("morsure_poudreuse", "Morsure poudreuse", "melee", 1, 22, 0.45, 0.16, 0.5, 1.6, *CLASSIC, knockback=140,
              slow=0.6, slowDuration=1.2, sound="sounds/story_puff.wav")],
        movement="hop", hop=170, speed=38, chase=1.3, knockback=0.1, detect=130, attack_range=22, lose=220, preferred=60,
        score=90, drops=[energy(0.25)], light=LUEUR, radius=20)
    # Deux murs de soie de part et d'autre de Nova, des fils qui tombent entre : sortir avant qu'ils montent.
    fileuse = enemy(
        "fileuse", "Fileuse",
        "Une araignée de poussière pendue à son fil. Elle tend deux rideaux de soie autour de toi et laisse tomber ses "
        "fils entre eux : sors avant qu'ils se ferment.",
        "flying", [16, 16], 3,
        [_atk("rideaux_de_soie", "Rideaux de soie", "cage", 1, 200, 0.9, 1.6, 0.8, 5.0, *CLASSIC, radius=70, height=60,
              duration=1.6, count=3, burstInterval=0.45, projectileSpeed=90, knockback=130, **FIL_SOIE)],
        flying=True, movement="fly", reaction="keepDistance", speed=36, chase=1.0, knockback=0.3, detect=200,
        attack_range=200, lose=280, preferred=110, score=170, drops=[energy(0.3)], light=LUEUR, radius=26, los=False)
    # Les lueurs perdues : deux doubles d'elle, qui tirent aussi (dégâts réduits) ; un coup brise un double.
    leurrette = enemy(
        "leurrette", "Leurrette",
        "Un ver luisant qui flotte dans le noir. Quand tu approches, il y en a trois : une seule est vraie.",
        "flying", [12, 12], 3,
        [_atk("lueurs_perdues", "Lueurs perdues", "mirror", 0, 220, 0.8, 0.4, 0.6, 7.0, *CLASSIC, duration=6.0,
              sound="sounds/mirror_split.wav"),
         _atk("grain_de_lueur_froide", "Grain de lueur froide", "projectile", 1, 180, 0.6, 0.2, 0.6, 2.6, *CLASSIC,
              projectile="lueur", projectileSpeed=110, gravity=0, count=1, spread=0, lead=0, projectileRadius=4,
              knockback=110, hitEffect="hit_spark", sound="sounds/story_glow.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.1, knockback=0, detect=220,
        attack_range=220, lose=280, preferred=110, score=170, drops=[energy(0.3), health(0.1)], light=LUEUR_PALE,
        radius=40, los=False)
    # On l'entend avant de la voir : son chant part en anneau, avec une ouverture ; qui y reste est paralysé un instant.
    stridule = enemy(
        "stridule", "Stridule",
        "Un grillon des galeries aux longues antennes. Tu l'entends avant de le voir : son chant part en anneau, et "
        "il cloue sur place qui ne trouve pas l'ouverture.",
        "ground", [18, 14], 4,
        [_atk("chant_en_anneau", "Chant en anneau", "ring", 1, 120, 0.9, 1.1, 0.8, 4.2, *CLASSIC, projectileSpeed=95,
              radius=120, spread=80, stun=0.7, knockback=120, projectile="flocon", sound="sounds/story_sing.wav"),
         _atk("bond_du_grillon", "Bond du grillon", "leap", 1, 110, 0.6, 0.6, 0.6, 3.0, *CLASSIC, minRange=40, lead=0.4,
              leapTime=0.6, knockback=170)],
        movement="hop", hop=180, speed=40, chase=1.2, knockback=0.3, detect=200, attack_range=120, lose=260,
        preferred=80, score=200, drops=[energy(0.35)], light=LUEUR, radius=24, los=False,
        sounds=sounds(alert="story_sing"))
    # Celle qui te suit : une marque derrière toi, elle s'y montre et frappe autour d'elle. Se retourner à temps.
    suivante = enemy(
        "suivante", "Suivante",
        "Une silhouette de poussière qui ne te quitte pas. Elle se défait dans le noir et se refait juste derrière "
        "toi : retourne-toi à temps.",
        "ground", [14, 26], 4,
        [_atk("pas_dans_le_dos", "Pas dans le dos", "blink", 1, 240, 0.8, 0.3, 0.9, 3.6, *CLASSIC, radius=40,
              knockback=170, sound="sounds/shadow_step.wav")],
        speed=34, chase=1.2, knockback=0.4, detect=240, attack_range=240, lose=320, preferred=60, score=210,
        drops=[energy(0.35)], light=LUEUR_NOIRE, radius=22, los=False, sounds=sounds(alert="story_soul"))
    # Roulé en boule, il charge droit devant et reste sonné contre le mur (la charge du moteur dure alors 1,8 fois plus) ;
    # sa carapace encaisse mal ce qui tombe d'en haut (ground_pound) et bien le reste.
    roulecendre = enemy(
        "roulecendre", "Roulecendre",
        "Un cloporte de cendre tassée. Il se roule en boule et fonce droit devant ; sa carapace ne craint que ce qui "
        "lui tombe dessus.",
        "heavy", [24, 16], 7,
        [_atk("boule_de_cendre", "Boule de cendre", "charge", 1, 150, 0.75, 1.1, 1.1, 2.6, *CLASSIC, minRange=30,
              lungeSpeed=210, knockback=230, sound="sounds/story_stone.wav")],
        speed=22, chase=1.2, knockback=0.8, detect=170, attack_range=150, lose=250, preferred=60,
        mult={"melee": 0.5, "wave": 0.5, "ground_pound": 2.5}, score=230, drops=[energy(0.4), health(0.1)],
        light=DUST_DARK, radius=22, sounds=sounds(death="crumble"))
    # Une couronne de trois écailles qui tourne autour d'elle, puis un piqué : les phalènes cherchent la lumière.
    phalenuit = enemy(
        "phalenuit", "Phalénuit",
        "Une grande phalène poudrée, attirée par ta lumière. Ses écailles tournent autour d'elle en couronne, puis "
        "elle fond sur toi.",
        "flying", [20, 14], 3,
        [_atk("couronne_d_ecailles", "Couronne d'écailles", "orbit", 1, 80, 0.8, 2.6, 0.8, 3.8, *CLASSIC, count=3,
              spread=120, radius=48, duration=2.6, projectileRadius=4, knockback=140, projectile="ecaille"),
         _atk("pique_vers_la_lumiere", "Piqué vers la lumière", "lunge", 1, 130, 0.55, 0.35, 0.7, 2.8, *CLASSIC,
              lungeSpeed=240, minRange=40, knockback=170)],
        flying=True, movement="fly", speed=50, chase=1.4, knockback=0.1, detect=230, attack_range=130, lose=280,
        preferred=70, score=190, drops=[energy(0.35)], light=LUEUR, radius=28, los=False,
        sounds=sounds(alert="story_wings"))
    # Abattue, elle laisse son cocon : brisé à temps, c'est sa fin ; sinon une Fileuse en sort.
    cocondre = enemy(
        "cocondre", "Cocondre",
        "Un sac de soie bourré de poussière qui rampe sur ses fils. Abattu, il laisse un cocon : brise-le avant "
        "qu'une Fileuse en sorte.",
        "ground", [20, 14], 4,
        [_atk("crachat_de_poussiere", "Crachat de poussière", "arc", 1, 150, 0.7, 0.25, 0.6, 3.0, *CLASSIC, count=1,
              projectileSpeed=150, lead=0.2, origin=[6, -10], slow=0.6, slowDuration=1.0, knockback=120,
              **{**FLOCON, "gravity": 380})],
        reaction="keepDistance", speed=20, chase=1.0, knockback=0.4, detect=180, attack_range=150, lose=240,
        preferred=100, score=200, drops=[energy(0.35)], light=LUEUR, radius=22)
    cocondre["egg"] = {"hatchSeconds": 5, "hp": 3, "anim": "egg", "size": [14, 14], "rageId": "fileuse"}
    return [
        poudrille,
        # La fileuse avant le cocondre : son cocon éclot en elle ; avant le gardien : il l'appelle.
        fileuse, leurrette, stridule, suivante, roulecendre, phalenuit, cocondre,
    ]


# ====================================================================== le gardien des galeries
def tisseur_poussiere():
    """Le gardien des Galeries de poussière : une grande araignée de soie et de poussière pendue sous la voûte de son
    atelier, le fuseau de son ventre plein de lueurs. Il donne le plan du Second nid.

    Sa mécanique : « le métier ». Il tend ses fils (cage), fait pleuvoir la poussière qui colle (rain, slow), lance un fil
    qui balaie la salle (laser), descend derrière Nova (blink), appelle ses fileuses ; en dernière phase, deux doubles de
    poussière copient ses coups (mirror) : un coup brise un double. Tout s'annonce : dans le noir, son fuseau s'allume
    avant chaque coup. Le Leurre holographique détourne ses fils (ce qu'il chasse suit d'abord la copie lumineuse)."""
    attacks = [
        _atk("coup_de_patte", "Coup de patte", "melee", 2, 64, 0.7, 0.25, 0.7, 2.4, "telegraph", "attack",
             knockback=260, sound="sounds/slash.wav"),
        _atk("metier_a_tisser", "Métier à tisser", "cage", 1, 520, 0.9, 1.8, 0.7, 5.0, "telegraph_fils", "fils",
             radius=96, height=80, duration=1.8, count=4, burstInterval=0.4, projectileSpeed=100, knockback=140, **FIL_SOIE),
        # La pluie colle : qui reste dessous ralentit. Six flocons en file de part et d'autre de Nova, aucun sur elle.
        _atk("pluie_de_poussiere", "Pluie de poussière", "rain", 1, 560, 0.85, 0.3, 0.5, 3.4, "telegraph_fils", "fils",
             count=6, spread=90, stagger=0.12, lead=0.5, rainHeight=120, projectileSpeed=90, slow=0.6, slowDuration=1.2,
             knockback=120, warningEffect="shockwave_dust", **FLOCON),
        _atk("fil_tendu", "Fil tendu", "laser", 1, 460, 1.0, 0.8, 0.7, 4.6, "telegraph_fuseau", "fuseau",
             laserLength=420, sweepDegrees=50, color="#e6dccb", beamTexture="frost", beamWidth=8, origin=[0, -30], knockback=180,
             sound="sounds/laser_fire.wav"),
        _atk("descente", "Descente", "blink", 2, 600, 0.9, 0.3, 0.9, 4.0, "telegraph_fuseau", "attack", radius=54,
             knockback=240, sound="sounds/shadow_step.wav"),
        _atk("appel_des_fileuses", "Appel des fileuses", "summon", 0, 900, 0.9, 0.4, 0.8, 11, "telegraph_fuseau",
             "fuseau", summonId="fileuse", summonCount=2, maxSummoned=3, sound="sounds/summon.wav"),
        _atk("doubles_de_poussiere", "Doubles de poussière", "mirror", 0, 700, 1.0, 0.4, 0.8, 9.0, "telegraph_fuseau",
             "fuseau", duration=7.0, sound="sounds/mirror_split.wav"),
        _atk("derniere_trame", "Dernière trame", "ring", 1, 2000, 1.2, 1.2, 0.8, 6.0, "telegraph_fuseau", "fuseau",
             projectileSpeed=100, radius=200, spread=70, knockback=160, projectile="flocon",
             sound="sounds/story_thread.wav"),
    ]
    first = ["coup_de_patte", "metier_a_tisser", "pluie_de_poussiere", "fil_tendu"]
    second = first + ["descente", "appel_des_fileuses"]
    third = second + ["doubles_de_poussiere"]
    d = enemy("tisseur_poussiere", "Le Tisseur de poussière",
              "Il tisse dans le noir depuis que la dernière lampe des galeries s'est éteinte. Toute la poussière qui "
              "tombe passe par ses fils.",
              "miniboss", [64, 56], 84, attacks, flying=True, movement="fly", reaction="keepDistance", speed=80,
              chase=1.2, contact=2, knockback=1, detect=420, attack_range=220, lose=2400, preferred=140,
              mult={"charge_shot": 1.2, "impulse": 1.2}, score=7000, drops=[health(1.0), energy(1.0)], light=LUEUR,
              radius=130, sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE TISSEUR DE POUSSIÈRE, GARDIEN DES GALERIES", "barColor": DUST, "enrageTime": 75,
                 "finalAttacks": ["derniere_trame"],
                 "finalText": "Le Tisseur défait toute sa trame : trouve l'ouverture !",
                 "phases": [
        phase("La trame", 1.0, first, lightColor=LUEUR),
        phase("La chaîne", 0.66, second, 1.1, 0.88, "Le Tisseur descend de sa voûte et appelle ses fileuses !",
              summon=True, telegraph=1.1, lightColor=LUEUR_PALE),
        phase("Le dernier fil", 0.33, third, 1.2, 0.75,
              "La poussière se lève : deux doubles du Tisseur ! Un coup brise un double.", combo=2, telegraph=1.2,
              lightColor=LUEUR_NOIRE),
    ]}
    # Le fuseau (son ventre plein de lueurs) est son point faible ; la tête aussi, moins ; ses pattes sont un blindage.
    d["parts"] = {"profile": "rig", "roles": {
        "fuseau": {"role": "weak", "damage": 2}, "tête": {"role": "normal", "damage": 1},
        "corps": {"role": "normal", "damage": 1}, "pattes": {"role": "armour", "damage": 0.5},
        "fils": {"role": "normal", "damage": 1}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== les montures (2.236)
def _monture_attaque(name, kind, damage, stamina, cooldown, range, **kw):
    a = {"name": name, "kind": kind, "damage": damage, "stamina": stamina, "cooldown": cooldown, "range": range,
         "count": 1, "spread": 0}
    a.update(kw)
    return a


def montures():
    """Les montures de l'Outremonde (docs/OUTREMONDE.md, « Les montures ») : une espèce nouvelle pour chaque catégorie des
    montures du jeu classique (tools/contentgen/drakonys.py, mounts()), chacune chez elle dans une région, ses données
    légèrement différentes de sa cousine (de 10 à 25 %, dans le sens de la bête). `accel`, `weight` et `glide` (2.236,
    game/player/MountFeel.h) : 1 par défaut, la cousine telle quelle. Leurs planches : tools/assetgen/characters/
    outremonde_<id>.py (kit om_kit_racines2). Région de chacune : la clé « outremonde » (rangée avant l'écriture).

    Cousines : drake_coureur (speed 1.6, jump 1.35, stamina 100, staminaRegen 35, hp 6), drake_grimpeur (speed 1.15,
    jump 1.05, stamina 110, effortCost 20, effortSpeed 150), wyverne (speed 1.25, jump 1.1, stamina 120, staminaRegen 30,
    effortCost 25, effortSpeed 140), drake_nageur (speed 1.0, jump 1.0, stamina 100, effortCost 10, effortSpeed 260)."""
    bite = dict(effect="hit_spark", sound="sounds/slash_hit.wav")
    out = []
    # Le coureur des Racines : plus léger que le drake, il part plus vite et bondit plus haut, mais court moins vite et
    # s'essouffle plus tôt (speed -12,5 %, jump +15 %, accel +20 %, weight -15 %, stamina -15 %, staminaRegen +14 %).
    c = enemy("cerfrene", "Cerfrêne",
              "Un jeune cerf de frêne aux bois de racine, une selle de mousse sur le dos. Affaibli, il se laisse monter : "
              "moins rapide que le drake coureur, il part plus vite et bondit plus haut.", "fast", [24, 30], 9,
              [_atk("coup_de_bois", "Coup de bois", "charge", 1, 220, 0.6, 1.0, 0.7, 3.4, "telegraph", "run",
                    lungeSpeed=280, minRange=40, knockback=240),
               _atk("ruade", "Ruade", "melee", 1, 30, 0.4, 0.2, 0.5, 1.8, *CLASSIC, knockback=200)],
              speed=85, chase=1.6, knockback=0.3, detect=200, attack_range=170, preferred=40, score=200,
              drops=[energy(0.6), health(0.3)], light=AMBER, radius=24)
    c["mount"] = {"kind": "runner", "tameRatio": 0.35, "hp": 5, "stamina": 85, "staminaRegen": 40,
                  "effortCost": 30, "effortSpeed": 170, "speed": 1.4, "jump": 1.55, "seat": 0.77,
                  "accel": 1.2, "weight": 0.85,
                  "attacks": [_monture_attaque("Coup de bois", "charge", 3, 25, 1.3, 120, speed=400,
                                               effect="dash_burst", sound="sounds/dash.wav"),
                              _monture_attaque("Ruade", "stomp", 2, 15, 1.0, 44, effect="slam_dust",
                                               sound="sounds/golem_slam.wav")]}
    c["outremonde"] = "racines"
    out.append(c)
    # Le grimpeur des Racines : un crapaud lourd, lent au sol, qui grimpe plus vite et à moindre effort que le drake, et saute
    # haut (speed -13 %, jump +14 %, effortSpeed +20 %, effortCost -20 %, stamina +14 %, staminaRegen -14 %, accel -15 %,
    # weight +15 %, hp +17 %).
    g = enemy("grimpaud", "Grimpaud",
              "Un gros crapaud d'écorce aux doigts collants, qui monte le long des racines pendantes. Dompté, il emporte "
              "Nova sur les murs, plus vite et à moindre effort que le drake grimpeur, mais il est lent au sol.",
              "ground", [36, 18], 10,
              [_atk("crachat_de_seve", "Crachat de sève", "projectile", 1, 200, 0.6, 0.2, 0.5, 2.6, *CLASSIC,
                    projectileSpeed=150, origin=[21, -11], slow=0.6, slowDuration=1.0, **BULLE),
               _atk("coup_de_langue", "Coup de langue", "melee", 1, 40, 0.4, 0.2, 0.5, 1.6, *CLASSIC, knockback=180)],
              reaction="keepDistance", speed=40, chase=1.4, detect=200, attack_range=200, preferred=70, score=200,
              drops=[energy(0.6), health(0.3)], light=GREEN, radius=24)
    g["mount"] = {"kind": "climber", "tameRatio": 0.35, "hp": 7, "stamina": 125, "staminaRegen": 30,
                  "effortCost": 16, "effortSpeed": 180, "speed": 1.0, "jump": 1.2, "seat": 0.9,
                  "accel": 0.85, "weight": 1.15,
                  "attacks": [_monture_attaque("Coup de langue", "bite", 2, 5, 0.4, 40, **bite),
                              _monture_attaque("Crachat de sève", "breath", 1, 14, 0.8, 220, speed=240,
                                               projectile="bulle_seve", effect="splash_water",
                                               sound="sounds/spore_spit.wav")]}
    g["outremonde"] = "racines"
    out.append(g)
    # Le volant des Racines, venu d'en dessous (la Mer de nuages) : il plane bien plus longtemps que la wyverne, file plus
    # vite en vol plané et bat des ailes à moindre coût, mais chaque battement le monte moins (glide -25 %, speed +12 %,
    # effortCost -20 %, effortSpeed -14 %, stamina +17 %, staminaRegen +13 %, jump -9 %, accel -10 %, weight -15 %).
    v = enemy("cirrelle", "Cirrelle",
              "Une raie de brume aux ailes de voile, montée de la mer de nuages jusque sous les racines. Domptée, elle "
              "porte Nova d'un long vol plané : elle descend bien plus lentement que la wyverne, mais monte moins fort.",
              "flying", [30, 16], 8,
              [_atk("souffle_d_aigrettes", "Souffle d'aigrettes", "spread", 1, 220, 0.6, 0.2, 0.5, 2.8, *CLASSIC,
                    projectileSpeed=140, count=3, spread=16, origin=[15, -9], **AIGRETTE),
               _atk("pique_de_brume", "Piqué de brume", "lunge", 1, 120, 0.5, 0.4, 0.6, 3.0, *CLASSIC, lungeSpeed=280,
                    minRange=20, knockback=200)],
              flying=True, movement="fly", reaction="keepDistance", speed=64, detect=220, attack_range=220,
              preferred=110, score=200, drops=[energy(0.6), health(0.3)], light=PINK, radius=24)
    v["mount"] = {"kind": "flyer", "tameRatio": 0.35, "hp": 5, "stamina": 140, "staminaRegen": 34,
                  "effortCost": 20, "effortSpeed": 120, "speed": 1.4, "jump": 1.0, "seat": 0.7,
                  "accel": 0.9, "weight": 0.85, "glide": 0.75,
                  "attacks": [_monture_attaque("Souffle d'aigrettes", "breath", 1, 12, 0.6, 240, count=3, spread=14,
                                               speed=280, projectile="aigrette", effect="spores",
                                               sound="sounds/spore_spit.wav"),
                              _monture_attaque("Coup d'aile", "bite", 2, 5, 0.4, 28, **bite)]}
    v["outremonde"] = "racines"
    out.append(v)
    # Le nageur des Lacs : une anguille, plus vive dans l'eau que le drake, maladroite sur la terre (effortSpeed +17 %,
    # accel +20 %, stamina +20 %, effortCost +20 %, speed -15 %, jump -10 %, weight +15 %).
    n = enemy("ondoyelle", "Ondoyelle",
              "Une longue anguille pâle à nageoire de voile, qui ondule dans l'eau noire des lacs. Domptée, elle y file avec "
              "Nova plus vite que le drake nageur ; sur la terre, elle n'avance qu'en se tortillant.",
              "ground", [40, 20], 9,
              [_atk("jet_d_eau", "Jet d'eau", "projectile", 1, 220, 0.6, 0.2, 0.5, 2.6, *CLASSIC, projectile="bulle_fond",
                    projectileSpeed=160, origin=[27, -5], hitEffect="splash_water", sound="sounds/story_bubbles.wav"),
               _atk("morsure_pale", "Morsure pâle", "melee", 1, 32, 0.4, 0.2, 0.5, 1.6, *CLASSIC, knockback=180)],
              speed=40, chase=1.4, detect=200, attack_range=200, preferred=70, score=200,
              drops=[energy(0.6), health(0.3)], light=CORAL, radius=24)
    n["mount"] = {"kind": "swimmer", "tameRatio": 0.35, "hp": 6, "stamina": 120, "staminaRegen": 35,
                  "effortCost": 12, "effortSpeed": 305, "speed": 0.85, "jump": 0.9, "seat": 0.52,
                  "accel": 1.2, "weight": 1.15,
                  # 2.241 (simulation 54): à la surface elle surfe les vagues, remonte un courant (la moitié de sa poussée) et
                  # passe un jet d'un coup de queue (game/player/WaterMounts.h).
                  "current": 0.5, "surf": True,
                  "attacks": [_monture_attaque("Jet d'eau", "breath", 1, 12, 0.6, 240, speed=320, projectile="bulle_fond",
                                               effect="splash_water", sound="sounds/story_bubbles.wav"),
                              _monture_attaque("Ondulation", "charge", 2, 22, 1.3, 180, speed=520, effect="splash_water",
                                               sound="sounds/dash.wav"),
                              _monture_attaque("Morsure pâle", "bite", 2, 5, 0.35, 26, **bite)]}
    n["outremonde"] = "lacs"
    out.append(n)
    # 2.241, la monture qui plonge des Lacs : une raie lestée d'un dôme de calcaire perlé, qui coule là où l'Ondoyelle flotte.
    # Laissée à elle-même sous l'eau, elle garde sa profondeur (« dive ») ; un courant ne la pousse qu'au quart (« current ») :
    # elle nage contre les plus forts. Face à l'Ondoyelle : effortSpeed -25 %, speed -30 %, jump -22 %, weight +40 %.
    pl = enemy("plombeline", "Plombeline",
               "Une raie lourde des lacs profonds, sous un dôme de calcaire semé de perles des grottes : elle coule comme du "
               "plomb là où l'Ondoyelle flotte, et broute le fond. Domptée, elle garde sa profondeur avec Nova sur le dos et "
               "nage contre les courants les plus forts.",
               "ground", [36, 18], 12,
               [_atk("coup_de_dome", "Coup de dôme", "melee", 1, 40, 0.5, 0.2, 0.6, 1.8, *CLASSIC, knockback=220,
                     hitEffect="splash_water", sound="sounds/pound_impact.wav")],
               speed=30, chase=1.3, knockback=0.6, detect=160, attack_range=40, preferred=40, score=220,
               drops=[energy(0.5), health(0.4)], light=CORAL, radius=22)
    pl["mount"] = {"kind": "swimmer", "tameRatio": 0.4, "hp": 9, "stamina": 140, "staminaRegen": 30,
                   "effortCost": 10, "effortSpeed": 230, "speed": 0.6, "jump": 0.7, "seat": 0.55,
                   "accel": 0.9, "weight": 1.6, "current": 0.25, "dive": True,
                   "attacks": [_monture_attaque("Coup de dôme", "charge", 2, 20, 1.2, 140, speed=420, effect="splash_water",
                                                sound="sounds/pound_impact.wav"),
                               _monture_attaque("Remous", "stomp", 2, 26, 1.6, 56, effect="splash_water",
                                                sound="sounds/story_bubbles.wav"),
                               _monture_attaque("Morsure", "bite", 2, 5, 0.4, 26, **bite)]}
    pl["outremonde"] = "lacs"
    out.append(pl)
    # 2.242, la monture de lave de la Forge noyée : une raie sous une carapace de scorie, un coureur lourd et lent sur la
    # terre, qui flotte sur la lave (« lava », game/player/LavaSuit.h) : domptée, elle y vogue avec Nova, monte et descend
    # avec ses vagues et dévale leurs pentes. Un geyser de lave la brûle (elle s'enfuit, Nova tombe). Face au drake
    # coureur : speed -25 %, jump -18 %, accel -15 %, weight +20 %, hp +17 %, stamina +10 %.
    s = enemy("scorielle", "Scorielle",
              "Une raie lourde sous une carapace de scorie fendue de braises, qui pagaie sur la lave de la Forge. Domptée, "
              "elle y porte Nova : elle flotte, suit les vagues et glisse sur leurs pentes ; un geyser de lave la fait fuir.",
              "ground", [36, 18], 10,
              [_atk("crachat_de_scorie", "Crachat de scorie", "projectile", 1, 210, 0.6, 0.2, 0.5, 2.8, *CLASSIC,
                    projectile="goutte_fonte", projectileSpeed=170, origin=[26, -8], hitEffect="fire_burst",
                    sound="sounds/fireball.wav"),
               _atk("coup_de_carapace", "Coup de carapace", "melee", 1, 34, 0.5, 0.2, 0.6, 1.8, *CLASSIC, knockback=220)],
              speed=34, chase=1.3, detect=200, attack_range=200, preferred=80, score=200,
              drops=[energy(0.6), health(0.3)], light="#ff7a3a", radius=26)
    s["mount"] = {"kind": "runner", "tameRatio": 0.35, "hp": 7, "stamina": 110, "staminaRegen": 35,
                  "effortCost": 30, "effortSpeed": 170, "speed": 1.2, "jump": 1.1, "seat": 0.62,
                  "accel": 0.85, "weight": 1.2, "lava": True,
                  "attacks": [_monture_attaque("Crachat de scorie", "breath", 2, 14, 0.7, 240, speed=300,
                                               projectile="goutte_fonte", effect="fire_burst",
                                               sound="sounds/fireball.wav", fire=True),  # simulation 52: it melts the melting crystals
                              _monture_attaque("Coup de carapace", "charge", 2, 22, 1.2, 140, speed=420,
                                               effect="dash_burst", sound="sounds/dash.wav")]}
    s["outremonde"] = "forge"
    out.append(s)
    return out


# ====================================================================== le cœur de l'outremonde
FIL = dict(projectile="fil_coeur", projectileRadius=4, hitEffect="hit_spark", sound="sounds/spore_spit.wav")
PERLE = dict(projectile="perle_huit", projectileRadius=5, sound="sounds/inhale.wav")


def coeur():
    bobinelle = enemy(
        "bobinelle", "Bobinelle",
        "Une bobine de pierre chair, toute enroulée de tresse. Elle se jette en roulant droit devant ; défaite, sa tresse "
        "tombe en deux Nouettes.",
        "ground", [18, 18], 4,
        [_atk("bobine_folle", "Bobine folle", "charge", 1, 110, 0.6, 1.0, 0.9, 2.8, *CLASSIC, minRange=26, lungeSpeed=220,
              knockback=200, sound="sounds/dash.wav")],
        speed=26, chase=1.4, knockback=0.3, detect=150, attack_range=110, lose=240, preferred=110, score=150,
        drops=[energy(0.3)], light=ORCHID, radius=24)
    bobinelle["deathSpawn"] = {"id": "nouette", "count": 2}
    # L'écho de Nova : il refait son chemin, 1,6 s derrière elle, et blesse au contact (EnemyMechanics : « shadow »). Son
    # attaque ne part jamais (l'écho mène tout) : elle donne seulement ses clips au moteur et aux éditeurs.
    redite = enemy(
        "redite", "Redite",
        "Ce que le Cœur se rappelle de toi : un fil qui refait ton chemin, un peu derrière toi. Ne reviens pas sur tes pas.",
        "ground", [10, 22], 3,
        [_atk("pas_repris", "Pas repris", "melee", 1, 18, 0.4, 0.15, 0.5, 2.0, *CLASSIC, knockback=150)],
        speed=60, chase=1.0, knockback=0, detect=200, attack_range=18, lose=400, preferred=20, score=140,
        drops=[energy(0.3)], light=ORCHID_PALE, radius=20, los=False)
    redite["shadow"] = {"delay": 1.6, "destructible": True}
    return [
        # La nouette d'abord : la bobinelle et le gardien la font naître.
        enemy("nouette", "Nouette",
              "Un petit nœud de trois fils autour d'un caillou de pierre chair. Il trottine vers toi et te lance une boucle.",
              "ground", [12, 13], 2,
              [_atk("noeud_coulant", "Nœud coulant", "melee", 1, 22, 0.4, 0.15, 0.45, 1.4, *CLASSIC, knockback=150)],
              speed=34, chase=1.7, knockback=0, detect=130, attack_range=22, lose=220, preferred=60, score=90,
              drops=[energy(0.2)], light=ORCHID, radius=20),
        # Une onde de chaque côté, au ras du sol : un saut, au battement.
        enemy("pulsine", "Pulsine",
              "Une chambre du cœur qui marche sur deux piliers. Quand elle bat, le sol bat avec elle : saute au battement.",
              "heavy", [24, 22], 7,
              [_atk("double_battement", "Double battement", "slam", 1, 90, 0.8, 0.3, 1.0, 3.2, *CLASSIC,
                    projectileSpeed=150, knockback=220, sound="sounds/golem_slam.wav")],
              speed=18, chase=1.2, contact=1, knockback=0.9, detect=160, attack_range=90, lose=240, preferred=60,
              mult={"ground_pound": 1.5}, score=230, drops=[health(0.4), energy(0.4)], light=ORCHID, radius=34),
        redite,
        bobinelle,
        # Ralentie un moment par chaque fil : ne pas rester dans l'éventail.
        enemy("tisseline", "Tisseline",
              "Un fuseau qui flotte, quatre longs fils pour bras. Elle lance un éventail de fils qui collent et ralentissent.",
              "flying", [18, 14], 4,
              [_atk("fils_collants", "Fils collants", "spread", 1, 170, 0.7, 0.3, 0.6, 2.8, *CLASSIC, projectileSpeed=170,
                    count=3, spread=36, lead=0, slow=0.5, slowDuration=1.2, origin=[10, -6], knockback=100, **FIL)],
              flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.0, knockback=0.6, detect=200,
              attack_range=170, lose=260, preferred=110, score=170, drops=[energy(0.3)], light=ORCHID, radius=26),
        # Elle passe dans la trame et ressort juste derrière Nova : se retourner à la marque.
        enemy("navetine", "Navetine",
              "Une navette de tisserand qui vole, un fil d'or derrière elle. Elle passe à travers la trame et ressort juste "
              "derrière toi.",
              "flying", [22, 10], 3,
              [_atk("coup_de_navette", "Coup de navette", "blink", 1, 300, 0.85, 0.35, 1.0, 4.0, "telegraph", "attack",
                    minRange=60, radius=36, knockback=200, projectile="perle_huit", sound="sounds/dash.wav")],
              flying=True, movement="fly", reaction="keepDistance", speed=70, chase=1.0, knockback=0.6, detect=220,
              attack_range=300, lose=300, preferred=120, score=170, drops=[energy(0.3)], light=ORCHID, radius=24),
        # Sept perles sur huit tournent loin autour de lui : la place vide est le passage.
        enemy("chapelet", "Chapelet",
              "Une souche de pierre chair couronnée de huit perles, une de chaque fil. Il les fait tourner loin autour de "
              "lui : attends le trou.",
              "turret", [24, 28], 6,
              [_atk("ronde_des_huit", "Ronde des huit", "orbit", 1, 96, 0.8, 3.0, 0.9, 3.6, *CLASSIC, count=7, spread=115,
                    radius=64, duration=3.0, knockback=160, **PERLE)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=170, attack_range=96,
              lose=240, preferred=0, score=220, drops=[energy(0.4)], light=ORCHID, radius=32),
        # Une onde en anneau, une seule brèche : la trouver.
        enemy("valvule", "Valvule",
              "Une valve du Cœur sortie du sol, trois lèvres fermées sur son cœur. Elle s'ouvre au battement et son pouls "
              "part en anneau, avec une seule brèche.",
              "turret", [24, 26], 6,
              [_atk("onde_du_pouls", "Onde du pouls", "ring", 1, 120, 0.95, 1.15, 0.9, 3.8, *CLASSIC, projectileSpeed=95,
                    radius=130, spread=80, knockback=170, sound="sounds/golem_slam.wav")],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=180, attack_range=120,
              lose=250, preferred=0, score=220, drops=[energy(0.4)], light=ORCHID, radius=32),
    ] + _coeur_plus()


def _coeur_plus():
    """1er janvier : les douze créatures de plus et les neuf boss de plus du Cœur (leurs modules)."""
    import outremonde_coeur_boss
    import outremonde_coeur_faune
    return outremonde_coeur_faune.faune() + outremonde_coeur_boss.tous()


# ====================================================================== le gardien du cœur
def coeur_lui_meme():
    """Le gardien du Cœur et la fin de l'Outremonde. Nova a tout trouvé : les huit formes et leurs pouvoirs. Rien de neuf à
    apprendre : il reprend ce que ses créatures ont montré (le battement de la Pulsine, l'onde de la Valvule, les fils de la
    Tisseline, la ronde du Chapelet, les Nouettes, l'écho de la Redite) et le noue. Tout s'annonce ; le cœur, au milieu, est
    son point faible, les racines un blindage."""
    attacks = [
        _atk("battement", "Battement", "slam", 2, 160, 0.8, 0.3, 0.7, 3.0, "telegraph_battement", "battement",
             projectileSpeed=170, knockback=260, sound="sounds/golem_slam.wav"),
        _atk("pouls", "Pouls", "ring", 1, 300, 0.9, 1.3, 0.7, 3.4, "telegraph_pouls", "pouls", projectileSpeed=120,
             radius=240, spread=70, knockback=180, sound="sounds/golem_slam.wav"),
        _atk("fils_tendus", "Fils tendus", "spread", 1, 360, 0.75, 0.75, 0.55, 2.8, "telegraph_fils", "fils",
             projectileSpeed=230, gravity=0, count=3, spread=26, bursts=2, burstInterval=0.4, lead=0, slow=0.5,
             slowDuration=1.0, origin=[24, -54], knockback=130, **{**FIL, "projectileRadius": 5}),
        # spread 50 et attack_range 140 vont ensemble, comme au Fondeur : dos au mur, se tenir entre deux marques.
        _atk("gouttes_de_coeur", "Gouttes de cœur", "rain", 1, 620, 0.85, 2.0, 0.5, 3.2, "telegraph_gouttes", "gouttes",
             projectile="goutte_coeur", projectileSpeed=200, gravity=900, count=10, spread=50, stagger=0.2, rainHeight=110,
             lead=0.5, projectileRadius=5, knockback=130, warningEffect="eruption_warning_spore", hitEffect="spores",
             sound="sounds/spore_spit.wav"),
        _atk("noeuds", "Nœuds", "summon", 0, 900, 0.9, 0.4, 0.8, 10, "telegraph", "appel", summonId="nouette",
             summonCount=2, maxSummoned=4, sound="sounds/boss_roar.wav"),
        # Sept perles sur huit : la place de la huitième est le passage. radius 96 > la boîte (84 / 2 + 34).
        _atk("ronde_des_huit_grande", "Ronde des huit", "orbit", 1, 150, 0.8, 3.2, 0.8, 4.4, "telegraph_ronde", "ronde",
             count=7, spread=120, radius=96, duration=3.2, knockback=170, **{**PERLE, "projectileRadius": 6}),
        _atk("echo", "Écho", "summon", 0, 900, 1.0, 0.4, 0.8, 14, "telegraph", "echo", summonId="redite", summonCount=1,
             maxSummoned=1, sound="sounds/inhale.wav"),
        _atk("dernier_battement", "Dernier battement", "rain", 1, 2000, 1.2, 0.6, 0.6, 6.0, "telegraph_gouttes",
             "gouttes", projectile="goutte_coeur", projectileSpeed=60, gravity=260, count=8, spread=60, stagger=0,
             rainHeight=110, lead=0, projectileRadius=6, knockback=160, warningEffect="eruption_warning_spore",
             hitEffect="spores", sound="sounds/boss_roar.wav"),
        # 1er janvier : le boss le plus dur de l'Outremonde vient au corps à corps : ses huit racines serrent (le poison de
        # outremonde_boss_durs), et il fonce sur Nova d'un bout à l'autre de sa chambre.
        _atk("etreinte_des_racines", "Étreinte des huit racines", "melee", 2, 96, 0.6, 0.3, 0.7, 2.0, "telegraph_battement",
             "battement", knockback=290, sound="sounds/golem_slam.wav"),
        _atk("ruee_du_coeur", "Ruée du Cœur", "charge", 2, 460, 0.7, 0.8, 1.0, 3.6, "telegraph_battement", "battement",
             minRange=100, lungeSpeed=320, knockback=290, sound="sounds/dash.wav"),
    ]
    first = ["battement", "pouls", "fils_tendus", "gouttes_de_coeur", "etreinte_des_racines"]
    second = ["battement", "pouls", "ronde_des_huit_grande", "noeuds", "echo", "etreinte_des_racines", "ruee_du_coeur"]
    third = ["battement", "pouls", "fils_tendus", "gouttes_de_coeur", "ronde_des_huit_grande", "noeuds", "echo",
             "etreinte_des_racines", "ruee_du_coeur"]
    d = enemy("coeur_lui_meme", "Le Cœur lui-même",
              "Le cœur du monde caché, debout sur ses huit racines tressées, une de chaque fil que Nova a trouvé. Il bat "
              "deux fois, et tout l'Outremonde bat avec lui.",
              "miniboss", [72, 84], 140, attacks, movement="guard", speed=44, chase=1.25, contact=2, knockback=1,
              detect=360, attack_range=140, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=9000, drops=[health(1.0), energy(1.0)], light=ORCHID, radius=120,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE CŒUR LUI-MÊME, AU FOND DE L'OUTREMONDE", "barColor": ORCHID, "enrageTime": 80,
                 "finalAttacks": ["dernier_battement"],
                 "finalText": "Le Cœur bat une dernière fois : glisse-toi entre les gouttes !",
                 "phases": [
        phase("Le premier battement", 1.0, first, lightColor=ORCHID),
        phase("Les huit fils", 0.66, second, 1.1, 0.88,
              "Le Cœur tire sur ses huit fils : ses perles tournent, ton écho se lève !", summon=True, telegraph=1.1,
              lightColor=ORCHID_PALE),
        phase("Tout est noué", 0.33, third, 1.2, 0.7, "Tout est noué : le Cœur frappe coup sur coup !", combo=2,
              telegraph=1.2, lightColor=ORCHID_WHITE),
    ]}
    normal = {"role": "normal", "damage": 1}
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": dict(normal), "lobes": dict(normal), "aortes": dict(normal),
        "racines": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d



# ====================================================================== le ciel des épaves
def ciel():
    """Septième région, « Le Ciel des épaves » : huit créatures des épaves suspendues (le docstring du module)."""
    # Un fantôme flotte : volant (« fly »), il se téléporte près de Nova (powers.teleport) et rend le coup de son faubert.
    moussaillon = enemy(
        "moussaillon", "Moussaillon",
        "Le fantôme d'un mousse qui n'a jamais quitté son épave. Il disparaît, reparaît juste à côté de toi et frappe de son "
        "faubert : retourne-toi.",
        "flying", [12, 20], 3,
        [_atk("coup_de_faubert", "Coup de faubert", "melee", 1, 26, 0.5, 0.2, 0.6, 1.8, *CLASSIC, knockback=170,
              sound="sounds/slime_split.wav")],
        flying=True, movement="fly", speed=40, chase=1.3, knockback=0.2, detect=180, attack_range=26, lose=260,
        preferred=40, score=150, drops=[energy(0.3)], light=FOLLET, radius=26)
    moussaillon["powers"]["teleport"] = {"enabled": True, "cooldown": 4.5, "range": 90}
    # bounces : le boulet roule sur le pont en sautillant ; il s'arrête de lui-même au bout de deux rebonds.
    canonnet = enemy(
        "canonnet", "Canonnet",
        "Un petit canon de pont revenu à la vie. Il allume sa mèche, recule et lâche un boulet qui rebondit sur le pont.",
        "turret", [22, 16], 5,
        [_atk("boulet_de_pont", "Boulet de pont", "arc", 1, 220, 0.8, 0.2, 0.7, 3.0, *CLASSIC, projectile="boulet",
              projectileSpeed=210, gravity=420, count=1, spread=0, lead=0.2, bounces=2, bounceSpeed=0.75,
              bounceDamping=0.45, projectileRadius=5, origin=[13, -16], knockback=170, hitEffect="rock_shatter",
              sound="sounds/bomb_explode.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=230, attack_range=220, lose=280,
        preferred=0, score=190, drops=[energy(0.35)], light=FOLLET, radius=26)
    # Force positive : l'aura attire (elle traverse les murs) ; près d'un bord, s'éloigner en courant.
    ancrelle = enemy(
        "ancrelle", "Ancrelle",
        "Une ancre vivante qui se dandine sur sa couronne. Autour d'elle, le pont glisse vers elle : ne t'arrête pas près du bord.",
        "heavy", [26, 30], 7,
        [_atk("coup_de_couronne", "Coup de couronne", "slam", 2, 70, 0.8, 0.3, 0.9, 2.8, *CLASSIC, projectileSpeed=150,
              knockback=230, sound="sounds/golem_slam.wav")],
        speed=18, chase=1.0, knockback=0.9, detect=170, attack_range=70, lose=250, preferred=60, score=230,
        drops=[energy(0.4), health(0.1)], light=FOLLET, radius=28)
    ancrelle["pullAura"] = {"radius": 96, "strength": 70}
    # La rafale de l'Éventaille, plus forte : sur un pont d'épave, elle pousse vers le vide.
    voilure = enemy(
        "voilure", "Voilure",
        "Une voile déchirée qui vole sur sa vergue. Elle se creuse, puis se gonfle et souffle : sur le pont, c'est vers le vide.",
        "flying", [22, 22], 4,
        [_atk("coup_de_vent", "Coup de vent", "gust", 1, 170, 0.9, 2.0, 0.9, 4.6, *CLASSIC, pull=120, duration=2.0,
              burstInterval=0.6, count=1, spread=8, projectileSpeed=70, projectile="rafale", knockback=140,
              sound="sounds/inhale.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=40, chase=1.0, knockback=0, detect=210, attack_range=170,
        lose=260, preferred=110, score=200, drops=[energy(0.4)], light=FOLLET, radius=30)
    # Comme l'Affleurine : par moments elle n'est plus tout à fait là ; son feu follet, lui, suit Nova.
    lanterneau = enemy(
        "lanterneau", "Lanterneau",
        "Un fanal de bord qui flotte sans son crochet. Par moments, il n'est plus tout à fait là : frappe-le quand il revient.",
        "flying", [12, 16], 3,
        [_atk("feu_follet", "Feu follet", "projectile", 1, 190, 0.7, 0.2, 0.6, 3.0, *CLASSIC, projectile="feu_follet",
              projectileSpeed=55, gravity=0, count=1, spread=0, homing=2.6, homingTime=2.4, origin=[8, -10],
              projectileRadius=5, knockback=130, hitEffect="hit_spark", sound="sounds/wisp_teleport.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.0, knockback=0.2, detect=210,
        attack_range=190, lose=260, preferred=110, score=180, drops=[energy(0.35)], light=FOLLET, radius=34)
    lanterneau["phase"] = {"phaseSeconds": 1.6, "cycleSeconds": 4.8, "telegraph": 0.5}
    # Le rayon part de la longue-vue (origin) et balaie 70° : passer dessous, ou sauter par-dessus.
    vigie = enemy(
        "vigie", "Vigie",
        "La vigie d'une épave, qui n'est jamais descendue de son nid. Sa longue-vue balaie le pont d'un rayon brûlant.",
        "turret", [18, 34], 5,
        [_atk("longue_vue_ardente", "Longue-vue ardente", "laser", 1, 160, 0.9, 0.7, 0.8, 3.4, *CLASSIC, laserLength=160,
              sweepDegrees=70, origin=[13, -35], beamWidth=6, color=FOLLET, knockback=160, sound="sounds/supernova.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=200, attack_range=160, lose=260,
        preferred=0, score=210, drops=[energy(0.4)], light=FOLLET, radius=30)
    # fuse : le tonnelet se pose, compte et saute ; l'Onde ou un coup l'éloigne (il recommence son compte plus loin).
    poudrin = enemy(
        "poudrin", "Poudrin",
        "Un rat de cale qui s'est glissé dans un tonneau de poudre et n'en est jamais ressorti. Il lance un tonnelet qui se "
        "pose, compte et saute.",
        "ground", [14, 14], 3,
        [_atk("tonnelet_lance", "Tonnelet lancé", "arc", 2, 160, 0.7, 0.2, 0.7, 3.4, *CLASSIC, projectile="tonnelet",
              projectileSpeed=170, gravity=420, count=1, spread=0, lead=0.3, fuse=2.0, explosionRadius=34, origin=[0, -14],
              projectileRadius=5, knockback=220, sound="sounds/boomerang_throw.wav")],
        reaction="keepDistance", speed=38, chase=1.2, knockback=0.3, detect=180, attack_range=160, lose=250,
        preferred=110, score=190, drops=[energy(0.35)], light=FOLLET, radius=24)
    # Elle jette son crochet (vortex : Nova est tirée vers elle 1,4 s), puis pique de sa pointe.
    gaffeline = enemy(
        "gaffeline", "Gaffeline",
        "Une gaffe de bord qui a pris vie, entourée d'une écharpe de brume. Elle jette son crochet et te tire vers elle, puis "
        "pique.",
        "flying", [14, 20], 4,
        [_atk("crochet_jete", "Crochet jeté", "vortex", 0, 150, 0.8, 0.2, 0.8, 5.0, *CLASSIC, pull=80, duration=1.4,
              knockback=0, sound="sounds/lever.wav"),
         _atk("coup_de_gaffe", "Coup de gaffe", "lunge", 1, 80, 0.5, 0.35, 0.7, 2.4, *CLASSIC, lungeSpeed=240, minRange=0,
              knockback=200)],
        flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.2, knockback=0.3, detect=200,
        attack_range=150, lose=260, preferred=100, score=210, drops=[energy(0.4)], light=FOLLET, radius=26)
    # Le moussaillon d'abord : le gardien l'appelle.
    return [moussaillon, canonnet, ancrelle, voilure, lanterneau, vigie, poudrin, gaffeline]


# ====================================================================== le gardien du ciel
def amiral_fantome():
    """Le gardien du Ciel des épaves : le fantôme de l'amiral qui a coulé toute la flotte dans le ciel et la passe encore en revue.
    Il vole au-dessus des ponts ; Nova a l'Hélicoptère, mais aucun pouvoir de combat neuf : tout se gagne avec ce qu'elle a.

    Sa mécanique : « le vent arrière ». Sa rafale repousse Nova vers le bord des épaves ; ses bordées et sa mitraille tombent
    en files qui laissent toujours une place ; son ancre rebondit sur les ponts ; ses boulets ramés ondulent. Son cœur, une
    lanterne au milieu de sa poitrine, est son point faible (× 2) ; son habit, un blindage (× 0,5)."""
    attacks = [
        _atk("coup_de_sabre", "Coup de sabre", "melee", 2, 84, 0.75, 0.3, 0.7, 2.6, "telegraph_sabre", "sabre",
             knockback=260, sound="sounds/golem_slam.wav"),
        # Trois boulets en éventail, deux fois : lead 0, ils partent là où est Nova quand il crie « Feu ! ».
        _atk("bordee", "Bordée", "spread", 1, 520, 0.8, 0.8, 0.55, 3.0, "telegraph_bordee", "bordee", projectile="boulet",
             projectileSpeed=200, gravity=0, count=3, spread=28, bursts=2, burstInterval=0.5, lead=0, projectileRadius=6,
             origin=[56, -62], knockback=150, hitEffect="rock_shatter", sound="sounds/bomb_explode.wav"),
        _atk("ancre_jetee", "Ancre jetée", "arc", 2, 520, 0.85, 0.3, 0.6, 3.6, "telegraph_bordee", "bordee", minRange=100,
             projectile="ancre", projectileSpeed=230, gravity=520, count=1, spread=0, lead=0.4, bounces=2, bounceSpeed=0.7,
             bounceDamping=0.4, projectileRadius=7, origin=[30, -60], knockback=220, hitEffect="rock_shatter",
             sound="sounds/story_stone.wav"),
        # La rafale de la Voilure, en grand : elle pousse Nova vers le bord de l'épave 2,4 s.
        _atk("vent_arriere", "Vent arrière", "gust", 1, 520, 0.9, 2.4, 0.8, 5.5, "telegraph_vent", "vent", weight=1.5,
             pull=140, duration=2.4, burstInterval=0.5, count=1, spread=10, projectileSpeed=80, projectile="rafale",
             origin=[20, -80], knockback=150, sound="sounds/inhale.wav"),
        _atk("appel_de_l_equipage", "Appel de l'équipage", "summon", 0, 900, 0.9, 0.4, 0.8, 11, "telegraph_appel", "appel",
             summonId="moussaillon", summonCount=2, maxSummoned=3, sound="sounds/boss_roar.wav"),
        # Six balles en file autour de Nova, l'une après l'autre (stagger), aucune sur elle : nombre pair.
        _atk("mitraille", "Mitraille", "rain", 1, 640, 0.85, 1.3, 0.5, 3.4, "telegraph_bordee", "bordee", projectile="mitraille",
             projectileSpeed=180, gravity=600, count=6, spread=60, stagger=0.12, rainHeight=110, lead=0.5,
             projectileRadius=5, knockback=130, warningEffect="shockwave_dust", hitEffect="rock_shatter",
             sound="sounds/story_tick.wav"),
        _atk("boulets_rames", "Boulets ramés", "projectile", 2, 520, 0.9, 0.3, 0.6, 3.8, "telegraph_bordee", "bordee",
             projectile="boulet_rame", projectileSpeed=150, gravity=0, count=1, spread=0, lead=0, wave=22, waveFrequency=1.4,
             projectileRadius=7, origin=[56, -62], knockback=200, hitEffect="rock_shatter", sound="sounds/boomerang_throw.wav"),
    ]
    first = ["coup_de_sabre", "bordee", "ancre_jetee", "vent_arriere"]
    second = ["coup_de_sabre", "bordee", "vent_arriere", "appel_de_l_equipage", "mitraille"]
    third = first + ["appel_de_l_equipage", "mitraille", "boulets_rames"]
    d = enemy("amiral_fantome", "L'Amiral fantôme",
              "Il a perdu toute sa flotte dans le ciel, et il la passe encore en revue. Son cœur brille comme le fanal de "
              "son vaisseau amiral.",
              "miniboss", [56, 80], 96, attacks, flying=True, movement="fly", reaction="keepDistance", speed=90, chase=1.2,
              contact=2, knockback=1, detect=420, attack_range=240, lose=2400, preferred=140,
              mult={"charge_shot": 1.2, "wave": 1.2}, score=7000, drops=[health(1.0), energy(1.0)], light=FOLLET,
              radius=120, sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "L'AMIRAL FANTÔME, MAÎTRE DU CIEL DES ÉPAVES", "barColor": "#3fd0c0", "enrageTime": 75, "phases": [
        phase("La revue des épaves", 1.0, first, lightColor=FOLLET),
        phase("Tout l'équipage sur le pont", 0.66, second, 1.1, 0.88,
              "L'Amiral fantôme appelle son équipage : la mitraille pleut sur le pont !", summon=True, lightColor=FOLLET_PALE),
        phase("Le vaisseau amiral sombre", 0.33, third, 1.2, 0.72,
              "Le vaisseau amiral sombre : l'Amiral frappe coup sur coup ! Tiens-toi loin du bord.", combo=2, telegraph=1.2,
              lightColor=FOLLET_WHITE),
    ]}
    # Ses parties sont des régions de son dessin au repos (136x118, pivot [66, 114]) : le cœur-lanterne au milieu de la
    # poitrine, le bicorne, l'habit sous la ceinture ; le reste (tête, buste, bras, sabre) est son corps.
    d["parts"] = {"profile": "regions", "regions": [
        {"name": "cœur", "poly": [55, 43, 70, 43, 70, 59, 55, 59]},
        {"name": "bicorne", "poly": [40, 6, 86, 6, 86, 25, 40, 25]},
        {"name": "habit", "poly": [30, 66, 92, 66, 92, 118, 30, 118]},
        {"name": "corps", "poly": [20, 20, 120, 20, 120, 66, 20, 66], "rest": True}],
        "roles": {"cœur": {"role": "weak", "damage": 2}, "bicorne": {"role": "normal", "damage": 1},
                  "habit": {"role": "armour", "damage": 0.5}, "corps": {"role": "normal", "damage": 1}}}
    d["partsFromVersion"] = 17
    return d


def main():
    racines_toutes = racines() + [aieule_racine()] + racines_roles() + ronces() + racines_troisieme() + racines_quatrieme() + racines_cinquieme() + racines_seigneurs()
    for region, natives in (("racines", racines_toutes), ("conduits", conduits() + outremonde_conduits_faune.faune() + [ver_conduits()] + outremonde_conduits_boss.boss()),
                            ("sables", sables() + outremonde_sables_creatures.toutes() + [reine_sables()] + outremonde_sables_boss.tous()), ("forge", forge() + outremonde_forge_creatures.tous() + [fondeur()] + outremonde_forge_boss.tous()),
                            ("lacs", lacs() + outremonde_lacs_faune.creatures() + outremonde_lacs_boss.en_jeu() + [leviathan_pale()]), ("cite", cite() + outremonde_cite_faune.creatures() + outremonde_cite_boss.en_jeu() + [horloge_sans_aiguilles()]), ("coeur", coeur() + [coeur_lui_meme()]), ("nuages", nuages() + [agnelune(), berger_des_lunes()] + nuages_ciel() + outremonde_nuages_faune.tous() + outremonde_nuages_boss.en_jeu() + outremonde_nuages_seigneurs.tous()),
                            ("ciel", ciel() + outremonde_ciel_faune.tous() + [amiral_fantome()] + outremonde_ciel_boss.tous()),
                            ("cristal", cristal() + [le_prisme()] + outremonde_cristal_creatures.tous() + outremonde_cristal_boss.tous()),
                            ("jardins", jardins() + [jardinier_renverse()]),
                            ("galeries", galeries() + outremonde_galeries_faune.toutes() + outremonde_galeries_boss.tous() + [tisseur_poussiere()])):
        for d in natives:
            d["outremonde"] = region
            if region == "racines":
                racines_plus_loin(d)
            cri_de_region(d, region)
            durcir(d, region)
            outremonde_boss_durs.durcir(d)
            with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
                json.dump(d, f, ensure_ascii=False, indent=2)
                f.write("\n")
            print(d["id"], "PV", d["hp"], "attaques", len(d.get("attacks", [])))
    # 2.240 : les boss de la Mer de nuages pas encore dans le monde (outremonde_nuages_boss.EN_JEU) : sans région, hors du
    # bestiaire, jusqu'à ce que leurs arènes soient posées (tools/levelgen/outremonde_nuages_boss.py, SALLES).
    for d in outremonde_nuages_boss.hors_jeu():
        with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(d["id"], "PV", d["hp"], "attaques", len(d.get("attacks", [])), "(pas encore dans le monde)")
    # 2.236 : les montures, chacune dans sa région (après les autres : rien d'écrit avant ne change).
    for d in montures():
        with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(d["id"], "PV", d["hp"], "monture", d["mount"]["kind"], "région", d["outremonde"])
    # 30 décembre : l'Archipel des lunes, son module à lui (tools/contentgen/outremonde_archipel.py).
    ecrire_archipel()
    # Simulation 57 : les champions des Racines sans générateur, durcis depuis leur fiche gardée.
    outremonde_boss_durs.ecrire_sans_generateur(DATA)
    # 1er janvier : les Jardins à l'envers, leurs neuf boss de plus et leurs créatures nouvelles (leurs modules à eux).
    ecrire_region("jardins", outremonde_jardins_faune.toutes() + outremonde_jardins_boss.tous())


def ecrire_region(region, natives):
    """Des fiches d'une région écrites à part (leur module), passées comme celles de la boucle de main."""
    for d in natives:
        d["outremonde"] = region
        cri_de_region(d, region)
        durcir(d, region)
        outremonde_boss_durs.durcir(d)
        with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(d["id"], "PV", d["hp"], "attaques", len(d.get("attacks", [])), "région", region)


def ecrire_archipel():
    import outremonde_archipel
    for d in outremonde_archipel.toutes():
        d["outremonde"] = "archipel"
        durcir(d, "archipel")
        outremonde_boss_durs.durcir(d)
        with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(d["id"], "PV", d["hp"], "attaques", len(d.get("attacks", [])), "région archipel")


if __name__ == "__main__":
    main()
