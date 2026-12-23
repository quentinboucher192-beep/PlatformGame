NOM ANGLAIS : Stakeward. DESCRIPTION ANGLAISE : Three poles lashed together, a drop of green sap beneath. It neither moves nor strikes: it holds those that fight.
QUESTION POSÉE : Il ne fait rien : pourquoi le casser, et quand ?
RÉPONSE VRAIE (calculée) : parce que le fil part de lui, et tout de suite : lui ne se défend pas, ses protégées si. 6 PV, aucun contact, aucun tir, aucune parade : six lames en 1,7 s ou trois Ondes de loin. Sa mort suffit à toute la bande qui le nomme ; il ne se répare pas et ne revient qu'avec la salle.
DÉFINITION (data/enemies/tuteur.json ; champs absents = défaut) : {"id":"tuteur","name":"Tuteur","description":"Trois perches liées, une goutte de sève verte dessous. Il ne bouge pas, ne frappe pas : il tient celles qui se battent.","family":"turret","outremonde":"racines","animation":"animations/tuteur.json","size":[20,46],"hp":6,"contactDamage":0,"speed":0,"chaseSpeedMultiplier":1.0,"knockbackResist":1,"detectionRange":16,"attackRange":0,"loseRange":32,"needsLineOfSight":true,"movement":"stationary","reaction":"none","hopVelocity":0,"rewards":{"score":220,"drops":[{"type":"energy_orb","chance":0.6},{"type":"health_orb","chance":0.2}]},"light":{"color":"#7cf0a8","radius":56},"sounds":{"hurt":"sounds/enemy_hurt.wav","death":"sounds/shell_shatter.wav","alert":"sounds/story_stone.wav"}}
ATTAQUES ET PORTÉES : aucune attaque, contact nul.
PLACEMENT : un par bande, objet enemy ordinaire, posé debout sur un sol plein, à découvert sur 3 tuiles, dans une galerie voisine du combat (variante d) ou au fond de la même salle. Le mettre à portée de lame : ni en l'air ni derrière une grille sans autre accès. Il doit exister comme fichier AVANT la Volubile (elle le cite par totem.id). Il peut servir d'autres protégées, dans d'autres régions, par leur bloc totem ou leur propriété de niveau.
PLANCHE : image 40×60, pivot [20, 58], boîte 20×46 = x 10..30, y 12..58 de l'image. 8 colonnes × 3 rangées : ×1 = 320×180 px, ×4 = 1280×720 px.
CE QU'ON DOIT RECONNAÎTRE : un trépied de perches à haricots, trois bouts qui dépassent au-dessus de la ligature, une goutte de lumière verte pendue dessous : on suit le fil, on tombe sur la seule lumière verte de la galerie.
OMBRE : un tipi de trois perches croisées au sommet, une traverse basse, une goutte pendue dans le jour ; le plus haut du lot, plus ouvert que l'Akène.
DESSIN (image 0 de « idle ») :
T3 #4a3228 20,58 20,2 [perche du fond]
T4 #6e4b36 5,58 20,18 27,3 [perche gauche]
T4 #96704c 35,58 20,18 13,3 [perche droite]
T1 #c49a6c 34,55 21,21 [arête claire]
T2 #2b1d1a 9,50 31,50 [traverse basse]
P #c49a6c 14,15 26,14 27,20 14,21 [ligature de corde]
T1 #96704c 14,17 27,16 [tour de lien]
T1 #96704c 14,20 27,18 [tour de lien]
T1 #7cf0a8 20,21 20,29 [fil du coeur]
E #1f6b45 14,28 26,41 [bulbe du coeur]
E #2fb98a 15,29 25,40 [coeur]
E #7cf0a8 17,31 23,38 [coeur clair]
E #eafff4 18,32 20,35 [point blanc]
P #2f9a5c 18,16 9,13 3,17 10,18 17,20 [crête : foliole gauche au lien]
P #6fd58a 22,16 31,12 38,15 30,18 23,19 [crête : foliole droite au lien]
COEUR : menthe.
CRÊTE DRESSÉE (annonces) : aucune annonce : les deux folioles du lien sont sa crête et ne font qu'onduler. Quand on le frappe, rien ne bouge (knockbackResist 1 : le moteur ne joue « hurt » que sous 0,75) ; le coup se lit à l'éclair blanc du moteur, au son et à la goutte.
CLIPS :
rangée 0 « idle » : 8 images, 6 i/s, en boucle. (0) dessin de repos. (1) coeur +1 px (la goutte pend), fil allongé. (2) coeur +2 px, n1. (3) coeur +2 px, n1, folioles -1 px. (4) coeur +1 px, n1. (5) coeur à sa place, n0. (6) folioles +1 px. (7) retour.
rangée 1 « hurt » : 2 images, 12 i/s, une fois. (0) (clip exigé, jamais joué en partie) trépied penché de 3 px, coeur balancé de 4 px à l'opposé. (1) trépied droit, coeur balancé de 2 px, n1.
rangée 2 « death » : 8 images, 10 i/s, une fois. (0) la ligature claque : trois brins #c49a6c. (1) coeur tombé de 6 px, éteint. (2) perche gauche qui s'écarte de 8 px. (3) perche droite qui s'écarte de 8 px, perche du fond droite. (4) perches à 45°. (5) perches au sol, croisées. (6) deux perches et trois brins. (7) une perche #4a3228 au sol.
