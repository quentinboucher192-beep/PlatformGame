# Rigodon

DESCRIPTION (affichée) : « Quatre crans, pas un de plus. Il compte tout haut, et toi, tu as jusqu'à trois. »
NOM ANGLAIS : Rigadoon. DESCRIPTION ANGLAISE : “Four notches, never one more. It counts out loud, and you have until three.”

QUESTION POSÉE AU JOUEUR : combien de temps as-tu ? Il se remonte en quatre crans qui claquent, puis se détend d'un coup.
RÉPONSE VRAIE, chiffrée : entrer pendant le remontage et le tuer avant le quatrième cran. Simulé avec ses 3 PV : attendre immobile, puis partir vers lui et marteler ; départ au plus tard 170 images après le premier clic à 50 px, 150 à 70 px (la détente est à 192) : 0 coup reçu, il est mort 100 à 140 images plus tard, le premier coup d'épée a annulé le remontage. Ne rien faire : touchée. Trop tard pour entrer ? Un saut sur place passe au-dessus : de 52 images avant la détente à 4 avant à 35 px, de -48 à +4 à 50 px, de -36 à +12 à 70 px. Dos au mur, le saut sur place ne suffit plus (il s'arrête sous toi) : sauter par-dessus lui, VERS lui, de -44 à -4 à 25 px, de -52 à -4 à 35 px, de -64 à 0 à 50 px, de -80 à +12 à 70 px. Fuir suffit en plein champ, mais te coûte sa mort facile : il recommence 3,2 s plus tard.
RALENTI TEMPOREL : le remontage dure 3,9 s au lieu de 1,6 (le Ralenti dure 3,5 s, le reste file à vitesse normale) : on a le temps d'en tuer deux. Aucun intérêt à payer 60 d'énergie pour lui seul ; c'est ici qu'on APPREND que le Ralenti étire l'attente. Attention pour le son : le moteur ralentit la règle, pas l'animation des bêtes ordinaires ; ses quatre clics gardent leur vitesse et finissent avant la détente. Rien dans la fiche ne promet le contraire.

DÉFINITION (data/enemies/rigodon.json ; sans guillemets ; valeurs communes à ajouter : voir style) :
{id:rigodon,name:Rigodon,family:ground,size:[20,14],hp:3,contactDamage:1,speed:40,chaseSpeedMultiplier:1.0,flying:false,knockbackResist:0,detectionRange:150,attackRange:90,loseRange:230,needsLineOfSight:true,movement:patrol,reaction:chase,preferredDistance:70,attacks:[{id:quatre_crans,name:Quatre crans,type:lunge,damage:1,range:90,telegraph:1.6,active:0.4,recover:0.8,cooldown:1.2,telegraphAnim:telegraph,attackAnim:attack,lungeSpeed:300,lead:0,knockback:160,sound:sounds/lever.wav}],rewards:{score:100,drops:[{type:energy_orb,chance:0.25}]},light:{color:#ea5cff,radius:20},outremonde:cite,sounds:{hurt:sounds/enemy_hurt.wav,death:sounds/enemy_death.wav,alert:sounds/enemy_alert.wav}}

ATTAQUES (1) ET RÈGLES :
1. quatre_crans « Quatre crans » (Four Notches). Quatre clics, un temps chacun, puis une détente au ras du sol, 300 px/s, qui glisse encore en reprise. Course vraie : 118 à 120 px. Portée au pire : 118 + 10 (demi-boîte) + 3 = 131 px. Mesure complète : 3,2 s, huit temps.
knockbackResist 0 : un coup le fait chanceler et annule le remontage. C'est ce qui rend la bonne réponse aussi courte.
Ses clics sont dans la planche (événement sfx:story_tick), pas dans l'attaque : le joueur compte à l'oreille même s'il ne regarde pas.
PLACEMENT : un seul au premier passage, sur 200 px de sol plat ; la détente ne s'arrête pas au bord d'un trou : 130 px libres devant lui au moins. Jamais deux Rigodons à la même patrouille : les comptes se brouillent.

PLANCHE : assets/sprites/enemies/rigodon.png, image 60×36, pivot [27, 36], 6 rangées (une par clip, dans l'ordre ci-dessous), 8 colonnes : ×1 480×216 px, ×4 1920×864 px. Boîte 20×14 : x 17–37, y 22–36. Dessin (contour compris) x 1–49, y 15–36 au repos, y 5 en haut crête dressée. Sol = y 36.

CE QU'ON DOIT RECONNAÎTRE : un piège à ressort qui rampe. Quatre choses, de l'arrière vers l'avant : une petite spire de ressort ronde, percée, qui traîne derrière ; UNE bosse haute et ramassée (20 px) ; une langue plate au sol, fine comme une lame ; et au-dessus d'elle un sabot carré que le ressort tient EN L'AIR, comme la barre armée d'un piège. Le jour entre le sabot et la langue (3 px au moins, ouvert sur l'avant) et le trou de la spire sont ce qui le sépare d'une chaussure ou d'un escargot (défauts de la v1 et de la v2) : ne jamais les boucher. Le sabot ne se pose que dans l'image de la détente. Aucune clé, aucun pied, jamais deux joues égales.

DESSIN (idle, image 0 ; notation expliquée dans le style, à peindre dans cet ordre) :
spire de ressort qui traîne derrière le dos : E #8393a8 2,24 9,31
trou de la spire : EFFACE E 4,26 7,29
mors, une langue d'acier plate qui s'amincit vers l'avant : P #384353 13,35 13,32 29,32 36,34 47,34 47,35
arête du mors : T1 #8393a8 21,32 29,32 36,34 46,34
bosse arrière, un bloc de laiton haut et ramassé, plus raide derrière : P #7d6236 10,35 9,26 12,18 17,16 22,18 24,25 23,35
face éclairée de la bosse : P #a3854b 12,35 11,26 13,19 17,17 17,35
lueur du réverbère sur le bord arrière : T1 #e8b878 10,33 9,26 12,19
ressort, une lame d'acier plate qui sort de la bosse et porte le sabot en l'air : T2 #8393a8 22,20 30,20 36,21 41,24
bord clair du ressort : T1 #a9b6c6 23,19 30,19 36,20
butée avant, un sabot d'émail relevé, 3 px de jour au-dessus de la semelle : P #9d978c 39,28 39,22 44,21 46,28
bord clair de l'émail : T1 #cbc6ba 40,22 44,22
fêlure : px #4a443f 43,24 43,25 44,26
crête couchée, lame 1 : T1 #74459a 16,16 7,20
crête couchée, lame 2 : T1 #4c2a66 13,18 5,25
liseré du cœur, losange du haut : P #4a1060 17,20 19,23 17,26 15,23
cœur, losange du haut : P #ea5cff 18,19 20,22 18,25 16,22
centre du losange du haut : P #fbe6ff 18,21 19,22 18,23 17,22
liseré du cœur, losange du bas : P #4a1060 17,27 19,30 17,33 15,30
cœur, losange du bas : P #ea5cff 18,26 20,29 18,32 16,29
centre du losange du bas : P #fbe6ff 18,28 19,29 18,30 17,29
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 17,16 14,6 ; lame 2 T1 #74459a 14,17 7,9.

CLIPS :
idle — 4 images, 5 i/s (0.80 s), boucle : 0 repos ; 1 losange du haut +1 px de demi-largeur (tic) ; 2 repos ; 3 losange du bas +1 px (tac).
walk — 6 images, 10 i/s (0.60 s), boucle, événements : footstep aux images 0 et 3 : 0 butée avant 3 px plus loin, ressort tendu et plat ; 1 même pose, TENUE ; 2 butée avant, fêlure +1 px (elle vibre) ; 3 bosse qui rattrape de 3 px, ressort bombé de 2 px ; 4 même pose, TENUE ; 5 bosse tremblée d'1 px.
telegraph — 8 images, durées 0.08 / 0.32 / 0.08 / 0.32 / 0.08 / 0.32 / 0.08 / 0.32 s (total 1.60 s), sans boucle, événements : sfx:story_tick aux images 0, 2, 4 et 6 : 0 premier cran : la bosse monte de 2 px, la butée recule de 2 px, le ressort se bombe de 2 px ; 1 pose TENUE, crête au quart ; 2 deuxième cran : encore 2 px de haut, 2 px de moins de long, cœur gonflé ; 3 pose TENUE, crête à mi-hauteur ; 4 troisième cran : encore 2 px, le ressort fait une bosse aussi haute que l'autre ; 5 pose TENUE, crête DRESSÉE, cœur chaud ; 6 quatrième cran : 8 px plus haut et 8 px plus court qu'au repos, butée contre la bosse ; 7 même pose tremblée d'1 px, cœur frappe (une barre).
attack — 4 images, durées 0.05 / 0.10 / 0.12 / 0.13 s (total 0.40 s), sans boucle, événements : fire image 0 : 0 détente : le ressort claque à plat, le sabot se rabat sur la langue et part 8 px devant, la bosse retombe à 16 px ; 1 étirée, 2 px au-dessus du sol, trois traits #c4a868 de 6 px derrière ; 2 la bosse rattrape de 6 px ; 3 pose de repos, ressort mou de 2 px, crête à mi-hauteur.
hurt — 2 images, durées 0.08 / 0.14 s (total 0.22 s), sans boucle : 0 toute la silhouette éclaircie de 60 % vers #ffffff, décalée d'1 px à gauche ; 1 dessin normal décalé d'1 px à droite, crête à mi-hauteur, une écaille d'émail #cbc6ba de 1 px qui tombe.
death — 6 images, durées 0.10 / 0.10 / 0.18 / 0.10 / 0.10 / 0.12 s (total 0.70 s), sans boucle : 0 blanchi ; 1 tremblement d'1 px, le ressort se fige ; 2 CŒUR ÉTEINT (#2c1840), RIEN ne bouge : pose tenue ; 3 la lame se détend d'un coup, un ressort spiral #c4a868 monte de 10 px ; 4 la butée d'émail tombe à plat devant ; 5 bosse ouverte, lame à terre, brin mou qui tremble d'1 px, trois écailles d'émail.
