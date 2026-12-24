# 2.199.0 : ce qui reste de la relecture croisée

Dix-huit remarques traitées ou écartées. Restent trois remarques de l'angle « sauvegarde », trouvées mais **pas contre-vérifiées** :

1. `game/outremonde/BaseAtelier.cpp:21` : fabriquer un coffre en bois coûte 110 éclats (20 + 6 bois à 15), l'acheter 100. Mettre le coût en éclats à 0 (90 en tout), avec sa fiche de wiki.
2. `game/outremonde/Outremonde.cpp:238` : la liste « balises » se lit sans limite ; une sauvegarde abîmée de 100 000 noms bloque l'entrée plusieurs secondes. Commencer aux `kMaxBalises` dernières entrées.
3. `game/outremonde/Voyage.cpp:75` : après un passage par la 2.198, une balise déjà connue n'est pas remise en fin de liste. Retirer la condition « absente » (effacer puis remettre, comme aux lignes 71-73).

**Le wiki ne connaît pas les recettes de l'établi** : il dit le Tapis « nulle part dans le monde » (il se fabrique à l'établi, 3 bois flottés) et ne range pas les trois trésors dans « Pas encore en jeu ». À corriger avec la 2.199.0 (`omUnlocks`, `server/site/outremonde-data.js`). Le dernier critique (« qu'est-ce qui manque ? ») n'a pas tourné.

## Le test rouge de la 2.198.0 sous Windows (cause prouvée)
« outremonde grand monde: the delivered world plays the same to the bit » : nouveau dans la 2.198.0, jamais passé sous Windows avant. La position des plateformes mobiles (`MovingPlatformEntity::routePos`, `PlatformEntities.cpp:270`) passe par `applyEase(Ease::InOutSine)`, qui utilise le `std::cos` du système (`engine/core/Easing.cpp:40`) : sa dernière décimale diffère entre Windows et Linux. L'Outremonde a 6 de ces plateformes et 21 niveaux de la campagne en ont aussi, mais aucun autre test ne les compare entre les deux systèmes.

- **Preuve** : sous Linux, avec un `cosf` calculé en double puis arrondi, le test donne exactement les empreintes de Windows (`0x53a38903ee4f9db0`, `0x42fe1fbe2dd918f7`).
- **Correction** : `dmath::cos` à la place de `std::cos` à cette ligne. Il donne les mêmes valeurs que ce calcul sur les 180 541 471 nombres de 1e-6 à pi : rien ne change sous Windows, seul Linux change. Donc pas de nouvelle `kSimulationVersion` à prévoir ; recalculer ensuite `kGolden` (le monde de la 2.199.0 change de toute façon) et rejouer `determinism`, `coop` et `tas`.
- Écartés : mémoire non initialisée (Valgrind : 0 erreur ; trois remplissages de la mémoire, même résultat).

## Les 6 échecs déjà connus sur la branche
Suite entière passée par la session « Protéger deux ouvertures d'écran » (2 100 sur 2 106, le 23 à 14 h 23 de Paris) :
1. `server/src/enemyFormat.json` plus à jour (Lacs, voir LISEZMOI) ;
2. « Corps · Crête · Draperies » (`leviathan_pale`) sans anglais ;
3. empreintes du grand monde (à recalculer, après la correction ci-dessus) ;
4. et 5. l'écran de la niche des compagnons ne s'ouvre pas (deux tests) ;
6. boutique de Lumen : la phrase qui dit où acheter les cartes et les balises n'est pas celle attendue.

À ajouter aux notes de la 2.199.0 : le choix d'un pouvoir ne s'ouvre plus sur une partie en coopération ou un raid qui s'en va (plantage en raid, `df670117`).

## Audit anglais de la 2.199.0 (24 déc.)

Pause, bestiaire, Grande carte, Seuil, Antichambre : rien en français. Éditeur d'entités : deux lignes techniques
(chemin `animations/affleurine.json` et ligne de débogage `affleurine [Patrol] hp …`) montrent en anglais
`animations/rippleskin.json` — le dictionnaire traduit le nom de la créature à l'intérieur de l'identifiant. Défaut
ancien (toute créature dont l'identifiant est aussi son nom français), pas de cette version : marquer ces deux lignes
`i18n::Verbatim` plus tard.
