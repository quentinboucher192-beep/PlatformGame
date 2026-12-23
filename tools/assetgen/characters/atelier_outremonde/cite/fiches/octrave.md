# Octrave

DESCRIPTION (affichée) : « La barrière se lève, la barrière retombe. Le péage est toujours le même : deux cœurs. »
NOM ANGLAIS : Tollbeat. DESCRIPTION ANGLAISE : “The barrier goes up, the barrier comes down. The toll never changes: two hearts.”

QUESTION POSÉE AU JOUEUR : de quel côté es-tu quand elle tombe ? Sa barre s'abat sur 82 px devant lui et reste à terre 0,6 s, presque autant qu'un saut simple (0,68 s) : on retombe dessus. Il ne se retourne pas pendant l'annonce : son dos est à toi.
RÉPONSE VRAIE, chiffrée : trois réponses vraies, la première est la bonne. PASSER DERRIÈRE : dès qu'il lève, un seul saut par-dessus lui, VERS lui, puis frapper dans son dos. Simulé, départ en images avant la chute : de 140 à 14 avant, de 25 à 75 px de son centre, dos au mur aussi ; à partir de 80 px le saut est trop court. Combat entier : 0 coup, mort en 3,0 à 4,7 s. SORTIR : se tenir à plus de 90 px quand elle tombe, revenir dès qu'elle remonte : 0 coup, mort en 5,7 à 6,0 s ; partir au plus tard 50 images avant à 30 px, 26 à 60, 14 à 75. DOUBLER, avec le double saut : premier saut de 50 à 10 images avant la chute, le second 38 images plus tard, même fenêtre à 30, 45, 60 et 75 px. Un saut SIMPLE sur place ou en s'éloignant ne passe jamais. Se baisser ne sert à rien : le rideau de lamelles touche terre (touchée de 30 à 80 px). Marteler au contact : 1 coup (2 cœurs), mort en 2,7 à 3,7 s.
RALENTI TEMPOREL : l'annonce dure jusqu'à 3,4 s : tout le temps de passer dans son dos. Mais la barre reste alors à terre jusqu'à 1,7 s au lieu de 0,6 : aucun saut sur place, même double, n'en revient. Bon usage pour bouger, mauvais pour sauter.

DÉFINITION (data/enemies/octrave.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:octrave,name:Octrave,family:heavy,size:[22,22],hp:6,contactDamage:1,speed:34,chaseSpeedMultiplier:1.0,flying:false,knockbackResist:0.8,detectionRange:170,attackRange:84,loseRange:250,needsLineOfSight:true,movement:patrol,reaction:guardZone,preferredDistance:60,attacks:[{id:bras_de_peage,name:Bras de péage,type:melee,damage:2,range:84,telegraph:1.2,active:0.6,recover:0.8,cooldown:1.0,telegraphAnim:telegraph,attackAnim:attack,knockback:220,sound:sounds/lever.wav}],rewards:{score:180,drops:[{type:energy_orb,chance:0.4}]},light:{color:#ea5cff,radius:26},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (1) ET RÈGLES :
1. bras_de_peage « Bras de péage » (Toll Arm). La perche d'émail tombe d'un bloc, à l'horizontale, son dessous à 16 px du sol, et ses cinq lamelles tombent avec elle, debout comme un rideau, jusqu'à terre ; tout reste là 0,6 s. 2 dégâts. Portée au pire : 11 (demi-boîte) + 0,85 × 84 = 82,4 px du centre, sur 26 px de haut. Mesure complète : 2,8 s, sept temps.
Il ne se retourne pas pendant l'annonce : c'est la clé. Il GARDE sa place (reaction guardZone) : il ne quitte jamais sa borne de plus de 48 px (1,5 fois une patrouille de 32 px) et y retourne dès que Nova s'en éloigne ; on peut donc toujours le laisser là.
PLACEMENT, règle ferme : le moteur ne teste aucun mur pour un coup de mêlée ; la barre frapperait au travers. Donc : patrouille de 2 tuiles (32 px) au plus, et sa borne à 99 px au moins (7 tuiles) de la face de tout mur, pilier ou cloison de 2 tuiles d'épaisseur ou plus : 48 px de course + 82,4 de barre − 32 de mur. Pour une cloison d'une seule tuile, 115 px (8 tuiles). Ce n'est pas au dessinateur de salles de s'en souvenir : à écrire en contrôle dans foe() de tools/levelgen/outremonde.py, qui refuse la salle (la patrouille y est connue, le mur se lit dans la grille). Un double saut demande 110 px de plafond libre. Jamais au bord d'un trou qui serait la seule zone d'arrivée. 100 px de sol libre de chaque côté.

PLANCHE : assets/sprites/enemies/octrave.png, image 120×108, pivot [33, 108], 7 rangées (une par clip, dans l'ordre ci-dessous), 7 colonnes : ×1 840×756 px, ×4 3360×3024 px. Boîte 22×22 : x 22–44, y 86–108. Dessin (contour compris) x 4–101, y 53–108 au repos, y 53 en haut crête dressée. Sol = y 108.

CE QU'ON DOIT RECONNAÎTRE : une barrière d'octroi vivante : une longue perche rayée de 5 px d'épaisseur, relevée de 25° AU REPOS (elle ne se dresse qu'à l'annonce), CINQ lamelles qui en pendent comme un rideau, une borne étroite, un contrepoids à jour derrière. Les lamelles et l'inclinaison basse sont ce qui la sépare d'un canon ou d'un mortier (défaut de la v1) : pas une pose sans elles.

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
contrepoids, une cage d'acier ouverte : quatre barreaux : T2 #5d6b80 6,94 17,90 20,100 9,104 6,94
barreau du milieu : T2 #384353 12,92 14,102
lueur du réverbère sur la cage : T1 #e8b878 5,95 8,104
petit bras : T2 #5d6b80 18,93 36,84
socle, une seule dalle basse : P #4f3c22 21,107 22,103 44,103 45,107
nez de la dalle : T1 #a3854b 22,103 44,103
borne qui porte le cœur, penchée d'1 px vers l'arrière : P #7d6236 24,103 23,89 27,87 33,88 35,103
face éclairée : P #a3854b 24,103 23,89 26,88 28,103
chape du pivot, une tige mince : T2 #384353 32,89 37,84
barre au repos : une perche d'émail de 5 px qui s'effile, levée de 25 degrés : P #9d978c 34,82 37,86 99,57 98,54
bord clair de la barre : T1 #cbc6ba 39,80 96,54
bande d'acier 1 : P #384353 49,75 57,71 59,75 51,79
bande d'acier 2 : P #384353 70,66 78,62 80,66 72,70
lamelle pendante 1 : T2 #8c7561 50,79 50,92
lamelle pendante 2 : T2 #6e5a4a 60,75 60,88
lamelle pendante 3 : T2 #8c7561 70,70 70,82
lamelle pendante 4, cassée plus court : T2 #6e5a4a 80,65 80,72
lamelle pendante 5 : T2 #8c7561 90,61 90,71
fêlure de l'émail : T1 #4a443f 86,62 89,59 92,59
pivot, un œil de laiton : E #c4a868 34,81 40,87
trou du pivot : px #0d0b12 37,84
crête couchée, lame 1 : T2 #74459a 26,87 16,84
crête couchée, lame 2 : T1 #4c2a66 23,90 15,88
liseré du cœur, losange du haut : P #4a1060 28,90 30,93 28,96 26,93
cœur, losange du haut : P #ea5cff 29,89 31,92 29,95 27,92
centre du losange du haut : P #fbe6ff 29,91 30,92 29,93 28,92
liseré du cœur, losange du bas : P #4a1060 28,97 30,100 28,103 26,100
cœur, losange du bas : P #ea5cff 29,96 31,99 29,102 27,99
centre du losange du bas : P #fbe6ff 29,98 30,99 29,100 28,99
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 27,87 23,75 ; lame 2 T1 #74459a 24,88 15,77.

CLIPS :
idle — 4 images, 4 i/s (1.00 s), boucle : 0 repos ; 1 losange du haut +1 px, lamelles balancées d'1 px ; 2 repos ; 3 losange du bas +1 px, cage du contrepoids -1 px.
walk — 4 images, 8 i/s (0.50 s), boucle, événements : footstep aux images 0 et 2 : 0 la dalle glisse de 3 px en avant, lamelles en arrière de 2 px ; 1 la borne suit, la perche oscille de 1° vers le haut ; 2 pose TENUE ; 3 la perche revient, lamelles en avant de 1 px.
telegraph — 6 images, durées 0.10 / 0.30 / 0.10 / 0.30 / 0.10 / 0.30 s (total 1.20 s), sans boucle, événements : sfx:lever aux images 0, 2 et 4 : 0 la perche se lève d'un cran (25° -> 45°), lamelles qui pendent droit, contrepoids -3 px, crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 second cran : perche à 63° ; 3 pose TENUE, crête DRESSÉE, cœur chaud ; 4 troisième cran : perche à 80°, lamelles rabattues contre elle, contrepoids au sol ; 5 même pose tremblée d'1 px, cœur frappe.
attack — 4 images, durées 0.04 / 0.10 / 0.20 / 0.26 s (total 0.60 s), sans boucle, événements : fire image 0 : 0 la perche est À PLAT, dessus à y 87, dessous à y 92, de x 37 à x 115 (82 px du centre) ; les cinq lamelles pendent dessous comme un rideau, 9 px de large, 6 px de jour entre elles (x 41–49, 56–64, 71–79, 86–94, 101–109), jusqu'au sol (y 107) : c'est la hauteur exacte du coup (26 px) et l'on VOIT qu'on ne se baisse pas dessous ; trois éclats #fbe6ff de 5 px au ras du sol, contrepoids levé de 10 px ; 1 même pose, éclats troués, poussière #b9b3a6 de 5 px au pied du rideau ; 2 pose TENUE, cœur chaud : la barre est encore dangereuse ; 3 même pose tremblée d'1 px.
recover — 4 images, durées 0.20 / 0.20 / 0.20 / 0.20 s (total 0.80 s), sans boucle : 0 la perche remonte à 8°, lamelles redevenues minces (2 px) ; 1 14° ; 2 20°, crête à mi-hauteur ; 3 25°, pose de repos.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 7 images, durées 0.10 / 0.10 / 0.20 / 0.10 / 0.10 / 0.10 / 0.12 s (total 0.82 s), sans boucle : 0 blanchi ; 1 la perche tremble d'1 px au bout ; 2 CŒUR ÉTEINT, RIEN ne bouge ; 3 la perche casse à la bande 2, un ressort #c4a868 sort de la cassure ; 4 le bout tombe devant avec trois lamelles ; 5 la cage du contrepoids tombe à plat derrière ; 6 borne penchée, deux morceaux de perche au sol, ressort mou, quatre écailles d'émail.
