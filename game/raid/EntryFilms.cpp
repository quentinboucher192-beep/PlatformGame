#include "game/raid/EntryFilms.h"

#include <cmath>

#include "game/gameplay/InputFrame.h"

namespace cosmic::raid {

const std::vector<EntryFilm>& entryFilms() {
    // The lengths are the films' (tools/levelgen/entry_films.py writes them; tests/test_entry_films.cpp checks both).
    static const std::vector<EntryFilm> films = {
        {"skullmaw", "entree_skullmaw", "asterion", "asterion_crane", 10.0f, 0},
        {"dreadfang", "entree_dreadfang", "asterion", "asterion_bras_gauche", 10.0f, 1},
        {"pyroclast", "entree_pyroclast", "asterion", "asterion_bras_droit", 10.0f, 2},
        {"heartbreaker", "entree_heartbreaker", "asterion", "asterion_torse", 10.0f, 3},
        {"voidworm", "entree_voidworm", "asterion", "asterion_abdomen", 10.0f, 4},
        {"graviton", "entree_graviton", "asterion", "asterion_jambe_gauche", 10.0f, 5},
        {"titanus", "entree_titanus", "asterion", "asterion_jambe_droite", 10.0f, 6},
        {"asterion_coeur", "entree_asterion_coeur", "asterion", "asterion_coeur", 12.0f, 7},
        {"jardinier", "entree_jardinier", "horloger", "horloger_serre", 10.0f, 8},
        {"colosse_givre", "entree_colosse_givre", "horloger", "horloger_glacier", 10.0f, 9},
        {"forgeron_fourneau", "entree_forgeron_fourneau", "horloger", "horloger_forge", 10.0f, 10},
        {"pelerin", "entree_pelerin", "horloger", "horloger_ruines", 10.0f, 11},
        {"bibliothecaire", "entree_bibliothecaire", "horloger", "horloger_archives", 10.0f, 12},
        {"sentinelle_cadran", "entree_sentinelle_cadran", "horloger", "horloger_cadran", 10.0f, 13},
        {"innomme", "entree_innomme", "horloger", "horloger_montee", 12.0f, 14},
    };
    return films;
}

const EntryFilm* entryFilmOf(const std::string& boss) {
    for (const EntryFilm& f : entryFilms())
        if (boss == f.boss) return &f;
    return nullptr;
}

const EntryFilm* entryFilmById(const std::string& film) {
    for (const EntryFilm& f : entryFilms())
        if (film == f.film) return &f;
    return nullptr;
}

uint32_t entryHoldTicks(const EntryFilm& f) {
    return static_cast<uint32_t>(std::lround((kEntryLead + f.seconds + kEntryFade) * static_cast<float>(kSimHz)));
}

}  // namespace cosmic::raid
