NOM ANGLAIS : Sapward. DESCRIPTION ANGLAISE : Three shingles of bark in front, tender wood behind. It always faces you, except when it strikes.
QUESTION POSÉE : Son devant est en écorce : par où le prendre ?
RÉPONSE VRAIE (calculée) : par-derrière, pendant qu'il frappe. Il se retourne sans cesse, mais le sens du coup est pris au début de l'annonce et gardé 0,8 + 0,25 + 1,1 = 2,15 s. On s'approche à 40 px, il lève son bardeau, on saute par-dessus (30 px de haut, saut de 58) ou on dashe à travers (69 px, invulnérable) : essai chiffré, départ de 30 à 40 px, réaction de 0,15 à 0,35 s : jamais touchée, dans son dos 0,8 à 1,15 s après le début de l'annonce, quatre lames de dos (trois avec un double saut). weakBack : ces coups vont droit aux 4 PV : UN passage réussi le couche. De face, chaque bardeau prend 3 dégâts et l'excès est perdu : 3 × 3 + 4 = treize lames, possible mais long. knockbackResist 0,9 : un coup ne l'arrête pas. Onde, balles, explosions : bloquées (cire). Le Tir chargé perce : de face il rompt un bardeau par tir (l'excès est perdu), donc quatre tirs, 80 d'énergie ; dans le dos un seul suffit (4 dégâts) : il ne dispense pas de passer derrière.
DÉFINITION (data/enemies/aubier.json ; champs absents = défaut) : {"id":"aubier","name":"Aubier","description":"Trois bardeaux d'écorce devant, le bois tendre derrière. Il te fait toujours face, sauf quand il frappe.","family":"heavy","outremonde":"racines","animation":"animations/aubier.json","size":[20,30],"hp":4,"contactDamage":1,"speed":26,"chaseSpeedMultiplier":1.3,"knockbackResist":0.9,"detectionRange":140,"attackRange":40,"loseRange":240,"needsLineOfSight":true,"movement":"guard","reaction":"chase","hopVelocity":0,"attacks":[{"id":"coup_de_bardeau","name":"Coup de bardeau","type":"melee","damage":1,"range":40,"telegraph":0.8,"active":0.25,"recover":1.1,"cooldown":2.4,"telegraphAnim":"telegraph","attackAnim":"attack","knockback":200}],"damageMultipliers":{"projectile":0,"wave":0,"explosion":0},"rewards":{"score":340,"drops":[{"type":"energy_orb","chance":0.6},{"type":"health_orb","chance":0.4}]},"light":{"color":"#ffc24a","radius":30},"sounds":{"hurt":"sounds/enemy_hurt.wav","death":"sounds/thorn_wall.wav","alert":"sounds/enemy_alert.wav"},"armorPlates":{"plates":3,"plateHp":3,"weakBack":true}}
ATTAQUES ET PORTÉES : « Coup de bardeau » (anglais « Shingle Slam »), type melee : la zone va de 10 + 0,85 × 40 = 44 px devant son centre à son centre ou presque, hauteur 34 px ; rien derrière lui, rien au-delà.
PLACEMENT : garde : 6 tuiles de sol libre de chaque côté et 5 tuiles d'air au-dessus pour passer par-dessus ; jamais dos à un mur (on ne pourrait plus passer derrière, il resterait les bardeaux). Un seul à la fois avant qu'on l'ait appris. Pas un bruit (variante d) : c'est la gardienne qu'aucune Onde n'entame ; deux dalles sûres, une de chaque côté. Butin piégé (variante c) : le gardien du coffre.
PLANCHE : image 44×44, pivot [20, 42], boîte 20×30 = x 10..30, y 12..42 de l'image. 8 colonnes × 7 rangées : ×1 = 352×308 px, ×4 = 1408×1232 px.
CE QU'ON DOIT RECONNAÎTRE : un dos plat, pâle et nu ; devant, trois bardeaux bombés aux bords ronds, de largeurs inégales (12, 20 et 16 px), détachés l'un de l'autre ; le coeur ENFONCÉ dans le dos au fond d'une plaie sombre de 3 px. Autant de bardeaux dessinés que de pastilles au-dessus de lui (3). Signe commun à tout le lot : une BANDE DE CIRE claire (#e9e2c4) sur l'écorce veut dire « balles, Ondes et explosions glissent dessus ; seul le Tir chargé la perce ». L'écorce tombe pour de vrai ? Non : le moteur ne change pas l'image, il joue éclats et bruit à chaque bardeau rompu.
OMBRE : trois lames recourbées vers le bas à droite, celle du milieu la plus longue, du jour entre elles ; dos droit avec une bosse ronde ; deux échardes couchées au sommet ; une semelle d'un seul tenant. Plus de demi-sapin.
DESSIN (image 0 de « idle ») :
P #2b1d1a 6,42 9,37 21,36 27,39 33,42 [semelle de racine, d'un seul tenant]
P #e9e2c4 10,6 19,6 20,38 10,38 [aubier : le dos nu, tout droit]
T1 #cfe8c0 12,8 12,36 [fibre]
T1 #c49a6c 16,9 16,36 [fibre]
P #4a3228 17,28 26,28 32,30 35,34 35,38 33,39 28,36 17,35 [bardeau 3 (bas, 16 px)]
P #6e4b36 17,17 28,17 35,20 39,25 39,30 37,31 32,27 25,25 17,25 [bardeau 2 (milieu, 20 px)]
P #4a3228 17,6 23,6 28,8 31,12 31,16 29,17 25,14 17,14 [bardeau 1 (haut, 12 px)]
T1 #96704c 18,7 23,7 28,10 [arête du bardeau 1]
T1 #96704c 18,29 26,29 32,32 [arête du bardeau 3]
T2 #e9e2c4 18,20 28,20 35,24 [bande de cire]
E #2b1d1a 5,17 18,31 [plaie sombre autour du coeur]
E #8a4a1c 7,19 16,29 [logement du coeur]
E #ffc24a 8,20 15,28 [coeur, enfoncé dans le dos]
E #fff2b0 9,21 12,24 [point blanc]
P #c49a6c 10,7 5,1 11,4 12,1 16,4 20,7 [crête : deux échardes couchées vers l'arrière]
COEUR : ambre.
CRÊTE DRESSÉE (annonces) : les deux échardes couchées se dressent, de 6 à 11 px, et s'écartent ; les bardeaux se soulèvent de 2 px et laissent voir un liseré #ffc24a.
CLIPS :
rangée 0 « idle » : 6 images, 5 i/s, en boucle. (0) dessin de repos. (1) corps +1 px, coeur n1. (2) bardeaux soulevés d'1 px l'un après l'autre (haut). (3) (milieu). (4) (bas), coeur n0. (5) retour.
rangée 1 « walk » : 6 images, 7 i/s, en boucle, événement « footstep » image 1, 4. (0) pied avant avancé de 3 px. (1) posé, corps +1 px, bardeau du bas écrasé d'1 px. (2) pied arrière décollé. (3) pied arrière avancé. (4) posé, corps +1 px. (5) pied avant décollé.
rangée 2 « telegraph » : 5 images, durées [0.14, 0.16, 0.16, 0.16, 0.18] s, une fois. (0) corps reculé de 2 px. (1) les deux bardeaux du haut se lèvent de 6 px devant, coeur n1. (2) tous les bardeaux basculent en arrière de 15°, coeur n1, crête à mi-hauteur. (3) même pose, coeur n2 : son éclat dépasse de la silhouette dans le dos. (4) même pose tremblée d'1 px, liseré #fff2b0.
rangée 3 « attack » : 4 images, durées [0.05, 0.08, 0.08, 0.1] s, une fois, événement « hit » image 1. (0) bardeaux rabattus à l'horizontale, bout à x 42. (1) au plus loin : le bardeau 2 touche le bord de l'image à y 24, traits #cfe8c0 d'1 px au-dessus. (2) bardeaux qui retombent, coeur n1. (3) corps penché de 4 px en avant, dos grand ouvert.
rangée 4 « recover » : 4 images, durées [0.25, 0.3, 0.3, 0.25] s, une fois. (0) penché de 4 px, bardeaux au sol, coeur n1. (1) même pose, coeur n0, deux gouttes d'ambre au dos. (2) redressé de 2 px. (3) redressé, bardeaux remis.
rangée 5 « hurt » : 2 images, 12 i/s, une fois. (0) (clip exigé, jamais joué en partie) corps poussé de 2 px, éclat #fff2b0 au bord. (1) retour.
rangée 6 « death » : 8 images, 10 i/s, une fois. (0) le bardeau du haut saute. (1) coeur éteint, deuxième bardeau tombé. (2) troisième bardeau tombé, l'aubier penche. (3) l'aubier se fend de haut en bas. (4) les deux moitiés s'écartent. (5) au sol, trois bardeaux épars. (6) deux bardeaux et une écharde. (7) un bardeau #4a3228.
