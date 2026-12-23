# Reprise : la Boule, troisième forme de Nova (`forme_boule.patch`)

- **Base exacte** : `be8aee5bcb43e85fe4102df1e32a4f593379c531` (branche `claude/cosmic-platformer-2d-15v4i5`, après la
  2.198.0). `git apply --check` passe sur cette base. Sur la tête c23c25e, un seul fichier refuse :
  `data/assets/asset_versions.json` (généré). Le plus simple : un arbre sur la base, `git apply`, commit, puis fusion
  de la tête ; ou, sur la tête, `git apply --exclude=data/assets/asset_versions.json --exclude=data/assets/code_refs.json`.
  Dans les deux cas, `python3 tools/assets/code_refs.py` régénère les deux fichiers (les quatre images de la Boule y
  sont notées « 2.198.0 » : à redater à la version qui les livre).

## Fait
- La forme (`game/outremonde/Formes.*`, `Player::stepRoll`, `stepRail`) : boule de 14 px, 300 px/s, élan 1,2 s, arrêt
  seule 2,5 s, frein 0,7 s, rebond sur les murs (70 %), un saut court, pas d'attaque. Pouvoirs et montures gardés.
- Deux objets réservés à l'Outremonde, absents des éditeurs (décision de la principale) : `om_gouttiere` (`style`
  `pente` ou `looping`, `flip`) et `om_battant` (s'ouvre à 240 px/s ou plus, dans les deux sens).
- Dessins par des scripts neufs (`nova_boule.py`, `outremonde_boule_art.py`), versions ×4 essayées avec `--scale 4 --out`.
- Les ajouts demandés par la principale : a) couronne des 99 vies posée sur la boule, droite, sans saut d'image
  (`CouronneEntity::posee`) ; b) pleine vitesse dans les quatre sens, balise et coffre pris en roulant, rail effacé à la
  mort, au téléport, au tuyau, au changement de forme ; la sauvegarde ne garde que la forme, jamais le rail ;
  c) le battant attend que la place soit libre (joueur, créature, bloc poussé), un compagnon n'est pas retenu ;
  e) gouttière pâle pour Nova, claire et parcourue de lumières pour la Boule.
- `docs/OUTREMONDE.md` à jour ; aucun texte nouveau (les textes de la Boule et leur anglais existaient déjà).

## Compilé et testé
- Jeu et tests compilés sans erreur, sur be8aee5 + tout le patch (seule la doc a changé après).
- Sur cet état : `boule:` **16/16 verts** (549 contrôles). C'est la **seule** série jouée sur l'état final.
- Avant la fusion de be8aee5 et avant les ajouts a) à e) : série large arrêtée par moi en cours de route, 584 verts,
  0 rouge, dont les tests « determinism » ; extract.py 22467/22467. **À rejouer sur l'état final** : « formes »,
  « determinism|fingerprint », « outremonde », « world fx », « i18n », extract.py --check, --i18n-audit.
- `check_links.py` : une erreur sur la base (pas de ce lot), déjà corrigée sur la tête.

## Simulation inchangée : PAS encore prouvée
- `kSimulationVersion` (35), coop (18), `kRankingGeneration` (9) et `tests/test_determinism.cpp` ne sont pas touchés, et
  aucune salle livrée ne donne la Boule ni ne contient ses objets.
- La comparaison demandée (une visite SANS forme, avec et sans le patch) a été **interrompue** : la trace avec le patch
  existait (28 800 pas), celle de la base n'a jamais été produite. Aucun ancien replay de l'Outremonde n'est dans le
  dépôt. Méthode : le test ci-dessous dans un dossier hors dépôt, `cmake -DCOSMIC_EXTRA_TESTS_DIR=<dossier>`, joué avec
  `COSMIC_TRACE=<fichier>` sur be8aee5 puis sur be8aee5 + patch, et `cmp` des deux fichiers.

## Le point « looping sin/cos »
Corrigé dans le patch : la ligne du looping se calculait avec `std::sin/cos`, qui varient d'une plateforme à l'autre ;
`GutterEntity::init` prend `dmath::sin/cos` (`engine/core/DetMath.h`). Les `std::sin/cos/atan2` restants de
`Formes.cpp` et `FormesEntities.cpp` ne servent qu'au dessin. Les 16 tests ont été joués après cette correction.

## Décisions et pièges
- Le moteur n'a **pas de pentes** : la gouttière est une ligne sans collision qui porte la Boule. Garder son rectangle
  libre de murs ; un battant demande ~115 px (8 cases) de plat depuis l'arrêt, de chaque côté.
- Sur le dessus d'un looping, une direction ne compte pas (sinon « droite » freinait la Boule et elle retombait).
- La gouttière confirme à chaque pas qu'elle porte la Boule (`holdRail`) : pas de pointeur vers un objet retiré.
- Captures 960×540 d'une salle d'essai : `COSMIC_BOULE_SHOTS=<dossier> cosmic_tests "boule: pictures"`.
- Un seul `cosmic_tests` à la fois ; ne pas filtrer sur « coop » ni « replay » (raids très longs).
- Aucun générateur du monde touché.

## Prochaine étape
Appliquer sur la base, fusionner la tête, compiler, jouer la comparaison sans forme et les séries à rejouer, puis
« prêt » à la principale (captures, note FR/EN). Non vérifié : une vraie partie à la manette, Windows, la suite entière.
Ensuite : la Géante.

## Le test de comparaison (jamais dans le dépôt)
```cpp
// Scratch (never committed): the hash of a scripted visit of the delivered Outremonde, step by step, without a form.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
using namespace cosmic;
TEST_CASE("zztrace: a visit without a form") {
    const char* out = std::getenv("COSMIC_TRACE");
    if (!out) return;
    FILE* f = std::fopen(out, "w");
    for (const char* name : {"outremonde.json", "antichambre.json"}) {
        auto j = FileUtil::loadJson(std::string(COSMIC_SOURCE_DIR) + "/data/outremonde/" + name);
        CHECK(j.has_value());
        std::string err;
        auto l = LevelData::fromJson(*j, &err);
        CHECK(l.has_value());
        LevelData visit = *l;
        outremonde::apply(visit, outremonde::Save{});
        ContentDatabase content;
        content.reload();
        ResourceManager res;
        AudioSystem audio;
        res.init(nullptr, &audio);
        GameWorld w(WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w.load(visit));
        w.setTraining(true);
        auto p = std::make_shared<outremonde::Partie>();
        w.outremonde = p;
        p->demarrer(w, 0);
        uint32_t r = 12345;
        InputFrame in;
        for (int i = 0; i < 14400; ++i) {
            if (i % 24 == 0) {
                r = r * 1664525u + 1013904223u;
                in = {};
                const int d = static_cast<int>((r >> 16) % 7u);
                in.moveX = static_cast<int8_t>(d < 4 ? 127 : d == 4 ? -127 : 0);
                if ((r >> 24) % 3u == 0) in.held |= 1u << static_cast<int>(Action::Jump), in.pressed |= 1u << static_cast<int>(Action::Jump);
                if ((r >> 27) % 4u == 0) in.held |= 1u << static_cast<int>(Action::Attack), in.pressed |= 1u << static_cast<int>(Action::Attack);
                if (i % 480 == 0) in.pressed |= 1u << InputFrame::kFormBit, in.held |= 1u << InputFrame::kFormBit;
            } else in.pressed = 0;
            stepWorld(w, in, 1.0f / 120.0f);
            std::fprintf(f, "%s %d %016llx\n", name, i, static_cast<unsigned long long>(simulationStateHash(w)));
        }
        std::printf("%s: fin en %.1f, %.1f\n", name, w.player().box.x, w.player().box.y);
    }
    std::fclose(f);
}
```
