# L'Outremonde mis à jour sans nouvel installateur (2.216)

Les salles, leurs placements, les séries de mécanismes, les récompenses, les créatures posées, les prix des boutiques et
l'anglais de leurs textes sont des **données** (`data/outremonde/*.json`, `data/i18n/en.json`). Une correction de ces
données n'a plus besoin d'une version du jeu ni de la CI : elle est publiée sur Cosmic Online comme une **révision du
monde**, et les jeux de la même version la prennent.

Ce qui demande toujours une nouvelle version : une règle du moteur (C++), tout ce qui change `kSimulationVersion`.

## Publier

```bash
python3 tools/levelgen/outremonde.py            # régénérer le monde
python3 tools/levelgen/outremonde_preuve.py …   # le prouver (docs/OUTREMONDE.md)
git commit … && git push                         # le monde publié est celui du dépôt
tools/release/publish_outremonde.sh              # l'envoyer
```

Le script refuse si `data/outremonde` ou `data/i18n` ne sont pas committés, ou si le moteur (`game/`, `engine/`) a
changé depuis le commit « Version X » de la version de `CMakeLists.txt` : le monde doit tourner sur le jeu livré. Il
envoie les fichiers dans R2 (`outremonde/r<n>/<fichier>`) puis, en dernier, le manifeste `outremonde/actuel.json` :

```json
{"revision": 4, "jeu": "2.216.0", "simulation": 37, "published_at": "…",
 "files": [{"name": "monde.json", "sha256": "…", "bytes": 1234}, …]}
```

## Le serveur (`server/src/outremondeMonde.ts`)

- `GET /api/v1/outremonde/monde` : le manifeste (`{monde: null}` avant la première publication), relu prudemment
  (`cleanManifest` : 16 fichiers au plus, noms simples, `monde.json` obligatoire). Cache public de 60 s.
- `GET /api/v1/outremonde/monde/{revision}/{fichier}` : un fichier de la révision **courante** seulement (404 pour une
  autre révision ou un nom hors du manifeste ; un client ne nomme jamais une clé R2). Etag = SHA-256, immuable.
- Le « content stamp » de `/social/unread` et `/events/live` porte l'etag du manifeste (`worldStamp`, relu au plus toutes
  les 30 s) : un jeu voit une publication en moins d'une minute.

## Le jeu (`game/online/OutremondeWorld.*`, `GameServices::…OutremondeWorld`)

1. Au démarrage, la révision gardée dans `<utilisateur>/online/outremonde/` (`actif.json` + `r<n>/`) est jouée si elle
   est entière (chaque fichier à sa taille) et faite pour **ce** jeu (`jeu` = sa version, `simulation` = ses règles).
   Sinon : le monde installé.
2. En ligne, le manifeste est lu au démarrage, quand le stamp du serveur change et toutes les 30 minutes. Une révision
   plus récente, faite pour ce jeu, est téléchargée ; ses fichiers sont vérifiés hors du fil principal (taille, SHA-256,
   JSON), écrits, puis `actif.json` en dernier : une révision à moitié écrite n'est jamais prise. Les révisions plus
   anciennes sont effacées.
3. Elle est jouée au **moment sûr** suivant (aucune partie de l'Outremonde en cours, comme les entités en ligne) : le
   joueur revient au menu, une notification le dit, la visite suivante a le nouveau monde. Une partie commencée garde le
   monde avec lequel elle a commencé.
4. `outremonde::fileOf` sert les fichiers de `outremonde/` depuis la révision quand elle les a, sinon ceux de
   l'installation ; le catalogue des objets (prix) est relu (`Catalogue::recharger`) ; son `en.json` devient le
   dictionnaire anglais.

Hors ligne, sans compte, ou pour un autre jeu : le monde gardé ou installé, rien ne bloque. Les tests ne téléchargent
jamais (dossier utilisateur temporaire). Les identifiants des salles restent stables : les sauvegardes restent valides.
En coop, les joueurs doivent avoir la même révision.
