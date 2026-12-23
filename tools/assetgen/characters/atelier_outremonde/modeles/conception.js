export const meta = {
  name: 'bestiaire-cite-conception',
  description: "Outremonde : conception du bestiaire inédit de la sixième région, « La Cité des engrenages » (8 entités, L'Horloge sans aiguilles, attaques, tirs), deux relectures contradictoires, version corrigée, contre-épreuve, version finale et fiches",
  phases: [
    { title: 'Conception', detail: 'un agent conçoit les entités, le gardien, les attaques et le style de la région' },
    { title: 'Critique', detail: 'deux relecteurs : conformité au moteur et aux tests ; jouabilité simulée, variété et originalité' },
    { title: 'Version 2', detail: 'un agent tranche, corrige et écrit les fiches' },
    { title: 'Contre-épreuve', detail: 'deux relecteurs neufs éprouvent la version 2' },
    { title: 'Version finale', detail: 'un agent corrige ce que la contre-épreuve prouve et fige les fiches' },
  ],
}

const S = '<atelier>'
const B = S + '/bestiaire'
const OUT = B + '/cite'
const REPO = S + '/wt_2197'
const IMG = '<image-d-inspiration-non-fournie>'

const DESIGN = {
  type: 'object',
  properties: {
    style: { type: 'string', description: "Direction artistique de la région : palette (codes hex), lumière, contour, matières, la couleur du cœur, la crête, la mort type, ce qui rend la famille reconnaissable et ce qui la sépare des Racines, des Conduits, des Sables creux, de la Forge noyée et des Lacs du dessous" },
    entities: {
      type: 'array',
      items: {
        type: 'object',
        properties: {
          id: { type: 'string', description: 'identifiant ^[a-z0-9_]{3,40}$, absent de data/enemies' },
          name: { type: 'string', description: 'nom français affiché' },
          role: { type: 'string', enum: ['ground_easy', 'ground_hard', 'flying', 'plant'] },
          spec: { type: 'string', description: "Fiche complète : description d'une phrase (affichée) et son anglais, nom anglais, family, taille d'image (l×h), boîte de collision, pivot, scale, PV, dégâts de contact, vitesse, movement, reaction, portées, needsLineOfSight, knockbackResist, lumière ; dessin (silhouette, parties, couleurs hex, ce qui bouge) ; clips (nom, nombre d'images, cadence ou durées, boucle, événements) ; attaques (id, nom français et anglais, type exact du moteur, tous les paramètres chiffrés, projectile, telegraph/active/recover/cooldown, portée réelle calculée au pire) ; la question posée au joueur et la VRAIE réponse ; sons existants" },
        },
        required: ['id', 'name', 'role', 'spec'],
      },
    },
    boss: {
      type: 'object',
      properties: {
        id: { type: 'string' },
        name: { type: 'string' },
        spec: { type: 'string', description: "Fiche complète du gardien : comme une entité, plus le bloc boss (titre, barIcon, barColor, enrageTime, phases avec seuils, attaques par phase, multiplicateurs, combo, textes d'entrée, couleur de lumière), le plan de ses parties de frappe (weak / normal / armour), sa note de difficulté recalculée, et pourquoi il passe tests/test_bosses.cpp" },
      },
      required: ['id', 'name', 'spec'],
    },
    projectiles: {
      type: 'array',
      items: {
        type: 'object',
        properties: {
          clip: { type: 'string', description: 'nom de clip nouveau' },
          spec: { type: 'string', description: "dessin, 16×16, 4 images, 14 i/s, couleurs, quelles attaques l'utilisent" },
        },
        required: ['clip', 'spec'],
      },
    },
    signatureAttacks: { type: 'array', items: { type: 'string' }, description: 'les attaques inédites de la région, en une phrase chacune' },
    notes: { type: 'string', description: 'doutes, corrections faites (liste numérotée), refus motivés, points à trancher ou à essayer en premier à l’intégration' },
  },
  required: ['style', 'entities', 'boss', 'projectiles', 'signatureAttacks'],
}

const CRITIQUE = {
  type: 'object',
  properties: {
    note: { type: 'number', description: 'note sur 10 de la conception telle quelle' },
    defauts: {
      type: 'array',
      items: {
        type: 'object',
        properties: {
          cible: { type: 'string', description: "id de l'entité, du gardien, du tir, ou « style »" },
          probleme: { type: 'string', description: 'ce qui ne tient pas, avec la preuve (fichier:ligne du moteur, calcul, simulation)' },
          correction: { type: 'string', description: 'la correction chiffrée à appliquer' },
          gravite: { type: 'string', enum: ['bloquant', 'important', 'mineur'] },
        },
        required: ['cible', 'probleme', 'correction', 'gravite'],
      },
    },
    verifie: { type: 'string', description: 'ce qui a été vérifié et tient (calculs refaits, simulations, lectures de code)' },
    non_verifie: { type: 'string', description: 'ce qui n’a pas pu être vérifié' },
  },
  required: ['note', 'defauts', 'verifie'],
}

const CONTEXTE = `
Projet : COSMIC PLATFORMER, jeu de plateformes C++20/SDL3 en pixel art. L'arbre à LIRE est ${REPO} (l'arbre de la prochaine version : il contient les quatre régions déjà livrées ; la cinquième est conçue, ses fiches sont hors du dépôt). Tu travailles en LECTURE SEULE sur ce dépôt : n'y modifie aucun fichier, ne lance ni compilation ni test du jeu (la machine n'a que 4 cœurs et une suite de tests y tourne : rien de lourd, au plus 2 fils, et lance tes scripts Python avec « nice -n 15 »). Tu n'écris que dans ${OUT}/ (crée le dossier ; tes scripts d'essai Python vont dans ${OUT}/essais/).

« L'Outremonde » est le monde caché du jeu (docs/OUTREMONDE.md ; maquette validée par le joueur : docs/media/outremonde_maquette.html, table RG des régions). Le joueur demande pour ce monde un bestiaire INÉDIT, région par région : nouvelles entités, nouvelles attaques, un gardien par région, JAMAIS de giga-boss, sprites animés dessinés par nos générateurs Python (×1 puis ×4). Douze régions en tout : chaque région doit se reconnaître au premier coup d'œil.

CINQ RÉGIONS SONT FAITES (quatre livrées dans le jeu, la cinquième conçue). Sers-t'en comme référence de niveau de détail ET pour ne rien répéter :
- « Les Racines suspendues » (végétal : écorce, feuilles, cœur de sève DORÉ) : conception finale ${B}/conception_v2.json, fiches ${B}/fiches/ (dont _style.md), planches ${B}/review/*.png ; définitions ${REPO}/data/enemies/{radicelle,bogue,souchard,marcotte,akene,samarelle,phyllie,lumignon,aieule_racine}.json.
- « Les Conduits » (bêtes vivantes de tuyauterie : cuivre, fer bleui, vapeur, cœur BLEU derrière un verre de jauge) : conception finale ${B}/conduits/conception_v2.json, fiches ${B}/conduits/fiches/, planche de famille ${B}/conduits/famille_conduits.png ; définitions ${REPO}/data/enemies/{fuitard,rivetin,avaloir,cornevent,grenaillon,girovanne,cymbalune,lichevent,ver_conduits}.json.
- « Les Sables creux » (bêtes de sable tassé, de sel et de verre, en strates horizontales, cœur de fulgurite TURQUOISE) : conception finale ${B}/sables/conception_v4.json (lis ses « notes » EN ENTIER : la liste de ce que quatre tours de relecture ont dû corriger est exactement ce qu'il ne faut pas refaire), fiches ${B}/sables/fiches/ (dont _style.md et _projectiles.md), planches ${B}/sables/review/*.png ; définitions ${REPO}/data/enemies/{bechon,crissel,portejarre,enlisard,sillonnier,gouttambre,voilesel,fumerose,reine_sables}.json.
- « La Forge noyée » (outils de fonderie qui ont pris vie : fonte noire, calamine, scorie, un VIDE dans chaque ombre, lumière venue d'en bas, cœur VERT ACIDE) : conception finale ${B}/forge/conception_v3.json (lis ses « notes » en entier), fiches ${B}/forge/fiches/ (dont _style.md et _projectiles.md), planches ${B}/forge/review/*.png ; définitions ${REPO}/data/enemies/{lingotin,tenaillon,creusard,gueusard,roulebande,coulaile,croquepalan,lingotiere,fondeur}.json.
- « Les Lacs du dessous » (bêtes AVEUGLES et décolorées : chair laiteuse gris-mauve et calcaire rongé qui se touchent sans se mêler, AUCUN œil, lumière venue d'en haut, une veine sombre du cœur à la crête, cœur CORAIL en deux poches) — région CONÇUE, pas encore dessinée ni intégrée : conception finale ${B}/lacs/conception_v3.json (lis ses « notes » en entier), fiches ${B}/lacs/fiches/ (dont _style.md et _projectiles.md), aperçus ${B}/lacs/essais/ombres_v3.png et ${B}/lacs/essais/couleurs_v3.png ; pas de définitions dans data/enemies.
- Le générateur des définitions des quatre régions livrées : ${REPO}/tools/contentgen/outremonde.py (lis-le : c'est le format exact attendu).
Regarde trois planches de chaque région livrée avec l'outil de lecture d'image, et les deux aperçus des Lacs.

CE QU'IL FAUT CONCEVOIR : la sixième région, « La Cité des engrenages » (maquette : « Une ville mécanique qui bat la mesure » ; mécaniques : portes à chrono, plateformes au rythme, circuits ; couleur de la région sur la carte #a9b4c2 ; on y entre avec le pouvoir RALENTI TEMPOREL de Nova ; gardien : « L'Horloge sans aiguilles » ; il donne la forme RESSORT de Nova).
- 8 entités : 2 « ground_easy », 3 « ground_hard », 2 « flying », 1 « plant » (une créature fixe, tourelle vivante) — les mêmes rôles que les cinq premières régions, pour les listes du générateur du monde (${REPO}/tools/levelgen/outremonde.py : GROUND_EASY, GROUND_HARD, FLYING, plante). AVANT de concevoir, lis ce que le moteur offre pour le RYTHME : les portes à chrono, les plateformes au rythme, les blocs de couleur et les plateformes sur circuit (${REPO}/docs/LEVEL_FORMAT.md, ${REPO}/game/levels/ObjectTypes.cpp, ${REPO}/game/gameplay), et ce que le pouvoir « Ralenti temporel » de Nova fait aux ennemis (cherche « slow » et « Ralenti » dans ${REPO}/game/gameplay/GameWorld.cpp et ${REPO}/game/enemies/Enemy.cpp) : si un ennemi ne peut pas se caler sur l'horloge du niveau, alors les créatures de la Cité battent LEUR mesure — des cadences fixes que le joueur peut compter (annonces et reprises multiples d'un même temps) — écris ce que tu as trouvé, fichier et ligne à l'appui, et n'invente aucune règle. Pense aussi que le joueur arrive ici AVEC le Ralenti temporel : dis pour chaque créature ce que ce pouvoir change (le moteur le dit), sans qu'il soit jamais obligatoire (toute question a une réponse sans pouvoir).
- Le gardien : « L'Horloge sans aiguilles » (id horloge_sans_aiguilles, à vérifier libre), boss inédit, salle d'environ 56 × 18 tuiles (tuile = 16 px), sol plat. ATTENTION : le jeu a déjà BEAUCOUP de machines et tout un raid d'horlogerie, « L'Horloger » (${REPO}/docs/HORLOGER.md : lis-le), avec ses boss et leurs pièces : ${REPO}/data/enemies/{jardinier,jardinier_balancier,jardinier_ressort,jardinier_noeud,pelerin,pelerin_aiguille,colosse_givre,colosse_givre_sablier,colosse_givre_glace,forgeron_fourneau,forgeron_fourneau_balancier,bibliothecaire,innomme,innomme_main,sentinelle_cadran}.json (« La Sentinelle, gardienne du cadran central »), et ses robots et machines : ${REPO}/data/enemies/{sentinel,prime_sentinel,echo_prime_sentinel,titan,drone_titan,bomber,forge_bomber,cryo_bomber,forge_drone,cryo_drone,bulwark,forge_bulwark,frost_bulwark,vanne}.json (et cherche les autres : tout ce qui parle d'horloge, de cadran, d'aiguille, de balancier, de ressort, de sablier, d'engrenage, de rouage, de robot, de drone, d'automate). Lis leurs définitions et regarde leurs planches AVANT de dessiner quoi que ce soit. L'Horloge sans aiguilles ne ressemble à AUCUN d'eux par la silhouette, les attaques, les noms d'attaque ni le titre : ce n'est ni un cadran à visage, ni un robot, ni un chevalier-automate à lance, ni une tour d'horloge à balancier, ni un sablier, ni un coucou. « Sans aiguilles » dit ce qu'elle est : une horloge qui ne sait plus montrer l'heure et qui la bat quand même — on ne lit rien sur elle, on la COMPTE. Les huit entités non plus : pas un robot à antenne, pas un drone, pas une bombe à clé qui marche, pas un engrenage à yeux, pas un soldat mécanique, pas une tourelle à canon. Sa boîte de collision doit tenir dans la salle sans entrer dans les murs à ses positions extrêmes (écris le calcul).
- Les attaques inédites de la région (au moins 6 « signatures ») et les tirs neufs qu'elles demandent. Chaque région a SA planche de tirs, ici assets/animations/outremonde_projectiles_cite.json (16×16, 4 images, 14 i/s, en boucle), à déclarer dans kMoreProjectiles (${REPO}/game/gameplay/Projectile.h). Le moteur cherche un clip par son NOM dans toutes les planches : les noms des clips doivent être neufs, donc absents de assets/animations/projectiles.json et différents de samare, bulle_seve, aigrette, pousse (Racines), de rivet, bille, tortillon, ecrou, goutte, colonne (Conduits), de note_sel, motte_lourde, jet_sable, bouffee, petale_gypse, jarre, filet_sable (Sables), de goutte_fonte, etincelle_fer, larme_scorie, creuset_plein, limaille (Forge) et de bulle_fond, larme_blanche, bulle_berceuse, perle_caverne, embrun_pale, lait_de_lune (Lacs). Ces vingt-huit clips peuvent resservir, mais la région doit avoir les siens (5 à 7).

STYLE. Tout l'Outremonde partage un signal universel, à garder : chaque créature a un CŒUR LUMINEUX et une CRÊTE ; pendant toute annonce d'attaque le cœur gonfle et blanchit et la crête se dresse ; à la mort le cœur s'éteint dès la 2e ou 3e image. La Cité des engrenages doit se lire comme une SIXIÈME famille : ni végétale, ni tuyauterie de cuivre, ni sable feuilleté, ni outils de fonderie, ni bêtes pâles des grottes, et pas non plus « les robots du jeu » ni les pièces du raid « L'Horloger ». Les Conduits ont déjà pris le cuivre, le fer bleui, les rivets, les jauges et la vapeur ; la Forge a pris la fonte noire, la calamine, les chaînes et les crochets : ne les reprends pas. Pense à une VILLE d'horlogerie désertée qui bat encore la mesure : laiton terni, acier poli gris-bleu, émail blanc craquelé, verre bombé, pierres de pivot, spiraux, échappements, cliquets, timbres et marteaux de carillon, poids et cordes, girouettes, enseignes, réverbères — et des bêtes NÉES là, pas fabriquées par quelqu'un : elles se remontent seules, elles muent en laissant leurs ressorts, elles nichent dans les beffrois… à toi de fixer la palette (codes hex, cinq tons par matière) et les matières, pour des salles au fond gris acier sombre (#a9b4c2 est la couleur de la région sur la carte ; les fonds des salles seront bien plus sombres) où la lumière vient des RÉVERBÈRES (halos chauds, ponctuels, de côté). Fixe la COULEUR DU CŒUR de la région : distincte au premier coup d'œil de l'or des Racines, du bleu des Conduits, du turquoise des Sables, du vert acide de la Forge et du corail des Lacs, point le plus clair de chaque sprite, et lisible sur du laiton et de l'acier (donc ni or, ni jaune, ni bleu acier ; attention aussi : pendant une annonce le moteur ajoute une lueur rouge rosé sur toute la créature, lis ${B}/lacs/fiches/_style.md qui le mesure) ; justifie ton choix par les écarts de teinte et de clarté, et pense qu'il restera six autres régions à distinguer (leurs couleurs de carte : #ff8fd0, #8a6fd8, #e6e9ff, #9fe0d0, #59e3ff, #b21f3f). Fixe aussi la CRÊTE de la région (couchée au repos, dressée pendant une annonce ; à une place différente d'une créature à l'autre, c'est ce qui change les ombres) et la MORT type (comment une bête d'horlogerie se défait en 0,9 s au plus — pas une explosion de boulons : les robots du jeu le font déjà).
Créatures VIVANTES, qui habitent la cité : elles battent la mesure, se remontent, se détendent d'un coup, avancent par crans, sonnent avant de frapper, se figent entre deux battements, gardent un passage, tournent autour d'un axe, pendent à un poids… Inspiration donnée par le joueur pour tout le bestiaire : une image de phénix en pixel art (regarde-la avec l'outil de lecture d'image : ${IMG}) — couches superposées, crête, cœur lumineux dans le poitrail, variantes d'élément. On s'en INSPIRE seulement, jamais de copie. INTERDIT : tout ce qui rappelle un personnage ou un ennemi d'un jeu, d'un film ou d'un livre existant (pas de bombe à clé qui marche, pas de robot à antenne ni d'androïde, pas d'horloge à visage et à bras, pas de pendule qui parle, pas de crocodile à réveil, pas de soldat de plomb ni de casse-noisette, pas d'armure animée, pas de hibou mécanique, pas de scie circulaire sur rail, pas de tourelle-canon, pas de char). Formes originales, qu'on reconnaît à leur ombre.

Notices écrites après lecture du moteur (LIS-LES en entier, elles fixent ce qui est possible) :
- ${B}/notice_format.md (format d'un ennemi, champs, clips exigés, pièges)
- ${B}/notice_attaques.md (les 39 types d'attaque, durées, projectiles, types réservés)
- ${B}/notice_boss.md (bloc boss, phases, parties de frappe, ce qu'exigent les tests)
- ${B}/notice_sprites.md (tailles d'image, conventions des planches, générateurs)
- ${B}/notice_registres.md et notice_editeurs.md (contraintes des tests et des éditeurs)
Vérifie dans le code ce dont tu dépends : ${REPO}/game/enemies/EnemyDefinition.h et .cpp (énumérations exactes, valeurs par défaut), EnemyPackage.cpp (bornes), EnemyAttacks.cpp, GuardianAttacks.cpp, Enemy.cpp, ${REPO}/docs/ENEMY_FORMAT.md, ${REPO}/tests/test_bosses.cpp, ${REPO}/tests/test_boss_difficulty.cpp, ${REPO}/tests/test_guardians.cpp, ${REPO}/tests/test_content.cpp.

CONTRAINTES FERMES
1. Uniquement des types d'attaque, mouvements et réactions QUI EXISTENT dans le moteur (une valeur inconnue est ignorée en silence). Une « attaque inédite » est une combinaison neuve de paramètres d'un type existant avec un tir, un effet ou un rythme neufs — pas un nouveau type (cela changerait la version de la simulation). Types et mécaniques réservés à d'autres boss : interdits (voir notice_attaques et notice_registres : sunbeam, sweep, glyph, hex, phylactery, curse, heat, stall, armor, vulnerability, egg, fuse, link, movement bounce, règles de tir « shot »…). Les signatures des cinq régions sont PRISES (lis les cinq listes « signatureAttacks » : vortex, vent, bille à ricochets, orbite, anneau, laser balayant, spirale ; notes lentes en file, couvée à la mort, motte qui alourdit puis gros coup, sillon de geysers, rayon qui reste, mirages et doubles, chute en vol à trois, nuage qui reste, pétales des deux côtés, émergence dans le dos, voûte en filets ; rage au premier coup reçu, étincelles qui retombent à distances fixes, bouclier qui tourne vers le joueur, chute du côté de l'élan, sol qui repousse puis bélier, flaque posée sur la place du joueur, piqué qui vole un pouvoir, moule qui fait des petits, coulées doubles, paires de tirs qui encadrent, trait à ricochets dessiné à l'avance, flaques une à une, dernière salve à zéro PV ; fausse orbe qui se referme, bulles qui montent des deux côtés du joueur, porte invulnérable tant que son petit respire, plaques qui tombent une par coup, bête qui devient de l'eau une fois sur deux, mort qui étourdit la meute, larmes égrenées sur la place du joueur, tourelle que l'Onde soigne, gouttes de la voûte dont aucune ne tombe sur le joueur, embruns qui tombent vers le haut, gardien intouchable 1,6 s toutes les 10 s) : la région doit se jouer autrement. Cherche parmi les types encore peu ou pas employés par les cinq régions ce qui dit « ville mécanique qui bat la mesure » : ce qui frappe à intervalles réguliers qu'on peut compter, ce qui se remonte longtemps puis se détend d'un coup, ce qui tourne à vitesse fixe, ce qui avance par crans, ce qui sonne avant de frapper, ce qui revient à sa place comme un balancier, ce qui se déclenche en chaîne de l'un à l'autre, ce qui s'arrête net entre deux battements.
2. Portée : aucune attaque d'une entité ordinaire ne touche à plus de 256 px (16 tuiles), calcul AU PIRE fait et écrit dans la fiche : portée de déclenchement + avance (lead) × vitesse de glissade de Nova (235 px/s, data/player.json) + écart, dispersion et hasard du moteur + rayon du tir ; pour un tir vers le haut, compter la vie du tir, l'origine au-dessus du centre et le rayon ; pour un tir à ricochets, la distance totale parcourue.
3. needsLineOfSight vaut true pour toute entité dont l'attaque naît à la place de Nova ou la vise à distance (rain, eruption, tirs, guidés…) : les salles du monde ne sont séparées que par 2 tuiles de mur, et sans cela la créature frappe à travers la roche une joueuse d'une autre salle.
4. family parmi : ground, robot, flying, turret, fast, heavy, caster, miniboss. Un volant a movement « fly ».
5. Tailles d'image : petites 24×16 à 32×24, moyennes 32×32 à 48×48 ; gardien 112×112 à 160×128. Varie silhouettes et tailles : on reconnaît chaque entité à sa forme, même en ombre (le bestiaire du jeu montrera les créatures non rencontrées en ombre noire), et aucune ne ressemble à une des quarante-cinq créatures des cinq premières régions ni à une machine, un robot ou une pièce d'horlogerie existante du jeu.
6. Le gardien n'est JAMAIS un giga-boss : 3 phases (moins de 8 dans tous les cas), enrageTime 75, au moins 6 attaques dont 3 différentes dès la phase 1, au moins deux qui atteignent un joueur perché à 160 px au-dessus du sol, chaque attaque citée dans une phase ou dans finalAttacks. PV : le joueur a trouvé les premiers gardiens trop longs à battre et leurs PV ont été réduits ; lis ceux des quatre gardiens livrés dans leurs définitions et dans ${REPO}/tools/levelgen/outremonde.py, ceux du Léviathan pâle dans ${B}/lacs/fiches/leviathan_pale.md, et place L'Horloge sans aiguilles un cran au-dessus du Léviathan pâle, pas plus. Difficulté (formule de BossDifficulty, à retrouver dans le code et à recalculer ; recalcule aussi celle du Fondeur à partir de sa définition et celle du Léviathan pâle à partir de sa fiche pour comparer) : moins de 10 étoiles, un peu au-dessus du Léviathan pâle, 2 à 3 étoiles. Son titre et son nom ne reprennent aucun nom ou titre existant (cherche dans data/enemies/*.json, data/i18n/en.json et tools/i18n/catalog.json).
7. Chaque entité pose une question différente au joueur, différente aussi de celles des quarante-cinq créatures existantes (lis leurs fiches). La fiche écrit la question ET la vraie réponse, vérifiée par un calcul ou une petite simulation Python (hauteurs et durées de saut de Nova : data/player.json ; trajectoires : le code du type d'attaque) : les relectures des Conduits, des Sables, de la Forge et des Lacs ont trouvé une vingtaine de réponses fausses, n'en laisse aucune.
8. Clips exigés par entité : idle, hurt, death, un clip de déplacement (move, walk ou run) sauf immobile, telegraph et attack (ou des clips nommés par attaque). 4 à 8 images par clip (6 à 12 pour le gardien). Le moteur efface un ennemi mort en 0,9 s : le clip death dure 0,9 s AU PLUS, gardien compris.
9. Pièges déjà rencontrés, à ne pas refaire : (a) sous knockbackResist 0,75 un coup étourdit la créature et efface son attaque sans arrêter un effet durable ; (b) les durées d'annonce d'un boss sont divisées par speedMultiplier de la phase : règle telegraphMultiplier par phase pour que la pose « cœur blanc » reste lisible ; (c) une copie faite dans l'éditeur d'entités ne réécrit pas projectileSpeed pour slam et leap, ni warningEffect pour rain (AttackDef::toJson) : n'en dépends pas, ou signale-le ; (d) un sauteur (movement hop) ignore les bords et peut tomber dans un trou ; (e) un nom d'attaque déjà porté par une autre attaque du jeu a dû être changé à l'intégration : chaque nom d'attaque, français et anglais, est unique dans tout le jeu ; (f) un volant poursuit sa cible 28 px au-dessus du centre : une attaque de mêlée d'un volant ne part jamais telle quelle ; (g) une créature qui se téléporte ou s'enterre a besoin d'une boîte qui touche le sol à 1 px près (Enemy::tryTeleport, groundBelow) ; (h) des doubles ou des copies répètent les attaques du modèle : choisis ce qu'ils ont le droit de copier ; (i) un nombre PAIR de colonnes ou de geysers centré sur le joueur laisse un abri au milieu ; (j) un nom trop proche d'un nom existant a dû être changé (cherche chaque nom, français et anglais, avant de le garder) ; (k) une silhouette qui évoque un animal connu sans le vouloir (une trompe = un éléphant) a dû être redessinée : regarde l'ombre de chaque créature.
10. Noms français, courts, évocateurs, originaux ; propose aussi l'anglais de chaque nom, de chaque description et de chaque nom d'attaque dans la fiche. Sons : uniquement des identifiants déjà utilisés par des ennemis existants. Toutes les entités portent "outremonde": "cite" ; leur dossier dans les éditeurs sera « Outremonde › Cité des engrenages ».
11. Toutes les textures de la région (huit entités, le gardien, les tirs) seront rendues en ×1 ET en ×4 : vérifie avec notice_sprites.md que la planche du gardien en ×4 reste sous la limite de pixels.
12. Les portes à chrono, les plateformes au rythme, les blocs de couleur et les circuits de la région sont ceux du jeu (ce qui existe déjà dans ${REPO}/game/gameplay, ${REPO}/game/levels et ${REPO}/docs : lis-le) : les créatures ne créent, ne déplacent ni ne commandent ces mécanismes ; elles peuvent s'en servir dans leur dessin et leur histoire, pas dans leurs règles. Une attaque qui « ralentit », « arrête » ou « rembobine » le joueur ou le temps n'existe que si le moteur a déjà ce type d'effet pour un ennemi ordinaire, non réservé : cite le fichier et la ligne. Les mécaniques du raid « L'Horloger » sont RÉSERVÉES (${REPO}/docs/HORLOGER.md, ${REPO}/tests/test_guardians.cpp, notice_registres) : aucune n'est reprise.
`

phase('Conception')
const premier = await agent(`${CONTEXTE}

TA TÂCHE : conçois ce bestiaire. Rends la fiche complète de chaque entité et du gardien, assez précise pour qu'un autre agent dessine la planche sans rien inventer (formes, couleurs hex, ce qui bouge à chaque image de chaque clip) et qu'un troisième écrive la définition JSON sans rien deviner (tous les nombres). Explique dans « style » la direction artistique de la région, la couleur du cœur, la crête et la mort type. Avant de rendre, fais un aperçu des neuf OMBRES (un petit script Python qui dessine chaque silhouette en noir à sa taille, ${OUT}/essais/ombres_v1.png), regarde-le avec l'outil de lecture d'image et corrige ce qui se confond. Écris aussi ton résultat complet (le même objet JSON) dans ${OUT}/conception_v1.json.`,
  { label: 'conception', phase: 'Conception', schema: DESIGN, effort: 'high' })
if (!premier) return { erreur: 'conception non rendue' }

const tacheMoteur = (v) => `TA TÂCHE (relecteur « MOTEUR ») : cherche tout ce qui ne tiendrait pas dans le moteur et les tests, code à l'appui, et rends la liste des défauts avec leur correction chiffrée. Tu ne réécris pas la conception.
- chaque type d'attaque, movement, reaction, family, champ et paramètre existe dans game/enemies/EnemyDefinition.cpp avec ce nom exact et dans les plages de game/enemies/EnemyPackage.cpp ; aucun type ou mécanique réservé (notice_registres, tests/test_guardians.cpp, tests/test_content.cpp) ;
- les portées au pire (contrainte 2) : refais CHAQUE calcul ; needsLineOfSight (contrainte 3) ; knockbackResist (contrainte 9a) ; des durées telegraph/active/recover/cooldown réalistes comparées aux ennemis existants et aux cinq régions ;
- le gardien passe réellement tests/test_bosses.cpp (lis le test : nombre d'attaques en 40 s, attaques distinctes en phase 1, touches sur un joueur mobile et sur un joueur perché, rage, toutes les phases, mort) et tests/test_boss_difficulty.cpp (retrouve la formule dans le code, recalcule sa note ET celles du Fondeur (à partir de sa définition) et du Léviathan pâle (à partir de sa fiche ${B}/lacs/fiches/leviathan_pale.md)) ; moins de 8 phases ; death ≤ 0,9 s ; telegraphMultiplier par phase (9b) ; sa boîte tient dans une salle de 56 × 18 tuiles à ses positions extrêmes ; ses parties de frappe sont dessinables et étiquetables (tools/assetgen/hitparts.py, notice_boss.md) ;
- chaque tir cité existe dans assets/animations/projectiles.json, dans les quatre planches de l'Outremonde, dans la liste des tirs des Lacs (${B}/lacs/fiches/_projectiles.md), OU figure dans la liste « projectiles » à créer, avec un nom neuf ; chaque son et chaque effet cité existe et est déjà employé par un ennemi ;
- les clips : tout clip cité par une attaque (telegraphAnim, attackAnim) est dans la liste des clips de l'entité ; nombres d'images et durées cohérents avec les durées d'annonce ; la planche du gardien en ×4 sous la limite de pixels ;
- les pièges 9c à 9i, un par un ; la contrainte 12 (aucune règle ne crée, ne déplace ni ne commande un mécanisme du niveau ; aucun effet sur le temps inventé ; aucune mécanique réservée du raid « L'Horloger »).
Dis dans « verifie » ce que tu as réellement recalculé ou lu, et dans « non_verifie » ce que tu n'as pas pu établir. (Version relue : ${v}.)`

const tacheJeu = (v) => `TA TÂCHE (relecteur « JEU ET ORIGINALITÉ ») : rends la liste des défauts avec leur correction. Tu ne réécris pas la conception.
1. JOUABILITÉ, par la simulation : pour chaque attaque de chaque entité et du gardien, écris une petite simulation Python (sous ${OUT}/essais/, en lisant data/player.json pour la course, le saut, le double saut, la glissade, les boîtes de Nova, et le code du moteur pour la trajectoire exacte du type d'attaque) et établis la vraie réponse du joueur : par où passe-t-on, avec quelle marge en pixels et en images ? Une attaque sans fenêtre d'esquive raisonnable (moins de 6 images à 120 Hz de marge, ou aucune) est un défaut BLOQUANT ; une « réponse » écrite dans la fiche qui ne marche pas est un défaut important. Vérifie aussi qu'un joueur perché à 160 px est bien atteint par au moins deux attaques du gardien, et qu'aucune entité ordinaire ne frappe à travers 2 tuiles de mur.
2. VARIÉTÉ : huit silhouettes et huit comportements vraiment différents entre eux ET différents des quarante-cinq créatures des cinq premières régions (lis leurs fiches et regarde leurs planches) ; chaque entité pose une question nouvelle ; la région ne se joue ni comme les Racines, ni comme les Conduits, ni comme les Sables, ni comme la Forge, ni comme les Lacs ; les rôles (2 faciles au sol, 3 difficiles au sol, 2 volants, 1 plante) sont tenus ; la difficulté des « faciles » est vraiment plus basse.
3. ORIGINALITÉ : rien qui rappelle un personnage, un ennemi ou un boss d'un jeu, film ou livre existant (silhouette, nom, attaque emblématique) — sois sévère, les relectures précédentes ont dû refaire quatre créatures pour cela ; rien non plus qui double une machine, un robot, un boss ou une pièce d'horlogerie DÉJÀ dans le jeu (ouvre les définitions et les planches citées dans le contexte, lis docs/HORLOGER.md, et cherche les autres) ; L'Horloge sans aiguilles n'est ni un cadran à visage, ni un robot, ni un chevalier-automate, ni une tour d'horloge à balancier, ni un sablier, ni une copie de la Sentinelle du cadran, du Pèlerin ou du Titan Mécanique ; aucun identifiant, nom d'entité, nom d'attaque (français et anglais), nom de phase ou titre déjà pris (cherche dans data/enemies/*.json, data/i18n/en.json, tools/i18n/catalog.json) ; les noms français sont courts, se prononcent bien, et ne font rire personne par accident.
4. DESSIN : le signal universel (cœur qui gonfle et blanchit, crête qui se dresse) est dessinable sur chaque créature à sa taille ; la couleur du cœur choisie se distingue de l'or des Racines, du bleu des Conduits, du turquoise des Sables, du vert acide de la Forge et du corail des Lacs ET reste le point le plus clair sur un corps de laiton et d'acier devant un fond gris acier sombre, même sous la lueur rouge rosé que le moteur ajoute pendant une annonce (compare les codes hex : écart de teinte et de clarté) ; chaque fiche de dessin est assez précise pour dessiner sans inventer ; chaque créature se reconnaît à son ombre seule (dessine les neuf ombres à leur taille dans ${OUT}/essais/ombres_${v}.png avec un petit script Python, regarde l'image, et dis lesquelles se confondent entre elles ou avec une créature existante).
Dis dans « verifie » ce que tu as réellement simulé ou comparé, et dans « non_verifie » ce que tu n'as pas pu établir.`

phase('Critique')
const texte1 = JSON.stringify(premier, null, 1)
const [cMoteur, cJeu] = await parallel([
  () => agent(`${CONTEXTE}

Un premier agent a conçu le bestiaire de la Cité des engrenages ci-dessous (aussi dans ${OUT}/conception_v1.json). Rien n'est encore dessiné : tout peut être corrigé.
${tacheMoteur('v1')}

BESTIAIRE À CRITIQUER :
${texte1}`,
    { label: 'critique:moteur', phase: 'Critique', schema: CRITIQUE, effort: 'high' }),
  () => agent(`${CONTEXTE}

Un premier agent a conçu le bestiaire de la Cité des engrenages ci-dessous (aussi dans ${OUT}/conception_v1.json). Rien n'est encore dessiné : tout peut être corrigé.
${tacheJeu('v1')}

BESTIAIRE À CRITIQUER :
${texte1}`,
    { label: 'critique:jeu', phase: 'Critique', schema: CRITIQUE, effort: 'high' }),
])
log(`critiques v1 : moteur ${cMoteur ? cMoteur.note + '/10, ' + cMoteur.defauts.length + ' défaut(s)' : 'non rendue'} ; jeu ${cJeu ? cJeu.note + '/10, ' + cJeu.defauts.length + ' défaut(s)' : 'non rendue'}`)

const corriger = (n, avant, texte, relA, relB, etiquette) => agent(`${CONTEXTE}

Un agent a conçu le bestiaire de la Cité des engrenages (version ${avant}, ci-dessous, aussi dans ${OUT}/conception_${avant}.json). Deux relecteurs l'ont éprouvée : l'un contre le moteur et les tests, l'autre par la simulation du jeu, la variété et l'originalité. Rien n'est encore dessiné : tu peux TOUT corriger, clips et créatures entières compris.
TA TÂCHE : rends la version CORRIGÉE et complète (même format que la conception), prête à fabriquer.
- Traite chaque défaut, les bloquants et les importants d'abord : vérifie-le toi-même avant de corriger (un relecteur peut se tromper : dis-le alors dans « notes », avec la preuve) ; quand deux corrections se contredisent, tranche et explique.
- Après tes corrections, REFAIS les calculs qu'elles touchent : portées au pire, note de difficulté du gardien (et sa place juste au-dessus du Léviathan pâle), fenêtres d'esquive, durées des clips face aux durées d'annonce, boîte du gardien dans sa salle. Les scripts de simulation des relecteurs sont sous ${OUT}/essais/ : relance ceux que tes corrections concernent (nice -n 15).
- Une créature redessinée : refais l'aperçu des neuf ombres (${OUT}/essais/ombres_${n}.png) et regarde-le.
- Chaque fiche garde la question posée au joueur et la vraie réponse, chiffrée.
- « notes » : ce que tu as corrigé (liste numérotée), ce que tu as refusé et pourquoi, ce qui reste à trancher ou à essayer en premier à l'intégration.
Écris ensuite, dans ${OUT}/ : conception_${n}.json (ton résultat complet, le même objet JSON), puis une fiche par entité fiches/<id>.md (le texte de sa fiche, tel quel ; supprime les fiches des créatures renommées), fiches/_style.md (le style : palette, cœur, crête, mort type) et fiches/_projectiles.md (les tirs).

RELECTURE « MOTEUR » :
${relA ? JSON.stringify(relA, null, 1) : '(non rendue : refais toi-même ces vérifications)'}

RELECTURE « JEU ET ORIGINALITÉ » :
${relB ? JSON.stringify(relB, null, 1) : '(non rendue : refais toi-même ces vérifications)'}

BESTIAIRE ${avant} :
${texte}`,
  { label: etiquette, phase: etiquette === 'version 2' ? 'Version 2' : 'Version finale', schema: DESIGN, effort: 'high' })

phase('Version 2')
const v2 = await corriger('v2', 'v1', texte1, cMoteur, cJeu, 'version 2')
if (!v2) return { final: premier, version: 'v1', corrige: false, critiques: { moteur: cMoteur, jeu: cJeu } }

phase('Contre-épreuve')
const texte2 = JSON.stringify(v2, null, 1)
const dejaVu = (c) => c ? c.defauts.map((d, i) => `${i + 1}. [${d.gravite}] ${d.cible} : ${d.probleme}`).join('\n') : '(relecture non rendue)'
const [eMoteur, eJeu] = await parallel([
  () => agent(`${CONTEXTE}

Le bestiaire de la Cité des engrenages en est à sa version 2 (ci-dessous, aussi dans ${OUT}/conception_v2.json, fiches dans ${OUT}/fiches/) : une première relecture a été traitée. Tu es un relecteur NEUF : ne fais confiance ni à la v2 ni à ce qu'elle dit avoir corrigé. Les Sables creux ont eu besoin de quatre tours de relecture : fais en sorte que celui-ci soit le dernier, en ne laissant passer aucun défaut bloquant ou important.
${tacheMoteur('v2')}
En plus : chaque correction annoncée dans les « notes » de la v2 est-elle réellement faite dans les fiches, et a-t-elle cassé autre chose (une portée, une durée, un clip, la note de difficulté) ?

Défauts déjà signalés au premier tour (pour mémoire ; vérifie qu'ils sont réglés, n'en refais pas la liste s'ils le sont) :
${dejaVu(cMoteur)}

BESTIAIRE V2 À ÉPROUVER :
${texte2}`,
    { label: 'contre-épreuve:moteur', phase: 'Contre-épreuve', schema: CRITIQUE, effort: 'high' }),
  () => agent(`${CONTEXTE}

Le bestiaire de la Cité des engrenages en est à sa version 2 (ci-dessous, aussi dans ${OUT}/conception_v2.json, fiches dans ${OUT}/fiches/) : une première relecture a été traitée. Tu es un relecteur NEUF : ne fais confiance ni à la v2 ni à ce qu'elle dit avoir corrigé. Les Sables creux ont eu besoin de quatre tours de relecture : fais en sorte que celui-ci soit le dernier, en ne laissant passer aucun défaut bloquant ou important.
${tacheJeu('v2')}
En plus : refais TES PROPRES simulations (ne relance pas seulement celles de ${OUT}/essais/ : elles peuvent porter l'erreur de leur auteur), en particulier pour chaque attaque changée depuis la v1 et pour chaque « vraie réponse ».

Défauts déjà signalés au premier tour (pour mémoire ; vérifie qu'ils sont réglés, n'en refais pas la liste s'ils le sont) :
${dejaVu(cJeu)}

BESTIAIRE V2 À ÉPROUVER :
${texte2}`,
    { label: 'contre-épreuve:jeu', phase: 'Contre-épreuve', schema: CRITIQUE, effort: 'high' }),
])
log(`contre-épreuve v2 : moteur ${eMoteur ? eMoteur.note + '/10, ' + eMoteur.defauts.length + ' défaut(s)' : 'non rendue'} ; jeu ${eJeu ? eJeu.note + '/10, ' + eJeu.defauts.length + ' défaut(s)' : 'non rendue'}`)

const reste = [eMoteur, eJeu].filter(Boolean).flatMap(c => c.defauts)
if (!reste.length) return { final: v2, version: 'v2', corrige: true, critiques: { moteur: cMoteur, jeu: cJeu }, contre_epreuve: { moteur: eMoteur, jeu: eJeu } }

phase('Version finale')
const v3 = await corriger('v3', 'v2', texte2, eMoteur, eJeu, 'version finale')
return { final: v3 || v2, version: v3 ? 'v3' : 'v2', corrige: true, critiques: { moteur: cMoteur, jeu: cJeu }, contre_epreuve: { moteur: eMoteur, jeu: eJeu } }
