// Raid 2 « L'HORLOGER » (docs/HORLOGER.md « Les récompenses de l'Horloger »): the grants that follow its shared falls,
// written once by the server (raidHorloger.storeBossDamage: the parts of every instance reached the boss's health).
//
// * A guardian's fall: the players of that world's instances get what grantFor gives (its badge to those present at the
//   fall, their instance's fight accepted at phase 4), again with each later table of an instance (raidZones).
// * L'Innommé pushed back (the final route, the Cœur d'Asterion's counterpart): « Carillon des six mondes » to each
//   player with a minute validated in the Montée and its workshop, the collective title « Veilleurs de l'heure juste » to
//   each clan with a player present at the fall (raid_clan_titles) and its item to the clan's players with validated
//   contributions; at the end of the event, the profile frame « Cadran des six mondes » to the 10 best mixed scores of
//   the final route's fighters, once. The registered players are told once (« innomme_pushed »).
// Nothing here comes from a client but the reports its instance's consensus accepted.

import { log, nowIso } from "./http";
import { FINAL_CATALOG, HORLOGER_RAID, isFinal, type WorldCatalog } from "./raidHorlogerCatalog";
import { HORLOGER_REWARDS, INNOMME_CLAN_TITLE, INNOMME_PARTICIPATION_TICKS, INNOMME_TOP_PLAYERS, type HorlogerRewardId } from "./raidHorlogerRewards";
import { grantFor, scoreOf } from "./raidRewards";
import { insertNotifications, notifData } from "./raidWorld";

async function grantMany(db: D1Database, eventId: string, reward: HorlogerRewardId, players: string[], now: string): Promise<number> {
    let n = 0;
    const why = HORLOGER_REWARDS[reward].why;
    for (let at = 0; at < players.length; at += 100) {
        const res = await db.batch(
            players
                .slice(at, at + 100)
                .map((p) =>
                    db
                        .prepare("INSERT OR IGNORE INTO raid_reward_grants (player_id, reward, event_id, instance_id, reason, granted_at) VALUES (?1, ?2, ?3, NULL, ?4, ?5)")
                        .bind(p, reward, eventId, why, now),
                ),
        );
        n += res.reduce((k, r) => k + (r.meta.changes ?? 0), 0);
    }
    return n;
}

/** Whether the server wrote l'Innommé's shared fall for the event (horloger_boss_falls, the final route). */
async function innommeFallen(db: D1Database, eventId: string): Promise<boolean> {
    if (!FINAL_CATALOG) return false;
    return !!(await db.prepare("SELECT 1 AS x FROM horloger_boss_falls WHERE event_id = ?1 AND world = ?2").bind(eventId, FINAL_CATALOG.id).first());
}

/**
 * The rewards of l'Innommé pushed back that do not wait for the end (each once): its « Carillon » to the final route's
 * fighters (a minute validated), the collective clan title to the clans present at the fall, its item to their players.
 * Called at the fall and again with each later table of a final route's instance (raidZones.report).
 */
export async function grantInnomme(db: D1Database, eventId: string, now = nowIso()): Promise<number> {
    if (!FINAL_CATALOG) return 0;
    try {
        if (!(await innommeFallen(db, eventId))) return 0;
        let n = 0;
        const fighters = (
            await db
                .prepare(
                    `SELECT c.player_id FROM raid_contributions c JOIN raid_instances i ON i.id = c.instance_id
                     WHERE c.event_id = ?1 AND i.branch = ?2 AND c.player_id IS NOT NULL GROUP BY c.player_id HAVING SUM(c.ticks) >= ?3`,
                )
                .bind(eventId, FINAL_CATALOG.id, INNOMME_PARTICIPATION_TICKS)
                .all<{ player_id: string }>()
        ).results.map((r) => r.player_id);
        n += await grantMany(db, eventId, "innomme_carillon", fighters, now);
        const clans = (
            await db
                .prepare(
                    `SELECT r.clan_id, COUNT(DISTINCT c.player_id) AS n FROM raid_contributions c JOIN raid_instances i ON i.id = c.instance_id
                     JOIN raid_gigaboss_fights f ON f.instance_id = c.instance_id AND f.phase = 4
                     JOIN raid_registrations r ON r.event_id = c.event_id AND r.player_id = c.player_id
                     WHERE c.event_id = ?1 AND i.branch = ?2 AND c.gigaboss = 1 AND c.player_id IS NOT NULL
                     GROUP BY r.clan_id ORDER BY n DESC, r.clan_id`,
                )
                .bind(eventId, FINAL_CATALOG.id)
                .all<{ clan_id: string; n: number }>()
        ).results;
        if (clans.length) {
            await db.batch(
                clans.map((c, i) =>
                    db
                        .prepare("INSERT OR IGNORE INTO raid_clan_titles (clan_id, event_id, title, rank, granted_at) SELECT ?1, ?2, ?3, ?4, ?5 WHERE EXISTS (SELECT 1 FROM clans WHERE id = ?1)")
                        .bind(c.clan_id, eventId, INNOMME_CLAN_TITLE, i + 1, now),
                ),
            );
            const marks = clans.map((_, i) => `?${i + 2}`).join(",");
            const members = (
                await db
                    .prepare(
                        `SELECT DISTINCT c.player_id FROM raid_contributions c JOIN raid_registrations r ON r.event_id = c.event_id AND r.player_id = c.player_id
                         WHERE c.event_id = ?1 AND c.player_id IS NOT NULL AND r.clan_id IN (${marks})`,
                    )
                    .bind(eventId, ...clans.map((c) => c.clan_id))
                    .all<{ player_id: string }>()
            ).results.map((r) => r.player_id);
            n += await grantMany(db, eventId, "innomme_clan", members, now);
        }
        return n;
    } catch (err) {
        log("error", "raid_innomme_grant_failed", { error: err instanceof Error ? err.message : String(err) });
        return 0;
    }
}

/**
 * At the end of an event whose Innommé was pushed back (its results read after the end, the cron): the profile frame of
 * the 10 best mixed scores of the event among the final route's fighters (never only the damage), once.
 */
export async function grantInnommeTop(db: D1Database, eventId: string, now = nowIso()): Promise<number> {
    if (!FINAL_CATALOG) return 0;
    try {
        if (!(await innommeFallen(db, eventId))) return 0;
        const done = await db.prepare("SELECT 1 AS x FROM raid_reward_grants WHERE event_id = ?1 AND reward = 'innomme_decor' LIMIT 1").bind(eventId).first();
        if (done) return 0; // granted once, at the end: the top never grows afterwards
        const rows = (
            await db
                .prepare(
                    `SELECT player_id, SUM(damage) AS damage, SUM(boss_damage) AS boss_damage, SUM(avoided) AS avoided, SUM(blocks) AS blocks,
                            SUM(rescues) AS rescues, SUM(vents) AS vents, SUM(weak_points) AS weak_points, SUM(objectives) AS objectives,
                            SUM(ticks) AS ticks, MAX(gigaboss) AS gigaboss
                     FROM raid_contributions WHERE event_id = ?1 AND player_id IS NOT NULL
                       AND player_id IN (SELECT c.player_id FROM raid_contributions c JOIN raid_instances i ON i.id = c.instance_id WHERE c.event_id = ?1 AND i.branch = ?2)
                     GROUP BY player_id`,
                )
                .bind(eventId, FINAL_CATALOG.id)
                .all<Parameters<typeof scoreOf>[0] & { player_id: string }>()
        ).results;
        const top = rows
            .map((t) => ({ id: t.player_id, score: scoreOf(t).total }))
            .filter((t) => t.score > 0)
            .sort((a, b) => b.score - a.score || (a.id < b.id ? -1 : 1))
            .slice(0, INNOMME_TOP_PLAYERS);
        return await grantMany(
            db,
            eventId,
            "innomme_decor",
            top.map((t) => t.id),
            now,
        );
    } catch (err) {
        log("error", "raid_innomme_top_failed", { error: err instanceof Error ? err.message : String(err) });
        return 0;
    }
}

/** The ended events of the Horloger whose Innommé was pushed back and whose frame was not granted yet (the cron). */
export async function grantEndedInnommeTops(db: D1Database, now: string): Promise<number> {
    if (!FINAL_CATALOG) return 0;
    let n = 0;
    try {
        const ended = await db
            .prepare(
                `SELECT e.id FROM raid_events e JOIN horloger_boss_falls h ON h.event_id = e.id AND h.world = ?3
                 WHERE e.raid = ?4 AND e.ends_at <= ?1 AND e.ends_at > ?2
                   AND NOT EXISTS (SELECT 1 FROM raid_reward_grants g WHERE g.event_id = e.id AND g.reward = 'innomme_decor')`,
            )
            .bind(now, new Date(Date.parse(now) - 7 * 86400000).toISOString(), FINAL_CATALOG.id, HORLOGER_RAID)
            .all<{ id: string }>();
        for (const e of ended.results) n += await grantInnommeTop(db, e.id, now);
    } catch {
        /* before migration 0280 */
    }
    return n;
}

/**
 * The shared fall of a world's boss, just written (raidHorloger.storeBossDamage returned true): what its players saw is
 * granted now (grantFor: the guardian's badge, the raid's titles), not only with their next table; l'Innommé pushed back
 * also gives its own rewards and tells the registered players once.
 */
export async function grantBossFall(
    db: D1Database,
    e: { id: string; raid?: string; format?: string; kind?: string; starts_at?: string },
    c: WorldCatalog,
    now = nowIso(),
): Promise<number> {
    let n = 0;
    try {
        const players = (
            await db
                .prepare(
                    `SELECT DISTINCT c.player_id FROM raid_contributions c JOIN raid_instances i ON i.id = c.instance_id
                     WHERE c.event_id = ?1 AND i.branch = ?2 AND c.player_id IS NOT NULL`,
                )
                .bind(e.id, c.id)
                .all<{ player_id: string }>()
        ).results.map((r) => r.player_id);
        if (players.length) n += await grantFor(db, e.id, players);
        if (!isFinal(c.id)) return n;
        n += await grantInnomme(db, e.id, now);
        const registered = (await db.prepare("SELECT player_id FROM raid_registrations WHERE event_id = ?1").bind(e.id).all<{ player_id: string }>()).results.map((r) => r.player_id);
        await insertNotifications(
            db,
            registered,
            notifData(
                {
                    id: e.id,
                    raid: e.raid ?? HORLOGER_RAID,
                    format: e.format ?? "standard",
                    kind: e.kind === "clan" ? "clan" : "world",
                    starts_at: e.starts_at ?? now,
                },
                "innomme_pushed",
                { raid_name: "L'Horloger" },
            ),
            `raid:innomme_pushed:${e.id}`,
        );
    } catch (err) {
        log("error", "raid_horloger_fall_grant_failed", { error: err instanceof Error ? err.message : String(err) });
    }
    return n;
}
