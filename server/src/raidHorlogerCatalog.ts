// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): its catalog as the game has it (raidHorloger.json, written by
// tools/levelgen/raid_horloger.py: never edit it by hand) and the pure rules of a world's state, shared with the game
// (game/raid/RaidBranch, game/raid/Horloger). No D1 here, no import of the other raid modules (raidMap imports this one).
//
// A world is a branch of the Asterion format (zones, edges, objectives): its objectives are its ambushes (role « ambush »),
// its MISSIONS (role « mission », each with its weight in the repair: the weights of a world add up to 100) and its boss
// (role « gigaboss », in its arena). Its state is the set of its objectives accepted for the event (raid_branch_objectives,
// branch = the world's id), the same for every instance of every clan: a mission done counts once for everyone. Its repair
// is the weight of its missions done; its portal (lock « repair ») opens once every mission and every ambush is done.

import horlogerJson from "./raidHorloger.json";

export interface HorlogerZone {
    id: number;
    name: string;
    sub: string;
    x: number;
    y: number;
    inside: string;
    event: string;
    secret: boolean;
    boss: boolean;
    groups_required: number;
}
export interface HorlogerObjective {
    id: string;
    index: number;
    zone: number;
    label: string;
    optional: boolean;
    role: string;
    pair: string;
    mission?: string;
    weight?: number;
    /** A mission: the ambushes of its world it waits for (the gates between it and the well). */
    ambushes?: string[];
}
export interface WorldCatalog {
    id: string;
    revision: number;
    raid: string;
    branch: string;
    world: string;
    name: string;
    gigaboss: string;
    start_zone: number;
    generators_needed: number;
    lock_texts?: Record<string, { hint: string; message: string; objective: string }>;
    zones: HorlogerZone[];
    edges: { a: number; b: number; lock: string; secret: boolean }[];
    objectives: HorlogerObjective[];
}
export interface HorlogerWorld {
    part: string;
    id: string;
    dir: string;
    hour: number;
    name: string;
    law: string;
    calm: string;
    boss: string;
    boss_enemy: string;
    color: string;
    open: boolean;
    reason: string;
}
interface HorlogerFile {
    revision: number;
    raid: string;
    name: string;
    minutes: number;
    worlds: HorlogerWorld[];
    final: { id: string; dir?: string; open?: boolean; name: string; description: string; sealed: string };
    innomme: { name: string; description: string };
    catalogs: WorldCatalog[];
    /** The final route « La Montée vers l'atelier » and l'Innommé's workshop (tools/levelgen/raid_montee.py), apart from `catalogs`. */
    final_catalog?: WorldCatalog;
}

export const HORLOGER = horlogerJson as unknown as HorlogerFile;
/** The raid's id (an event's `raid`). */
export const HORLOGER_RAID = "horloger";
/** Every game of an instance plays the same rules: the relay's GO carries « <world revision>.<HORLOGER_REVISION> ». */
export const HORLOGER_REVISION = HORLOGER.revision;
/** The raid lasts two hours (the owner's decision): lost at its end if l'Innommé still stands. */
export const HORLOGER_MINUTES = HORLOGER.minutes;
/**
 * The raid is complete (2.134: its six guardians, its final route and l'Innommé): an administrator may publish one of its
 * world events (adminPublish). Until then it was reserved to the administrators' tests (an event never published, so no
 * player ever saw one); its guardians' sheets show to players only while a published event of it is scheduled or running.
 */
export const HORLOGER_PUBLIC = true;
/** The worlds that have a map (their catalogs), the others closed. */
export const WORLD_CATALOGS: WorldCatalog[] = HORLOGER.catalogs;
/**
 * The final route (« La Montée vers l'atelier », no ambush) and l'Innommé's arena: a branch of the same format, never one of
 * the six worlds (the guardians fallen are counted on WORLD_CATALOGS only). Undefined while its map does not exist.
 */
export const FINAL_CATALOG: WorldCatalog | undefined = HORLOGER.final?.open ? HORLOGER.final_catalog : undefined;
/** The shared health of a world's boss (ten-thousandths, as the Cœur d'Asterion's). */
export const BOSS_UNITS = 10000;

export const isHorlogerBranch = (id: string) => id.startsWith("horloger_");
export const worldCatalog = (id: string): WorldCatalog | undefined =>
    WORLD_CATALOGS.find((c) => c.id === id) ?? (FINAL_CATALOG && FINAL_CATALOG.id === id ? FINAL_CATALOG : undefined);
/** The final route's branch (« horloger_montee »): its boss is l'Innommé, fought by every group of the event. */
export const isFinal = (id: string): boolean => !!FINAL_CATALOG && FINAL_CATALOG.id === id;
export const worldOf = (part: string): HorlogerWorld | undefined => HORLOGER.worlds.find((w) => w.part === part);

const done = (mask: number, index: number) => index >= 0 && index < 32 && ((mask >>> index) & 1) === 1;

export function missionsOf(c: WorldCatalog): HorlogerObjective[] {
    return c.objectives.filter((o) => o.role === "mission");
}

/** The world's repair in `mask`: 0 to 100, the weights of its missions done. */
export function repairOf(c: WorldCatalog, mask: number): number {
    let total = 0;
    let sum = 0;
    for (const o of missionsOf(c)) {
        total += Math.max(0, o.weight ?? 0);
        if (done(mask, o.index)) sum += Math.max(0, o.weight ?? 0);
    }
    return total > 0 ? Math.min(100, Math.floor((sum * 100) / total)) : 0;
}

/** Every mission of the world done in `mask`. */
export function repairedIn(c: WorldCatalog, mask: number): boolean {
    const m = missionsOf(c);
    return m.length > 0 && m.every((o) => done(mask, o.index));
}

/** The lock « repair » (the portal of its well): every mission and every ambush of the world done (game: Branch::lockOpen). */
export function repairLockOpen(c: WorldCatalog, mask: number): boolean {
    return repairedIn(c, mask) && c.objectives.filter((o) => o.role === "ambush").every((o) => done(mask, o.index));
}

/** The objective of the world's boss (role « gigaboss »). */
export function bossObjective(c: WorldCatalog): HorlogerObjective | undefined {
    return c.objectives.find((o) => o.role === "gigaboss");
}

/** « endormi » until the world is repaired (its portal open), « eveille » then, « tombe » once its fall is accepted. */
export function bossState(c: WorldCatalog, mask: number): "endormi" | "eveille" | "tombe" {
    const b = bossObjective(c);
    if (b && done(mask, b.index)) return "tombe";
    return repairLockOpen(c, mask) ? "eveille" : "endormi";
}
