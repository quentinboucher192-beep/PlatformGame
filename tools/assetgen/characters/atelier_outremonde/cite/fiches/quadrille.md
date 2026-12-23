# Quadrille

DESCRIPTION (affichée) : « Deux bras à plat, deux bras debout. Entre quand ils sont debout. »
NOM ANGLAIS : Quarterstep. DESCRIPTION ANGLAISE : “Two arms flat, two arms upright. Step in when they are upright.”

QUESTION POSÉE AU JOUEUR : sur quel temps entres-tu ? Il lance ses picots deux par deux : une ligne COUCHÉE qui rase le sol des deux côtés, puis une ligne DEBOUT qui monte et descend sans toucher personne, puis couchée, puis debout.
RÉPONSE VRAIE, chiffrée : on entre pendant la ligne debout. Le premier rang part droit vers toi, le second à 90°, 0,8 s plus tard. Simulé : rester immobile, on est touché par chaque ligne couchée (à 40, 60, 90 et 115 px : 2 coups par figure). Sur place, deux sauts séparés de 192 images (deux lignes) passent : le premier de 8 à 40 images après le départ de la figure à 40 px, de 52 à 84 à 60 px, de 116 à 148 à 90 px, de 172 à 204 à 115 px (32 images de marge). Mieux : sauter la ligne couchée quand elle est à 14–28 px de soi, courir jusqu'à lui pendant la ligne debout, frapper, ressauter : 0 coup, mort en 1,9 à 2,8 s. Marteler sans regarder : 1 coup, 2,0 à 2,3 s.
RALENTI TEMPOREL : les picots avancent à 19 px/s et les lignes s'écartent de 2,3 s : on passe entre deux lignes sans sauter, à la course.

DÉFINITION (data/enemies/quadrille.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:quadrille,name:Quadrille,family:turret,size:[20,24],hp:5,contactDamage:1,speed:0,chaseSpeedMultiplier:1.0,flying:false,knockbackResist:1.0,detectionRange:170,attackRange:120,loseRange:240,needsLineOfSight:true,movement:stationary,reaction:none,preferredDistance:0,attacks:[{id:chasse_croise,name:Chassé-croisé,type:spiral,damage:1,range:120,telegraph:0.8,active:3.0,duration:3.0,recover:1.0,cooldown:1.0,telegraphAnim:telegraph,attackAnim:attack,arms:2,spread:90,burstInterval:0.8,projectile:picot_tournant,projectileSpeed:55,projectileRadius:4.5,knockback:130,hitEffect:charge_spark,sound:sounds/story_tick.wav}],rewards:{score:170,drops:[{type:energy_orb,chance:0.4}]},light:{color:#ea5cff,radius:24},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (1) ET RÈGLES :
1. chasse_croise « Chassé-croisé » (Crossed Steps). Quatre lignes de deux picots opposés, une tous les deux temps, chacune tournée de 90° : couchée, debout, couchée, debout. Portée au pire : 9,6 + 55 × 4 + 4,5 = 234 px du centre. Mesure : 4,8 s, douze temps, dont six de silence.
L'angle de la première ligne est fixé au début de l'annonce, vers Nova : si Nova est sur une corniche, c'est la ligne vers ELLE qui part d'abord. Le sens de rotation est tiré au sort par le moteur, mais avec deux bras et des pas de 90° les deux sens donnent la même figure. Les picots naissent à 9,6 px de son centre et s'arrêtent dans le décor.
PLACEMENT : au milieu d'un passage plat de 240 px, ou sur une corniche où sa ligne debout gêne un saut ; jamais à moins de 120 px d'une entrée. Une plateforme au rythme passant au-dessus de lui fait une excellente salle : deux mesures à lire. Il ne bouge pas (movement stationary, reaction none).

PLANCHE : assets/sprites/enemies/quadrille.png, image 60×48, pivot [26, 48], 5 rangées (une par clip, dans l'ordre ci-dessous), 7 colonnes : ×1 420×240 px, ×4 1680×960 px. Boîte 20×24 : x 16–36, y 24–48. Dessin (contour compris) x 4–54, y 11–48 au repos, y 11 en haut crête dressée. Sol = y 48. Immobile : il n'a pas de clip de déplacement.

CE QU'ON DOIT RECONNAÎTRE : un tourniquet d'entrée posé de travers : un moyeu à huit pans, quatre barres DROITES finies par un tampon d'émail carré, un trépied bas. Au repos la croix est tournée de 20° et n'est JAMAIS droite (ce serait une tombe) ; les bras ne sont JAMAIS coudés dans le même sens (signe à proscrire). Ni moulin, ni barre de navire (pas de cercle).

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
pied, un trépied bas : patte arrière : P #384353 23,42 13,47 18,47 26,44
patte avant : P #384353 29,42 38,47 33,47 26,44
fût court : P #4f3c22 22,46 23,36 29,36 30,46
lueur du réverbère : T1 #e8b878 22,44 23,38
bras 1, une barre d'acier droite : T3 #5d6b80 25,31 20,18
bout du bras 1, un tampon d'émail carré : P #9d978c 17,14 21,12 24,17 20,19
bras 2, une barre d'acier droite : T3 #8393a8 29,33 46,27
bout du bras 2, un tampon d'émail carré : P #b9b3a6 45,24 49,22 52,27 48,29
bras 3, une barre d'acier droite : T3 #5d6b80 23,35 10,40
bout du bras 3, un tampon d'émail carré : P #9d978c 5,38 9,36 12,41 8,43
bras 4, court, il passe devant le fût : T3 #5d6b80 27,37 30,43
bout du bras 4 : P #726d66 28,42 32,41 34,45 30,46
moyeu de laiton, à huit pans : P #7d6236 19,30 23,27 30,27 33,31 33,37 29,41 23,41 19,37
dessus du moyeu : T1 #c4a868 20,30 23,27 30,27
fêlure du bout avant : T1 #4a443f 47,26 50,28
crête couchée, lame 1 : T1 #74459a 20,37 13,40
crête couchée, lame 2 : T1 #4c2a66 21,39 15,44
liseré du cœur, losange du haut : P #4a1060 25,30 27,32 25,34 23,32
cœur, losange du haut : P #ea5cff 26,29 28,31 26,33 24,31
centre du losange du haut : P #fbe6ff 26,30 27,31 26,32 25,31
liseré du cœur, losange du bas : P #4a1060 25,36 27,38 25,40 23,38
cœur, losange du bas : P #ea5cff 26,35 28,37 26,39 24,37
centre du losange du bas : P #fbe6ff 26,36 27,37 26,38 25,37
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 19,36 8,36 ; lame 2 T1 #74459a 20,39 10,44.

CLIPS :
idle — 4 images, 5 i/s (0.80 s), boucle : 0 repos ; 1 losange du haut +1 px (tic) ; 2 repos ; 3 losange du bas +1 px (tac).
telegraph — 4 images, durées 0.08 / 0.32 / 0.08 / 0.32 s (total 0.80 s), sans boucle, événements : sfx:story_tick aux images 0 et 2 : 0 les quatre bras rentrent de 4 px dans le moyeu, crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 ils rentrent encore de 4 px, tampons collés au moyeu ; 3 même pose tremblée d'1 px, crête DRESSÉE, cœur frappe.
attack — 6 images, durées 0.08 / 0.32 / 0.40 / 0.08 / 0.32 / 0.40 s (total 1.60 s), boucle, événements : sfx:story_tick aux images 0 et 3 : 0 la croix se redresse mais reste INÉGALE (jamais une croix droite à quatre bras égaux) : la paire COUCHÉE est sortie de 5 px de plus que l'autre, éclat #fbe6ff de 3 px à ses deux tampons ; l'autre paire est rentrée de 6 px ; 1 pose TENUE, crête DRESSÉE, cœur chaud ; 2 même pose, éclats éteints ; 3 tout a sauté d'un quart de tour d'un coup (aucune image entre les deux) : c'est la paire DEBOUT qui est sortie, éclats aux tampons, l'autre rentrée ; 4 pose TENUE ; 5 même pose, éclats éteints.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 7 images, durées 0.10 / 0.10 / 0.20 / 0.10 / 0.10 / 0.10 / 0.12 s (total 0.82 s), sans boucle : 0 blanchi ; 1 les bras tremblent de 2° ; 2 CŒUR ÉTEINT, RIEN ne bouge ; 3 un bras saute, un ressort #c4a868 sort du moyeu à sa place ; 4 deux bras tombent ; 5 le moyeu se penche de 25° ; 6 trépied, moyeu ouvert, trois barres au sol, ressort mou, trois écailles d'émail.
