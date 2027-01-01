"""1er janvier : les boss du Cœur de l'Outremonde, portés à dix comme ceux des régions ouvertes (le gardien, Le Cœur lui-même,
quatre champions, cinq seigneurs des lieux).

Appelé par tools/contentgen/outremonde.py (main, la liste du Cœur) : `tous()` rend leurs neuf fiches, avant la passe des boss
durs (outremonde_boss_durs.durcir : +1 cœur par coup, le poison de près, la paralysie de loin, plus de PV). Chacun porte en plus
son effet propre, posé ici : le poison du sang noué, la paralysie du battement, le ralentissement des fils qui collent, la
brûlure de la fièvre ; tous viennent au corps à corps et tirent vite. La dernière région : ses boss nouent ce que les autres
ont montré (le bond, la ruée, la cage, la crue, les doubles, le puits), deux gestes à la fois. Leurs planches :
tools/assetgen/characters/outremonde_<id>.py (kit om_kit_coeur) ; leurs arènes : tools/levelgen/outremonde_salles.py
(CHAMPION, CHAMPIONS, SEIGNEURS, entrée « coeur »), posées par tools/levelgen/outremonde_coeur.py (BOSS).

Les champions (`bossKind` champion) :
  grand_noeud   Le Grand Nœud : une boule de huit tresses serrées sur une pierre chair ; il serre (poison), roule sur Nova,
                fouette de ses tresses (elles collent) et tire tout vers lui ;
  artere_vive   L'Artère vive : un serpent d'artère qui nage dans l'air du Cœur ; ses morsures empoisonnent, son jet de sang
                balaie, ses gouttes tournent en spirale ;
  chambre_close La Chambre close : une chambre du cœur sur quatre piliers ; elle claque ses valves, bondit, enferme Nova dans
                une cage de fils et fait jaillir le sol ;
  navette_or    La Navette d'or : la navette du métier du Cœur ; elle passe dans la trame et ressort derrière Nova, pique, fait
                pleuvoir des perles et tend ses fils.
Les seigneurs des lieux :
  grande_valve  La Grande Valve : la valve qui ferme le Cœur ; elle s'ouvre et la salle se remplit de sang noir (grimper et
                attendre), son pouls part en anneau, ses lèvres mordent ;
  caillot       Le Caillot : un caillot de sang qui flotte ; il aspire Nova (ralentit), crache un nuage qui empoisonne, plonge ;
  ventricule    Le Ventricule : une chambre qui bat à deux temps ; il frappe deux fois, bondit, fait jaillir le sol et charge ;
  redite_mere   La Redite-Mère : l'écho de tous les pas de Nova ; elle se dédouble, ressort derrière Nova, lance des âmes
                qui la suivent ;
  tresseuse     La Tresseuse : l'araignée qui noue les huit fils ; ses perles tournent, son fil balaie la salle, elle enferme.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

ORCHID, ORCHID_PALE, ROSE, SANG = "#e070ff", "#f0a0d0", "#f4d0de", "#ff6a8a"
OR, BLEU, TURQ = "#ffd86a", "#6fb4ff", "#3fe0d0"

FIL = dict(projectile="fil_coeur", projectileRadius=5, hitEffect="hit_spark", sound="sounds/spore_spit.wav")
PERLE = dict(projectile="perle_huit", projectileRadius=5, sound="sounds/inhale.wav")
GOUTTE = dict(projectile="goutte_coeur", projectileRadius=5, hitEffect="spores", sound="sounds/spore_spit.wav")
AME = dict(projectile="soul", projectileRadius=5, hitEffect="hit_spark", sound="sounds/inhale.wav")
GLU = dict(projectile="sticky_glob", projectileRadius=5, hitEffect="splash_water", sound="sounds/spore_spit.wav")
JAILLI = dict(projectile="goutte_coeur", projectileRadius=6, warningEffect="eruption_warning_spore", eruptionEffect="spores",
              hitEffect="spores")
SANG_JET = dict(color="#ff6a8a", beamTexture="thorn")      # le jet de sang
FIL_JET = dict(color="#ffd86a", beamTexture="star")        # le fil d'or tendu
NOUE = dict(poison=6.0)                                    # le sang noué
BAT = dict(stun=0.6)                                       # le battement qui étourdit
COLLE = dict(slow=0.5, slowDuration=2.0)                   # les fils qui collent
FIEVRE = dict(burn=2.4)                                    # la fièvre


def _boss(id, name, title, desc, size, hp, attacks, phases, light, kind="champion", **kw):
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000, score=2500,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=light, radius=90,
              los=False, sounds={"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"},
              **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 65, "phases": phases}
    d["bossKind"] = kind
    return d


# ---------------------------------------------------------------------------------------------------------- champions
def grand_noeud():
    return _boss(
        "grand_noeud", "Le Grand Nœud", "LE GRAND NŒUD, GARDE DU CŒUR",
        "Huit tresses serrées sur une pierre chair, grosses comme des troncs : ce qu'il attrape, il le serre jusqu'au sang, "
        "et il roule sur tout ce qui reste au sol.", [52, 50], 44,
        [_atk("serrage", "Serrage", "melee", 2, 58, 0.55, 0.25, 0.7, 1.8, *CLASSIC, knockback=250, **NOUE),
         _atk("roulade_du_noeud", "Roulade du nœud", "charge", 2, 460, 0.7, 0.8, 1.2, 3.2, "telegraph_roule", "roule",
              minRange=80, lungeSpeed=320, knockback=260),
         _atk("fouets_de_tresse", "Fouets de tresse", "spread", 1, 520, 0.6, 0.25, 0.6, 2.4, "telegraph_fouet", "fouet",
              projectileSpeed=330, count=5, spread=44, origin=[22, -30], knockback=150, **FIL, **COLLE),
         _atk("noeud_coulant_geant", "Nœud coulant", "vortex", 1, 260, 0.75, 1.8, 0.8, 5.0, "telegraph_serre", "serre",
              minRange=40, pull=140, duration=1.8, knockback=230),
         _atk("grele_de_tresses", "Grêle de tresses", "rain", 1, 1100, 0.7, 0.3, 0.5, 3.0, "telegraph_fouet", "fouet",
              projectileSpeed=260, count=5, spread=46, lead=0.8, rainHeight=110, knockback=140, **FIL, **COLLE),
         _atk("battement_sourd", "Battement sourd", "ring", 2, 260, 0.75, 1.0, 0.8, 4.0, "telegraph_serre", "serre",
              projectileSpeed=260, radius=220, spread=80, knockback=200, **BAT)],
        [phase("Nœud serré", 1.0, ["serrage", "roulade_du_noeud", "fouets_de_tresse", "noeud_coulant_geant", "grele_de_tresses"],
               lightColor=ORCHID),
         phase("Nœud qui se défait", 0.5, ["serrage", "roulade_du_noeud", "fouets_de_tresse", "noeud_coulant_geant",
                                            "grele_de_tresses", "battement_sourd"], 1.15, 0.85, "Le Grand Nœud se desserre : ses tresses fouettent !",
               combo=2, lightColor=SANG)],
        ORCHID, movement="guard", speed=44, chase=1.5, attack_range=180, preferred=60, mult={"charge_shot": 1.2})


def artere_vive():
    return _boss(
        "artere_vive", "L'Artère vive", "L'ARTÈRE VIVE, FLEUVE DU CŒUR",
        "Une artère arrachée au Cœur qui nage dans son air comme un serpent : sa morsure empoisonne, et le sang qu'elle "
        "crache balaie la salle d'un bout à l'autre.", [60, 26], 40,
        [_atk("morsure_d_artere", "Morsure d'artère", "dive", 2, 460, 0.6, 0.5, 0.6, 1.2, "telegraph_plonge", "plonge",
              lungeSpeed=520, count=1, radius=60, lead=0.5, knockback=220, **NOUE),
         _atk("coup_de_queue_artere", "Coup de queue", "lunge", 2, 200, 0.5, 0.3, 0.5, 1.4, *CLASSIC, lungeSpeed=460,
              knockback=240),
         _atk("jet_de_sang", "Jet de sang", "laser", 2, 240, 0.7, 0.8, 0.6, 2.2, "telegraph_jet", "jet", laserLength=240,
              sweepDegrees=70, origin=[26, -12], beamWidth=10, knockback=190, **SANG_JET, **FIEVRE),
         _atk("gouttes_en_spirale", "Gouttes en spirale", "spiral", 1, 480, 0.7, 1.6, 0.6, 2.4, "telegraph_jet", "jet",
              projectileSpeed=210, arms=4, spread=16, burstInterval=0.14, duration=1.6, knockback=150, **GOUTTE),
         _atk("anneau_de_sang", "Anneau de sang", "orbit", 1, 110, 0.75, 2.6, 0.6, 4.2, "telegraph_jet", "jet", count=4,
              spread=90, radius=84, duration=2.6, knockback=170, **GOUTTE)],
        [phase("Pouls lent", 1.0, ["morsure_d_artere", "coup_de_queue_artere", "jet_de_sang", "gouttes_en_spirale"],
               lightColor=SANG),
         phase("Pouls emballé", 0.5, ["morsure_d_artere", "coup_de_queue_artere", "jet_de_sang", "gouttes_en_spirale",
                                      "anneau_de_sang"], 1.15, 0.85, "L'Artère vive s'emballe : le sang tourne autour d'elle !",
               combo=2, lightColor=ORCHID)],
        SANG, flying=True, movement="fly", reaction="chase", speed=100, chase=1.4, attack_range=200, preferred=60,
        mult={"charge_shot": 1.2})


def chambre_close():
    return _boss(
        "chambre_close", "La Chambre close", "LA CHAMBRE CLOSE, OÙ LE CŒUR SE FERME",
        "Une chambre du Cœur debout sur quatre piliers de pierre chair : ses valves claquent sur ce qui passe, et quand "
        "elle retombe de tout son poids, ses fils tissent une cage autour de toi.", [50, 56], 46,
        [_atk("claque_de_valve", "Claque de valve", "melee", 3, 62, 0.6, 0.25, 0.8, 2.0, *CLASSIC, knockback=280, **BAT),
         _atk("chute_de_chambre", "Chute de la chambre", "leap", 3, 540, 0.65, 1.4, 0.7, 4.0, "telegraph_saut", "saut",
              minRange=60, projectileSpeed=260, lead=0.9, leapTime=0.7, knockback=290),
         _atk("onde_de_chambre", "Onde de chambre", "slam", 2, 160, 0.65, 0.3, 0.8, 2.6, "telegraph_saut", "saut",
              projectileSpeed=320, knockback=250),
         _atk("cage_de_fils", "Cage de fils", "cage", 1, 1100, 0.8, 0.2, 0.6, 4.0, "telegraph_cage", "cage", duration=3.2,
              radius=110, height=110, knockback=200, projectileSpeed=150, burstInterval=0.4, **FIL),
         _atk("sol_qui_saigne", "Le sol saigne", "eruption", 2, 1100, 0.7, 0.3, 0.5, 3.2, "telegraph_cage", "cage",
              projectileSpeed=300, gravity=430, count=4, spread=40, lead=0.8, knockback=190, **JAILLI, **NOUE)],
        [phase("Valves ouvertes", 1.0, ["claque_de_valve", "chute_de_chambre", "onde_de_chambre", "sol_qui_saigne"],
               lightColor=ROSE),
         phase("Chambre close", 0.5, ["claque_de_valve", "chute_de_chambre", "onde_de_chambre", "cage_de_fils",
                                      "sol_qui_saigne"], 1.15, 0.85, "La Chambre se ferme sur toi : ses fils tissent la cage !",
               combo=2, lightColor=ORCHID)],
        ROSE, movement="guard", speed=40, chase=1.5, attack_range=170, preferred=60, mult={"wave": 1.2})


def navette_or():
    return _boss(
        "navette_or", "La Navette d'or", "LA NAVETTE D'OR, QUI TISSE LE MONDE CACHÉ",
        "La navette du grand métier du Cœur, longue comme une barque et dorée : elle passe dans la trame, ressort juste "
        "derrière toi et pique, ses fils collent et ses perles pleuvent.", [56, 24], 40,
        [_atk("pique_de_navette", "Piqué de navette", "dive", 2, 320, 0.6, 0.5, 0.6, 2.2, "telegraph_pique", "pique",
              lungeSpeed=520, count=1, radius=60, lead=0.5, knockback=220, **NOUE),
         _atk("coup_de_pointe", "Coup de pointe", "melee", 2, 60, 0.5, 0.25, 0.6, 1.7, *CLASSIC, knockback=240),
         _atk("passe_dans_la_trame", "Passe dans la trame", "blink", 2, 620, 0.7, 0.4, 0.8, 3.2, "telegraph_trame", "trame",
              minRange=90, radius=50, knockback=240, projectile="perle_huit", sound="sounds/teleport_in.wav", **BAT),
         _atk("pluie_de_perles", "Pluie de perles", "rain", 1, 1100, 0.7, 0.3, 0.5, 3.0, "telegraph_trame", "trame",
              projectileSpeed=260, count=6, spread=44, lead=0.8, rainHeight=110, knockback=140, **PERLE),
         _atk("fils_d_or", "Fils d'or", "spread", 1, 520, 0.6, 0.25, 0.6, 2.6, "telegraph_pique", "pique",
              projectileSpeed=330, count=5, spread=40, origin=[24, -4], knockback=150, **FIL, **COLLE)],
        [phase("Trame lâche", 1.0, ["pique_de_navette", "coup_de_pointe", "passe_dans_la_trame", "fils_d_or"], lightColor=OR),
         phase("Trame serrée", 0.5, ["pique_de_navette", "coup_de_pointe", "passe_dans_la_trame", "pluie_de_perles",
                                     "fils_d_or"], 1.15, 0.85, "La Navette d'or file : la trame se referme sur toi !",
               combo=2, lightColor=ORCHID)],
        OR, flying=True, movement="fly", reaction="chase", speed=80, chase=1.4, attack_range=200, preferred=60,
        mult={"wave": 1.2})


# ----------------------------------------------------------------------------------------------------------- seigneurs
def grande_valve():
    return _boss(
        "grande_valve", "La Grande Valve", "LA GRANDE VALVE, PORTE DU SANG",
        "La valve qui ferme le Cœur, trois lèvres de pierre chair sur un gouffre : ses lèvres mordent, et quand elle "
        "s'ouvre, la salle se remplit d'un sang noir. Grimpe et attends qu'il redescende.", [56, 46], 46,
        [_atk("morsure_des_levres", "Morsure des lèvres", "melee", 2, 58, 0.55, 0.3, 0.7, 1.8, *CLASSIC, knockback=240,
              **NOUE),
         _atk("pouls_en_anneau", "Pouls en anneau", "ring", 2, 240, 0.7, 1.0, 0.8, 3.6, "telegraph_pouls", "pouls",
              projectileSpeed=250, radius=200, spread=84, knockback=200, **BAT),
         _atk("crue_de_sang", "Crue de sang", "flood", 1, 2000, 1.0, 0.5, 0.6, 10.0, "telegraph_crue", "crue", duration=3.5,
              height=56, look="souls"),
         _atk("caillots_lances", "Caillots lancés", "arc", 1, 1100, 0.6, 0.3, 0.5, 3.0, "telegraph_pouls", "pouls",
              projectileSpeed=320, gravity=520, count=3, spread=30, lead=0.8, origin=[24, -30], knockback=150, **GLU, **COLLE),
         _atk("gueule_ouverte", "Gueule ouverte", "well", 2, 520, 0.8, 0.2, 0.6, 7.0, "telegraph_crue", "crue", pull=95,
              radius=24, duration=3.2, knockback=220, **NOUE)],
        [phase("Valve close", 1.0, ["morsure_des_levres", "pouls_en_anneau", "crue_de_sang", "caillots_lances"],
               lightColor=SANG),
         phase("Valve ouverte", 0.5, ["morsure_des_levres", "pouls_en_anneau", "crue_de_sang", "caillots_lances",
                                      "gueule_ouverte"], 1.15, 0.85, "La Grande Valve s'ouvre en grand : le sang monte !",
               combo=2, lightColor=ORCHID)],
        SANG, kind="champion", movement="guard", speed=34, chase=1.5, attack_range=160, preferred=60, mult={"melee": 1.2})


def caillot():
    return _boss(
        "caillot", "Le Caillot", "LE CAILLOT, CE QUI BOUCHE LE CŒUR",
        "Un caillot de sang gros comme une barrique, qui flotte dans le Cœur en bouchant tout : il aspire ce qui passe, et "
        "son nuage noir empoisonne.", [50, 46], 42,
        [_atk("ecrasement_du_caillot", "Écrasement", "dive", 2, 320, 0.6, 0.5, 0.6, 2.2, "telegraph_plonge", "plonge",
              lungeSpeed=480, count=1, radius=60, lead=0.5, knockback=240, **BAT),
         _atk("coup_de_caillot", "Coup de caillot", "melee", 2, 60, 0.5, 0.25, 0.6, 1.7, *CLASSIC, knockback=240, **NOUE),
         _atk("nuage_noir", "Nuage noir", "cloud_shot", 1, 520, 0.6, 0.25, 0.6, 2.6, "telegraph_nuage", "nuage",
              projectile="spore_big", projectileSpeed=300, gravity=300, count=1, spread=0, lead=0.8, radius=46,
              duration=3.4, look="ash", projectileRadius=6, origin=[0, -6], knockback=150, hitEffect="slam_dust", **NOUE),
         _atk("aspiration_du_caillot", "Aspiration", "vortex", 1, 260, 0.75, 1.8, 0.8, 3.6, "telegraph_nuage", "nuage",
              minRange=40, pull=140, duration=1.8, knockback=230, **COLLE),
         _atk("grumeaux", "Grumeaux", "spread", 1, 1100, 0.55, 0.25, 0.5, 2.4, *CLASSIC, projectileSpeed=320, count=5,
              spread=48, origin=[20, -10], knockback=150, **GLU, **COLLE)],
        [phase("Sang épais", 1.0, ["ecrasement_du_caillot", "coup_de_caillot", "nuage_noir", "aspiration_du_caillot"],
               lightColor=SANG),
         phase("Sang noir", 0.5, ["ecrasement_du_caillot", "coup_de_caillot", "nuage_noir", "aspiration_du_caillot",
                                  "grumeaux"], 1.15, 0.85, "Le Caillot gonfle : tout colle à lui !", combo=2,
               lightColor="#8a2a4a")],
        SANG, kind="champion", flying=True, movement="fly", reaction="chase", speed=64, chase=1.4, attack_range=200,
        preferred=60, mult={"charge_shot": 1.2})


def ventricule():
    return _boss(
        "ventricule", "Le Ventricule", "LE VENTRICULE, LE DOUBLE BATTEMENT",
        "Une chambre du Cœur qui a appris à marcher : elle bat à deux temps, et chaque battement frappe le sol deux fois. "
        "Saute au premier, encore au second.", [50, 56], 48,
        [_atk("double_frappe", "Double frappe", "melee", 3, 62, 0.6, 0.25, 0.8, 2.0, *CLASSIC, knockback=280, **NOUE),
         _atk("double_onde", "Double onde", "slam", 2, 160, 0.65, 0.3, 0.8, 2.6, "telegraph_bat", "bat", projectileSpeed=320,
              knockback=250, **BAT),
         _atk("bond_du_ventricule", "Bond", "leap", 3, 540, 0.65, 1.4, 0.7, 4.0, "telegraph_saut", "saut", minRange=60,
              projectileSpeed=260, lead=0.9, leapTime=0.7, knockback=290),
         _atk("systole", "Systole", "eruption", 2, 620, 0.7, 0.3, 0.5, 3.4, "telegraph_bat", "bat", projectileSpeed=300,
              gravity=430, count=4, spread=40, lead=0.8, knockback=190, **JAILLI, **FIEVRE),
         _atk("ruee_du_sang", "Ruée du sang", "charge", 2, 460, 0.65, 0.8, 1.2, 3.2, "telegraph_charge", "charge",
              minRange=80, lungeSpeed=320, knockback=270, **COLLE)],
        [phase("Diastole", 1.0, ["double_frappe", "double_onde", "bond_du_ventricule"], lightColor=ROSE),
         phase("Tachycardie", 0.5, ["double_frappe", "double_onde", "bond_du_ventricule", "systole", "ruee_du_sang"], 1.15,
               0.85, "Le Ventricule s'emballe : ba-boum, ba-boum !", combo=2, lightColor=SANG)],
        ROSE, movement="guard", speed=40, chase=1.5, attack_range=170, preferred=60, mult={"charge_shot": 1.2})


def redite_mere():
    return _boss(
        "redite_mere", "La Redite-Mère", "LA REDITE-MÈRE, MÉMOIRE DES PAS",
        "Tout ce que le Cœur se rappelle de ceux qui sont passés, noué en une seule silhouette de fils pâles : elle se "
        "dédouble, ressort derrière toi, et ses âmes te suivent.", [36, 54], 40,
        [_atk("pas_repris_mere", "Pas repris", "melee", 2, 54, 0.5, 0.25, 0.6, 1.7, *CLASSIC, knockback=240, **NOUE),
         _atk("retour_en_arriere", "Retour en arrière", "blink", 2, 620, 0.7, 0.4, 0.8, 3.2, "telegraph_fondu", "fondu",
              minRange=90, radius=50, knockback=240, projectile="soul", sound="sounds/teleport_in.wav", **BAT),
         _atk("souvenirs", "Souvenirs", "ring", 2, 240, 0.7, 1.0, 0.8, 3.6, "telegraph_souvenir", "souvenir",
              projectileSpeed=240, radius=200, spread=84, knockback=200),
         _atk("ames_qui_suivent", "Âmes qui suivent", "projectile", 1, 480, 0.6, 0.3, 0.6, 3.6, "telegraph_souvenir",
              "souvenir", minRange=40, projectileSpeed=150, count=3, spread=36, homing=2.2, homingTime=2.6, origin=[0, -44],
              knockback=150, **AME, **COLLE),
         _atk("redites_jumelles", "Redites jumelles", "mirror", 0, 900, 0.7, 0.3, 0.4, 12.0, "telegraph_fondu", "fondu",
              duration=6.0, projectile="soul", count=1),
         _atk("fil_de_memoire", "Fil de mémoire", "laser", 2, 260, 0.75, 1.0, 0.6, 4.2, "telegraph_souvenir", "souvenir",
              laserLength=260, sweepDegrees=90, origin=[0, -44], beamWidth=12, knockback=190, **FIL_JET, **FIEVRE)],
        [phase("Souvenir pâle", 1.0, ["pas_repris_mere", "retour_en_arriere", "souvenirs", "ames_qui_suivent"],
               lightColor=ORCHID_PALE),
         phase("Tous les pas", 0.5, ["pas_repris_mere", "retour_en_arriere", "souvenirs", "ames_qui_suivent",
                                     "redites_jumelles", "fil_de_memoire"], 1.15, 0.85,
               "La Redite-Mère se souvient de tout : laquelle est la vraie ?", combo=2, lightColor=ORCHID)],
        ORCHID_PALE, movement="guard", speed=42, chase=1.5, attack_range=180, preferred=60,
        mult={"charge_shot": 1.2, "wave": 1.2})


def tresseuse():
    return _boss(
        "tresseuse", "La Tresseuse", "LA TRESSEUSE, QUI NOUE LES HUIT FILS",
        "Une araignée de pierre chair aux huit pattes de huit couleurs, une par fil : c'est elle qui noue l'Outremonde. Ses "
        "perles tournent, son fil d'or balaie, et ce qu'elle attrape, elle l'enferme.", [62, 36], 44,
        [_atk("morsure_de_tresseuse", "Morsure", "melee", 2, 56, 0.5, 0.25, 0.6, 1.6, *CLASSIC, knockback=240, **NOUE),
         _atk("ronde_des_perles", "Ronde des perles", "orbit", 1, 120, 0.75, 2.6, 0.6, 4.0, "telegraph_ronde", "ronde",
              count=5, spread=72, radius=84, duration=2.6, knockback=170, **PERLE),
         _atk("fil_balayeur", "Fil balayeur", "laser", 2, 260, 0.75, 0.9, 0.6, 4.0, "telegraph_fil", "fil", laserLength=260,
              sweepDegrees=-40, origin=[26, -20], beamWidth=14, knockback=200, **FIL_JET, **BAT),
         _atk("bond_de_l_araignee", "Bond de l'araignée", "lunge", 2, 220, 0.55, 0.3, 0.6, 2.0, "telegraph_fil", "fil",
              lungeSpeed=460, knockback=250, **COLLE),
         _atk("pluie_de_fils", "Pluie de fils", "rain", 1, 1100, 0.7, 0.3, 0.5, 3.0, "telegraph_fil", "fil",
              projectileSpeed=260, count=7, spread=40, lead=0.8, rainHeight=110, knockback=140, **FIL),
         _atk("cocon", "Cocon", "cage", 1, 1100, 0.8, 0.2, 0.6, 4.0, "telegraph_ronde", "ronde", duration=3.2, radius=110,
              height=110, knockback=200, projectileSpeed=150, burstInterval=0.4, **FIL)],
        [phase("Premier nœud", 1.0, ["morsure_de_tresseuse", "ronde_des_perles", "fil_balayeur", "bond_de_l_araignee",
                                     "pluie_de_fils"], lightColor=OR),
         phase("Huitième nœud", 0.5, ["morsure_de_tresseuse", "ronde_des_perles", "fil_balayeur", "bond_de_l_araignee",
                                      "pluie_de_fils", "cocon"], 1.15, 0.85, "La Tresseuse tire ses huit fils : le cocon se ferme !",
               combo=2, lightColor=ORCHID)],
        OR, movement="guard", speed=48, chase=1.5, attack_range=170, preferred=60, mult={"melee": 1.2})


CHAMPIONS = [grand_noeud, artere_vive, chambre_close, navette_or]
SEIGNEURS = [grande_valve, caillot, ventricule, redite_mere, tresseuse]


def tous():
    """Les neuf fiches, champions puis seigneurs (la région est posée par outremonde.py)."""
    return [f() for f in CHAMPIONS + SEIGNEURS]
