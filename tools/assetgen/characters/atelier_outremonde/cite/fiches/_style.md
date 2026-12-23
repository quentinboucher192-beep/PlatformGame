LA CITÉ DES ENGRENAGES : la sixième famille. Une ville d'horlogerie désertée, où le mobilier de rue s'est mis à vivre parce que plus personne ne l'arrêtait. Ses bêtes sont NÉES là : un piège à ressort, une borne, une barrière d'octroi, une hie de paveur, une balançoire de fonte, un volant de sonnerie, une cloche, un tourniquet. Aucune n'a été construite pour se battre, aucune n'imite un homme ou un animal, et aucune ne montre l'heure.

L'IDÉE EN UNE PHRASE : dans cette région on ne lit pas une bête, on la COMPTE. UN TEMPS = 0,4 s (48 images à 120 Hz). Toutes les durées (annonce, coup, reprise, cadence des tirs) sont des multiples de ce temps ou de sa moitié (à deux exceptions près : l'arrêt de la Sarabande, et les reprises du gardien, qui sont des silences, pas des coups) ; chaque fiche dit la mesure de sa bête : Rigodon 8 temps, Ostinet 3, Octrave 7, Pavane 4, Sarabande 10 (l'aller, le retour, puis l'arrêt), Syncope 7, Tocsine 9, Quadrille 12, et deux temps d'annonce pour les attaques du gardien, sauf le treizième coup, qui en prend quatre. Ces mesures sont les LEURS : le moteur ne permet pas à une bête de suivre l'horloge des plateformes au rythme (période 3 s) ni d'ouvrir une porte à chrono, et aucune fiche ne le prétend. Le Ralenti temporel (0,35 fois la vitesse pendant 3,5 s, 60 d'énergie) étire le temps de 0,4 à 1,14 s. Il ne dure pas toute une longue attente : 3,5 s de Ralenti n'avalent que 1,2 s de bête, donc 0,8 s devient 2,3 s, 1,2 devient 3,4, mais 1,6 devient 3,9 (et non 4,6). Et il ralentit la RÈGLE (délais, vitesse, tirs) des bêtes ordinaires, PAS leur dessin ni leurs clics, qui finissent en avance (seul le gardien, qui a des parties de frappe, est animé au rythme ralenti). Chaque fiche dit ce qu'il y change ; il n'est jamais obligatoire.

LES NOMS sont ceux des danses et des mots de la mesure : on bat une Pavane en dansant, un Ostinet à contretemps.

RECONNAÎTRE LA FAMILLE EN UN COUP D'ŒIL : quatre signes, sur chaque sprite.
1. ELLES BOUGENT PAR CRANS. Jamais d'adoucissement, jamais d'image intermédiaire molle : une pose saute en une image courte (0,04 à 0,1 s), puis elle est TENUE (0,18 à 0,32 s). C'est la règle la plus importante pour qui dessine : la région se reconnaît au mouvement avant de se reconnaître à la forme.
2. TROIS MATIÈRES franches, chacune à sa place : le laiton terni porte, l'acier poli frappe, l'émail fêlé reçoit les coups (une butée, une dalle, une lèvre, une palette). Une fêlure par pièce d'émail, d'1 px, coudée deux fois au moins.
3. LA LUEUR DU RÉVERBÈRE : un trait d'1 px #e8b878 sur le bord ARRIÈRE (gauche) des pièces verticales. La lumière vient de CÔTÉ, chaude ; les autres régions sont éclairées de face, d'en haut (Lacs), d'en bas (Forge) ou de l'intérieur.
4. AUCUN ŒIL, aucun visage, aucun cadran, aucun chiffre, aucune aiguille, aucune dent d'engrenage en couronne régulière.

MATIÈRES, cinq tons (ombre, sombre, milieu, clair, lumière) :
- Laiton terni : #2a2015 #4f3c22 #7d6236 #a3854b #c4a868 (brun vert, jamais orange : ce n'est pas du cuivre).
- Acier poli : #1c222c #384353 #5d6b80 #8393a8 #a9b6c6 (gris bleu ; aplats nets, arête claire d'1 px en haut).
- Émail fêlé : #3d3a38 #726d66 #9d978c #b9b3a6 #cbc6ba ; fêlures #4a443f.
- Verre bombé (gardien seul) : #22303a #3b4f5c #5f7883 #8aa3ab #b4c6c8.
- Cordes et bois : #2b2320 #4a3c34 #6e5a4a #8c7561.
- Acier revenu au violet (la crête, et rien d'autre) : #2c1840 #4c2a66 #74459a #a071c4. C'est la vraie couleur que prend l'acier d'un ressort chauffé.
- Contour : #0d0b12, 1 px, autour de toute la silhouette. Lueur : #e8b878.
PLAFOND DE CLARTÉ (calculé en L*, essais/contact.py) : surfaces à 73 au plus ; les derniers tons (laiton 70, acier 74, émail 80, verre 79) ne servent qu'à des traits d'1 px. Le corps du cœur est à 64 mais c'est la seule teinte vive ; son centre est à 94. #fbe6ff est RÉSERVÉ au cœur, aux tirs et aux éclats d'une image ; #ffffff au cœur frappe.

LE CŒUR : AMÉTHYSTE, et DOUBLE. Deux petits losanges debout, l'un AU-DESSUS de l'autre, comme les deux points qui battent entre les heures et les minutes : corps #ea5cff, centre #fbe6ff, liseré #4a1060 (la même forme décalée d'1 px vers l'arrière et vers le bas, jamais un cerne complet : un cerne ferait un œil). Au repos ils battent TOUR À TOUR : haut (tic), bas (tac). Jamais côte à côte (deux yeux), jamais ronds, jamais un seul.
À L'ANNONCE : les deux losanges se rejoignent en UNE barre verticale, cernée de #1a0a24 : deux points qui deviennent un trait, on arrête de compter, ça tombe. Il le fallait : le moteur ajoute par-dessus toute la bête une lueur rouge-rose (255,60,90) ; l'améthyste s'y perdrait. Écarts (ΔE Lab, lueur à 120) de la barre blanche : 54 à 66 contre le laiton, 49 à 61 contre l'acier, 67 contre le verre sombre, 36 contre l'émail milieu, 22 contre l'émail clair : le cœur n'est donc JAMAIS posé sur de l'émail. Éteint : #2c1840.
Pourquoi l'améthyste : c'est l'opposé du laiton sur la roue des couleurs, c'est la teinte des rubis et améthystes sur lesquels tournent les axes d'une montre, et elle est libre. Écarts au repos : or des Racines #ffc24a 139, bleu des Conduits #6fc4ff 88, turquoise des Sables #08f0e2 136, vert de la Forge #a6ff1f 194, corail des Lacs #ff9a8c 89 ; laiton 112 à 116, acier 88, émail 98, fond #1d2128 104 ; orbe de soin #ff4d6d 78, lave #ff9a3a 127. Régions à venir : #a9b4c2 90, #e6e9ff 90, #9fe0d0 116, #59e3ff 111, #b21f3f 82, et les deux plus proches, à surveiller : #ff8fd0 49, #8a6fd8 43. VIOLET VIF RÉSERVÉ dans les salles de la Cité : ce qui est améthyste bat.

LA CRÊTE : un PEIGNE de lames d'acier revenues au violet, comme le clavier d'une boîte à musique : deux lames (trois chez la Pavane, cinq chez le gardien), droites, de longueurs différentes, toutes du même côté. Au repos : couchées, ternes (#74459a, #4c2a66). À l'annonce : elles se DRESSENT, d'un cran, et s'éclaircissent d'un ton (#a071c4, #74459a). Sa place change : bosse (Rigodon), dalle (Ostinet), épaule de la borne (Octrave), traverse (Pavane, où elles se redressent au-dessus), bout arrière de la traverse (Sarabande), noix, en bas derrière (Syncope), anse (Tocsine), bas du moyeu (Quadrille), pied de l'arche (gardien). Deux lames égales et écartées feraient des antennes : toujours inégales, toujours ensemble.

SIGNAL UNIVERSEL et mots des clips : cœur gonflé = chaque losange 1 px de demi-largeur en plus, couleurs du repos ; cœur chaud = barre jointe #fbe6ff, cerne #1a0a24 ; cœur frappe = la même barre #ffffff. Chez le gardien la barre fait 11 px de large. Crête à mi-hauteur = milieu, point par point, entre couchée et dressée. La pose complète est atteinte à l'avant-dernière image au plus tard.

MORT TYPE, « l'arrêt, puis la détente » (0,9 s au plus) : 0 blanchi ; 1 un tremblement d'1 px ; 2 le cœur s'ÉTEINT (#2c1840), crête #4c2a66, et RIEN ne bouge (l'image la plus longue : dans une région où tout bat, le silence est la mort) ; 3 un ressort spiral #c4a868 d'1 px se déroule d'un coup vers le haut ; ensuite les pièces retombent une à une ; à la fin un ressort mou tremble d'1 px au milieu de deux à quatre écailles d'émail. Jamais d'explosion, jamais de boulons qui volent, jamais une image vide. ACCEPTÉ : à la mort, la famille heavy (Octrave, Pavane, Sarabande) sème quelques débris de pierre ajoutés par le moteur ; ce sont des pavés, ils vont avec la rue. Ne pas les dessiner en plus.

HURT COMMUN : 0 silhouette éclaircie de 60 % vers #ffffff, 1 px à gauche ; 1 dessin normal 1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba qui tombe.

LUMIÈRE DE JEU : #ea5cff pour toutes (rayon 20 à 26), le gardien 110, teintée par phase : #ea5cff, #f07cff, #f6a8ff.

SUR LES FONDS : salles gris acier sombre (#1d2128 à #2c323c), réverbères en halos chauds. Le ton sombre des matières reste au-dessus du fond. Aperçus : essais/ombres_v3.png, essais/couleurs_v3.png, essais/dressees_v3.png (crête dressée) ; la surimpression d'annonce du moteur est dans essais/annonces_v2.png, encore valable pour les teintes.

CE QUI SÉPARE LA RÉGION DES CINQ AUTRES : Racines = courbes, fibres, or, balancement ; Conduits = cylindres, brides, cuivre et bleu, pression ; Sables = tranches couchées, ocre et sel, glissement ; Forge = pièces coulées d'un bloc, noires, éclairées d'en bas, poids ; Lacs = chair molle et tuf, dérive ; Cité = pièces fines assemblées à jour, laiton, acier et émail, éclairées de côté, et l'arrêt net entre deux crans. Avec les robots du jeu et L'Horloger : aucune tête, aucune antenne, aucun bras en paire, aucun engrenage denté, aucune plaque d'armure, aucun cadran.

NOTATION DES DESSINS (toutes les fiches) : coordonnées en px ×1 depuis le coin haut gauche de l'image, « x,y ». P couleur points = polygone plein ; E couleur coin coin = ellipse pleine dans ce rectangle ; T1, T2… couleur points = trait de cette épaisseur (bouts ronds à partir de 3) ; px couleur points = pixels ; EFFACE = la même forme rendue transparente. Formes de l'arrière vers l'avant ; ensuite contour extérieur d'1 px #0d0b12. « +1 px » pour un corps veut dire plus HAUT, « -1 px » plus bas. « Pose TENUE » = image identique à la précédente. Les clips partent toujours de l'image 0 de idle ; une rotation se fait autour du point qui porte la pièce. Les angles se comptent depuis l'horizontale avant.

VALEURS COMMUNES DES DÉFINITIONS (à écrire quand la fiche ne dit rien d'autre) : format cosmic.enemy, animation animations/<id>.json, scale 1.0, fleeHealthRatio 0, hopVelocity 0, damageMultipliers {}, powers teleport / defend / reinforcements enabled false ; « outremonde »: "cite" partout. Clip de marche : walk au sol, move en vol.

TIRS : six clips dans assets/animations/outremonde_projectiles_cite.json, planche assets/sprites/projectiles/outremonde_projectiles_cite.png (6 rangées de 4 images, dans l'ordre des fiches : 64×96 en ×1, 256×384 en ×4) ; ajouter ce chemin à kMoreProjectiles, dans game/gameplay/Projectile.h, après celui des Lacs.

TAILLES : plusieurs images dépassent 48 px (Octrave 120×108, Sarabande 64×52, Syncope 56×56, Tocsine 72×56, Pavane 56×72, Rigodon, Ostinet et Quadrille 60 de large) : c'est VOULU, l'image contient le coup jusqu'où il touche et la crête dressée ; les corps restent petits ou moyens.

IMAGES : tournées vers la droite, une rangée par clip, pivot au milieu du bas de la boîte. MARGES : 1 px vide au moins dans toutes les poses, sauf en bas au sol ; une pose qui dépasserait est ramenée d'autant. TOUTES les planches sortent en ×1 ET en ×4 du même canevas de générateur. Dossier des éditeurs : « Outremonde › Cité des engrenages » (anglais : “Otherworld › City of Gears”).

ATTAQUES INÉDITES :
- Quatre crans (Rigodon) : quatre clics d'un temps, puis la détente ; on compte, on entre et on le tue avant le quatrième. Fuir suffit, mais on le retrouve armé trois secondes plus tard.
- Petit coup têtu (Ostinet) : un toc tous les trois temps, que rien n'interrompt ; on frappe à contretemps.
- Bras de péage (Octrave) : une barre et son rideau de lamelles tombent sur 82 px devant lui et y restent ; il ne se retourne pas : un saut par-dessus lui pendant l'annonce, et son dos est libre.
- Coup de pavé (Pavane) : un choc tous les quatre temps, sans pause ; un saut par mesure en avançant, plus tard quand on est plus loin.
- Elle va, elle revient (Sarabande) : le premier passage est annoncé deux temps, le second un seul ; sauter deux fois avant de frapper, puis elle s'arrête 1,4 s.
- Temps fort, temps faible (Syncope) : au tic elle vise ta place, au tac elle vise à côté ; un pas, puis surtout pas.
- Tocsin (Tocsine) : la voir avant qu'elle te voie ; sinon tout ce qui est au repos ou en ronde à 130 px d'elle est prévenu, murs compris.
- Chassé-croisé (Quadrille) : une ligne couchée, une ligne debout ; on entre quand elle est debout.
- Volée fêlée (L'Horloge sans aiguilles) : quatre salves de trois timbres sur la place où tu étais ; pas, arrêt, pas, arrêt ; courir sans cesse est puni.
- La minute volée (L'Horloge sans aiguilles) : un creux de temps qui te plaque contre elle ; on court à l'opposé en sautant ce qui était déjà en route.
- Le treizième coup (L'Horloge sans aiguilles) : deux clics, deux temps de silence, un tir lent ; il faut attendre pour sauter.
