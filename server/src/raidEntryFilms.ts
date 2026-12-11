// Titan 20 / Horloger 4 (docs/RAIDS.md §50, docs/HORLOGER.md §25): the entry films of the raids' gigaboss. At the group's
// first arrival in the arena of a gigaboss (a player of the instance coming in by a passage, its gigaboss not fallen), the
// game holds that zone for a fixed number of steps (game/raid/EntryFilms.h: the transition, the film, its fade): its gigaboss
// stays dormant, nothing of its fight can happen before. raidEntryFilms.json (written by tools/levelgen/entry_films.py,
// the same numbers as the game) gives those steps per catalog; a report of the fight (« boss », « heart », « world_boss »)
// whose step comes before the end of the hold is refused.
//
// The arrival is the first « zones » report of the instance (any of its players: never one player's word alone) naming the
// gigaboss's zone among its seats. An instance that began in the arena itself (a zone taken back after a wipe: its
// `start_zone`) plays no film. Without any such report (an older test, a lost request), nothing is refused here: every
// report still needs the majority of the instance's players, which the hold binds as well.

import filmsJson from "./raidEntryFilms.json";

export interface EntryFilm {
    boss: string;
    film: string;
    raid: string;
    catalog: string;
    seconds: number;
    bit: number;
    hold_ticks: number;
}

const FILE = filmsJson as unknown as { lead: number; fade: number; sim_hz: number; films: EntryFilm[] };
export const ENTRY_FILMS: readonly EntryFilm[] = FILE.films;
/** Steps of tolerance between the arrival's step and the hold's first one (the order of a step's work). */
export const ENTRY_SLACK_TICKS = 2;

/** The entry film of a catalog's gigaboss (« asterion_crane », « horloger_serre »…), undefined: none. */
export const entryFilmOf = (catalog: string): EntryFilm | undefined => ENTRY_FILMS.find((f) => f.catalog === catalog);

/** The steps a hold lasts, as the game counts them: (transition + film + fade) at 120 Hz, rounded. */
export const holdTicksOf = (f: EntryFilm): number => Math.round((FILE.lead + f.seconds + FILE.fade) * FILE.sim_hz);

/** The first step this instance's « zones » reports put a seat in `bossZone` (values « zone:tick:hash:seats »). */
export function arrivalTick(values: readonly string[], bossZone: number): number | undefined {
    let first: number | undefined;
    for (const v of values) {
        const parts = v.split(":");
        if (parts.length < 4) continue;
        const tick = Number(parts[1]);
        const seats = parts[3]!.split(",").map(Number);
        if (!Number.isInteger(tick) || !seats.includes(bossZone)) continue;
        if (first === undefined || tick < first) first = tick;
    }
    return first;
}

/** Why a report of the fight at `tick` comes too early ("" when it does not). */
export function entryHoldProblem(film: EntryFilm | undefined, startZone: number | null | undefined, bossZone: number, arrival: number | undefined, tick: number): string {
    if (!film || !bossZone || startZone === bossZone || arrival === undefined) return "";
    return tick + ENTRY_SLACK_TICKS < arrival + film.hold_ticks ? "combat avant la fin du film d'entrée de l'arène" : "";
}
