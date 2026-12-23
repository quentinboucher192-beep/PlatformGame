NOM ANGLAIS : Graftling. DESCRIPTION ANGLAISE : One branch grafted onto another. They go in twos, joined by a thread of sap: whichever stands raises the one that falls.
QUESTION POSÉE : Pourquoi celui que j'ai abattu se relève-t-il ?
RÉPONSE VRAIE (calculée) : parce que l'autre est debout. À 0 PV avec un partenaire vivant, il tombe (état Fallen, inoffensif, intouchable) et revient au bout de 5 s avec ses 3 PV et 0,6 s d'invulnérabilité ; le partenaire n'a rien à faire. Si le second tombe pendant ces 5 s, les deux meurent. Avec la lame seule : trois coups = 0,71 s, il reste donc 4,3 s pour rejoindre l'autre (640 px en courant), dix fois assez dans une salle où ils se tiennent à moins de 240 px. L'Onde (2 dégâts, traverse une cible) en ligne sur les deux gagne encore du temps. L'erreur punie est de courir ailleurs après le premier. Son bond : 0,55 s d'annonce, il vise jusqu'à 0,15 s de la fin, parcourt 44 px : reculer de 25 px, ou sauter PAR-DESSUS lui (vers l'avant) ; un saut sur place retombe sur lui six fois sur dix.
DÉFINITION (data/enemies/greffon.json ; champs absents = défaut) : {"id":"greffon","name":"Greffon","description":"Une branche greffée sur une autre. Ils vont par deux, liés par un fil de sève : celui qui reste relève celui qui tombe.","family":"ground","outremonde":"racines","animation":"animations/greffon.json","size":[14,26],"hp":3,"contactDamage":1,"speed":30,"knockbackResist":0.1,"detectionRange":150,"attackRange":60,"loseRange":240,"needsLineOfSight":true,"movement":"patrol","reaction":"chase","hopVelocity":0,"attacks":[{"id":"bond_greffe","name":"Bond greffé","type":"lunge","damage":1,"range":60,"telegraph":0.55,"active":0.4,"recover":0.8,"cooldown":2.4,"telegraphAnim":"telegraph","attackAnim":"attack","lungeSpeed":170,"knockback":160}],"rewards":{"score":140,"drops":[{"type":"energy_orb","chance":0.3},{"type":"health_orb","chance":0.1}]},"light":{"color":"#ffc24a","radius":26},"sounds":{"hurt":"sounds/enemy_hurt.wav","death":"sounds/enemy_death.wav","alert":"sounds/enemy_alert.wav"},"link":{"reviveSeconds":5,"beamDamage":0,"beamColor":"#ffc24a","range":240}}
ATTAQUES ET PORTÉES : « Bond greffé » (anglais « Grafted Leap »), type lunge au sol : vitesse 170 px/s freinée de 300 px/s², active 0,4 s = 44 px, plus la demi-boîte (7), le +2 de la frappe et 2 px de glisse = 55 px depuis son centre ; déclenché à 60 px. Le fil entre les deux est un dessin (beamDamage 0).
PLACEMENT : toujours DEUX, de 5 à 8 tuiles l'un de l'autre, même sol, avec la même propriété de niveau linkGroup (« greffon_<salle> ») ; un troisième resterait sans partenaire et mourrait normalement. Jamais dans une salle à Baliveau. Un Greffon posé seul est une bête ordinaire de 3 PV : bonne première rencontre.
PLANCHE : image 36×40, pivot [18, 38], boîte 14×26 = x 11..25, y 12..38 de l'image. 7 colonnes × 6 rangées : ×1 = 252×240 px, ×4 = 1008×960 px.
CE QU'ON DOIT RECONNAÎTRE : un Y : à gauche la branche sciée net au bois clair, à droite le greffon et son bourgeon vert, trois tours de ligature claire dessous, le coeur sous la ligature ; un fil d'ambre file vers son jumeau.
OMBRE : un Y épais sur un pied d'un seul bloc, une branche coupée à plat, l'autre terminée par deux feuilles.
DESSIN (image 0 de « idle ») :
P #4a3228 14,24 9,17 3,9 8,4 14,12 18,20 [branche coupée (arrière)]
P #e9e2c4 3,9 8,4 10,6 5,11 [coupe nette, bois clair]
P #6e4b36 17,22 20,14 26,8 30,11 25,17 22,24 [branche greffée (avant)]
P #6fd58a 25,9 26,2 30,5 34,2 33,9 29,12 [crête : bourgeon à deux feuilles]
P #b9f5a8 27,8 28,5 31,7 29,10 [bourgeon clair]
P #4a3228 13,23 23,23 23,34 28,38 20,38 18,36 15,38 8,38 13,34 [tronc et pied d'un seul bloc]
P #6e4b36 13,24 16,24 16,34 12,36 14,33 [joue claire]
T1 #e9e2c4 12,22 23,20 [ligature 1]
T1 #cfe8c0 12,24 23,22 [ligature 2]
E #8a4a1c 14,25 22,33 [logement du coeur]
E #ffc24a 15,26 21,32 [coeur]
E #fff2b0 16,27 18,29 [point blanc]
COEUR : ambre.
CRÊTE DRESSÉE (annonces) : les deux feuilles du bourgeon passent de 6 à 10 px, dressées et écartées ; la ligature s'éclaircit en #fff2b0.
CLIPS :
rangée 0 « idle » : 6 images, 6 i/s, en boucle. (0) dessin de repos. (1) bourgeon +1 px en bas. (2) les deux branches s'écartent d'1 px, coeur n1. (3) comme (2), coeur n0. (4) bourgeon -1 px. (5) retour.
rangée 1 « walk » : 6 images, 10 i/s, en boucle. (0) pied tendu de 2 px en avant. (1) corps -2 px, pied rassemblé. (2) corps -3 px, bourgeon rejeté en arrière. (3) corps -2 px. (4) retombée, corps écrasé d'1 px. (5) repos.
rangée 2 « telegraph » : 5 images, durées [0.1, 0.11, 0.11, 0.11, 0.12] s, une fois. (0) corps -> 1 px vers l'arrière. (1) corps écrasé de 3 px, coeur n1, bourgeon à mi-hauteur. (2) branches rabattues de 3 px l'une vers l'autre, coeur n1. (3) coeur n2, crête dressée, ligature #fff2b0. (4) même pose tremblée d'1 px.
rangée 3 « attack » : 4 images, durées [0.06, 0.12, 0.12, 0.1] s, une fois, événement « hit » image 0. (0) corps étiré de 4 px, penché de 20° en avant, pied qui quitte le sol. (1) en vol : bourgeon en pointe devant, à x 34. (2) même pose, coeur n1. (3) pied reposé, corps écrasé de 2 px.
rangée 4 « hurt » : 3 images, durées [0.12, 0.12, 0.1] s, une fois. (0) plié en deux vers l'arrière, coeur #8a4a1c. (1) à demi redressé, coeur n0, bourgeon rabattu : un coup ordinaire n'étourdit que 0,22 s, on ne voit donc que ces deux premières images (0,24 s). (2) COUCHÉ : branches à plat au sol sur 26 px, coupe et ligature en #fff2b0 plein, coeur #8a4a1c. C'est l'image qui reste pendant les 5 s où il est à terre ; le moteur la rend à 40 % d'opacité et dessine autour l'anneau qui se referme jusqu'au réveil : la coupe et la ligature doivent rester les deux seules taches claires pour qu'on lise « tombé, pas mort ».
rangée 5 « death » : 7 images, 9 i/s, une fois. (0) ligature rompue, coeur n0. (1) les deux branches se séparent, coeur éteint. (2) la branche sciée tombe à gauche. (3) la branche greffée tombe à droite, bourgeon fané #143d2c. (4) tronc fendu. (5) éclats clairs #e9e2c4 et deux feuilles. (6) deux éclats au sol.
