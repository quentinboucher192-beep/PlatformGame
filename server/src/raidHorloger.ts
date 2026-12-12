// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): the server's side. Its catalog and the pure rules of a world's state are in
// raidHorlogerCatalog.ts (shared with the game); here, what reads and writes D1.
//
// * The Dôme — GET /raids/events/{id}/horloger: the six worlds in the order of the hours, each with its state of repair (the
//   weight of its missions accepted for the event, for every instance of every clan: one state per world), its missions and
//   who did them (« [TAG]·2 »), its boss (asleep, awake once the world is repaired, fallen: its shared health), the groups
//   in it, mine; the final route (sealed until the six bosses fell) and l'Innommé (« scelle », « ouvert », « repousse », its
//   shared health), the order the worlds were repaired (horloger_world_repairs: l'Innommé's phases, one per world).
// * Entering a world — POST /raids/events/{id}/horloger/worlds/{part}/join: the instance of my group in that world (made
//   once: the unique group/world of an instance), my place there, the relay made (its level « raid:<world> », its hash
//   « <world revision>.<HORLOGER_REVISION>.d<difficulty> »). A closed world: 409 WORLD_CLOSED with its reason. The final
//   route (part « horloger_montee »): 409 HORLOGER_FINAL_SEALED until the six guardians fell (counted here, never taken from
//   the client); then its instance, the answer's `instance.order` the worlds in the order they were repaired (their index in
//   the order of the hours: l'Innommé's phases, the same on every computer). The player is always the session's (never an id
//   from the request), their group (the clan's players in play by groups of 8 in the order of registration, the raid leader
//   first: groupOf).
// * Missions — a report « mission » (raidZones.report: the consensus of the instance, as an objective, its key « o:<id> »,
//   its value with the seats that took part) counts the mission once for the event (raid_branch_objectives); then its
//   players (horloger_mission_players: who did which mission, the seats mapped to the players who held them), and the
//   world repaired told once (horloger_world_repairs: journaled, the registered players told).
// * A world's boss — a report « world_boss » {damage} (ten-thousandths of its health this instance took): its largest part
//   kept per instance (horloger_boss_damage, MAX), its shared health 10000 − their sum; at 10000 its fall is written once
//   (horloger_boss_falls, and its objective in the world's state: every relay gives it). The relay of an instance in a
//   world's arena gives its games the part of the OTHER instances (raid::HeartShared, as the Cœur d'Asterion). L'Innommé, in
//   the final route's workshop, is one more « world_boss » (its part kept the same way, pushed back once for all: its
//   objective then ends the raid in victory, raidMap.outcomeOf), reported only once the six guardians fell.
//
// Published by an administrator since the raid is complete (HORLOGER_PUBLIC, 2.135); before, reserved to the
// administrators' tests: the routes answered only for an event published by the tests (vitest).

import { requireAuth } from "./auth";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { enter, doneOf, maskOfIds, putIn, INSTANCE_SIZE, type Catalog } from "./raidMap";
import { spectatorAnswer, spectatorOf } from "./raidWipe";
import { rosterSplit, raidState, MAX_IN_PLAY } from "./raids";
import { requireEntry, journal, insertNotifications } from "./raidWorld";
import { packHeart } from "./raidHeart";
import { RULES, rateLimit } from "./ratelimit";
import { Validator } from "./validate";
import {
    BOSS_UNITS,
    HORLOGER,
    HORLOGER_RAID,
    WORLD_CATALOGS,
    FINAL_CATALOG,
    bossObjective,
    bossState,
    isFinal,
    isHorlogerBranch,
    missionsOf,
    repairOf,
    repairedIn,
    worldCatalog,
    worldOf,
    type WorldCatalog,
} from "./raidHorlogerCatalog";

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

interface EventRow {
    id: string;
    kind: string;
    raid: string;
    format: string;
    difficulty?: number | null;
    clan_id: string | null;
    starts_at: string;
    lock_at: string;
    ends_at: string;
    registration_open: number;
    capacity: number;
    published_at: string | null;
    cancelled_at: string | null;
}
interface InstanceRow {
    id: string;
    event_id: string;
    clan_id: string;
    group_no: number;
    branch: string;
    zone: number;
    players: number;
    wiped_zone?: number | null;
    start_zone?: number | null;
    relieves?: string | null;
    prelude?: number | null;
    created_at?: string;
}

async function eventOf(db: D1Database, id: string): Promise<EventRow> {
    if (!ID_RE.test(id)) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    const e = await db.prepare("SELECT * FROM raid_events WHERE id = ?1").bind(id).first<EventRow>();
    if (!e || !e.published_at) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    if (e.raid !== HORLOGER_RAID) throw Errors.conflict("NOT_HORLOGER", "Cet événement n'est pas un raid de l'Horloger.");
    return e;
}

async function registrationOf(db: D1Database, eventId: string, playerId: string) {
    return await db
        .prepare("SELECT r.clan_id, c.tag FROM raid_registrations r JOIN clans c ON c.id = r.clan_id WHERE r.event_id = ?1 AND r.player_id = ?2")
        .bind(eventId, playerId)
        .first<{ clan_id: string; tag: string }>();
}

/** The state of each world of an event (its objectives accepted, bits of its catalog). */
export function worldMasks(done: Map<string, Set<string>>): Map<string, number> {
    const out = new Map<string, number>();
    for (const c of WORLD_CATALOGS) out.set(c.id, maskOfIds(c as unknown as Catalog, done.get(c.id) ?? []));
    return out;
}

/** The shared health a world's boss has lost (ten-thousandths: the sum of the instances' largest parts, capped). */
export async function bossTakenOf(db: D1Database, eventId: string, world: string): Promise<{ total: number; rows: { instance_id: string; damage: number }[] }> {
    const rows = (
        await db.prepare("SELECT instance_id, damage FROM horloger_boss_damage WHERE event_id = ?1 AND world = ?2").bind(eventId, world).all<{ instance_id: string; damage: number }>()
    ).results;
    return { total: Math.min(BOSS_UNITS, rows.reduce((n, r) => n + r.damage, 0)), rows };
}

/**
 * Horloger 6 (docs/HORLOGER.md §22): the key of an instance's part of a shared health — a relief instance replays the wiped
 * instance's game and goes on from it (its part counts what the wiped group took before), so the wiped instance and its
 * reliefs keep ONE part: the first instance of the chain (followed through the reliefs that imported it, `prelude` > 0).
 */
export async function damageKeyOf(db: D1Database, instanceId: string): Promise<string> {
    let id = instanceId;
    for (let k = 0; k < 16; ++k) {
        const r = await db.prepare("SELECT relieves, prelude FROM raid_instances WHERE id = ?1").bind(id).first<{ relieves: string | null; prelude: number | null }>();
        if (!r?.relieves || !(r.prelude && r.prelude > 0)) return id;
        id = r.relieves;
    }
    return id;
}

/**
 * Horloger 6 (docs/HORLOGER.md §22): an instance's group FINISHED its world — its guardian fallen, the final route not open
 * yet: its players spectate (as Asterion's groups whose Gigaboss fell) until a call for help or the final route.
 */
export function worldFinished(branch: string, masks: Map<string, number>): boolean {
    const c = worldCatalog(branch);
    if (!c || isFinal(c.id) || finalOpenIn(masks)) return false;
    return bossState(c, masks.get(c.id) ?? 0) === "tombe";
}

/**
 * Horloger 7 (docs/HORLOGER.md §22): the first world, in the order of the hours (the catalogue's), that NO group of the
 * event has started yet — no instance there, of any clan — and whose guardian stands; null when every world is taken
 * (started, being played or finished) or the final route is open. A group that finished its world goes there before it
 * spectates (sendToFreeWorld).
 */
export async function freeWorldOf(db: D1Database, eventId: string, masks: Map<string, number>): Promise<WorldCatalog | null> {
    if (finalOpenIn(masks)) return null;
    const started = new Set(
        (await db.prepare("SELECT DISTINCT branch FROM raid_instances WHERE event_id = ?1").bind(eventId).all<{ branch: string }>()).results.map((r) => r.branch),
    );
    for (const w of HORLOGER.worlds) {
        const c = worldCatalog(w.id);
        if (!c || !w.open || started.has(c.id) || bossState(c, masks.get(c.id) ?? 0) === "tombe") continue;
        return c;
    }
    return null;
}

/**
 * Horloger 7 (docs/HORLOGER.md §22): group `from` (its newest instance, in a world whose guardian fell) goes whole to a
 * world no group has started yet (freeWorldOf: the first in the order of the hours), in a fresh instance of its own made
 * there (never where any group already is: two groups finishing at once take two worlds), its placements following it
 * (journaled « monde_libre »: `by` the player who asked, null the server); its players' games join it at their next look.
 * The group's instance now (this one, or the one a concurrent call already gave it), or null when every world is taken:
 * then the group spectates (and relieves the wiped groups of its clan, raidWipe.ts answerCalls).
 */
export async function sendToFreeWorld(db: D1Database, eventId: string, from: InstanceRow, by: string | null, now: string): Promise<InstanceRow | null> {
    if (!isHorlogerBranch(from.branch) || isFinal(from.branch) || from.wiped_zone != null) return null;
    for (let k = 0; k < HORLOGER.worlds.length; ++k) {
        const masks = worldMasks(await doneOf(db, eventId));
        if (!worldFinished(from.branch, masks)) return null;
        const c = await freeWorldOf(db, eventId, masks);
        if (!c) return null;
        // Made only while that world has no instance at all and the group has no newer one (once per finished instance).
        await db
            .prepare(
                `INSERT OR IGNORE INTO raid_instances (id, event_id, clan_id, group_no, branch, zone, players, created_at, updated_at)
                 SELECT ?1, ?2, ?3, ?4, ?5, ?6, 0, ?7, ?7
                 WHERE NOT EXISTS (SELECT 1 FROM raid_instances WHERE event_id = ?2 AND branch = ?5)
                   AND NOT EXISTS (SELECT 1 FROM raid_instances WHERE event_id = ?2 AND clan_id = ?3 AND group_no = ?4 AND id != ?8 AND created_at >= ?9)`,
            )
            .bind(crypto.randomUUID(), eventId, from.clan_id, from.group_no, c.id, c.start_zone, now, from.id, from.created_at ?? now)
            .run();
        const rows = (
            await db
                .prepare("SELECT * FROM raid_instances WHERE event_id = ?1 AND clan_id = ?2 AND group_no = ?3 ORDER BY created_at, id LIMIT 50")
                .bind(eventId, from.clan_id, from.group_no)
                .all<InstanceRow>()
        ).results;
        const cur = rows[rows.length - 1];
        if (cur && cur.id !== from.id) {
            if (cur.branch === c.id)
                // The whole group goes: its placements follow it there (journaled), each player's game moves at its next look.
                await db.batch([
                    db
                        .prepare(
                            `INSERT INTO raid_placement_log (event_id, player_id, from_instance, to_instance, by_player, reason, created_at)
                             SELECT ?1, player_id, ?2, ?3, ?4, 'monde_libre', ?5 FROM raid_placements WHERE event_id = ?1 AND instance_id = ?2`,
                        )
                        .bind(eventId, from.id, cur.id, by, now),
                    db
                        .prepare("UPDATE raid_placements SET instance_id = ?3, branch = ?4, updated_at = ?5 WHERE event_id = ?1 AND instance_id = ?2")
                        .bind(eventId, from.id, cur.id, cur.branch, now),
                ]);
            return cur.wiped_zone == null ? cur : null;
        }
        // That world taken by another group meanwhile: the next one.
    }
    return null;
}

/**
 * Horloger 7: whether group `group`'s newest instance was given by the server — a relief, or a world no group had started
 * (the group had finished a world before it): its players join it whatever world they ask.
 */
export function sentByServer(rows: InstanceRow[], newest: InstanceRow, masks: Map<string, number>): boolean {
    if (newest.relieves) return true;
    return rows.some((r) => r.id !== newest.id && r.group_no === newest.group_no && isHorlogerBranch(r.branch) && !isFinal(r.branch) && worldFinished(r.branch, masks));
}

/** RAID_STATE's u32 for an instance in a world's arena: the part of the OTHER instances, its phase (5: fallen). */
export async function worldBossPackFor(db: D1Database, eventId: string, world: string, instanceId: string): Promise<number> {
    const c = worldCatalog(world);
    if (!c) return 0;
    const taken = await bossTakenOf(db, eventId, world);
    const key = await damageKeyOf(db, instanceId); // Horloger 6: a relief's part is its chain's
    const own = taken.rows.find((r) => r.instance_id === key)?.damage ?? 0;
    const fallen = !!(await db.prepare("SELECT 1 AS x FROM horloger_boss_falls WHERE event_id = ?1 AND world = ?2").bind(eventId, world).first());
    const phase = fallen ? 5 : taken.total >= 7500 ? 4 : taken.total >= 5000 ? 3 : taken.total >= 2500 ? 2 : 1;
    return packHeart(Math.max(0, taken.total - own), phase, 0);
}

/** Who did each mission (« [TAG]·2 »: the group whose instance was accepted first), by mission id, for the event. */
async function missionsBy(db: D1Database, eventId: string): Promise<Map<string, string>> {
    const rows = (
        await db
            .prepare(
                `SELECT o.branch, o.objective_id, i.group_no, c.tag FROM raid_branch_objectives o
                 LEFT JOIN raid_instances i ON i.id = o.instance_id LEFT JOIN clans c ON c.id = i.clan_id
                 WHERE o.event_id = ?1 AND o.branch LIKE 'horloger_%'`,
            )
            .bind(eventId)
            .all<{ branch: string; objective_id: string; group_no: number | null; tag: string | null }>()
    ).results;
    return new Map(rows.map((r) => [`${r.branch}:${r.objective_id}`, r.tag ? `[${r.tag}]·${r.group_no}` : ""]));
}

/** The guardians fallen (the six worlds only, never the final route): at six, the final route opens. */
export function fallenCount(masks: Map<string, number>): number {
    let n = 0;
    for (const c of WORLD_CATALOGS) if (bossState(c, masks.get(c.id) ?? 0) === "tombe") ++n;
    return n;
}

/** The final route open: its map exists and the six guardians fell (the six worlds of the dial, each with its catalog). */
export function finalOpenIn(masks: Map<string, number>): boolean {
    return !!FINAL_CATALOG && WORLD_CATALOGS.length >= HORLOGER.worlds.length && fallenCount(masks) >= HORLOGER.worlds.length;
}

/** L'Innommé: « scelle » until the final route opens, « ouvert » then, « repousse » once its fall is written (once for all). */
export function innommeState(masks: Map<string, number>, finalMask: number): "scelle" | "ouvert" | "repousse" {
    const b = FINAL_CATALOG ? bossObjective(FINAL_CATALOG) : undefined;
    if (b && ((finalMask >>> b.index) & 1) === 1) return "repousse";
    return finalOpenIn(masks) ? "ouvert" : "scelle";
}

/** The worlds in the order they were repaired (their index in the order of the hours), the first repair first. */
export async function repairOrderOf(db: D1Database, eventId: string): Promise<number[]> {
    const rows = (
        await db.prepare("SELECT world FROM horloger_world_repairs WHERE event_id = ?1 ORDER BY repaired_at, world").bind(eventId).all<{ world: string }>()
    ).results;
    const out: number[] = [];
    for (const r of rows) {
        const k = HORLOGER.worlds.findIndex((w) => w.id === r.world);
        if (k >= 0 && !out.includes(k)) out.push(k);
    }
    return out;
}

/** GET /raids/events/{eventId}/horloger: the Dôme (see the header). A registered player, or a member of a clan taking part. */
export async function domeView(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const db = ctx.env.DB;
    const now = nowIso();
    const e = await eventOf(db, ctx.params.eventId ?? "");
    const reg = await registrationOf(db, e.id, me);
    if (!reg) {
        const member = await db
            .prepare("SELECT 1 AS x FROM raid_clan_entries x JOIN clan_members m ON m.clan_id = x.clan_id WHERE x.event_id = ?1 AND m.player_id = ?2")
            .bind(e.id, me)
            .first();
        if (!member) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    }
    const done = await doneOf(db, e.id);
    const masks = worldMasks(done);
    const by = await missionsBy(db, e.id);
    const placed = reg
        ? await db
              .prepare("SELECT p.instance_id, i.branch, i.group_no FROM raid_placements p JOIN raid_instances i ON i.id = p.instance_id WHERE p.event_id = ?1 AND p.player_id = ?2")
              .bind(e.id, me)
              .first<{ instance_id: string; branch: string; group_no: number }>()
        : null;
    const counts = (
        await db
            .prepare("SELECT branch, COUNT(*) AS n FROM raid_instances WHERE event_id = ?1 AND players > 0 AND wiped_zone IS NULL GROUP BY branch")
            .bind(e.id)
            .all<{ branch: string; n: number }>()
    ).results;
    const worlds = [];
    for (const w of HORLOGER.worlds) {
        const c = worldCatalog(w.id);
        const mask = masks.get(w.id) ?? 0;
        if (!c) {
            worlds.push({ part: w.part, name: w.name, hour: w.hour, open: false, reason: w.reason, repair: 0, missions: [], boss: { name: w.boss, state: "endormi", health: BOSS_UNITS }, groups: 0, mine: false });
            continue;
        }
        const taken = await bossTakenOf(db, e.id, c.id);
        const state = bossState(c, mask);
        worlds.push({
            part: w.part,
            name: w.name,
            hour: w.hour,
            open: true,
            reason: "",
            repair: repairOf(c, mask),
            missions: missionsOf(c).map((o) => ({
                id: o.id,
                label: o.label,
                kind: o.mission ?? "",
                weight: o.weight ?? 0,
                done: ((mask >>> o.index) & 1) === 1,
                by: by.get(`${c.id}:${o.id}`) ?? "",
            })),
            boss: { name: w.boss, state, health: state === "tombe" ? 0 : BOSS_UNITS - taken.total },
            groups: counts.find((x) => x.branch === c.id)?.n ?? 0,
            mine: !!placed && placed.branch === c.id,
        });
    }
    const fallen = fallenCount(masks);
    const finalMask = FINAL_CATALOG ? maskOfIds(FINAL_CATALOG as unknown as Catalog, done.get(FINAL_CATALOG.id) ?? []) : 0;
    const innomme = innommeState(masks, finalMask);
    const innommeTaken = FINAL_CATALOG && innomme === "ouvert" ? (await bossTakenOf(db, e.id, FINAL_CATALOG.id)).total : 0;
    const order = await repairOrderOf(db, e.id);
    return json(ctx, {
        server_time: now,
        event: { id: e.id, state: raidState(e, now), raid: e.raid, ends_at: e.ends_at },
        revision: HORLOGER.revision,
        minutes: HORLOGER.minutes,
        worlds,
        final: {
            id: HORLOGER.final.id,
            name: HORLOGER.final.name,
            open: finalOpenIn(masks),
            fallen,
            total: HORLOGER.worlds.length,
            sealed: HORLOGER.final.sealed,
            groups: counts.find((x) => x.branch === HORLOGER.final.id)?.n ?? 0,
            mine: !!placed && placed.branch === HORLOGER.final.id,
        },
        innomme: { name: HORLOGER.innomme.name, open: innomme === "ouvert", state: innomme, health: innomme === "repousse" ? 0 : BOSS_UNITS - innommeTaken },
        // L'Innommé's phases: one per world, in the order they were repaired (their parts).
        order: order.map((k) => HORLOGER.worlds[k]!.part),
        my: { registered: !!reg, clan_tag: reg?.tag ?? null, group: placed?.group_no ?? 0, instance_id: placed?.instance_id ?? null, world: placed?.branch ?? null },
    });
}

/**
 * The group of a registered player (its number, 1 to 7): the clan's players in play in the order of registration, the raid
 * leader first (as raids.ts groupsOf), by groups of 8 FULL (an instance's size): a clan of 8 plays together, not in seven
 * groups of one as the seven branches of Asterion need.
 */
async function groupOf(db: D1Database, eventId: string, clanId: string, me: string): Promise<number> {
    const [entry, roster] = await db.batch([
        db.prepare("SELECT leader_id FROM raid_clan_entries WHERE event_id = ?1 AND clan_id = ?2").bind(eventId, clanId),
        db
            .prepare("SELECT p.id FROM raid_registrations r JOIN players p ON p.id = r.player_id WHERE r.event_id = ?1 AND r.clan_id = ?2 ORDER BY r.created_at, p.username LIMIT 200")
            .bind(eventId, clanId),
    ]);
    const leader = (entry!.results[0] as { leader_id: string | null } | undefined)?.leader_id ?? null;
    const list = roster!.results as { id: string }[];
    const rank = list.findIndex((p) => p.id === me);
    if (rank < 0) throw Errors.forbidden("RAID_NOT_REGISTERED", "Inscrivez-vous au raid pour y combattre.");
    if (rank >= MAX_IN_PLAY)
        throw new ApiError(403, "RAID_WAITLIST", `Vous êtes sur la liste d'attente de votre clan (rang ${rank - MAX_IN_PLAY + 1}).`, { rank: rank - MAX_IN_PLAY + 1 });
    const ordered = rosterSplit(list).inPlay;
    const li = leader ? ordered.findIndex((p) => p.id === leader) : -1;
    if (li > 0) ordered.unshift(...ordered.splice(li, 1));
    return Math.floor(Math.max(0, ordered.findIndex((p) => p.id === me)) / INSTANCE_SIZE) + 1;
}

/** POST /raids/events/{eventId}/horloger/worlds/{part}/join: my group's instance in that world (see the header). */
export async function joinWorld(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const db = ctx.env.DB;
    await rateLimit(ctx, RULES.raidWrite, "player:" + me);
    const e = await eventOf(db, ctx.params.eventId ?? "");
    const now = nowIso();
    if (raidState(e, now) !== "en_cours") throw Errors.conflict("RAID_NOT_RUNNING", "Le raid n'est pas en cours : les combats se jouent pendant l'événement.");
    new Validator(await readJsonObject(ctx), []).done();
    const reg = await registrationOf(db, e.id, me);
    if (!reg) throw Errors.forbidden("RAID_NOT_REGISTERED", "Inscrivez-vous au raid pour y combattre.");
    await requireEntry(db, e, me);
    const part = ctx.params.part ?? "";
    // Horloger 6 (docs/HORLOGER.md §22), the same rules as Asterion's groups: a player whose group was wiped only watches for
    // the rest of the raid; a group the server sent somewhere (to relieve a wiped one; Horloger 7: to a world no group had
    // started) plays that instance, whatever world is asked. Horloger 7: a group whose world's guardian fell goes first to a
    // world no group of the event has started yet (the first in the order of the hours); it spectates only once every world
    // is taken (the final route open: it climbs it).
    const spect = await spectatorOf(db, e.id, me);
    if (spect) return spectatorAnswer(ctx, e, spect, me);
    {
        const done = await doneOf(db, e.id);
        const masks = worldMasks(done);
        if (!(part === HORLOGER.final.id && finalOpenIn(masks))) {
            const group = await groupOf(db, e.id, reg.clan_id, me);
            const rows = (
                await db
                    .prepare("SELECT * FROM raid_instances WHERE event_id = ?1 AND clan_id = ?2 AND group_no = ?3 ORDER BY created_at, id LIMIT 50")
                    .bind(e.id, reg.clan_id, group)
                    .all<InstanceRow>()
            ).results;
            const newest = rows[rows.length - 1];
            if (newest && newest.wiped_zone != null && !isFinal(newest.branch)) return enter(ctx, e as never, newest as never, me, true);
            if (newest && !isFinal(newest.branch)) {
                if (worldFinished(newest.branch, masks)) {
                    const sent = await sendToFreeWorld(db, e.id, newest, me, now);
                    if (!sent) return enter(ctx, e as never, newest as never, me, true, true);
                    if (!(await putIn(db, e.id, reg.clan_id, me, sent as never, null, "choix")))
                        throw Errors.conflict("INSTANCE_FULL", "Votre groupe a déjà 8 joueurs dans ce monde.");
                    return enter(ctx, e as never, sent as never, me);
                }
                if (sentByServer(rows, newest, masks) && newest.branch !== part && (await putIn(db, e.id, reg.clan_id, me, newest as never, null, "choix")))
                    return enter(ctx, e as never, newest as never, me);
            }
        }
    }
    let c: WorldCatalog | undefined;
    let extra: Record<string, unknown> = {};
    if (part === HORLOGER.final.id) {
        // The final route: open once the six guardians fell (counted here from the event's state, never from the client).
        const done = await doneOf(db, e.id);
        const masks = worldMasks(done);
        const fallen = fallenCount(masks);
        if (!finalOpenIn(masks))
            throw Errors.conflict("HORLOGER_FINAL_SEALED", `${HORLOGER.final.name} s'ouvre quand les six gardiens sont tombés (${fallen} / ${HORLOGER.worlds.length}).`, {
                fallen,
            });
        const finalMask = maskOfIds(FINAL_CATALOG as unknown as Catalog, done.get(FINAL_CATALOG!.id) ?? []);
        if (innommeState(masks, finalMask) === "repousse") throw Errors.conflict("HORLOGER_INNOMME_PUSHED", "L'Innommé est déjà repoussé derrière la montre.");
        c = FINAL_CATALOG!;
        // L'Innommé's phases, the same on every computer of the instance: the worlds in the order they were repaired.
        extra = { order: await repairOrderOf(db, e.id) };
    } else {
        const w = worldOf(part);
        if (!w) throw Errors.notFound("WORLD_NOT_FOUND", "Ce monde de l'Horloger n'existe pas.");
        c = worldCatalog(w.id);
        if (!c || !w.open) throw Errors.conflict("WORLD_CLOSED", `${w.name} est fermé : ${w.reason}`, { reason: w.reason });
    }
    const group = await groupOf(db, e.id, reg.clan_id, me);
    await db
        .prepare(
            `INSERT OR IGNORE INTO raid_instances (id, event_id, clan_id, group_no, branch, zone, players, created_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, 0, ?7, ?7)`,
        )
        .bind(crypto.randomUUID(), e.id, reg.clan_id, group, c.id, c.start_zone, now)
        .run();
    const inst = await db
        .prepare("SELECT * FROM raid_instances WHERE event_id = ?1 AND clan_id = ?2 AND group_no = ?3 AND branch = ?4")
        .bind(e.id, reg.clan_id, group, c.id)
        .first<InstanceRow>();
    if (!inst) throw Errors.conflict("INSTANCE_BUSY", "Beaucoup de joueurs arrivent en même temps : réessayez.");
    if (inst.wiped_zone != null) throw Errors.conflict("INSTANCE_WIPED", "Votre groupe a été éliminé dans ce monde : il ne peut plus que regarder.");
    if (!(await putIn(db, e.id, reg.clan_id, me, inst as never, null, "choix")))
        throw Errors.conflict("INSTANCE_FULL", "Votre groupe a déjà 8 joueurs dans ce monde.");
    return enter(ctx, e as never, inst as never, me, false, false, extra);
}

/**
 * Plausibility of a report « world_boss »: the world's arena, the world repaired (the final route: the six guardians fallen,
 * `finalOpen`), a pace a group can keep. "" when plausible.
 */
export function bossReportProblem(c: WorldCatalog, zone: number, mask: number, damage: number, tick: number, finalOpen = false): string {
    const arena = c.zones.find((z) => z.boss)?.id ?? 0;
    if (zone !== arena) return isFinal(c.id) ? "l'Innommé n'est pas dans cette zone" : "le gardien du monde n'est pas dans cette zone";
    if (isFinal(c.id)) {
        if (!finalOpen) return "les six gardiens ne sont pas tombés : l'Innommé est scellé";
    } else if (!repairedIn(c, mask)) return "le monde n'est pas réparé : son gardien dort encore";
    if (damage > Math.ceil((tick * BOSS_UNITS) / (120 * 60)) + 100) return "dégâts au gardien impossibles";
    return "";
}

/** A part accepted for an instance: its largest kept; the fall once the parts reach its whole health. True when it fell now. */
export async function storeBossDamage(db: D1Database, e: { id: string }, c: WorldCatalog, instanceId: string, damage: number, tick: number, now: string): Promise<boolean> {
    const key = await damageKeyOf(db, instanceId); // Horloger 6: one part per chain of instances (a relief goes on with it)
    await db
        .prepare(
            `INSERT INTO horloger_boss_damage (event_id, world, instance_id, damage, tick, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6)
             ON CONFLICT (event_id, world, instance_id) DO UPDATE SET damage = MAX(damage, excluded.damage), tick = MAX(tick, excluded.tick),
                 updated_at = excluded.updated_at`,
        )
        .bind(e.id, c.id, key, damage, tick, now)
        .run();
    const taken = await bossTakenOf(db, e.id, c.id);
    if (taken.total < BOSS_UNITS) return false;
    const fell = await db
        .prepare("INSERT OR IGNORE INTO horloger_boss_falls (event_id, world, instance_id, fallen_at) VALUES (?1, ?2, ?3, ?4)")
        .bind(e.id, c.id, instanceId, now)
        .run();
    const b = bossObjective(c);
    if (b)
        await db
            .prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, ?4, ?5)")
            .bind(e.id, c.id, b.id, instanceId, now)
            .run();
    if (fell.meta.changes > 0) {
        if (isFinal(c.id))
            await journal(db, e.id, "info", "horloger_innomme_pushed", "L'Innommé est repoussé derrière la montre : une seule fois pour tous les groupes.", { world: c.id }, null, `boss:${c.id}`);
        else await journal(db, e.id, "info", "horloger_boss_fallen", `${c.gigaboss} est tombé : une seule fois pour tous les groupes.`, { world: c.id }, null, `boss:${c.id}`);
        return true;
    }
    return false;
}

/**
 * A mission accepted for an instance (raidZones.report, after it counted in raid_branch_objectives): who took part (the
 * seats at 1, each mapped to the player who held it at the report's step), then the world repaired, told once.
 */
export async function acceptMission(
    db: D1Database,
    e: { id: string; raid?: string; format?: string; kind?: string; starts_at?: string },
    c: WorldCatalog,
    instanceId: string,
    missionId: string,
    seats: number[],
    tick: number,
    now: string,
    holderOf: (seat: number, from: number) => string | null,
): Promise<void> {
    const stmts: D1PreparedStatement[] = [];
    seats.forEach((on, seat) => {
        if (on !== 1) return;
        const player = holderOf(seat, tick);
        if (!player) return;
        stmts.push(
            db
                .prepare(
                    `INSERT OR IGNORE INTO horloger_mission_players (event_id, world, mission_id, player_id, instance_id, seat, accepted_at)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)`,
                )
                .bind(e.id, c.id, missionId, player, instanceId, seat, now),
        );
    });
    if (stmts.length) await db.batch(stmts);
    const done = await doneOf(db, e.id);
    const mask = maskOfIds(c as unknown as Catalog, done.get(c.id) ?? []);
    if (!repairedIn(c, mask)) return;
    const first = await db
        .prepare("INSERT OR IGNORE INTO horloger_world_repairs (event_id, world, instance_id, repaired_at) VALUES (?1, ?2, ?3, ?4)")
        .bind(e.id, c.id, instanceId, now)
        .run();
    if (!first.meta.changes) return;
    const w = worldOf(c.id);
    const name = w?.name ?? c.name;
    await journal(db, e.id, "info", "horloger_world_repaired", `${name} est réparée : son portail est ouvert, son gardien s'éveille.`, { world: c.id }, null, `repair:${c.id}`);
    const registered = (await db.prepare("SELECT player_id FROM raid_registrations WHERE event_id = ?1").bind(e.id).all<{ player_id: string }>()).results.map((r) => r.player_id);
    await insertNotifications(
        db,
        registered,
        { event: "horloger_world_repaired", event_id: e.id, raid_name: "L'Horloger", world: c.id, world_name: name, format: e.format ?? "standard", raid_kind: e.kind ?? "world" },
        `raid:horloger_repair:${e.id}:${c.id}`,
    );
}

/** Whether a report's objective of a world is a mission (`mission` kind) or one of its other objectives. */
export function isMission(c: WorldCatalog, objectiveId: string): boolean {
    return missionsOf(c).some((o) => o.id === objectiveId);
}

export { isHorlogerBranch };
