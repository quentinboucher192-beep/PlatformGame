#pragma once

// Titan 20 / Horloger 4 (docs/RAIDS.md §50, docs/HORLOGER.md §25): the entry film of each gigaboss of the raids. When the
// group first reaches the arena of a gigaboss in an instance (a player arriving by a passage, the gigaboss not fallen),
// its zone is HELD for a fixed number of steps, the same on every computer of the instance (RaidRun): the gigaboss stays
// dormant, the players frozen where they arrived, and every computer shows the same short film (data/raids/entree_*.json,
// tools/levelgen/entry_films.py), which nobody can skip; then the fight starts as before (its title, its music).
//
// The hold is the transition from the vestiaire (kEntryLead: its closing then its opening), the film, and its fade
// (kEntryFade). The server knows the same number of steps per catalog (server/src/raidEntryFilms.json): no report of the
// fight before it is over.
//
// Display only, keyed on the same gigaboss: the transition of each arena, its doors, its title (game/gameplay/ArenaStyles.h).

#include <cstdint>
#include <string>
#include <vector>

namespace cosmic::raid {

struct EntryFilm {
    const char* boss;   // the gigaboss's enemy id (data/enemies/<boss>.json, the level object's « enemy »)
    const char* film;   // its film (data/raids/<film>.json, a « film » story)
    const char* raid;   // « asterion » or « horloger »
    const char* catalog;  // the server's catalog of its branch (« asterion_crane », « horloger_serre »)
    float seconds;      // the film's length (its shots and title card)
    int bit;            // its bit in Progression::entryFilms (seen: unlocked in the Films)
};

/// The transition before the film (0.4 s closing on the vestiaire, 0.7 s opening on the arena) and the film's fade.
constexpr float kEntryClose = 0.4f;
constexpr float kEntryOpen = 0.7f;
constexpr float kEntryLead = kEntryClose + kEntryOpen;
constexpr float kEntryFade = 0.9f;

/// The fifteen films, in the order of the Films (Asterion's eight, then the Horloger's seven).
const std::vector<EntryFilm>& entryFilms();
/// The film of a gigaboss (null: none).
const EntryFilm* entryFilmOf(const std::string& boss);
const EntryFilm* entryFilmById(const std::string& film);
/// The steps its zone is held: the transition, the film, its fade (whole steps at 120 Hz).
uint32_t entryHoldTicks(const EntryFilm& f);

}  // namespace cosmic::raid
