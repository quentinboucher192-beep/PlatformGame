// The « Contributions » of a raid being played (the tab of the raid's pause, docs/RAIDS.md « Le tableau des contributions »):
// GET /raids/events/{eventId}/contributions. Validated data only (what the consensus of each instance accepted), never a
// number from the client:
//
// * `groups`: every group of MY clan (a registered player's clan, or the clan of a member of a clan taking part), each
//   with its instances (one per branch or world it played, oldest first) and, per instance, each player's record
//   (raid_contributions: the gigaboss's damage, weak points, vents, objectives, time in play…) and the sum of their zone
//   tables (raid_zone_contributions: mechanisms, mini-bosses, deaths, revives…), plus, in L'Horloger, the missions each one
//   took part in (horloger_mission_players). Another clan's groups stay private (as the results' zone tables).
// * `bosses`: each gigaboss of the raid (Asterion: the seven and the Cœur; L'Horloger: the six guardians and l'Innommé),
//   for every clan: fallen (its objective accepted) and since when, the fights of the instances (their best phase), its
//   shared health when the server holds one (the Cœur, the guardians, l'Innommé: validated parts only; an Asterion gigaboss
//   has none on the server, only its phases: `health` null), the groups in its branch now.
//
// No side effect (unlike the results, which grant the top rewards at the end).

import { requireAuth } from "./auth";
import { Errors, json, nowIso, type Ctx } from "./http";
import { CATALOGS, HEART, doneOf, maskOfIds, type Catalog } from "./raidMap";
import { HEART_OBJECTIVE, heartStatusOf } from "./raidHeart";
import { BOSS_UNITS, FINAL_CATALOG, HORLOGER, HORLOGER_RAID, WORLD_CATALOGS, bossState, repairOf, type WorldCatalog } from "./raidHorlogerCatalog";
import { finalOpenIn, innommeState, worldMasks } from "./raidHorloger";

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const MAX_ROWS = 3000;

interface EventRow {
    id: string;
    kind: string;
    raid?: string | null;
    starts_at: string;
    ends_at: string;
    published_at: string | null;
}
interface InstanceRow {
    id: string;
    group_no: number;
    branch: string;
    zone: number;
    players: number;
    wiped_zone: number | null;
    created_at: string;
}
interface RecordRow {
    instance_id: string;
    seat: number;
    from_tick: number;
    player_id: string | null;
    username: string | null;
    damage: number;
    boss_damage: number;
    avoided: number;
    blocks: number;
    rescues: number;
    vents: number;
    weak_points: number;
    objectives: number;
    ticks: number;
    gigaboss: number;
}
interface ZoneSumRow {
    instance_id: string;
    seat: number;
    from_tick: number;
    player_id: string | null;
    username: string | null;
    boss_damage: number;
    damage: number;
    support: number;
    mechanisms: number;
    objectives: number;
    mini_damage: number;
    deaths: number;
    revives: number;
    revived: number;
    v2: number;
    zones: number;
}
interface FightRow {
    instance_id: string;
    branch: string;
    phase: number;
    defeated_at: string | null;
    group_no: number;
    clan_id: string;
    tag: string;
}

/** Seconds from an ISO date to now (null: none). */
function agoOf(at: string | null | undefined, now: string): number | null {
    if (!at) return null;
    const t = Date.parse(at), n = Date.parse(now);
    return Number.isFinite(t) && Number.isFinite(n) ? Math.max(0, Math.round((n - t) / 1000)) : null;
}

/** The clan whose groups the reader sees: their registration's, or (a clan event) the clan they are a member of. */
async function readerClan(db: D1Database, e: EventRow, me: string): Promise<{ clan_id: string; tag: string } | null> {
    const reg = await db
        .prepare("SELECT r.clan_id, c.tag FROM raid_registrations r JOIN clans c ON c.id = r.clan_id WHERE r.event_id = ?1 AND r.player_id = ?2")
        .bind(e.id, me)
        .first<{ clan_id: string; tag: string }>();
    if (reg) return reg;
    return await db
        .prepare(
            `SELECT x.clan_id, c.tag FROM raid_clan_entries x JOIN clan_members m ON m.clan_id = x.clan_id JOIN clans c ON c.id = x.clan_id
             WHERE x.event_id = ?1 AND m.player_id = ?2`,
        )
        .bind(e.id, me)
        .first<{ clan_id: string; tag: string }>();
}

/** GET /raids/events/{eventId}/contributions (see the header). */
export async function eventContributions(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const db = ctx.env.DB;
    const now = nowIso();
    const id = ctx.params.eventId ?? "";
    if (!ID_RE.test(id)) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    const e = await db.prepare("SELECT * FROM raid_events WHERE id = ?1").bind(id).first<EventRow>();
    if (!e || !e.published_at) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    const clan = await readerClan(db, e, me);
    if (!clan) throw Errors.notFound("RAID_NOT_FOUND", "Événement introuvable.");
    const horloger = e.raid === HORLOGER_RAID;

    const [instR, recR, zoneR, fightR, placedR, missionR, hereR] = await db.batch([
        db
            .prepare("SELECT id, group_no, branch, zone, players, wiped_zone, created_at FROM raid_instances WHERE event_id = ?1 AND clan_id = ?2 ORDER BY group_no, created_at, id LIMIT 200")
            .bind(e.id, clan.clan_id),
        db
            .prepare(
                `SELECT x.instance_id, x.seat, x.from_tick, x.player_id, p.username, x.damage, x.boss_damage, x.avoided, x.blocks, x.rescues, x.vents,
                    x.weak_points, x.objectives, x.ticks, x.gigaboss
                 FROM raid_contributions x JOIN raid_instances i ON i.id = x.instance_id LEFT JOIN players p ON p.id = x.player_id
                 WHERE x.event_id = ?1 AND i.clan_id = ?2 ORDER BY x.instance_id, x.seat, x.from_tick LIMIT ${MAX_ROWS}`,
            )
            .bind(e.id, clan.clan_id),
        db
            .prepare(
                `SELECT z.instance_id, z.seat, z.from_tick, MAX(z.player_id) AS player_id, MAX(p.username) AS username, SUM(z.boss_damage) AS boss_damage,
                    SUM(z.damage) AS damage, SUM(z.support) AS support, SUM(z.mechanisms) AS mechanisms, SUM(z.objectives) AS objectives,
                    SUM(COALESCE(z.mini_damage, 0)) AS mini_damage, SUM(COALESCE(z.deaths, 0)) AS deaths, SUM(COALESCE(z.revives, 0)) AS revives,
                    SUM(COALESCE(z.revived, 0)) AS revived, MIN(CASE WHEN z.deaths IS NULL THEN 0 ELSE 1 END) AS v2, COUNT(*) AS zones
                 FROM raid_zone_contributions z JOIN raid_instances i ON i.id = z.instance_id LEFT JOIN players p ON p.id = z.player_id
                 WHERE z.event_id = ?1 AND i.clan_id = ?2 GROUP BY z.instance_id, z.seat, z.from_tick ORDER BY z.instance_id, z.seat, z.from_tick LIMIT ${MAX_ROWS}`,
            )
            .bind(e.id, clan.clan_id),
        // Every clan's fights (as the results: their phases are public), mine marked.
        db
            .prepare(
                `SELECT f.instance_id, f.branch, f.phase, f.defeated_at, i.group_no, i.clan_id, c.tag FROM raid_gigaboss_fights f
                 JOIN raid_instances i ON i.id = f.instance_id JOIN clans c ON c.id = i.clan_id WHERE f.event_id = ?1 ORDER BY f.branch, f.phase DESC LIMIT 400`,
            )
            .bind(e.id),
        db
            .prepare("SELECT p.instance_id, i.group_no FROM raid_placements p JOIN raid_instances i ON i.id = p.instance_id WHERE p.event_id = ?1 AND p.player_id = ?2")
            .bind(e.id, me),
        db
            .prepare(
                `SELECT m.instance_id, m.player_id, m.seat, m.world, m.mission_id FROM horloger_mission_players m JOIN raid_instances i ON i.id = m.instance_id
                 WHERE m.event_id = ?1 AND i.clan_id = ?2 LIMIT ${MAX_ROWS}`,
            )
            .bind(e.id, clan.clan_id),
        // The groups (every clan) in each branch now: in play there, not wiped.
        db.prepare("SELECT branch, COUNT(*) AS n FROM raid_instances WHERE event_id = ?1 AND players > 0 AND wiped_zone IS NULL GROUP BY branch").bind(e.id),
    ]);
    const instances = instR!.results as unknown as InstanceRow[];
    const records = recR!.results as unknown as RecordRow[];
    const zones = zoneR!.results as unknown as ZoneSumRow[];
    const fights = fightR!.results as unknown as FightRow[];
    const placed = placedR!.results[0] as { instance_id: string; group_no: number } | undefined;
    const missions = missionR!.results as unknown as { instance_id: string; player_id: string; seat: number; world: string; mission_id: string }[];
    const here = new Map((hereR!.results as unknown as { branch: string; n: number }[]).map((r) => [r.branch, r.n]));

    // Each instance's players: a line per seat holder (its seat, the step it took it), its record and its zones joined.
    type Line = {
        name: string | null;
        me: boolean;
        seat: number;
        from: number;
        record: Record<string, number | boolean> | null;
        zones: Record<string, number | boolean> | null;
        missions: string[];
        player: string | null;
    };
    const lines = new Map<string, Map<string, Line>>();
    const lineOf = (inst: string, seat: number, from: number, player: string | null, username: string | null): Line => {
        let m = lines.get(inst);
        if (!m) lines.set(inst, (m = new Map()));
        const key = `${seat}:${from}`;
        let l = m.get(key);
        if (!l) m.set(key, (l = { name: null, me: false, seat, from, record: null, zones: null, missions: [], player: null }));
        if (player && !l.player) {
            l.player = player;
            l.me = player === me;
        }
        if (username && !l.name) l.name = username;
        return l;
    };
    for (const r of records)
        lineOf(r.instance_id, r.seat, r.from_tick, r.player_id, r.username).record = {
            damage: r.damage,
            boss_damage: r.boss_damage,
            avoided: r.avoided,
            blocks: r.blocks,
            rescues: r.rescues,
            vents: r.vents,
            weak_points: r.weak_points,
            objectives: r.objectives,
            ticks: r.ticks,
            gigaboss: r.gigaboss === 1,
        };
    for (const z of zones)
        lineOf(z.instance_id, z.seat, z.from_tick, z.player_id, z.username).zones = {
            boss_damage: z.boss_damage,
            damage: z.damage,
            support: z.support,
            mechanisms: z.mechanisms,
            objectives: z.objectives,
            mini_damage: z.mini_damage,
            deaths: z.deaths,
            revives: z.revives,
            revived: z.revived,
            v2: z.v2 === 1,
            tables: z.zones,
        };
    // A mission's players: on the line of that seat whose holder is that player (else the newest holder of the seat).
    for (const m of missions) {
        const of = lines.get(m.instance_id);
        const cands = of ? [...of.values()].filter((l) => l.seat === m.seat) : [];
        const l = cands.find((c) => c.player === m.player_id) ?? cands.sort((a, b) => b.from - a.from)[0];
        if (l) l.missions.push(`${m.world}:${m.mission_id}`);
        else {
            const n = lineOf(m.instance_id, m.seat, 0, m.player_id, null);
            n.missions.push(`${m.world}:${m.mission_id}`);
        }
    }

    // My clan's groups.
    const groups = new Map<number, { group: number; name: string; mine: boolean; instances: unknown[] }>();
    for (const i of instances) {
        const g = groups.get(i.group_no) ?? { group: i.group_no, name: `[${clan.tag}]·${i.group_no}`, mine: !!placed && placed.group_no === i.group_no, instances: [] };
        const fight = fights.find((f) => f.instance_id === i.id);
        g.instances.push({
            branch: i.branch,
            zone: i.zone,
            players: i.players,
            wiped: i.wiped_zone != null,
            mine: !!placed && placed.instance_id === i.id,
            fight: fight ? { phase: fight.phase, fallen: !!fight.defeated_at, fallen_ago: agoOf(fight.defeated_at, now) } : null,
            rows: [...(lines.get(i.id)?.values() ?? [])].map((l) => ({
                name: l.name,
                me: l.me,
                seat: l.seat,
                from: l.from,
                record: l.record,
                zones: l.zones,
                missions: l.missions,
            })),
        });
        groups.set(i.group_no, g);
    }

    // The bosses of the raid (every clan).
    const done = await doneOf(db, e.id);
    const fightsOf = (branch: string) =>
        fights
            .filter((f) => f.branch === branch)
            .map((f) => ({ group: `[${f.tag}]·${f.group_no}`, mine: f.clan_id === clan.clan_id, phase: f.phase, fallen: !!f.defeated_at, fallen_ago: agoOf(f.defeated_at, now) }));
    const firstFall = (branch: string) => {
        let best: number | null = null;
        for (const f of fights) if (f.branch === branch && f.defeated_at) best = Math.max(best ?? 0, agoOf(f.defeated_at, now) ?? 0);
        return best;
    };
    const bosses: unknown[] = [];
    let heart: unknown = null;
    if (horloger) {
        const masks = worldMasks(done);
        const takenR = (await db.prepare("SELECT world, SUM(damage) AS taken FROM horloger_boss_damage WHERE event_id = ?1 GROUP BY world").bind(e.id).all<{ world: string; taken: number }>()).results;
        const fallsR = (await db.prepare("SELECT world, fallen_at FROM horloger_boss_falls WHERE event_id = ?1").bind(e.id).all<{ world: string; fallen_at: string }>()).results;
        const takenOf = (w: string) => Math.min(BOSS_UNITS, takenR.find((r) => r.world === w)?.taken ?? 0);
        const fallOf = (w: string) => agoOf(fallsR.find((r) => r.world === w)?.fallen_at, now);
        for (const w of HORLOGER.worlds) {
            const c: WorldCatalog | undefined = WORLD_CATALOGS.find((x) => x.id === w.part);
            if (!c) {
                bosses.push({ branch: w.part, open: false, state: "endormi", fallen: false, health: null, phase: null, repair: 0, groups: 0, fights: [] });
                continue;
            }
            const mask = masks.get(c.id) ?? 0;
            const state = bossState(c, mask);
            const taken = takenOf(c.id);
            bosses.push({
                branch: c.id,
                open: true,
                state,
                fallen: state === "tombe",
                fallen_ago: state === "tombe" ? fallOf(c.id) : null,
                health: state === "tombe" ? 0 : state === "eveille" ? BOSS_UNITS - taken : null,
                phase: state === "eveille" ? (taken >= 7500 ? 4 : taken >= 5000 ? 3 : taken >= 2500 ? 2 : 1) : null,
                repair: repairOf(c, mask),
                groups: here.get(c.id) ?? 0,
                fights: fightsOf(c.id),
            });
        }
        if (FINAL_CATALOG) {
            const finalMask = maskOfIds(FINAL_CATALOG as unknown as Catalog, done.get(FINAL_CATALOG.id) ?? []);
            const st = innommeState(masks, finalMask);
            const taken = takenOf(FINAL_CATALOG.id);
            bosses.push({
                branch: FINAL_CATALOG.id,
                open: finalOpenIn(masks),
                state: st,
                fallen: st === "repousse",
                fallen_ago: st === "repousse" ? fallOf(FINAL_CATALOG.id) : null,
                health: st === "repousse" ? 0 : st === "ouvert" ? BOSS_UNITS - taken : null,
                phase: null,
                repair: null,
                groups: here.get(FINAL_CATALOG.id) ?? 0,
                fights: fightsOf(FINAL_CATALOG.id),
            });
        }
    } else {
        for (const c of CATALOGS) {
            const giga = c.objectives.find((o) => o.role === "gigaboss");
            const fallen = !!giga && !!done.get(c.id)?.has(giga.id);
            const list = fightsOf(c.id);
            bosses.push({
                branch: c.id,
                open: true,
                fallen,
                fallen_ago: fallen ? firstFall(c.id) : null,
                // The server never knows an Asterion gigaboss's health: its best phase only (each instance fights its own).
                health: fallen ? 0 : null,
                phase: fallen ? null : list.reduce<number | null>((n, f) => (f.fallen ? n : Math.max(n ?? 0, f.phase)), null),
                groups: here.get(c.id) ?? 0,
                fights: list,
            });
        }
        const h = await heartStatusOf(db, e.id);
        if (HEART) {
            let fallenAgo: number | null = null;
            if (h.fallen) {
                const at = await db
                    .prepare("SELECT accepted_at FROM raid_branch_objectives WHERE event_id = ?1 AND branch = ?2 AND objective_id = ?3")
                    .bind(e.id, HEART.id, HEART_OBJECTIVE)
                    .first<{ accepted_at: string }>();
                fallenAgo = agoOf(at?.accepted_at, now);
            }
            bosses.push({
                branch: HEART.id,
                open: h.open || h.fallen,
                fallen: h.fallen,
                fallen_ago: fallenAgo,
                health: h.health,
                phase: h.fallen ? null : h.phase,
                groups: here.get(HEART.id) ?? 0,
                fights: fightsOf(HEART.id),
            });
        }
        heart = h;
    }

    return json(ctx, {
        server_time: now,
        raid: horloger ? HORLOGER_RAID : "asterion",
        event: { id: e.id, starts_at: e.starts_at, ends_at: e.ends_at },
        clan_tag: clan.tag,
        my: { group: placed?.group_no ?? 0 },
        groups: [...groups.values()].sort((a, b) => a.group - b.group),
        bosses,
        heart,
    });
}
