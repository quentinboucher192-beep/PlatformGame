NOM ANGLAIS : Twiner. DESCRIPTION ANGLAISE : A vine knotted upon itself, two pink horns at its ends. Nothing hurts it while its stake holds it by a thread.
QUESTION POSÉE : Mes coups ne lui font rien : à quoi mène ce fil vert ?
RÉPONSE VRAIE (calculée) : à son Tuteur. Tant qu'il vit, EnemyMechanics::intercept refuse TOUS les coups (étincelles, son de bouclier) ; un rai #7cf0a8 part de lui vers elle à travers les murs. Le Tuteur brisé (6 lames ou 3 Ondes), le fil casse, chaque Volubile de la bande est étourdie 3,0 s une seule fois (clip « dizzy ») puis reste une bête de 3 PV : trois lames. 3,0 s à 150 px/s = 450 px : on a le temps de revenir d'une galerie voisine pour la première. Sa volute avance à 56 px/s, à l'horizontale, à 16 à 24 px du sol, dans le sens où la Volubile regardait au DÉBUT de l'annonce (0,75 s) : on la saute, on glisse dessous (la glissade fait 11 px de haut) ou on passe derrière.
DÉFINITION (data/enemies/volubile.json ; champs absents = défaut) : {"id":"volubile","name":"Volubile","description":"Une liane nouée sur elle-même, deux cornets roses au bout. Rien ne la blesse tant que son tuteur la tient par un fil.","family":"caster","outremonde":"racines","animation":"animations/volubile.json","size":[18,18],"hp":3,"contactDamage":1,"speed":24,"chaseSpeedMultiplier":1.0,"knockbackResist":0.2,"detectionRange":180,"attackRange":150,"loseRange":240,"needsLineOfSight":true,"movement":"guard","reaction":"keepDistance","preferredDistance":90,"hopVelocity":0,"attacks":[{"id":"volute","name":"Volute","type":"spread","damage":1,"range":150,"telegraph":0.75,"active":0.2,"recover":0.7,"cooldown":2.8,"telegraphAnim":"telegraph","attackAnim":"attack","minRange":24,"projectile":"volute","projectileSpeed":56,"gravity":0,"count":1,"spread":0,"origin":[20,-20],"projectileRadius":4,"knockback":140,"hitEffect":"spores","sound":"sounds/spore_spit.wav"}],"rewards":{"score":180,"drops":[{"type":"energy_orb","chance":0.4}]},"light":{"color":"#ff7cc0","radius":28},"sounds":{"hurt":"sounds/enemy_hurt.wav","death":"sounds/enemy_death.wav","alert":"sounds/enemy_alert.wav"},"totem":{"id":"tuteur","offset":[-64,0],"stun":3.0,"beamColor":"#7cf0a8"}}
ATTAQUES ET PORTÉES : « Volute » (anglais « Pollen Curl »), type spread à un seul tir, sans lead donc droit devant : 20 px d'avance + 56 px/s × 4 s de vie + 4 de rayon = 248 px au pire, quel que soit le point de déclenchement (150 px).
PLACEMENT : deux ou trois dans la même salle, chacune avec la propriété de niveau totem = l'identifiant de l'objet du MÊME Tuteur : toute la bande est tenue par lui. Sans cette propriété, le moteur fait naître un Tuteur 64 px derrière chacune (summonedBy, non compté) : repli pour l'éditeur seulement, il lui faut du sol. Le fil doit traverser au moins un pan de mur visible : Tuteur dans la galerie voisine, à moins de 20 tuiles. Première rencontre : une Volubile, un Tuteur, dans la même salle.
PLANCHE : image 46×36, pivot [20, 34], boîte 18×18 = x 11..29, y 16..34 de l'image. 8 colonnes × 7 rangées : ×1 = 368×252 px, ×4 = 1472×1008 px.
CE QU'ON DOIT RECONNAÎTRE : un noeud de liane percé d'un jour, un cornet rose vers l'avant, un cornet dressé : une petite fanfare. Le fil vert qui lui tombe dessus vient du moteur.
OMBRE : un noeud à jour, trapu, avec un cornet évasé devant et un cornet en étoile dessus ; aucune tête, aucune patte.
DESSIN (image 0 de « idle ») :
T4 #1f6b45 8,30 4,24 8,18 18,16 28,20 32,27 27,32 18,33 8,30 [grande boucle du noeud]
T4 #2f9a5c 12,34 15,25 22,18 30,16 [brin qui croise]
T1 #6fd58a 7,28 5,24 9,19 17,17 [arête claire]
P #c2408c 27,18 33,14 40,7 43,14 42,22 34,20 [cornet avant]
P #ffe0f2 39,8 43,14 42,21 39,15 [gorge du cornet]
P #ff7cc0 16,17 15,11 9,4 17,6 21,1 23,7 28,6 22,12 20,17 [crête : cornet dressé]
P #ffe0f2 16,8 21,5 23,9 19,12 [gorge de la crête]
T2 #2f9a5c 7,29 2,31 1,27 4,26 [vrille de queue]
E #8a4a1c 14,21 23,30 [logement du coeur]
E #ff7cc0 15,22 22,29 [coeur]
E #ffe0f2 17,23 20,26 [point blanc]
COEUR : rose.
CRÊTE DRESSÉE (annonces) : le cornet du haut s'ouvre de 12 à 18 px de large et se dresse de 4 px ; sa gorge #ffe0f2 grossit de 2 px.
CLIPS :
rangée 0 « idle » : 6 images, 6 i/s, en boucle. (0) dessin de repos. (1) noeud +1 px en largeur, coeur n1. (2) cornet avant -1 px, cornet haut +1 px. (3) comme (2). (4) noeud revenu, coeur n0. (5) vrille de queue relevée de 2 px.
rangée 1 « walk » : 6 images, 8 i/s, en boucle. (0) noeud écrasé de 2 px. (1) noeud basculé de 10° vers l'avant, vrille tendue. (2) la boucle avant se pose 3 px plus loin. (3) la boucle arrière suit, corps -1 px. (4) corps droit, vrille ramenée. (5) comme (0), à demi.
rangée 2 « telegraph » : 5 images, durées [0.14, 0.15, 0.15, 0.15, 0.16] s, une fois. (0) cornet avant reculé de 2 px, coeur n1. (1) une boule rose de 4 px part du coeur dans la liane. (2) la boule est au col du cornet avant, coeur n2, crête à mi-hauteur. (3) cornet avant gonflé de 3 px, crête dressée. (4) même pose tremblée d'1 px, gorge #fff2b0.
rangée 3 « attack » : 4 images, durées [0.05, 0.08, 0.1, 0.1] s, une fois, événement « hit » image 0. (0) cornet projeté de 3 px en avant, volute de 5 px à la bouche. (1) cornet au plus ouvert, noeud reculé de 2 px. (2) cornet dégonflé, coeur n0. (3) repos.
rangée 4 « dizzy » : 4 images, 6 i/s, en boucle. (0) noeud desserré : boucle élargie de 3 px, cornets tombants vers le sol. (1) cornets balancés de 2 px à gauche. (2) cornets au centre, coeur #c2408c. (3) cornets balancés de 2 px à droite.
rangée 5 « hurt » : 2 images, 12 i/s, une fois. (0) noeud reculé de 3 px, cornets fermés. (1) noeud revenu, cornet haut penché.
rangée 6 « death » : 8 images, 10 i/s, une fois. (0) le noeud se desserre, coeur n0. (1) coeur éteint, le noeud s'ouvre en une seule longueur. (2) liane à plat sur 30 px, cornets couchés. (3) cornet avant détaché. (4) cornet haut fané #6e1f52. (5) liane coupée en trois. (6) deux tronçons #1f6b45. (7) un tronçon et un pétale.
