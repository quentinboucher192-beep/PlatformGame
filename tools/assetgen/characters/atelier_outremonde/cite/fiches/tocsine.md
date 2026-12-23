# Tocsine

DESCRIPTION (affichée) : « Elle n'a rien contre toi. Elle le dit seulement à tout le monde. »
NOM ANGLAIS : Tattlebell. DESCRIPTION ANGLAISE : “It has nothing against you. It just tells everyone.”

QUESTION POSÉE AU JOUEUR : vas-tu te faire voir ? Dès qu'elle te voit (130 px), elle sonne, et tout ce qui est au repos ou en ronde à 130 px autour d'elle est prévenu, à travers les murs.
RÉPONSE VRAIE, chiffrée : la prendre de loin ou ne pas passer dans son œil. Une Onde porte à 300 px et lui prend ses 2 PV : elle meurt sans avoir sonné. Sans énergie : passer derrière un mur ou un pilier (elle a besoin de te voir), ou l'approcher par-dessous. Trop tard ? Se cacher 2,5 s rend leur calme aux bêtes réveillées, et à elle. Ses tintements partent vers l'endroit où tu étais au DÉBUT du son : simulé à 60, 90 et 120 px, un pas de 24 images EN S'ÉLOIGNANT passe toujours, commencé de 0,8 s avant le tir à 0,8 s après ; le même pas VERS elle ramène sous le tintement d'à côté, et rester est toujours puni à 90 px et moins. Dos au mur, où le pas en arrière n'existe pas : courir SOUS elle dès l'annonce, au plus tard 16 images avant le tir à 60 px, 36 à 90 px, 56 à 120 px ; ou, si l'on a manqué le départ, attendre le tintement et sauter par-dessus vers elle (à 90 px, de 164 à 184 images après le tir : 20 images, c'est la solution de secours). Combat entier : 0 coup, morte en 3,1 à 6,8 s.
RALENTI TEMPOREL : les tintements tombent à 19 px/s, on passe entre eux. L'alerte, elle, part dans l'instant : le Ralenti n'empêche pas d'être vue.

DÉFINITION (data/enemies/tocsine.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:tocsine,name:Tocsine,family:flying,size:[16,18],hp:2,contactDamage:0,speed:44,chaseSpeedMultiplier:1.0,flying:true,knockbackResist:0.3,detectionRange:130,attackRange:130,loseRange:240,needsLineOfSight:true,movement:fly,reaction:keepDistance,preferredDistance:110,attacks:[{id:trois_tintements,name:Trois tintements,type:spread,damage:1,range:130,telegraph:0.8,active:0.4,recover:0.8,cooldown:2.4,telegraphAnim:telegraph,attackAnim:attack,projectile:tintement,projectileSpeed:55,gravity:0,count:3,spread:40,lead:0.01,origin:[0,-2],projectileRadius:5,knockback:110,hitEffect:charge_spark,sound:sounds/story_gong.wav}],powers:{reinforcements:{enabled:true,radius:130}},rewards:{score:150,drops:[{type:energy_orb,chance:0.35}]},light:{color:#ea5cff,radius:24},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/mech_alarm.wav}}

ATTAQUES (1) ET RÈGLES :
1. trois_tintements « Trois tintements » (Three Chimes). Trois éclats de son en éventail (40° entre eux), très lents, visés au début du son. Portée au pire : 7 + 55 × 4 (durée de vie) + 5 = 232 px. Mesure : 3,6 s, neuf temps.
powers.reinforcements {enabled true, radius 130} : au passage de repos à alerte, le moteur réveille les autres (sauf les dormantes et les déguisées) ; il ne les appelle pas par un téléporteur, il les prévient. Sa voix est sounds/mech_alarm.wav (sounds.alert). lead 0,01 : presque nul, mais non nul, car un éventail sans aucune avance part toujours à l'horizontale et passerait au-dessus de Nova.
PLACEMENT, règle ferme : toujours avec deux ou trois bêtes de sol à moins de 130 px d'elle, dont une visible du chemin de Nova ; seule, elle n'a pas de question. Ces bêtes ne portent JAMAIS dormant:true dans la salle : le moteur n'éveille pas une dormante par une alerte (Enemy::alert les ignore), et la leçon disparaîtrait. 40 px libres derrière l'endroit où Nova la rencontre, pour le pas en arrière. Un pilier, une corniche ou un mur à moins de 60 px de son chemin ; on doit la VOIR 40 px avant qu'elle voie. Son rayon traverse les murs : pas de bête d'une autre salle dans ces 130 px.

PLANCHE : assets/sprites/enemies/tocsine.png, image 72×56, pivot [38, 37], 6 rangées (une par clip, dans l'ordre ci-dessous), 6 colonnes : ×1 432×336 px, ×4 1728×1344 px. Boîte 16×18 : x 30–46, y 19–37. Dessin (contour compris) x 4–56, y 13–53 au repos, y 6 en haut crête dressée. La bête vole : y 37 est le bas de sa boîte, pas le sol.

CE QU'ON DOIT RECONNAÎTRE : une cloche penchée qui nage, sa corde de sonneur en S derrière elle, un gland au bout ; le battant pend SOUS la lèvre et c'est le cœur. Ni méduse (bord dur, bouche en biais, une seule corde, derrière), ni fleur.

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
corde de sonneur : elle ondule en S derrière : T2 #6e5a4a 32,21 25,18 21,23 23,29 18,33 13,30
brin éclairé de la corde : T1 #8c7561 31,20 25,17 21,22
gland de la corde : P #4c2a66 13,28 14,32 7,35 5,31
anse, deux boucles de laiton : T2 #7d6236 32,22 29,16 34,14 36,19
seconde boucle, plus petite : T2 #4f3c22 35,19 38,14 41,17 39,21
robe de la cloche, penchée vers l'avant, bouche ouverte : P #7d6236 30,24 33,19 40,18 45,23 48,30 54,33 51,37 40,40 34,42 33,37 30,31
face éclairée : P #a3854b 30,24 33,19 37,18 35,27 38,39 34,42 33,37 30,31
lueur du réverbère : T1 #e8b878 30,24 30,31 33,37
lèvre de la cloche, en émail : P #b9b3a6 54,33 51,37 40,40 34,42 34,39 41,37 50,34
fêlure de la lèvre, elle remonte dans la robe : T1 #4a443f 44,38 43,33 45,29
tige du battant : T1 #8393a8 42,38 44,42
crête couchée, lame 1 : T1 #74459a 37,18 28,14
crête couchée, lame 2 : T1 #4c2a66 32,20 26,14
liseré du cœur, losange du haut : P #4a1060 44,42 46,44 44,46 42,44
cœur, losange du haut : P #ea5cff 45,41 47,43 45,45 43,43
centre du losange du haut : P #fbe6ff 45,42 46,43 45,44 44,43
liseré du cœur, losange du bas : P #4a1060 44,47 46,49 44,51 42,49
cœur, losange du bas : P #ea5cff 45,46 47,48 45,50 43,48
centre du losange du bas : P #fbe6ff 45,47 46,48 45,49 44,48
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 38,18 40,8 ; lame 2 T1 #74459a 34,19 32,7.

CLIPS :
idle — 4 images, 6 i/s (0.67 s), boucle : 0 repos ; 1 battant 2 px en avant, losange du haut +1 px ; 2 repos ; 3 battant 2 px en arrière, losange du bas +1 px.
move — 6 images, 10 i/s (0.60 s), boucle : 0 la corde pousse : la vague est à la boucle proche ; 1 la vague passe à la deuxième boucle, cloche +1 px ; 2 la vague arrive au gland, gland à l'opposé de 3 px ; 3 repos, pose TENUE ; 4 la vague repart, cloche -1 px ; 5 pose TENUE.
telegraph — 4 images, durées 0.10 / 0.30 / 0.10 / 0.30 s (total 0.80 s), sans boucle : 0 la cloche bascule de 20° en arrière, crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 20° de plus, battant collé à la lèvre arrière, corde tendue droite ; 3 même pose tremblée d'1 px, crête DRESSÉE, cœur frappe.
attack — 4 images, durées 0.06 / 0.10 / 0.12 / 0.12 s (total 0.40 s), sans boucle, événements : fire image 0 : 0 la cloche rabat de 45° vers l'avant, battant contre la lèvre avant, éclat #fbe6ff de 7 px au point de choc ; 1 deux arcs #ea5cff de 1 px devant la bouche, rayons 8 et 13 ; 2 battant de l'autre côté ; 3 position de repos, crête à mi-hauteur.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 6 images, durées 0.10 / 0.10 / 0.18 / 0.10 / 0.10 / 0.12 s (total 0.70 s), sans boucle : 0 blanchie ; 1 le battant se décroche de 2 px ; 2 CŒUR ÉTEINT, cloche immobile en l'air, RIEN ne bouge : pas un son ; 3 la corde se détend et tombe en boucles, un ressort #c4a868 sort par l'anse ; 4 la cloche tombe sur la lèvre et se fend le long de la fêlure ; 5 deux moitiés de cloche, corde en tas, battant éteint à côté.
