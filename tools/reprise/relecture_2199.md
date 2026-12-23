# 2.199.0 : ce qui reste de la relecture croisée

Dix-huit remarques traitées ou écartées. Restent trois remarques de l'angle « sauvegarde », trouvées mais **pas contre-vérifiées** :

1. `game/outremonde/BaseAtelier.cpp:21` : fabriquer un coffre en bois coûte 110 éclats (20 + 6 bois à 15), l'acheter 100. Mettre le coût en éclats à 0 (90 en tout), avec sa fiche de wiki.
2. `game/outremonde/Outremonde.cpp:238` : la liste « balises » se lit sans limite ; une sauvegarde abîmée de 100 000 noms bloque l'entrée plusieurs secondes. Commencer aux `kMaxBalises` dernières entrées.
3. `game/outremonde/Voyage.cpp:75` : après un passage par la 2.198, une balise déjà connue n'est pas remise en fin de liste. Retirer la condition « absente » (effacer puis remettre, comme aux lignes 71-73).

**Le wiki ne connaît pas les recettes de l'établi** : il dit le Tapis « nulle part dans le monde » (il se fabrique à l'établi, 3 bois flottés) et ne range pas les trois trésors dans « Pas encore en jeu ». À corriger avec la 2.199.0 (`omUnlocks`, `server/site/outremonde-data.js`). Le dernier critique (« qu'est-ce qui manque ? ») n'a pas tourné.
