// Clan raids « Asterion », 2.75 (docs/RAIDS.md §20): the group wiped, its spectators and the zones
// to take again.
//
// * In a raid a player down comes back as many times as a teammate revives them. When EVERY player of
//   an instance is down at once, its games report a « wipe » (raidZones.report, the same consensus as
//   every report): once accepted, the instance is out of that zone for good — no restart, no
//   checkpoint, no seat any more, no report accepted from it (its zone is NOT validated by it) —
//   and the players who held a seat in it are SPECTATORS for the rest of the event (raid_spectators):
//   a join gives them a spectator link (a socket that watches, never a seat), on their instance or on
//   any instance of their branch still playing (GET /raids/instances/{id}/watch lists its players).
// * The zone stays « à reprendre » (to retake) while one of its objectives that is not optional is
//   not done. §41 (titan 16): replacement is the only help. A group WAITING in its branch (its Gigaboss
//   fell, the Cœur not open yet) replaces a wiped group of its clan (POST /raids/instances/{id}/retake):
//   the whole group goes to a fresh instance of that zone (`start_zone`, the validated state of the
//   branch kept), made once per wiped instance and clan, never where the clan still has a group (one
//   group per branch). Nobody waiting: the zone stays to take. Only that group's reports can validate it.
// * §42 (titan 17): a group whose Gigaboss fell before the seven FINISHED its branch: its players SPECTATE the clan's groups
//   still playing (GET …/watch: every branch, by group and seat; a join gives them a spectator link; their instance's
//   sockets only watch; a new objective reported from it is refused) until the seventh falls (their own Cœur instance), a
//   call for help or the raid's end. A call for help is a group of the clan wiped: the SERVER answers it (answerCalls, when
//   the wipe is accepted and when a Gigaboss is validated), as the simulated raid does (RaidSimulation::dispatch): the
//   group that finished the earliest goes, whole, to a relief instance of the wiped zone. Their games see it at their next
//   look and join it. The manual retake stays (the same rules).
// * Titan 23 / Horloger 6 (docs/RAIDS.md « Le groupe de relève reprend tout tel quel », docs/HORLOGER.md §22): the relief
//   takes EVERYTHING over as it was left — its relay replays the wiped instance's game (coop.ts /export, that relay's own
//   storage: nothing comes from a game) and goes on from it (`prelude`): the objectives, the boss's health and phase, the
//   checkpoints, the monsters dead or alive, the mechanisms. Each wiped instance is its own call (wiped groups served in
//   the order of their wipes; a wiped relief is called in turn, never the instance it relieved). The same rules in the
//   Horloger: a finished group relieves a wiped one even while other groups play in that world; nobody finished: the place waits. A
//   wiped group never comes back. Horloger 7: a group whose world's guardian fell goes first, whole, to a world no group
//   of the event has started yet (raidHorloger.ts sendToFreeWorld: the first in the order of the hours, at its guardian's
//   fall or at its next join); it spectates (and answers the calls) only once every world is taken.

import { requireAuth } from "./auth";
import { ask } from "./coop";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import {
    HEART,
    catalogById,
    catalogByPart,
    clanInstancesOf,
    currentOf,
    doneOf,
    enter,
    gigabossFallen,
    groupsInPlay,
    isDone,
    outcomeOf,
    partOf,
    statesOf,
    type Catalog,
} from "./raidMap";
import { heartOpenIn } from "./raidHeart";
import { finalOpenIn, sendToFreeWorld, sentByServer, worldFinished, worldMasks } from "./raidHorloger";
import { isFinal, isHorlogerBranch } from "./raidHorlogerCatalog";
import { raidState } from "./raids";
import { requireEntry } from "./raidWorld";
import { RULES, rateLimit } from "./ratelimit";
import { Validator } from "./validate";

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

export interface WipeInstanceRow {
    id: string;
    event_id: string;
    clan_id: string;
    group_no: number;
    branch: string;
    zone: number;
    players: number;
    started_at: string | null;
    wiped_zone: number | null;
    wiped_at: string | null;
    start_zone: number | null;
    relieves: string | null;
    seat_zones?: string | null;   // 2.78
    wiped_zones?: string | null;  // 2.78
    created_at?: string;
}

export interface Spectator {
    instance_id: string;
    branch: string;
    zone: number;
}

/** Whether a player is a spectator of an event (their group was wiped): null when they play. */
export async function spectatorOf(db: D1Database, eventId: string, playerId: string): Promise<Spectator | null> {
    return await db
        .prepare("SELECT instance_id, branch, zone FROM raid_spectators WHERE event_id = ?1 AND player_id = ?2")
        .bind(eventId, playerId)
        .first<Spectator>();
}

/** A zone is finished when every objective of it that is not optional is done (none: nothing to finish). */
export function zoneFinished(c: Catalog, zone: number, mask: number): boolean {
    return c.objectives.filter((o) => o.zone === zone && !o.optional).every((o) => isDone(mask, o.index));
}

export interface ZoneToRetake {
    zone: number;
    instance_id: string;
    clan_tag: string;
    group: number;
    since: string;
    relieved_by: string | null;
}

/** The zones of a branch to take again: a group was wiped there and they are not finished since (oldest first). */
export async function zonesToRetake(db: D1Database, eventId: string, c: Catalog, mask: number): Promise<ZoneToRetake[]> {
    const rows = (
        await db
            .prepare(
                `SELECT i.id, i.wiped_zone, i.wiped_zones, i.wiped_at, i.group_no, c.tag,
                    (SELECT r.id FROM raid_instances r WHERE r.relieves = i.id AND r.wiped_zone IS NULL ORDER BY r.created_at LIMIT 1) AS relief
                 FROM raid_instances i JOIN clans c ON c.id = i.clan_id
                 WHERE i.event_id = ?1 AND i.branch = ?2 AND i.wiped_zone IS NOT NULL ORDER BY i.wiped_at, i.id LIMIT 200`,
            )
            .bind(eventId, c.id)
            .all<{ id: string; wiped_zone: number; wiped_zones: string | null; wiped_at: string; group_no: number; tag: string; relief: string | null }>()
    ).results;
    const out: ZoneToRetake[] = [];
    for (const r of rows) {
        // 2.78: a group wiped across several zones (its players spread over them): each one to retake.
        const zones = r.wiped_zones ? r.wiped_zones.split(",").map((x) => Number(x)).filter((z) => z > 0) : [r.wiped_zone];
        for (const zone of zones) {
            if (zoneFinished(c, zone, mask) || out.some((z) => z.zone === zone)) continue;
            out.push({ zone, instance_id: r.id, clan_tag: r.tag, group: r.group_no, since: r.wiped_at, relieved_by: r.relief });
        }
    }
    return out;
}

/**
 * An accepted wipe: the instance is out of `zone` for good (once), the players who held a seat in it
 * become spectators (their placements freed: a join never seats them again), its relay closes its seats.
 */
export async function acceptWipe(ctx: Ctx, eventId: string, inst: { id: string; branch: string }, zone: number, now: string, zones: number[] = [zone]): Promise<void> {
    const db = ctx.env.DB;
    await db.batch([
        db
            .prepare("UPDATE raid_instances SET wiped_zone = ?2, wiped_zones = ?4, wiped_at = ?3, updated_at = ?3 WHERE id = ?1 AND wiped_zone IS NULL")
            .bind(inst.id, zone, now, zones.join(",")),
        db
            .prepare(
                `INSERT OR IGNORE INTO raid_spectators (event_id, player_id, instance_id, branch, zone, created_at)
                 SELECT ?1, player_id, ?2, ?3, ?4, ?5 FROM raid_instance_members WHERE instance_id = ?2`,
            )
            .bind(eventId, inst.id, inst.branch, zone, now),
        db.prepare("DELETE FROM raid_placements WHERE instance_id = ?1 AND player_id IN (SELECT player_id FROM raid_spectators WHERE instance_id = ?1)").bind(inst.id),
    ]);
    ctx.exec.waitUntil(ask(ctx.env, inst.id, "/wiped").catch(() => undefined));
}

/** The answer of a spectator's join: their wiped instance, to watch (never a seat). */
export async function spectatorAnswer(ctx: Ctx, e: { id: string }, s: Spectator, me: string): Promise<Response> {
    const inst = await ctx.env.DB.prepare("SELECT * FROM raid_instances WHERE id = ?1").bind(s.instance_id).first<WipeInstanceRow>();
    if (!inst) throw Errors.notFound("INSTANCE_NOT_FOUND", "Ce groupe n'est plus en jeu.");
    return enter(ctx, e as never, inst, me, true);
}

async function instanceOf(db: D1Database, id: string): Promise<WipeInstanceRow> {
    if (!ID_RE.test(id)) throw Errors.notFound("INSTANCE_NOT_FOUND", "Instance introuvable.");
    const inst = await db.prepare("SELECT * FROM raid_instances WHERE id = ?1").bind(id).first<WipeInstanceRow>();
    if (!inst) throw Errors.notFound("INSTANCE_NOT_FOUND", "Instance introuvable.");
    return inst;
}

async function runningEvent(db: D1Database, id: string, now: string) {
    const e = await db.prepare("SELECT * FROM raid_events WHERE id = ?1").bind(id).first<{ id: string; starts_at: string; ends_at: string; published_at: string | null }>();
    if (!e || !e.published_at) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    if (raidState(e as never, now) !== "en_cours") throw Errors.conflict("RAID_NOT_RUNNING", "Le raid n'est pas en cours.");
    return e;
}

/**
 * §42: whether an instance plays a branch whose Gigaboss is validated before the Cœur opened (its group finished: spectators).
 * Horloger 6: a world whose guardian fell before the final route opened.
 */
export function branchFinished(inst: { branch: string }, done: Map<string, Set<string>>): boolean {
    if (isHorlogerBranch(inst.branch)) return worldFinished(inst.branch, worldMasks(done));
    const c = catalogById(inst.branch);
    if (!c || (HEART && c.id === HEART.id) || heartOpenIn(done)) return false;
    return gigabossFallen(c, statesOf(done));
}

/**
 * §42: the clan's groups that finished their branch (their current instance's Gigaboss validated, the Cœur closed), the
 * earliest first (when that Gigaboss was validated, then the group's number): the candidates of the calls for help.
 */
export async function finishedGroups(db: D1Database, eventId: string, rows: WipeInstanceRow[], done: Map<string, Set<string>>): Promise<WipeInstanceRow[]> {
    if (heartOpenIn(done) || finalOpenIn(worldMasks(done))) return [];
    const fin = (groupsInPlay(rows as never) as unknown as WipeInstanceRow[]).filter((i) => branchFinished(i, done));
    if (!fin.length) return [];
    if (fin.some((i) => isHorlogerBranch(i.branch))) {
        // Horloger 6: the earliest guardian's fall first (horloger_boss_falls), then the group's number.
        const fell = new Map(
            (
                await db.prepare("SELECT world, fallen_at FROM horloger_boss_falls WHERE event_id = ?1").bind(eventId).all<{ world: string; fallen_at: string }>()
            ).results.map((r) => [r.world, r.fallen_at]),
        );
        return fin.sort((a, b) => (fell.get(a.branch) ?? "").localeCompare(fell.get(b.branch) ?? "") || a.group_no - b.group_no);
    }
    const gigas = fin.map((i) => catalogById(i.branch)?.objectives.find((o) => o.role === "gigaboss")?.id ?? "");
    const at = new Map(
        (
            await db
                .prepare("SELECT branch, accepted_at FROM raid_branch_objectives WHERE event_id = ?1 AND objective_id IN (SELECT value FROM json_each(?2))")
                .bind(eventId, JSON.stringify(gigas))
                .all<{ branch: string; accepted_at: string }>()
        ).results.map((r) => [r.branch, r.accepted_at]),
    );
    return fin.sort((a, b) => (at.get(a.branch) ?? "").localeCompare(at.get(b.branch) ?? "") || a.group_no - b.group_no);
}

export interface CallForHelp {
    group: number; // the group wiped
    branch: string; // its branch (catalog id)
    zone: number; // the zone to take back (its first one)
    instance_id: string; // the wiped instance
    since: string;
}

/**
 * §42: the calls for help of a clan still open. Titan 23 / Horloger 6: each wiped instance nobody relieved yet (a wiped relief
 * is called in turn, never the instance it relieved), where its branch's Gigaboss (its world's guardian) stands — Asterion:
 * where the clan has no group in play (one group per branch); the Horloger: even while other groups play in that world.
 * The oldest wipe first. None once the Cœur (the final route) opened.
 */
export async function callsOf(db: D1Database, eventId: string, rows: WipeInstanceRow[], done: Map<string, Set<string>>): Promise<CallForHelp[]> {
    const masks = worldMasks(done);
    if (heartOpenIn(done) || finalOpenIn(masks)) return [];
    const states = statesOf(done);
    const inPlay = groupsInPlay(rows as never);
    const out: CallForHelp[] = [];
    for (const i of rows) {
        if (i.wiped_zone == null || !i.wiped_at || rows.some((r) => r.relieves === i.id)) continue;
        if (isHorlogerBranch(i.branch)) {
            if (isFinal(i.branch) || worldFinished(i.branch, masks)) continue; // its guardian fell: nothing left to relieve
        } else {
            const c = catalogById(i.branch);
            if (!c || (HEART && c.id === HEART.id) || gigabossFallen(c, states) || inPlay.some((p) => p.branch === c.id)) continue;
        }
        out.push({ group: i.group_no, branch: i.branch, zone: i.wiped_zone, instance_id: i.id, since: i.wiped_at });
    }
    return out.sort((a, b) => a.since.localeCompare(b.since) || a.group - b.group);
}

/**
 * The relief: group `from` (its current instance) goes whole to a fresh instance of `branch` starting at `zone`, relieving
 * the wiped instance `wiped` (made once per wiped instance and clan; never when `from` is no longer its group's newest
 * instance: one call at a time per group). Its placements follow, journaled (`by`: the player who asked, null: the
 * server). The relief instance, or null when another group of the clan relieves it already.
 */
async function relieve(db: D1Database, eventId: string, from: WipeInstanceRow, branch: string, zone: number, wiped: string, by: string | null, now: string) {
    await db
        .prepare(
            `INSERT OR IGNORE INTO raid_instances (id, event_id, clan_id, group_no, branch, zone, players, created_at, updated_at, start_zone, relieves)
             SELECT ?1, ?2, ?3, ?4, ?5, ?6, 0, ?7, ?7, ?6, ?8
             WHERE NOT EXISTS (SELECT 1 FROM raid_instances WHERE relieves = ?8 AND clan_id = ?3 AND wiped_zone IS NULL)
               AND NOT EXISTS (SELECT 1 FROM raid_instances WHERE event_id = ?2 AND clan_id = ?3 AND group_no = ?4 AND id != ?9 AND created_at >= ?10)`,
        )
        .bind(crypto.randomUUID(), eventId, from.clan_id, from.group_no, branch, zone, now, wiped, from.id, from.created_at ?? now)
        .run();
    const relief = await db
        .prepare("SELECT * FROM raid_instances WHERE relieves = ?1 AND clan_id = ?2 AND wiped_zone IS NULL ORDER BY created_at LIMIT 1")
        .bind(wiped, from.clan_id)
        .first<WipeInstanceRow>();
    if (!relief || relief.group_no !== from.group_no) return null;
    // The whole group goes: its placements follow it there (journaled), each player's game moves at its next look.
    await db.batch([
        db
            .prepare(
                `INSERT INTO raid_placement_log (event_id, player_id, from_instance, to_instance, by_player, reason, created_at)
                 SELECT ?1, player_id, ?2, ?3, ?4, 'remplacement', ?5 FROM raid_placements WHERE event_id = ?1 AND instance_id = ?2`,
            )
            .bind(eventId, from.id, relief.id, by, now),
        db
            .prepare("UPDATE raid_placements SET instance_id = ?3, branch = ?4, updated_at = ?5 WHERE event_id = ?1 AND instance_id = ?2")
            .bind(eventId, from.id, relief.id, relief.branch, now),
    ]);
    return relief;
}

/**
 * §42 (titan 17): the server answers a clan's calls for help itself (the oldest first), each with the group that finished
 * its branch the earliest, as the simulated raid (RaidSimulation::dispatch): nothing comes from a game. Called once a wipe
 * is accepted and once a Gigaboss is validated (a group that finishes while a call waits answers it). Returns how many.
 */
export async function answerCalls(db: D1Database, eventId: string, clanId: string): Promise<number> {
    const done = await doneOf(db, eventId);
    if (heartOpenIn(done)) return 0;
    const rows = (await clanInstancesOf(db, eventId, clanId)) as unknown as WipeInstanceRow[];
    const now = nowIso();
    let free = await finishedGroups(db, eventId, rows, done);
    // Horloger 7 (docs/HORLOGER.md §22): a group that finished its world goes first to a world no group has started yet (the
    // earliest finished first, each to the first such world in the order of the hours); only the groups left once every
    // world is taken spectate, and answer the calls below.
    if (free.some((i) => isHorlogerBranch(i.branch))) {
        const left: WipeInstanceRow[] = [];
        for (const g of free) if (!isHorlogerBranch(g.branch) || !(await sendToFreeWorld(db, eventId, g as never, null, now))) left.push(g);
        free = left;
    }
    const calls = await callsOf(db, eventId, rows, done);
    if (!calls.length) return 0;
    let n = 0;
    for (const call of calls) {
        // The earliest finished group that can go (the Horloger: a group already with an instance in that world cannot have a
        // second one there: the next one goes).
        for (let k = 0; k < free.length; ++k) {
            if (await relieve(db, eventId, free[k]!, call.branch, call.zone, call.instance_id, null, now)) {
                free.splice(k, 1);
                ++n;
                break;
            }
        }
        if (!free.length) break;
    }
    return n;
}

/**
 * §42: answerCalls for every clan with a group in `branch` (its Gigaboss just validated: each clan's group there finished).
 * Horloger 6: also when a world's guardian falls (raidZones.ts « world_boss »); Horloger 7: its groups first sent to the
 * worlds no group has started yet, the clans in the order they entered that world (then their id: always the same order).
 */
export async function answerCallsAfterFall(db: D1Database, eventId: string, branch: string): Promise<void> {
    const clans = await db
        .prepare("SELECT clan_id FROM raid_instances WHERE event_id = ?1 AND branch = ?2 GROUP BY clan_id ORDER BY MIN(created_at), clan_id")
        .bind(eventId, branch)
        .all<{ clan_id: string }>();
    for (const c of clans.results) await answerCalls(db, eventId, c.clan_id);
}

/**
 * POST /raids/instances/{instanceId}/retake {zone, branch?}: §41 (titan 16), a group WAITING (its branch's Gigaboss
 * fell, the Cœur not open yet) replaces a wiped group of its clan: it takes the zone where that group fell (in its
 * branch, `branch`, its own by default), with the branch's validated state (`start_zone`). One group per branch: never
 * where the clan still has a group in play. The whole group goes (its placements moved to the relief instance, made
 * once per wiped instance); a player of that group asks it from their group's instance.
 */
export async function retake(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const db = ctx.env.DB;
    await rateLimit(ctx, RULES.raidWrite, "player:" + me);
    const now = nowIso();
    const inst = await instanceOf(db, ctx.params.instanceId ?? "");
    const e = await runningEvent(db, inst.event_id, now);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["zone", "branch"]);
    const zone = v.int("zone", { min: 1, max: 32 })!;
    const part = v.str("branch", { max: 32, pattern: /^[a-z_]{1,32}$/, optional: true });
    v.done();
    const reg = await db.prepare("SELECT clan_id FROM raid_registrations WHERE event_id = ?1 AND player_id = ?2").bind(e.id, me).first<{ clan_id: string }>();
    if (!reg || reg.clan_id !== inst.clan_id) throw Errors.forbidden("NOT_IN_INSTANCE", "Vous ne jouez pas dans ce groupe.");
    await requireEntry(db, e, me);
    if (await spectatorOf(db, e.id, me)) throw Errors.forbidden("RAID_SPECTATOR", "Votre groupe a été éliminé : vous ne pouvez plus que regarder.");
    const member = await db
        .prepare(
            `SELECT 1 AS x FROM raid_instance_members WHERE instance_id = ?1 AND player_id = ?2 AND left_at IS NULL
             UNION SELECT 1 FROM raid_placements WHERE instance_id = ?1 AND player_id = ?2`,
        )
        .bind(inst.id, me)
        .first();
    if (!member) throw Errors.forbidden("NOT_IN_INSTANCE", "Vous ne jouez pas dans ce groupe.");
    if (inst.wiped_zone !== null) throw Errors.conflict("INSTANCE_WIPED", "Ce groupe a été éliminé.");
    const rows = await clanInstancesOf(db, e.id, inst.clan_id);
    if (currentOf(rows, inst.group_no)?.id !== inst.id) throw Errors.forbidden("NOT_IN_INSTANCE", "Votre groupe ne joue plus dans cette instance.");
    const done = await doneOf(db, e.id);
    const states = statesOf(done);
    const own = catalogById(inst.branch);
    if (!own || (HEART && own.id === HEART.id) || !gigabossFallen(own, states))
        throw Errors.conflict(
            "RAID_NOT_WAITING",
            "Seul un groupe en attente (le Gigaboss de sa branche est tombé) remplace un groupe éliminé : finissez d'abord votre branche.",
        );
    if (heartOpenIn(done)) throw Errors.conflict("RAID_NOTHING_TO_RETAKE", "Le Cœur d'Asterion est ouvert : plus aucune zone à reprendre.");
    const c = part !== undefined ? catalogByPart(part) : own;
    if (!c || (HEART && c.id === HEART.id)) throw Errors.notFound("BRANCH_NOT_FOUND", "Cette branche du titan n'existe pas.");
    if (groupsInPlay(rows).some((i) => i.branch === c.id))
        throw Errors.conflict("RAID_BRANCH_TAKEN", "Un groupe de votre clan joue déjà cette branche : jamais deux groupes dans une branche.");
    const target = (await zonesToRetake(db, e.id, c, states.get(c.id) ?? 0)).find((z) => z.zone === zone && rows.some((i) => i.id === z.instance_id));
    if (!target) throw Errors.conflict("RAID_NOTHING_TO_RETAKE", "Cette zone n'est pas à reprendre.");
    // The relief: this group's instance on that branch, starting in that zone, relieving the wiped one (made once).
    const relief = await relieve(db, e.id, inst, c.id, zone, target.instance_id, me, now);
    if (!relief) throw Errors.conflict("RAID_ALREADY_RETAKEN", "Un autre groupe de votre clan reprend déjà cette zone.");
    return enter(ctx, e as never, relief, me);
}

/**
 * GET /raids/instances/{instanceId}/watch: what a spectator can watch and what their group does now. §42 (titan 17): the
 * players of the asker's CLAN still playing, in every branch (its groups neither wiped nor finished: by group and seat, with
 * their branch), so that a wiped or finished group watches the others; and, for the group of that instance (the asker's
 * clan only): its state (`en_jeu`, `spectateur`: its branch finished before the seven, `elimine`), its current instance
 * (a relief once the server answered a call for help with it), the calls for help still open, the Cœur open, the outcome.
 * Everything from the server's rows: nothing comes from the game.
 */
export async function watchTargets(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const db = ctx.env.DB;
    const inst = await instanceOf(db, ctx.params.instanceId ?? "");
    const reg = await db.prepare("SELECT clan_id FROM raid_registrations WHERE event_id = ?1 AND player_id = ?2").bind(inst.event_id, me).first<{ clan_id: string }>();
    if (!reg) throw Errors.forbidden("RAID_NOT_REGISTERED", "Inscrivez-vous au raid pour y combattre.");
    const e = await db.prepare("SELECT id, ends_at FROM raid_events WHERE id = ?1").bind(inst.event_id).first<{ id: string; ends_at: string }>();
    if (!e) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    const done = await doneOf(db, e.id);
    const rows = (await clanInstancesOf(db, e.id, reg.clan_id)) as unknown as WipeInstanceRow[];
    const playing = (groupsInPlay(rows as never) as unknown as WipeInstanceRow[]).filter((i) => !branchFinished(i, done));
    const members = playing.length
        ? (
              await db
                  .prepare(
                      `SELECT m.instance_id, m.seat, p.username AS name, i.group_no, i.branch, i.zone, i.seat_zones, i.start_zone, c.tag FROM raid_instance_members m
                       JOIN raid_instances i ON i.id = m.instance_id JOIN players p ON p.id = m.player_id JOIN clans c ON c.id = i.clan_id
                       WHERE m.instance_id IN (SELECT value FROM json_each(?1)) AND m.active = 1 AND m.left_at IS NULL
                       ORDER BY i.group_no, m.seat LIMIT 200`,
                  )
                  .bind(JSON.stringify(playing.map((i) => i.id)))
                  .all<{ instance_id: string; seat: number; name: string; group_no: number; branch: string; zone: number; seat_zones: string | null; start_zone: number | null; tag: string }>()
          ).results
        : [];
    const s = await spectatorOf(db, e.id, me);
    const mine = inst.clan_id === reg.clan_id;
    const cur = mine ? (currentOf(rows as never, inst.group_no) as WipeInstanceRow | null) : null;
    const calls = mine ? await callsOf(db, e.id, rows, done) : [];
    const nameOf = (branch: string) => catalogById(branch)?.name ?? "";
    const zoneName = (branch: string, zone: number) => catalogById(branch)?.zones.find((z) => z.id === zone)?.name ?? "";
    return json(ctx, {
        instance: { id: inst.id, wiped_zone: inst.wiped_zone, zone: inst.zone },
        spectator: !!s,
        // 2.78: each player in their own zone (a spectator can watch the other zones); §42: every branch of the clan.
        targets: members.map((r) => ({
            instance_id: r.instance_id,
            seat: r.seat,
            name: r.name,
            clan_tag: r.tag,
            group: r.group_no,
            part: partOf(r.branch),
            branch_name: nameOf(r.branch),
            zone: (r.seat_zones ? Number(r.seat_zones.split(",")[r.seat] ?? 0) : 0) || r.zone,
            start_zone: r.start_zone ?? 0,
        })),
        // §42: the group of this instance (the asker's clan only).
        group: mine
            ? {
                  number: inst.group_no,
                  state: !cur ? "elimine" : branchFinished(cur, done) ? "spectateur" : "en_jeu",
                  instance_id: cur?.id ?? null,
                  part: partOf(cur?.branch ?? inst.branch),
                  branch_name: nameOf(cur?.branch ?? inst.branch),
                  start_zone: cur?.start_zone ?? 0,
                  relieves_group: cur?.relieves ? (rows.find((i) => i.id === cur.relieves)?.group_no ?? null) : null,
                  // Horloger 7: the server sent it to a world no group had started (it had finished another one).
                  free_world: !!cur && !cur.relieves && isHorlogerBranch(cur.branch) && !isFinal(cur.branch) && sentByServer(rows as never, cur as never, worldMasks(done)),
              }
            : null,
        calls: calls.map((c) => ({ group: c.group, part: partOf(c.branch), branch_name: nameOf(c.branch), zone: c.zone, zone_name: zoneName(c.branch, c.zone), since: c.since })),
        heart_open: heartOpenIn(done),
        // Horloger 6: the final route open (its finished groups climb it, as Asterion's go to the Cœur).
        final_open: finalOpenIn(worldMasks(done)),
        outcome: outcomeOf(e, nowIso(), done, mine ? (rows as never) : null),
    });
}
