# Syncope

DESCRIPTION (affichée) : « Au tic, elle vise ta place. Au tac, elle vise à côté. Ne te trompe pas de pied. »
NOM ANGLAIS : Skipbeat. DESCRIPTION ANGLAISE : “On the tick it aims at you. On the tock it aims beside you. Don't step on the wrong one.”

QUESTION POSÉE AU JOUEUR : tic ou tac ? Un grelot tombe sur ta place, puis deux grelots tombent de chaque côté, puis un, puis deux. Le pas qui sauve du premier mène sous le second.
RÉPONSE VRAIE, chiffrée : au TIC (une palette levée), un petit pas de 24 images (30 px) ; au TAC (les deux palettes écartées), ne PAS bouger. Simulé, départ du pas en images autour du coup, VERS elle : à 40 px, de -16 à +32 ; de 60 à 80 px, de -12 à +28 ; de 100 à 115 px, de -8 à +24, dos au mur exactement pareil. En s'éloignant : de -12 à +40, en plein champ seulement. Au tac, rester immobile passe à toute place de 40 à 115 px ; un pas commencé entre 16 images avant et 44 après est puni. Quatre joueurs de 20 s : immobile, 6 à 7 coups ; un pas à chaque coup, 6 à 7 coups ; en courant sans cesse, 1 ; en lisant, 0. Combat entier : la lire, puis courir sous elle après le tac (0,8 s d'arrêt et 0,4 d'annonce), sauter, frapper : 0 coup, morte en 3,0 à 4,1 s, 3,3 au plus dos au mur. Foncer tout de suite de moins de 110 px : 0 coup, morte en 1 s : c'est une récompense, elle n'a que 2 PV.
RALENTI TEMPOREL : l'annonce passe de 0,4 à 1,1 s : on a le temps de VOIR si c'est une palette ou deux. Les grelots flottent plus d'une seconde au lieu d'une demie : au tic, un pas lent suffit.

DÉFINITION (data/enemies/syncope.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:syncope,name:Syncope,family:flying,size:[14,18],hp:2,contactDamage:0,speed:60,chaseSpeedMultiplier:1.0,flying:true,knockbackResist:0,detectionRange:190,attackRange:115,loseRange:270,needsLineOfSight:true,movement:fly,reaction:keepDistance,preferredDistance:80,attacks:[{id:temps_fort,name:Temps fort,type:arc,damage:1,range:115,telegraph:0.4,active:0.4,recover:0.4,cooldown:1.2,telegraphAnim:telegraph_tic,attackAnim:attack,projectile:grelot_sourd,projectileSpeed:400,gravity:900,count:1,spread:0,bursts:1,lead:0,origin:[0,0],projectileRadius:6,knockback:150,hitEffect:charge_spark,sound:sounds/story_tick.wav},{id:temps_faible,name:Temps faible,type:arc,damage:1,range:115,telegraph:0.4,active:0.4,recover:0.8,cooldown:1.2,telegraphAnim:telegraph_tac,attackAnim:attack,projectile:grelot_sourd,projectileSpeed:400,gravity:900,count:2,spread:60,bursts:1,lead:0,origin:[0,0],projectileRadius:6,knockback:150,hitEffect:charge_spark,sound:sounds/story_tock.wav}],rewards:{score:150,drops:[{type:energy_orb,chance:0.35}]},light:{color:#ea5cff,radius:22},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (2) ET RÈGLES :
1. temps_fort « Temps fort » (Strong Beat). UN grelot en cloche, visé sur ta place à l'instant du tir, 0,5 s de vol. Sec, puis un temps d'arrêt.
2. temps_faible « Temps faible » (Off Beat). DEUX grelots, à 31 px à gauche et à droite de ta place : rien au milieu. Puis deux temps d'arrêt.
Portée au pire : 115 (déclenchement) + 94 (Nova qui court à 235 px/s pendant l'annonce) + 31 (écart) + 6 (rayon) = 246 px, sous la limite de 256. Mesure : 2,8 s, sept temps : tic, coup, silence, tac, coup, silence, silence. Les délais (1,2 s) font alterner les deux d'eux-mêmes, en commençant par le tic : vérifié sur 20 s simulées. Un seul tir par attaque : le moteur ne revise donc rien en route.
contactDamage 0 : la toucher ne coûte rien, ce sont ses grelots qui comptent. knockbackResist 0 : la frapper pendant l'annonce annule tout.
CE QUI LA SÉPARE DE LA LARMIÈRE ET DES VAGUES DE FONTE DU FONDEUR : là, une seule réponse (bouger) répétée à chaque salve ; ici deux coups qui se ressemblent demandent deux gestes OPPOSÉS, et la figure d'annonce est la seule façon de les distinguer.
PLACEMENT : 60 px libres de chaque côté de l'endroit où Nova la rencontre ; jamais au-dessus d'un vide étroit (le pas y mènerait). Elle reste 40 px plus haut que Nova : une épée la touche en sautant.

PLANCHE : assets/sprites/enemies/syncope.png, image 56×56, pivot [29, 41], 8 rangées (une par clip, dans l'ordre ci-dessous), 6 colonnes : ×1 336×448 px, ×4 1344×1792 px. Boîte 14×18 : x 22–36, y 23–41. Dessin (contour compris) x 5–49, y 8–52 au repos, y 8 en haut crête dressée. La bête vole : y 41 est le bas de sa boîte, pas le sol.

CE QU'ON DOIT RECONNAÎTRE : un volant de sonnerie, la petite hélice qui règle le silence entre deux coups d'une horloge : un arbre vertical mince terminé par un crochet, une noix de laiton qui porte le cœur, deux palettes INÉGALES au bout de deux queues fines (la grande d'émail en haut derrière, la petite d'acier en bas devant), et un grelot fendu pendu dessous. Verticale, de travers, jamais symétrique : à plat et égale ce serait un drone, une aiguille ou une libellule. Les queues fines entre noix et palettes sont ce qui empêche d'y voir des ailes.

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
arbre vertical, une tige d'acier mince : T1 #5d6b80 29,11 29,43
crochet du haut, plié d'un seul côté : T1 #8393a8 29,11 33,9 35,12
queue de la grande palette : T1 #8393a8 26,24 17,19
palette du haut, grande, un carré long d'émail au bout de sa queue : P #9d978c 18,23 15,13 6,10 7,22
bord clair de l'émail : T1 #cbc6ba 15,14 7,11
lueur du réverbère : T1 #e8b878 6,11 7,21
fêlure de l'émail : T1 #4a443f 11,12 13,16 11,20
coin rongé : EFFACE P 5,17 8,17 8,19 5,20
queue de la petite palette : T1 #8393a8 33,29 41,33
palette du bas, petite, en acier, au bout de l'autre queue : P #5d6b80 40,30 47,32 46,39 39,37
arête de la petite palette : T1 #a9b6c6 40,30 47,32
noix de laiton, elle porte le cœur : P #4f3c22 25,21 32,20 35,24 34,35 26,36 23,32
dessus de la noix : T1 #a3854b 25,21 32,20
grelot, la coque, fendue dessous : P #7d6236 26,38 32,38 36,42 36,47 32,50 26,50 22,47 22,42
face éclairée du grelot : P #a3854b 26,38 29,38 26,44 24,48 22,47 22,42
fente du grelot : EFFACE P 28,44 30,44 30,51 28,51
bille du grelot, éteinte : px #74459a 29,49 29,50 30,49 30,50
crête couchée, lame 1 : T1 #74459a 25,32 18,33
crête couchée, lame 2 : T1 #4c2a66 25,34 19,37
liseré du cœur, losange du haut : P #4a1060 28,24 30,26 28,28 26,26
cœur, losange du haut : P #ea5cff 29,23 31,25 29,27 27,25
centre du losange du haut : P #fbe6ff 29,24 30,25 29,26 28,25
liseré du cœur, losange du bas : P #4a1060 28,30 30,32 28,34 26,32
cœur, losange du bas : P #ea5cff 29,29 31,31 29,33 27,31
centre du losange du bas : P #fbe6ff 29,30 30,31 29,32 28,31
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 25,30 12,29 ; lame 2 T1 #74459a 25,33 14,36.

CLIPS :
idle — 4 images, 6 i/s (0.67 s), boucle : 0 repos ; 1 losange du haut +1 px, grande palette +1 px ; 2 repos ; 3 losange du bas +1 px, petite palette +1 px.
move — 6 images, 10 i/s (0.60 s), boucle : 0 les palettes ont tourné d'un cran autour de l'arbre : la grande n'a plus que 6 px de large ; 1 pose TENUE ; 2 la grande palette passe devant, à droite ; 3 troisième cran : 6 px de large, à droite ; 4 pose TENUE ; 5 les palettes à leur place.
telegraph_tic — 4 images, durées 0.04 / 0.16 / 0.04 / 0.16 s (total 0.40 s), sans boucle, événements : sfx:story_tick image 0 : 0 la GRANDE palette d'émail se lève toute droite au-dessus de l'arbre, la petite rentre contre la noix : un seul bras, silhouette en « I », crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 elle monte encore de 3 px, crête DRESSÉE ; 3 même pose tremblée d'1 px, cœur frappe.
telegraph_tac — 4 images, durées 0.04 / 0.16 / 0.04 / 0.16 s (total 0.40 s), sans boucle, événements : sfx:story_tock image 0 : 0 les DEUX palettes s'écartent à plat, une de chaque côté, queues tendues : silhouette en « T », 44 px de large, crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 elles s'écartent encore de 2 px, crête DRESSÉE ; 3 même pose tremblée d'1 px, cœur frappe.
attack — 4 images, durées 0.05 / 0.10 / 0.10 / 0.15 s (total 0.40 s), sans boucle, événements : fire image 0 : 0 le grelot claque 5 px plus bas, fente ouverte de 4 px, éclat #fbe6ff de 7 px, palettes revenues d'un coup à leur place de repos ; 1 même pose, éclat troué ; 2 palettes qui ont tourné d'un cran, fente refermée, cœur gonflé ; 3 grelot remonté contre la noix, tout est immobile.
recover — 4 images, 10 i/s (0.40 s), boucle (une fois après le tic, deux fois après le tac) : 0 posée en l'air, de travers de 8°, crochet qui tremble d'1 px ; 1 -8° ; 2 8°, losange du haut +1 px ; 3 -8°, losange du bas +1 px.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 6 images, durées 0.10 / 0.10 / 0.18 / 0.10 / 0.10 / 0.12 s (total 0.70 s), sans boucle : 0 blanchie ; 1 l'arbre tremble de 2° ; 2 CŒUR ÉTEINT, elle reste en l'air, RIEN ne bouge ; 3 un ressort #c4a868 se déroule par le haut, 14 px, le crochet saute ; 4 le grelot se décroche et tombe ; 5 palettes à plat, grelot fendu en deux, ressort mou qui tremble d'1 px.
