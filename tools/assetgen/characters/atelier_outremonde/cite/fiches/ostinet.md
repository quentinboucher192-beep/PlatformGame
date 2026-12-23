# Ostinet

DESCRIPTION (affichée) : « Toc. Toc. Toc. Il frappe à une porte qui n'est plus là, et tu es devant. »
NOM ANGLAIS : Ostinock. DESCRIPTION ANGLAISE : “Knock. Knock. Knock. It is knocking on a door that is gone, and you are standing there.”

QUESTION POSÉE AU JOUEUR : sais-tu frapper à contretemps ? Il cogne tous les trois temps, sans jamais se presser ni s'arrêter ; un coup d'épée ne le dérange pas.
RÉPONSE VRAIE, chiffrée : frapper entre deux « toc », pas pendant. Simulé : coller et marteler le bouton, il meurt en 1,4 s mais on prend 1 coup ; reculer dès qu'il arme (0,4 s d'annonce) puis revenir : 0 coup, mort en 1,7 s ; sauter sur place entre 45 et 12 images avant le choc : 0 coup, 1,7 s aussi. À 39 px de son centre, le heurtoir n'atteint plus. Trois coups d'épée suffisent.
RALENTI TEMPOREL : son toc passe de 1,2 s à 3,4 s : on place les trois coups dans un seul silence.

DÉFINITION (data/enemies/ostinet.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:ostinet,name:Ostinet,family:ground,size:[14,22],hp:3,contactDamage:0,speed:48,chaseSpeedMultiplier:1.0,flying:false,knockbackResist:1.0,detectionRange:140,attackRange:44,loseRange:220,needsLineOfSight:true,movement:patrol,reaction:chase,preferredDistance:30,attacks:[{id:petit_coup_tetu,name:Petit coup têtu,type:melee,damage:1,range:32,telegraph:0.4,active:0.2,recover:0.2,cooldown:0.6,telegraphAnim:telegraph,attackAnim:attack,knockback:150,sound:sounds/story_tock.wav}],rewards:{score:110,drops:[{type:energy_orb,chance:0.25}]},light:{color:#ea5cff,radius:20},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (1) ET RÈGLES :
1. petit_coup_tetu « Petit coup têtu » (Stubborn Little Knock). Le heurtoir s'abat devant lui. Portée au pire : 7 (demi-boîte) + 0,85 × 32 = 34,2 px du centre. Mesure complète : 1,2 s, trois temps.
contactDamage 0 : le frôler ne coûte rien, seul le heurtoir compte ; c'est aussi lui que le gardien appelle (« Les petites heures »), et il ne fallait pas qu'il devienne un mur. knockbackResist 1 : on ne l'interrompt pas, il est têtu.
PLACEMENT : devant une vraie porte à chrono, il bat une autre mesure qu'elle, exprès ; deux Ostinets à 60 px l'un de l'autre donnent un rythme à deux voix, plus dur qu'il n'y paraît. Pas plus de deux.

PLANCHE : assets/sprites/enemies/ostinet.png, image 60×44, pivot [19, 44], 6 rangées (une par clip, dans l'ordre ci-dessous), 6 colonnes : ×1 360×264 px, ×4 1440×1056 px. Boîte 14×22 : x 12–26, y 22–44. Dessin (contour compris) x 5–41, y 7–44 au repos, y 7 en haut crête dressée. Sol = y 44.

CE QU'ON DOIT RECONNAÎTRE : une borne trapue coiffée d'une dalle en biais, UN bras court levé devant avec un coin d'acier debout au bout : un poing prêt à frapper à une porte. Le bras monte, il ne retombe jamais le long du fût : pendu, il faisait une cafetière (essayé, corrigé). Aucun visage sous la dalle.

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
talon, un pied plat posé de travers : P #384353 10,43 11,40 25,39 27,43
borne, elle penche d'1 px vers l'avant et s'évase en haut : P #7d6236 13,40 14,29 11,22 24,20 23,30 24,40
face éclairée : P #a3854b 13,40 14,29 11,22 16,21 18,30 18,40
lueur du réverbère : T1 #e8b878 13,39 14,29 11,22
dalle du dessus, en émail, biseautée vers l'arrière : P #b9b3a6 10,22 12,18 25,16 26,20
fêlure de la dalle : T1 #4a443f 18,17 20,20
bras du heurtoir, levé devant sa charnière : T2 #8393a8 23,24 30,22 33,17
tête du heurtoir, un coin d'acier debout : P #5d6b80 29,10 34,8 39,17 34,19
arête de la tête : T1 #a9b6c6 29,10 34,8
axe du heurtoir, un rubis d'horlogerie éteint : px #4c2a66 23,24 23,25
crête couchée, lame 1 : T1 #74459a 12,18 22,14
crête couchée, lame 2 : T1 #4c2a66 11,20 6,25
liseré du cœur, losange du haut : P #4a1060 18,25 20,28 18,31 16,28
cœur, losange du haut : P #ea5cff 19,24 21,27 19,30 17,27
centre du losange du haut : P #fbe6ff 19,26 20,27 19,28 18,27
liseré du cœur, losange du bas : P #4a1060 18,33 20,36 18,39 16,36
cœur, losange du bas : P #ea5cff 19,32 21,35 19,38 17,35
centre du losange du bas : P #fbe6ff 19,34 20,35 19,36 18,35
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 13,18 11,9 ; lame 2 T1 #74459a 11,20 5,13.

CLIPS :
idle — 4 images, 5 i/s (0.80 s), boucle : 0 repos ; 1 losange du haut +1 px (tic) ; 2 repos ; 3 losange du bas +1 px (tac).
walk — 6 images, 10 i/s (0.60 s), boucle, événements : footstep aux images 1 et 4 : 0 le talon arrière se lève de 2 px, la borne penche de 1 px ; 1 elle retombe 2 px plus loin ; 2 pose TENUE ; 3 le bord avant se lève de 2 px ; 4 elle retombe 2 px plus loin ; 5 pose TENUE.
telegraph — 4 images, durées 0.07 / 0.13 / 0.07 / 0.13 s (total 0.40 s), sans boucle : 0 le bras recule d'un cran (25° vers l'arrière), crête à mi-hauteur ; 1 pose TENUE, cœur gonflé ; 2 second cran : le bras est à la verticale au-dessus de la dalle, crête DRESSÉE, cœur chaud ; 3 même pose tremblée d'1 px, cœur frappe.
attack — 4 images, durées 0.04 / 0.05 / 0.05 / 0.06 s (total 0.20 s), sans boucle, événements : fire image 0 : 0 le bras est à l'horizontale devant, tête à x 53 (34 px du centre), y 30 ; éclat #fbe6ff en étoile de 7 px ; 1 même pose, éclat troué de 9 px ; 2 le bras rebondit de 20° vers le haut ; 3 le bras revient à sa place de repos, crête à mi-hauteur.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 6 images, durées 0.10 / 0.10 / 0.18 / 0.10 / 0.10 / 0.12 s (total 0.70 s), sans boucle : 0 blanchi ; 1 le bras tremble d'1 px ; 2 CŒUR ÉTEINT, le bras reste levé, RIEN ne bouge ; 3 la dalle saute de 6 px, un ressort #c4a868 se déroule dessous ; 4 la dalle retombe de travers, le bras pend ; 5 borne penchée de 4 px, ressort mou qui tremble d'1 px, deux écailles d'émail.
