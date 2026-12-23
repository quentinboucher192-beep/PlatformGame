# Sarabande

DESCRIPTION (affichée) : « Elle va, elle revient. Elle n'a jamais su faire autre chose, et tu es au milieu. »
NOM ANGLAIS : Saraband. DESCRIPTION ANGLAISE : “It goes, it comes back. It never learned anything else, and you are in the middle.”

QUESTION POSÉE AU JOUEUR : as-tu fini de sauter ? Elle va, et elle REVIENT. Le premier passage est annoncé deux temps, le second un seul, presque aussitôt ; qui s'est retourné pour la frapper après le premier la prend de face.
RÉPONSE VRAIE, chiffrée : sauter l'aller, ne PAS frapper, sauter le retour, puis frapper : au bout du retour elle est à bout d'élan et s'arrête 1,4 s, plus 0,8 s d'annonce. Simulé, un saut sur place, en images autour de son départ (l'aller et le retour ont les mêmes fenêtres à 2 images près) : à 25 px, de -44 à -8 ; à 40 px, de -34 à +2 ; à 60 px, de -20 à +14 ; à 80 px, de -8 à +28 ; à 100 px, de +4 à +42 ; à 120 px elle s'arrête sous toi : reculer d'un pas. Dos au mur, sauter VERS elle : à 25 px de -60 à -10, à 40 px de -60 à -2, à 60 px de -60 à +10, à 80 px de -60 à +24, à 100 px de -52 à +38, à 120 px de -40 à +52 ; sur place, collée au mur, on retombe dessus. Combat entier : attendre le retour, 0 coup, morte en 4,7 à 5,0 s en sautant sur place, 8,2 s en sautant par-dessus ; frapper dès l'aller passé (l'habitude prise avec les autres bêtes qui chargent), 2 coups ; marteler, 1 coup, morte en 2,5 à 4,0 s.
RALENTI TEMPOREL : elle glisse à 63 px/s et son retour s'annonce en 1,1 s au lieu de 0,4 : on a le temps de comprendre qu'elle revient. Son arrêt, étiré jusqu'à 2,6 s, donne trois coups d'épée tranquilles. C'est au retour qu'il faut le payer, pas à l'aller.

DÉFINITION (data/enemies/sarabande.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:sarabande,name:Sarabande,family:heavy,size:[30,24],hp:5,contactDamage:1,speed:30,chaseSpeedMultiplier:1.0,flying:false,knockbackResist:1.0,detectionRange:190,attackRange:130,loseRange:270,needsLineOfSight:true,movement:patrol,reaction:chase,preferredDistance:60,attacks:[{id:elle_va,name:Elle va,type:charge,damage:1,range:130,telegraph:0.8,active:0.6,recover:0.2,cooldown:2.2,telegraphAnim:telegraph_va,attackAnim:attack,lungeSpeed:180,knockback:200,sound:sounds/lever.wav},{id:elle_revient,name:Elle revient,weight:0.01,type:charge,damage:1,range:130,telegraph:0.4,active:0.6,recover:1.4,cooldown:2.2,telegraphAnim:telegraph_vient,attackAnim:attack,lungeSpeed:180,knockback:200,sound:sounds/lever.wav}],rewards:{score:200,drops:[{type:energy_orb,chance:0.45}]},light:{color:#ea5cff,radius:26},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (2) ET RÈGLES :
1. elle_va « Elle va » (It Goes). Deux temps d'annonce, elle bascule sur son berceau et glisse d'un trait, 180 px/s pendant 0,6 s, puis freine un demi-temps. 1 dégât.
2. elle_revient « Elle revient » (It Comes Back). Un seul temps d'annonce, la même course dans l'autre sens, puis 1,4 s d'arrêt. 1 dégât. weight 0,01 (le moteur n'accepte pas moins) : quand les deux sont prêtes elle commence TOUJOURS par aller ; ensuite les délais (2,2 s chacune) les font alterner d'eux-mêmes, vérifié sur 20 s simulées.
Course vraie : 108 px, puis 23 px de glissade. Portée au pire : 108 + 23 + 15 (demi-boîte) + 2 = 148 px. Mesure : 4,0 s, dix temps : 2 d'annonce, 1,5 de course, 0,5 de frein, 1 d'annonce, 1,5 de course, 3,5 d'arrêt. knockbackResist 1 : un coup ne l'arrête pas. À chaque annonce elle choisit son côté UNE fois et ne se retourne plus.
CONTRE UN MUR : le moteur sonne la bête qui charge dans un mur (reprise × 1,8, son golem_slam) et n'use PAS le délai de l'attaque. Si c'est l'aller qui finit dans le mur, elle ne revient pas : elle reprend l'aller 1,2 s plus tard (0,36 d'arrêt, 0,8 d'annonce), ce qui laisse 1,16 s pour frapper. Si c'est le retour, elle reste sonnée 2,5 s : l'y attirer est la vraie ruse.
CE QUI LA SÉPARE DES AUTRES CHARGES DU JEU : elles se règlent en UN saut puis on frappe ; ici ce réflexe coûte un cœur à chaque fois.
PLACEMENT : 150 px de sol plat de chaque côté de sa place, jamais de trou ni de pointes sur sa course (elle ne freine pas au bord), jamais deux dans la même salle. Jamais avec une Tocsine au premier passage.

PLANCHE : assets/sprites/enemies/sarabande.png, image 64×52, pivot [30, 52], 8 rangées (une par clip, dans l'ordre ci-dessous), 7 colonnes : ×1 448×416 px, ×4 1792×1664 px. Boîte 30×24 : x 15–45, y 28–52. Dessin (contour compris) x 4–55, y 16–52 au repos, y 10 en haut crête dressée. Sol = y 52.

CE QU'ON DOIT RECONNAÎTRE : une balançoire de fonte : un berceau d'acier cintré, posé sur son ventre, corne arrière haute et corne avant basse ; une traverse de laiton qui les relie de travers et dépasse derrière ; dessous, un lourd lingot de laiton pendu à deux sangles courtes, avec du jour tout autour. C'est le lingot qui porte le cœur, et c'est lui qui DIT de quel côté elle va partir : il recule avant. Pas un balancier d'horloge (le poids est plus large que haut, pendu à deux sangles), pas une barque (pas de coque pleine, pas de gouttes), pas une chope (essayé, corrigé).

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
berceau, une lame d'acier cintrée : corne arrière haute, ventre au sol, corne avant basse : T4 #384353 11,27 11,38 16,46 24,50 35,50 43,46 48,39 49,33
arête du berceau : T1 #8393a8 12,29 13,39 18,46 25,49 35,49 42,45
lueur du réverbère : T1 #e8b878 9,27 9,38 14,46
bout de la corne avant, un sabot d'émail : P #9d978c 45,36 45,29 53,28 52,37
bord clair de l'émail : T1 #cbc6ba 46,29 52,28
fêlure de l'émail : T1 #4a443f 49,30 48,34
traverse, une barre de laiton qui dépasse derrière : T2 #a3854b 5,24 48,29
bord clair de la traverse : T1 #c4a868 6,23 46,28
sangle arrière : T1 #8c7561 23,26 23,31
sangle avant : T1 #8c7561 37,28 37,32
masse suspendue, un lingot de laiton plus large en bas : P #7d6236 21,30 38,31 41,43 18,44
face éclairée de la masse : P #a3854b 21,30 27,30 25,44 18,44
dessus de la masse : T1 #c4a868 21,30 38,31
crête couchée, lame 1 : T2 #74459a 17,22 7,19
crête couchée, lame 2 : T1 #4c2a66 20,23 13,17
liseré du cœur, losange du haut : P #4a1060 29,33 31,35 29,37 27,35
cœur, losange du haut : P #ea5cff 30,32 32,34 30,36 28,34
centre du losange du haut : P #fbe6ff 30,33 31,34 30,35 29,34
liseré du cœur, losange du bas : P #4a1060 29,39 31,41 29,43 27,41
cœur, losange du bas : P #ea5cff 30,38 32,40 30,42 28,40
centre du losange du bas : P #fbe6ff 30,39 31,40 30,41 29,40
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 19,22 15,11 ; lame 2 T1 #74459a 23,23 23,13.

CLIPS :
idle — 4 images, 5 i/s (0.80 s), boucle : 0 repos ; 1 losange du haut +1 px (tic), lingot 1 px en avant ; 2 repos ; 3 losange du bas +1 px (tac), lingot 1 px en arrière.
walk — 4 images, 8 i/s (0.50 s), boucle, événements : footstep aux images 0 et 2 : 0 berceau penché de 5° en avant, lingot 2 px en arrière ; 1 elle glisse de 3 px, pose TENUE ; 2 berceau penché de 5° en arrière, lingot 2 px en avant ; 3 elle rattrape, pose TENUE.
telegraph_va — 4 images, durées 0.08 / 0.32 / 0.08 / 0.32 s (total 0.80 s), sans boucle, événements : sfx:lever aux images 0 et 2 : 0 le berceau bascule d'un cran de 8° VERS L'ARRIÈRE, le lingot recule de 4 px, crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 second cran : 14°, corne avant levée de 7 px, lingot contre la corne arrière, crête DRESSÉE ; 3 même pose tremblée d'1 px, cœur frappe.
telegraph_vient — 4 images, durées 0.05 / 0.15 / 0.05 / 0.15 s (total 0.40 s), sans boucle, événements : sfx:lever image 0 : 0 le lingot n'a pas eu le temps de revenir au milieu : il est DÉJÀ contre la corne arrière, berceau à 14°, crête DRESSÉE d'un coup (pas de mi-hauteur : c'est ce qui dit « elle repart ») ; 1 pose TENUE, cœur chaud ; 2 berceau à 18°, corne avant levée de 9 px ; 3 même pose tremblée d'1 px, cœur frappe.
attack — 6 images, durées 0.06 / 0.10 / 0.14 / 0.06 / 0.10 / 0.14 s (total 0.60 s), sans boucle, événements : fire image 0 : 0 le berceau a basculé de 12° VERS L'AVANT, lingot contre la corne avant, éclat #fbe6ff de 9 px sous le ventre ; 1 pose TENUE, trois traits #a9b6c6 de 6 px derrière elle, au ras du sol ; 2 même pose, traits plus courts, cœur chaud ; 3 berceau à 6°, lingot toujours en avant ; 4 pose TENUE, traits de 3 px ; 5 berceau à plat, lingot 4 px en avant.
recover — 4 images, durées 0.08 / 0.12 / 0.40 / 0.80 s (total 1.40 s), sans boucle : 0 elle freine : berceau penché de 6° en arrière, étincelle #fbe6ff de 3 px sous le ventre ; 1 pose TENUE, crête encore dressée (l'aller s'arrête ici, au bout de 0,2 s) ; 2 berceau à plat, lingot qui pend de travers, crête COUCHÉE : elle est finie ; 3 même pose, lingot d'aplomb, cœur éteint d'un ton : le temps de frapper.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 7 images, durées 0.10 / 0.10 / 0.20 / 0.10 / 0.10 / 0.10 / 0.12 s (total 0.82 s), sans boucle : 0 blanchie ; 1 les sangles vibrent d'1 px ; 2 CŒUR ÉTEINT, le lingot s'arrête en l'air au bout de sa balance, RIEN ne bouge ; 3 la sangle avant casse d'un coup, un ressort #c4a868 jaillit de la traverse ; 4 le lingot tombe au fond du berceau et le fait basculer de 20° ; 5 la traverse glisse derrière ; 6 berceau couché sur le flanc, lingot à terre, sangle molle, ressort mou, deux écailles d'émail.
