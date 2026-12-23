NOM ANGLAIS : Broodfan. DESCRIPTION ANGLAISE : A wooden fan full of cells: as long as it holds the ground, it keeps letting Phyllies out.
QUESTION POSÉE : Faut-il se battre contre ce qui arrive, ou contre ce qui l'envoie ?
RÉPONSE VRAIE (calculée) : contre le nid. Elles naissent PAR DEUX, la première fois 1,7 s après qu'il a vu Nova (alerte 0,32 + annonce 1,0 + sortie 0,4), puis toutes les 5,9 s (1,0 + 0,4 + 4,5 : la récupération de 0,7 s et la recharge courent ensemble), trois Phyllies vivantes au plus (maxSummoned est compté sur summonedBy) : la salle ne se noie jamais, 3 × 2 PV. En tuer une rouvre seulement sa place. On ne peut plus finir la salle avant que la question existe : à la course puis à la lame, douze lames mènent à 5 s environ, deux Phyllies en l'air depuis 1,7 s ; l'Onde ne lui fait que la moitié : douze Ondes, 120 d'énergie sur 150, 6 à 6,5 s. Qui perd du temps sur les deux premières en revoit arriver à 7,6 s. Le nid tombe, et GameWorld::onEnemyKilled fait disparaître AVEC lui tout ce qu'il a fait naître (vanishing : ni butin ni points). Il ne blesse pas au contact, ne frappe pas, et knockbackResist 1 fait qu'un coup n'interrompt pas une naissance commencée. Un sprint de 195 px arrive sur lui avec la première paire. Il voit à 320 px, plus loin que l'Onde ne porte (300) : on ne le vide pas sans qu'il réponde. Les Phyllies tuées gardent leur butin (une orbe d'énergie sur trois ou quatre) : accepté, l'énergie revient déjà seule (18 par seconde) et chacune coûte 5,9 s d'attente. Ce qui le sépare de la Lingotière de la Forge (fixe, une à la fois, deux au plus, 7 PV, au sol) : ses enfants volent et passent au-dessus de la mêlée, et la salle ne finit que par lui.
DÉFINITION (data/enemies/couvain.json ; champs absents = défaut) : {"id":"couvain","name":"Couvain","description":"Un éventail de bois creusé d'alvéoles : tant qu'il tient au sol, il relâche des Phyllies.","family":"turret","outremonde":"racines","animation":"animations/couvain.json","size":[30,30],"hp":12,"contactDamage":0,"speed":0,"chaseSpeedMultiplier":1.0,"knockbackResist":1,"detectionRange":320,"attackRange":320,"loseRange":340,"needsLineOfSight":true,"movement":"stationary","reaction":"none","hopVelocity":0,"attacks":[{"id":"envol_de_nymphes","name":"Envol de nymphes","type":"summon","damage":0,"range":320,"telegraph":1.0,"active":0.4,"recover":0.7,"cooldown":4.5,"telegraphAnim":"telegraph","attackAnim":"summon","summonId":"phyllie","summonCount":2,"maxSummoned":3}],"damageMultipliers":{"wave":0.5},"rewards":{"score":300,"drops":[{"type":"energy_orb","chance":0.8},{"type":"health_orb","chance":0.4}]},"light":{"color":"#ffc24a","radius":48},"sounds":{"hurt":"sounds/enemy_hurt.wav","death":"sounds/shell_shatter.wav","alert":"sounds/enemy_alert.wav"}}
ATTAQUES ET PORTÉES : « Envol de nymphes » (anglais « Nymph Flight »), type summon : aucun dégât, aucune portée de frappe. Les deux Phyllies naissent à 28 px de lui, une de chaque côté, au niveau du sol, déjà éveillées ; elles gardent leurs propres règles (piqué déclenché à 120 px).
PLACEMENT : au fond de la salle, à 12 à 16 tuiles de l'entrée, 3 tuiles de sol libre et 4 tuiles d'air de chaque côté (les Phyllies naissent à ±28 px) ; needsLineOfSight l'empêche de couver tant que Nova n'est pas en vue. Un seul par salle ; jamais avec d'autres volants. La Phyllie doit avoir été vue seule avant lui. La sortie de la salle dépend de sa mort seule (événement killed).
PLANCHE : image 56×48, pivot [28, 46], boîte 30×30 = x 13..43, y 16..46 de l'image. 8 colonnes × 5 rangées : ×1 = 448×240 px, ×4 = 1792×960 px.
CE QU'ON DOIT RECONNAÎTRE : un éventail festonné posé sur des griffes, cinq festons ronds détachés l'un de l'autre (2 à 6 px d'entaille), chacun percé d'une alvéole À JOUR de taille différente (4, 6, 7, 6, 4 px) : un rayon de ruche déplié, pas un visage ; dessous, un manche qui se serre de 20 à 10 px, où bat le coeur, et trois griffes.
OMBRE : cinq ronds percés en arc sur un pied mince : du jour dans chaque rond et sous les festons ; ni visage, ni chaudron (première version refusée pour cela), ni urne (Lumignon), ni boule (Bogue).
DESSIN (image 0 de « idle ») :
P #4a3228 23,33 9,27 14,16 28,10 42,16 47,27 33,33 [éventail, corps]
P #6e4b36 24,32 11,26 16,17 27,12 26,32 [flanc éclairé]
E #4a3228 2,18 14,30 [feston 1]
E #4a3228 8,6 22,20 [feston 2]
E #4a3228 20,1 36,17 [feston 3, le plus grand]
E #4a3228 34,6 48,20 [feston 4]
E #4a3228 42,18 54,30 [feston 5]
E #96704c 4,20 12,28 [lèvre 1]
E #96704c 10,8 20,18 [lèvre 2]
E #96704c 22,3 34,15 [lèvre 3]
E #96704c 36,8 46,18 [lèvre 4]
E #96704c 44,20 52,28 [lèvre 5]
EFFACE (transparent) ellipse 6,22 9,25 [alvéole 1, à jour (4 px)]
EFFACE (transparent) ellipse 12,10 17,15 [alvéole 2, à jour (6 px)]
EFFACE (transparent) ellipse 25,6 31,12 [alvéole 3, à jour (7 px)]
EFFACE (transparent) ellipse 38,10 43,15 [alvéole 4, à jour (6 px)]
EFFACE (transparent) ellipse 47,22 50,25 [alvéole 5, à jour (4 px)]
T1 #2b1d1a 28,18 28,26 [pli central]
T1 #2b1d1a 18,20 23,28 [pli]
T1 #2b1d1a 38,20 33,28 [pli]
P #6e4b36 18,31 38,31 33,39 33,43 23,43 23,39 [manche, qui se serre de 20 à 10 px]
P #2b1d1a 14,46 22,42 34,42 42,46 33,45 28,44 23,45 [griffes de racine]
E #8a4a1c 23,26 33,36 [logement du coeur]
E #ffc24a 25,28 31,34 [coeur]
E #fff2b0 26,29 28,31 [point blanc]
P #2f9a5c 23,41 17,36 18,40 [crête repliée, gauche]
P #2f9a5c 33,41 39,36 38,40 [crête repliée, droite]
COEUR : ambre.
CRÊTE DRESSÉE (annonces) : les deux feuilles repliées contre le manche se dressent à la verticale (de 5 à 12 px, sommets x 16 et x 40, y 28) ; les lèvres d'alvéoles passent de #96704c à #c49a6c.
CLIPS (le moteur joue « summon » par son nom au départ de l'invocation ; « stationary » dispense du clip de marche) :
rangée 0 « idle » : 6 images, 5 i/s, en boucle. (0) dessin de repos. (1) coeur n1, festons 1 et 5 baissés d'1 px. (2) coeur n1, festons 2 et 4 baissés d'1 px, 1 et 5 revenus. (3) coeur n0, feston 3 monté d'1 px. (4) coeur n0, feston 3 revenu, une étincelle #ff7cc0 d'1 px passe derrière l'alvéole 2. (5) retour vers (0).
rangée 1 « telegraph » : 6 images, durées [0.16, 0.16, 0.16, 0.16, 0.18, 0.18] s, une fois. (0) coeur n1, feuilles à mi-hauteur. (1) deux gouttes roses #ff7cc0 de 3 px montent du manche vers les alvéoles 2 et 4. (2) les gouttes sont à mi-chemin des deux plis de côté, coeur n2, feuilles dressées. (3) les alvéoles 2 et 4 se remplissent : une nymphe de 4 px dans chacune. (4) nymphes de 6 px qui touchent la lèvre, les deux lèvres #fff2b0. (5) même image tremblée d'1 px, éventail penché de 2 px vers l'avant.
rangée 2 « summon » : 4 images, durées [0.06, 0.1, 0.12, 0.12] s, une fois, événement « hit » image 1. (0) les deux nymphes sortent à moitié, l'une à gauche, l'autre à droite, deux ailes roses de 4 px chacune. (1) alvéoles 2 et 4 vides et à jour, deux pétales #ffe0f2 à 6 px au-dessus de chacune. S'il ne reste qu'une place sur trois, le jeu n'en fait naître qu'une et l'image en montre deux : accepté. (2) éventail revenu droit, coeur n1. (3) feuilles qui se replient, coeur n0.
rangée 3 « hurt » : 2 images, 12 i/s, une fois. (0) (clip exigé, jamais joué en partie) éventail écrasé de 2 px, éclat #fff2b0 sur le bord droit. (1) retour, coeur n1.
rangée 4 « death » : 8 images, 10 i/s, une fois. (0) fente sombre #2b1d1a du manche au sommet, coeur n1. (1) coeur éteint, l'éventail s'ouvre en deux moitiés. (2) moitiés écartées de 6 px, cire brisée. (3) moitiés penchées à 45°. (4) moitiés au sol. (5) griffes seules et quatre éclats. (6) trois éclats #6e4b36. (7) deux éclats #4a3228 au sol.
