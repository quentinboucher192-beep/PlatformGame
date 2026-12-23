# Pavane

DESCRIPTION (affichée) : « Elle pave la rue depuis toujours. La rue est finie ; elle, non. »
NOM ANGLAIS : Pavestep. DESCRIPTION ANGLAISE : “It has been paving the street forever. The street is finished; it is not.”

QUESTION POSÉE AU JOUEUR : tiens-tu la cadence ? Un coup au sol tous les 1,6 s, deux ondes qui courent, et elle avance entre les coups.
RÉPONSE VRAIE, chiffrée : un saut par mesure, sans jamais cesser d'avancer. L'onde court à 120 px/s : l'heure du saut dépend de ta place. Simulé, en images autour du choc : à 25 px, de -56 à -4 ; à 40 px, de -40 à +16 ; à 60 px, de -20 à +36 ; à 80 px, de 0 à +56 ; à 96 px, de +16 à +58. Un saut par mesure en frappant entre deux : 0 coup, morte en 2,5 à 4,0 s. Marteler sans sauter : 1 à 2 coups. Le piège : sauter trop tôt parce qu'on est loin. Elle avance à 40 px/s entre deux coups : attendre qu'elle s'éloigne ne marche pas, elle gagne un pas à chaque mesure.
RALENTI TEMPOREL : l'onde court à 42 px/s : le saut simple (0,68 s) la laisse passer sans effort et on la voit venir ; une mesure dure jusqu'à 3,9 s.

DÉFINITION (data/enemies/pavane.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:pavane,name:Pavane,family:heavy,size:[20,30],hp:7,contactDamage:1,speed:40,chaseSpeedMultiplier:1.0,flying:false,knockbackResist:1.0,detectionRange:180,attackRange:130,loseRange:260,needsLineOfSight:true,movement:patrol,reaction:chase,preferredDistance:60,attacks:[{id:coup_de_pave,name:Coup de pavé,type:slam,damage:1,range:100,telegraph:0.8,active:0.4,recover:0.4,cooldown:0.4,telegraphAnim:telegraph,attackAnim:attack,projectileSpeed:120,knockback:170}],rewards:{score:190,drops:[{type:energy_orb,chance:0.45}]},light:{color:#ea5cff,radius:26},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (1) ET RÈGLES :
1. coup_de_pave « Coup de pavé » (Paver's Blow). Le fût saute de 10 px et retombe : choc sous lui (50 px de large) et deux ondes au sol. Portée au pire : 10 (demi-boîte) + 100 + 7 (rayon) = 117 px du centre. Mesure : 1,6 s, quatre temps.
AUCUNE pause longue : le repos fait partie de la mesure (telegraph 0,8 + active 0,4 + cooldown 0,4). C'est ce qui la sépare du Souchard et de la Buvonde, qui frappent aussi le sol mais une fois, après un guet : ici il n'y a pas de guet, on saute à chaque mesure ou l'on recule.
PLACEMENT : 120 px de sol plat des deux côtés ; sur un sol en marches l'onde s'arrête au premier bord et la leçon disparaît. Jamais deux ensemble. knockbackResist 1 : on ne l'interrompt pas.

PLANCHE : assets/sprites/enemies/pavane.png, image 56×72, pivot [27, 72], 6 rangées (une par clip, dans l'ordre ci-dessous), 7 colonnes : ×1 392×432 px, ×4 1568×1728 px. Boîte 20×30 : x 17–37, y 42–72. Dessin (contour compris) x 4–46, y 24–72 au repos, y 14 en haut crête dressée. Sol = y 72.

CE QU'ON DOIT RECONNAÎTRE : une hie de paveur : un T. Un sabot lourd et large, une hampe haute et mince, une traverse à deux bras INÉGAUX d'où pendent deux poignées de longueurs différentes. Deux poignées courbes près du fût faisaient une théière (essayé, corrigé) ; deux bras égaux feraient une balance. Pas de tête : le cœur est à mi-hauteur, dans la noix.

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
fût, une hampe haute et mince : P #7d6236 23,62 24,28 30,28 32,62
face éclairée du fût : P #a3854b 23,62 24,28 26,28 26,62
lueur du réverbère : T1 #e8b878 23,60 24,30
noix qui porte le cœur, à mi-hauteur du fût : P #4f3c22 21,58 21,44 25,41 32,41 35,45 34,58
dessus de la noix : T1 #a3854b 21,44 25,41 32,41
traverse d'acier, deux bras inégaux, elle penche vers l'avant : T4 #5d6b80 9,27 40,30
arête de la traverse : T1 #a9b6c6 9,25 40,28
poignée arrière, longue, en bois sombre : P #6e5a4a 5,26 10,26 11,38 7,39
poignée avant, courte : P #6e5a4a 39,29 44,30 44,37 40,37
sabot, un bloc d'acier plus large en bas : P #384353 14,71 15,63 20,60 35,60 39,63 40,71
dessus du sabot : P #5d6b80 15,64 20,60 35,60 39,64
semelle d'émail : T1 #b9b3a6 15,71 39,71
fêlure de la semelle : T1 #4a443f 30,71 32,69
crête couchée, lame 1 : T2 #74459a 30,32 38,35
crête couchée, lame 2 : T1 #4c2a66 30,35 37,39
crête couchée, lame 3 : T1 #4c2a66 31,38 36,42
liseré du cœur, losange du haut : P #4a1060 27,44 29,47 27,50 25,47
cœur, losange du haut : P #ea5cff 28,43 30,46 28,49 26,46
centre du losange du haut : P #fbe6ff 28,45 29,46 28,47 27,46
liseré du cœur, losange du bas : P #4a1060 27,53 29,56 27,59 25,56
cœur, losange du bas : P #ea5cff 28,52 30,55 28,58 26,55
centre du losange du bas : P #fbe6ff 28,54 29,55 28,56 27,55
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 30,27 34,15 ; lame 2 T1 #74459a 27,26 27,15 ; lame 3 T1 #74459a 23,25 19,17.

CLIPS :
idle — 4 images, 5 i/s (0.80 s), boucle : 0 repos ; 1 losange du haut +1 px (tic), poignée arrière balance d'1 px ; 2 repos ; 3 losange du bas +1 px (tac), poignée avant balance d'1 px.
walk — 6 images, 10 i/s (0.60 s), boucle, événements : footstep aux images 2 et 5 : 0 le bord avant du sabot se lève de 2 px ; 1 tout avance de 2 px, traverse penchée de 3° en arrière ; 2 sabot à plat, pose TENUE ; 3 le bord arrière se lève de 2 px ; 4 tout avance de 2 px, traverse penchée de 3° en avant ; 5 sabot à plat, pose TENUE.
telegraph — 4 images, durées 0.08 / 0.32 / 0.08 / 0.32 s (total 0.80 s), sans boucle, événements : sfx:story_tick aux images 0 et 2 : 0 la hampe monte d'un cran de 5 px dans le sabot, qui reste au sol, crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 second cran : hampe 10 px plus haut, poignées à l'horizontale ; 3 même pose tremblée d'1 px, crête DRESSÉE, cœur frappe.
attack — 4 images, durées 0.05 / 0.10 / 0.12 / 0.13 s (total 0.40 s), sans boucle, événements : fire image 0 : 0 hampe retombée 2 px plus bas qu'au repos, sabot écrasé de 2 px et élargi d'1 px de chaque côté, éclat #fbe6ff de 24 px de long au ras du sol ; 1 éclat troué, deux éclats d'émail qui sautent de 8 px ; 2 la hampe remonte de 2 px ; 3 pose de repos, crête à mi-hauteur.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 7 images, durées 0.10 / 0.10 / 0.20 / 0.10 / 0.10 / 0.10 / 0.12 s (total 0.82 s), sans boucle : 0 blanchie ; 1 la hampe tremble d'1 px ; 2 CŒUR ÉTEINT, RIEN ne bouge ; 3 la noix s'ouvre, un ressort #c4a868 en sort vers le haut, 12 px ; 4 la traverse glisse d'un côté ; 5 la hampe se couche derrière ; 6 sabot seul debout, hampe et traverse au sol, ressort mou, trois écailles d'émail.
