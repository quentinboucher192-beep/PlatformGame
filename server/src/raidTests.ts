// 2.80: an administrator's test of Asterion played with invited players (docs/RAIDS.md « Tester avec des joueurs invités »).
//
// ADMINISTRATION › Raids › « Tester Asterion » (one zone, or the whole raid simulated) stays local and
// offline while nobody is invited. With invited players, the test becomes a relayed TEST (raid_tests,
// migration 0195): a CoopRoom marked as a test (coop.ts, `test`), the administrator on seat 0, each
// invited player on another seat once they accepted. Every computer of the test builds the same test
// from its settings (`config`, checked here) and plays the same steps: the simulated players are
// computed by every computer alike, the relay gives the real players' frames and, at a step
// (TEST_SEATS), where each one plays (group, seat of the test) and whether they are invincible.
//
// * Only an active administrator creates a test, invites, cancels, changes a player's group or
//   « Invincible », and ends it — the session's role, checked on every request (requireAdminRole: for
//   anyone else the routes do not exist). The actor is always the session, never an id of the body.
// * An invitation goes to a player connected now (their presence, shown), never one blocked either way;
//   rate-limited; it lasts 3 minutes (INVITE_TTL_MS), or until the test ends; the player accepts or
//   declines it. Only the administrator and the players who accepted reach the relay of the test.
// * A real player takes the seat of a simulated one in their group, never one more than the group's
//   seats; a group full of real players refuses another one.
// * Version: an invited game must have the test's fingerprint (the game's version, the rules of the
//   simulation and of the titan): another one is refused with a clear message.
// * 2.144 (migration 0312): the test exists from the first invitation sent from its settings, in its LOBBY (started_at
//   NULL): its invitations arrive at once and last until the launch (LOBBY_TTL_MS at most); the players who accept wait
//   in its lobby (their game builds the test and says « prêt »), everyone starts at step 0 when the administrator
//   launches it (/launch). A player who accepts after the launch waits for the next one (the administrator relaunches
//   the test with them, coop.ts TEST_RELAUNCH): never the history. A lobby whose settings were left (no sign of
//   life from them for LOBBY_IDLE_MS) ends, and in any case LOBBY_TTL_MS after its creation.
// * A test never counts: no raid instance, no member, no report (raidZones.ts refuses any report that
//   names a test), no contribution, reward, ranking or progress of the titan.

import { requireAuth } from "./auth";
import { requireAdminRole } from "./adminRoles";
import { MAX_RAID_PLAYERS, TEST_NONE, ask, stub } from "./coop";
import { PRESENCE_TIMEOUT_MS, presenceOf } from "./friends";
import { setChatHeaders } from "./raidChat";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { notify } from "./notifications";
import { RULES, rateLimit } from "./ratelimit";
import { Validator, likePrefix, normalizeUsername, paging, queryString } from "./validate";
import { HORLOGER_RAID } from "./raidHorlogerCatalog";
import { stampInvited } from "./invitationPulse";

/** 2.144: an invitation sent while the test waits in its lobby lasts until the launch, this long at most; a lobby ends
 * this long after its creation if not launched. */
export const LOBBY_TTL_MS = 30 * 60 * 1000;
/** 2.144: a lobby whose administrator gave no sign of life as long (their settings poll it every 3 s: closed, left)
 * ends, its invitations with it. */
export const LOBBY_IDLE_MS = 3 * 60 * 1000;
/** 2.144: the administrator's sign of life is written at most this often. */
const ACTIVE_WRITE_MS = 60 * 1000;
/** An invitation is valid this long (or until the test ends). */
export const INVITE_TTL_MS = 3 * 60 * 1000;
/** Real players invited at once at most (the relay's seats, the administrator's aside). */
export const MAX_GUESTS = MAX_RAID_PLAYERS - 1;
/** §41 (titan 16): the full raid's simulation, as a real raid: always seven groups, 14 to 56 players spread over them. */
export const SIM_GROUPS = 7;
export const SIM_MIN_PLAYERS = 14;
export const SIM_MAX_PLAYERS = 56;
/** Raid 2 « L'Horloger » (docs/HORLOGER.md §22): its simulation, 8 to 56 players in groups of 8 complete (the last the rest),
 *  as the game's catalogue says (data/raids/horloger_body.json « simulation »). */
export const HORLOGER_SIM_GROUP = 8;
export const HORLOGER_SIM_MIN_PLAYERS = 8;

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const FINGERPRINT_RE = /^[A-Za-z0-9._:|+-]{8,64}$/;
const BRANCH_RE = /^[a-z0-9_]{1,40}$/;

type Mode = "zone" | "raid";

interface TestRow {
    id: string;
    admin_id: string;
    mode: Mode;
    config: string;
    fingerprint: string;
    groups: number;
    seats: number;
    status: "open" | "ended";
    created_at: string;
    ended_at: string | null;
    /** 2.144 (migration 0312): launched (NULL: in its lobby), and the administrator's last sign of life in it. */
    started_at?: string | null;
    active_at?: string | null;
    /** 2.144: the revision of its settings (each change in its lobby raises it; its relay's level id « raid_test:<rev> »). */
    config_rev?: number;
}

interface InvitationRow {
    test_id: string;
    player_id: string;
    group_no: number;
    invincible: number;
    status: string;
    created_at: string;
    expires_at: string;
    answered_at: string | null;
    /** 0305: when the invited player's game first received the invitation. */
    seen_at?: string | null;
    username: string | null;
    role: string | null;
}

/** The status as the player sees it now (a pending invitation past its time is expired). */
function statusOf(r: Pick<InvitationRow, "status" | "expires_at">, now: string): string {
    return r.status === "pending" && r.expires_at < now ? "expired" : r.status;
}

function invitationJson(r: InvitationRow, now: string) {
    return {
        player: { id: r.player_id, username: r.username ?? "", role: r.role === "admin" ? "admin" : "player" },
        group: r.group_no,
        invincible: r.invincible === 1,
        status: statusOf(r, now),
        created_at: r.created_at,
        expires_at: r.expires_at,
        answered_at: r.answered_at,
        // 0305: the invited player's game has it (its banner, its window): « reçue par son jeu ».
        seen_at: r.seen_at ?? null,
    };
}

function testJson(t: TestRow) {
    return {
        id: t.id,
        mode: t.mode,
        config: JSON.parse(t.config) as Record<string, unknown>,
        fingerprint: t.fingerprint,
        groups: t.groups,
        seats: t.seats,
        status: t.status,
        created_at: t.created_at,
        ended_at: t.ended_at,
        // 2.144: still in its lobby (before « Lancer »), or when it was launched.
        lobby: t.status === "open" && !t.started_at,
        started_at: t.started_at ?? null,
        config_rev: t.config_rev ?? 0,
    };
}

type RaidId = "asterion" | typeof HORLOGER_RAID;

/**
 * The raid a test plays: the whole raid's simulation names it (`raid`, absent: Asterion); a zone, by its
 * branch (Asterion's are « asterion_* »; the Horloger's worlds « horloger_* » and its trial arenas « essai_* »).
 */
export function raidOfTest(mode: Mode, config: Record<string, unknown>): RaidId {
    if (mode === "raid") return config.raid === HORLOGER_RAID ? HORLOGER_RAID : "asterion";
    const branch = typeof config.branch === "string" ? config.branch : "";
    return branch.startsWith("asterion_") || branch === "" ? "asterion" : HORLOGER_RAID;
}

/** « Asterion », « L'Horloger »: the raid's name as the game shows it. */
function raidName(raid: RaidId): string {
    return raid === HORLOGER_RAID ? "L'Horloger" : "Asterion";
}

/**
 * « Asterion · une zone », « L'Horloger · raid complet simulé »: what the invitation says of the test (never a
 * text of the game; a game before 0305 shows it as it is, a newer one reads `raid` and `mode`).
 */
function summary(mode: Mode, raid: RaidId): string {
    return `${raidName(raid)} · ${mode === "zone" ? "une zone" : "raid complet simulé"}`;
}

/**
 * The settings of a test, checked field by field and written again by the server (bounded numbers,
 * booleans, a branch id): every computer of the test builds the same test from them.
 */
function readConfig(mode: Mode, raw: unknown, fail: (m: string) => never): { config: Record<string, unknown>; groups: number; seats: number } {
    if (!raw || typeof raw !== "object" || Array.isArray(raw)) fail("objet attendu");
    const c = raw as Record<string, unknown>;
    const common = ["skill", "invincible", "bots_invincible", "difficulty"];
    const keys = mode === "zone" ? [...common, "branch", "zone", "players", "start_phase", "parts", "relics"] : [...common, "players", "full_groups", "raid"];
    const v = new Validator(c, keys);
    const out: Record<string, unknown> = {};
    out.skill = v.int("skill", { min: 0, max: 2 });
    out.invincible = v.bool("invincible");
    out.bots_invincible = v.bool("bots_invincible", { optional: true }) ?? false;
    out.difficulty = v.int("difficulty", { min: 1, max: 5, optional: true }) ?? 3; // titan 13: « Difficulté » of the test
    let groups = 1;
    let seats = 2;
    if (mode === "zone") {
        out.branch = v.str("branch", { min: 1, max: 40, pattern: BRANCH_RE });
        out.zone = v.int("zone", { min: -1, max: 64 });
        out.players = v.int("players", { min: 1, max: MAX_RAID_PLAYERS });
        out.start_phase = v.int("start_phase", { min: 1, max: 7 }); // 2.134: l'Innommé (the end of raid 2) has seven phases
        out.parts = v.int("parts", { min: 0, max: 127 });
        out.relics = v.int("relics", { min: 0, max: 7 });
        seats = (out.players as number | undefined) ?? 1;
    } else {
        // Raid 2: the raid simulated (absent: Asterion, as every game before it writes it).
        const raid = v.str("raid", { min: 1, max: 40, pattern: BRANCH_RE, optional: true }) ?? "asterion";
        if (raid !== "asterion" && raid !== HORLOGER_RAID) v.fail("raid", "raid inconnu");
        const horloger = raid === HORLOGER_RAID;
        if (horloger) out.raid = raid;
        // §41: the raid's players (14 to 56, the administrator's place counted) spread over seven groups (2 to 8 each);
        // raid 2: 8 to 56 in groups of 8 complete, the last the rest.
        out.players = v.int("players", { min: horloger ? HORLOGER_SIM_MIN_PLAYERS : SIM_MIN_PLAYERS, max: SIM_MAX_PLAYERS });
        // 2.77.3 (« Joueurs par groupe »): the administrator's place of the other groups played by a simulated player too.
        out.full_groups = v.bool("full_groups", { optional: true }) ?? false;
        const players = (out.players as number | undefined) ?? SIM_MIN_PLAYERS;
        if (horloger) {
            groups = Math.max(1, Math.ceil(players / HORLOGER_SIM_GROUP));
            seats = Math.min(MAX_RAID_PLAYERS, players - HORLOGER_SIM_GROUP * (groups - 1)); // the last group's places (the smallest)
        } else {
            groups = SIM_GROUPS;
            seats = Math.min(MAX_RAID_PLAYERS, Math.floor(players / SIM_GROUPS)); // the smallest group's places
        }
    }
    if (v.errors.length) fail(v.errors.map((e) => `${e.field} : ${e.message}`).join(", "));
    return { config: out, groups, seats };
}

async function testOf(ctx: Ctx, id: string): Promise<TestRow | null> {
    if (!ID_RE.test(id)) return null;
    const t = await ctx.env.DB.prepare("SELECT * FROM raid_tests WHERE id = ?1").bind(id).first<TestRow>();
    // 2.144: a lobby its administrator left (their settings closed without ending it) or too old ends.
    if (
        t &&
        t.status === "open" &&
        !t.started_at &&
        (Date.parse(t.active_at ?? t.created_at) < Date.now() - LOBBY_IDLE_MS || Date.parse(t.created_at) < Date.now() - LOBBY_TTL_MS)
    ) {
        await endTestNow(ctx, t.id);
        return { ...t, status: "ended", ended_at: nowIso() };
    }
    return t;
}

/** 2.144: the administrator's sign of life in the test's lobby (written at most once a minute). */
async function stampActive(ctx: Ctx, t: TestRow): Promise<void> {
    if (t.status !== "open" || t.started_at || Date.parse(t.active_at ?? t.created_at) > Date.now() - ACTIVE_WRITE_MS) return;
    await ctx.env.DB.prepare("UPDATE raid_tests SET active_at = ?2 WHERE id = ?1").bind(t.id, nowIso()).run();
}

/** The administrator's own test, still open (another administrator's does not exist for them). */
async function ownOpenTest(ctx: Ctx, me: string): Promise<TestRow> {
    const t = await testOf(ctx, ctx.params.testId ?? "");
    if (!t || t.admin_id !== me) throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    if (t.status !== "open") throw Errors.conflict("RAID_TEST_ENDED", "Ce test est terminé.");
    return t;
}

async function invitationsOf(ctx: Ctx, testId: string): Promise<InvitationRow[]> {
    const rows = await ctx.env.DB.prepare(
        `SELECT i.*, p.username, p.role FROM raid_test_invitations i LEFT JOIN players p ON p.id = i.player_id
         WHERE i.test_id = ?1 ORDER BY i.created_at, i.player_id`,
    )
        .bind(testId)
        .all<InvitationRow>();
    return rows.results;
}

/** The test ends: its pending invitations expire, its relay tells every game (nothing is kept). */
async function endTestNow(ctx: Ctx, id: string): Promise<void> {
    const now = nowIso();
    await ctx.env.DB.batch([
        ctx.env.DB.prepare("UPDATE raid_tests SET status = 'ended', ended_at = COALESCE(ended_at, ?2) WHERE id = ?1").bind(id, now),
        ctx.env.DB.prepare("UPDATE raid_test_invitations SET status = 'expired' WHERE test_id = ?1 AND status = 'pending'").bind(id),
    ]);
    await ask(ctx.env, id, "/test-end", {});
}

/**
 * Whether `group` of the test has a seat for one more real player (`except`: a player already counted
 * there who moves), and the test one more guest: the invitations pending or accepted.
 */
async function checkRoom(ctx: Ctx, t: TestRow, group: number, except: string): Promise<void> {
    const now = nowIso();
    const rows = await ctx.env.DB.prepare(
        `SELECT player_id, group_no FROM raid_test_invitations WHERE test_id = ?1 AND player_id <> ?2
           AND (status = 'accepted' OR (status = 'pending' AND expires_at >= ?3))`,
    )
        .bind(t.id, except, now)
        .all<{ player_id: string; group_no: number }>();
    if (rows.results.length >= MAX_GUESTS) throw Errors.conflict("RAID_TEST_FULL", `Un test reçoit ${MAX_GUESTS} joueurs invités au plus.`);
    const inGroup = rows.results.filter((r) => r.group_no === group).length;
    if (inGroup >= t.seats - 1)
        throw Errors.conflict(
            "RAID_TEST_GROUP_FULL",
            t.seats <= 1
                ? "Aucun joueur simulé à remplacer : ajoutez-en au moins un avant d'inviter."
                : "Ce groupe n'a plus de joueur simulé à remplacer : choisissez-en un autre.",
        );
}

// ------------------------------------------------------------------ the administrator

/**
 * POST /admin/raid-tests {mode: "zone" | "raid", config, fingerprint}: a relayed test, its relay made
 * at once. An older open test of the same administrator ends. 2.144: made at the first invitation sent from the
 * test's settings: it waits in its lobby until the administrator launches it (/launch).
 */
export async function create(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.raidTestCreate, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["mode", "config", "fingerprint"]);
    const mode = v.oneOf("mode", ["zone", "raid"] as const);
    const fingerprint = v.str("fingerprint", { min: 8, max: 64, pattern: FINGERPRINT_RE });
    v.done();
    const { config, groups, seats } = readConfig(mode!, body.config, (m) => {
        v.fail("config", m);
        v.done();
        throw new Error("unreachable");
    });
    const db = ctx.env.DB;
    const open = await db.prepare("SELECT id FROM raid_tests WHERE admin_id = ?1 AND status = 'open'").bind(me).all<{ id: string }>();
    for (const r of open.results) await endTestNow(ctx, r.id);
    const id = crypto.randomUUID();
    const now = nowIso();
    await db
        .prepare(
            `INSERT INTO raid_tests (id, admin_id, mode, config, fingerprint, groups, seats, status, created_at, active_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, 'open', ?8, ?8)`,
        )
        .bind(id, me, mode, JSON.stringify(config), fingerprint, groups, seats, now)
        .run();
    await ask(ctx.env, id, "/create", {
        id,
        host: me,
        host_name: auth.player.username,
        level: { source: "raid_test", id: "raid_test", hash: fingerprint, title: raidOfTest(mode!, config) === HORLOGER_RAID ? "Test de L'Horloger" : "Test d'Asterion" },
        test: { test_id: id, groups, seats, invincible: config.invincible === true },
    });
    const row = (await testOf(ctx, id))!;
    return json(ctx, { test: testJson(row), invitations: [] }, { status: 201 });
}

/** GET /admin/raid-tests/{testId}: my test, its invitations and where each real player plays now. */
export async function get(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const t = await testOf(ctx, ctx.params.testId ?? "");
    if (!t || t.admin_id !== auth.player.id) throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    await stampActive(ctx, t);
    return json(ctx, await testView(ctx, t, true));
}

/** 2.144: where the test's real players are now, as its relay says (its lobby, its game, those waiting for a launch). */
interface RoomView {
    started: boolean;
    places: { player_id: string; group: number; game_seat: number; connected: boolean; absent: boolean }[];
    lobby: { player_id: string; connected: boolean; ready: boolean }[];
    waiting: string[];
}

async function roomView(ctx: Ctx, t: TestRow): Promise<RoomView> {
    const out: RoomView = { started: false, places: [], lobby: [], waiting: [] };
    if (t.status !== "open") return out;
    const st = await ask<{
        started: boolean;
        seats: { seat: number; player_id: string; connected: boolean; absent: boolean; vacant: boolean; ready?: boolean }[];
        waiting?: { player_id: string }[];
        test: { places: { seat: number; player_id: string; group: number; game_seat: number }[] } | null;
    }>(ctx.env, t.id, "/status");
    out.started = !!st.started;
    out.places = (st.test?.places ?? [])
        .filter((p) => p.player_id && p.group !== TEST_NONE)
        .map((p) => {
            const s = st.seats.find((x) => x.seat === p.seat);
            return { player_id: p.player_id, group: p.group, game_seat: p.game_seat, connected: !!s?.connected, absent: !!s?.absent };
        });
    if (!st.started) out.lobby = st.seats.filter((s) => s.player_id).map((s) => ({ player_id: s.player_id, connected: s.connected, ready: !!s.ready }));
    out.waiting = (st.waiting ?? []).map((w) => w.player_id);
    return out;
}

/**
 * The test and its invitations as its administrator sees them (`admin`), or as one of its players sees them: never an
 * account id of another player then, only their names, groups and states.
 */
async function testView(ctx: Ctx, t: TestRow, admin: boolean) {
    const now = nowIso();
    const rows = await invitationsOf(ctx, t.id);
    const room = await roomView(ctx, t);
    const invitations = rows.map((r) => {
        const where = room.places.find((p) => p.player_id === r.player_id);
        const inLobby = room.lobby.find((p) => p.player_id === r.player_id);
        const base = invitationJson(r, now);
        const live = {
            playing: where ? { group: where.group, seat: where.game_seat, connected: where.connected && !where.absent } : null,
            // 2.144: in the lobby (its game connected, the test built and its images loaded: « prêt »), or waiting for the
            // next launch (accepted after it).
            lobby: inLobby ? { connected: inLobby.connected, ready: inLobby.ready } : null,
            waiting: room.waiting.includes(r.player_id),
        };
        return admin
            ? { ...base, ...live }
            : { player: { username: base.player.username }, group: base.group, status: base.status, ...live };
    });
    const adminName = admin ? "" : ((await ctx.env.DB.prepare("SELECT username FROM players WHERE id = ?1").bind(t.admin_id).first<{ username: string }>())?.username ?? "");
    const adminLobby = room.lobby.find((p) => p.player_id === t.admin_id);
    return {
        server_time: now,
        test: {
            ...testJson(t),
            ...(admin ? {} : { admin: { username: adminName, connected: !!adminLobby?.connected || room.places.some((p) => p.player_id === t.admin_id && p.connected) } }),
            raid: raidOfTest(t.mode, JSON.parse(t.config) as Record<string, unknown>),
            started: room.started || !!t.started_at,
        },
        invitations,
    };
}

/**
 * POST /admin/raid-tests/{testId}/config {mode, config, fingerprint}: 2.144, the test's settings changed while it waits
 * in its lobby: the games waiting in it build it again (its relay's LOBBY carries the new fingerprint). Refused once
 * launched, or when its invited players no longer fit its groups.
 */
export async function config(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const t = await ownOpenTest(ctx, me);
    await rateLimit(ctx, RULES.adminWrite, "player:" + me);
    if (t.started_at) throw Errors.conflict("RAID_TEST_STARTED", "Ce test est déjà lancé : ses réglages ne changent plus.");
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["mode", "config", "fingerprint"]);
    const mode = v.oneOf("mode", ["zone", "raid"] as const);
    const fingerprint = v.str("fingerprint", { min: 8, max: 64, pattern: FINGERPRINT_RE });
    v.done();
    const read = readConfig(mode!, body.config, (m) => {
        v.fail("config", m);
        v.done();
        throw new Error("unreachable");
    });
    const now = nowIso();
    const live = (await invitationsOf(ctx, t.id)).filter((r) => {
        const st = statusOf(r, now);
        return st === "pending" || st === "accepted";
    });
    for (const r of live) {
        const g = r.group_no < read.groups ? r.group_no : 0;
        if (live.filter((x) => (x.group_no < read.groups ? x.group_no : 0) === g).length > read.seats - 1)
            throw Errors.conflict("RAID_TEST_GROUP_FULL", "Ces réglages n'ont plus assez de joueurs simulés à remplacer pour les joueurs invités.");
    }
    const db = ctx.env.DB;
    await db
        .prepare(
            "UPDATE raid_tests SET mode = ?2, config = ?3, fingerprint = ?4, groups = ?5, seats = ?6, active_at = ?7, config_rev = config_rev + 1 WHERE id = ?1",
        )
        .bind(t.id, mode, JSON.stringify(read.config), fingerprint, read.groups, read.seats, now)
        .run();
    for (const r of live)
        if (r.group_no >= read.groups) {
            await db.prepare("UPDATE raid_test_invitations SET group_no = 0 WHERE test_id = ?1 AND player_id = ?2").bind(t.id, r.player_id).run();
            await ask(ctx.env, t.id, "/test-place", { player_id: r.player_id, group: 0, invincible: r.invincible === 1 });
        }
    const after = (await testOf(ctx, t.id))!;
    await ask(ctx.env, t.id, "/test-config", {
        hash: fingerprint,
        title: raidOfTest(mode!, read.config) === HORLOGER_RAID ? "Test de L'Horloger" : "Test d'Asterion",
        rev: after.config_rev ?? 0,
    });
    return json(ctx, await testView(ctx, after, true));
}

/**
 * POST /admin/raid-tests/{testId}/launch {fingerprint}: 2.144, the administrator launches the test waiting in its lobby
 * (their game then starts its relay: every game in the lobby at step 0). Its invitations not answered yet last
 * INVITE_TTL_MS from now (an invitation accepted after the launch waits for the next one).
 */
export async function launch(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const t = await ownOpenTest(ctx, me);
    await rateLimit(ctx, RULES.adminWrite, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["fingerprint"]);
    const fingerprint = v.str("fingerprint", { min: 8, max: 64, pattern: FINGERPRINT_RE })!;
    v.done();
    if (fingerprint !== t.fingerprint) throw Errors.conflict("RAID_TEST_CHANGED", "Les réglages du test ont changé : relancez-le depuis ses réglages.");
    if (!t.started_at) {
        const now = nowIso();
        const until = new Date(Date.now() + INVITE_TTL_MS).toISOString();
        await ctx.env.DB.batch([
            ctx.env.DB.prepare("UPDATE raid_tests SET started_at = ?2 WHERE id = ?1 AND started_at IS NULL").bind(t.id, now),
            ctx.env.DB.prepare("UPDATE raid_test_invitations SET expires_at = ?2 WHERE test_id = ?1 AND status = 'pending' AND expires_at > ?2").bind(t.id, until),
        ]);
    }
    return json(ctx, await testView(ctx, (await testOf(ctx, t.id))!, true));
}

/**
 * GET /admin/raid-test-players?q=&test=&limit=&offset=: the players connected now (their presence, shown
 * and fresh), active, never me nor a player blocked either way, by name (`q`, anywhere in it); with
 * `test`, those already invited to it (waiting or accepted) are left out. Administrators are listed too.
 */
export async function players(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const page = paging(ctx.url, 30, 50);
    const q = queryString(ctx.url, "q", /^[A-Za-z0-9_.-]{1,20}$/);
    const test = queryString(ctx.url, "test", ID_RE);
    const now = nowIso();
    const binds: unknown[] = [me, new Date(Date.now() - PRESENCE_TIMEOUT_MS).toISOString()];
    const where = [
        "p.account_status = 'active'",
        "p.id <> ?1",
        "p.presence_state IS NOT NULL",
        "p.presence_at >= ?2",
        "p.presence_visible = 1",
        "NOT EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id = p.id) OR (b.player_id = p.id AND b.blocked_id = ?1))",
    ];
    if (q) {
        binds.push("%" + likePrefix(normalizeUsername(q)));
        where.push(`p.username_normalized LIKE ?${binds.length} ESCAPE '\\'`);
    }
    if (test) {
        binds.push(test, now);
        where.push(
            `NOT EXISTS (SELECT 1 FROM raid_test_invitations i WHERE i.test_id = ?${binds.length - 1} AND i.player_id = p.id
               AND (i.status = 'accepted' OR (i.status = 'pending' AND i.expires_at >= ?${binds.length})))`,
        );
    }
    const cond = where.join(" AND ");
    const count = await ctx.env.DB.prepare(`SELECT COUNT(*) AS n FROM players p WHERE ${cond}`)
        .bind(...binds)
        .first<{ n: number }>();
    binds.push(page.limit + 1, page.offset);
    const rows = await ctx.env.DB.prepare(
        `SELECT p.id, p.username, p.role, p.presence_state, p.presence_at, p.presence_visible FROM players p WHERE ${cond}
         ORDER BY p.username_normalized, p.id LIMIT ?${binds.length - 1} OFFSET ?${binds.length}`,
    )
        .bind(...binds)
        .all<{ id: string; username: string; role: string | null; presence_state: string | null; presence_at: string | null; presence_visible: number }>();
    const list = rows.results.slice(0, page.limit);
    return json(ctx, {
        players: list.map((p) => ({ id: p.id, username: p.username, role: p.role === "admin" ? "admin" : "player", presence: presenceOf(p) })),
        total: count?.n ?? 0,
        offset: page.offset,
        has_more: rows.results.length > page.limit,
    });
}

/**
 * POST /admin/raid-tests/{testId}/invitations {player_id, group?, invincible?}: invites a player connected
 * now (an administrator or not) to my open test, in a group (the whole raid's simulation; 0 for a zone),
 * « Invincible » or not. They are told (a notification) and answer within 3 minutes.
 */
export async function invite(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const t = await ownOpenTest(ctx, me);
    await rateLimit(ctx, RULES.raidTestInvite, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["player_id", "group", "invincible"]);
    const target = v.str("player_id", { min: 36, max: 36, pattern: ID_RE })!;
    const group = v.int("group", { min: 0, max: t.groups - 1, optional: true }) ?? 0;
    const invincible = v.bool("invincible", { optional: true }) ?? false;
    v.done();
    if (target === me) throw Errors.conflict("RAID_TEST_SELF", "Vous êtes déjà dans votre test.");
    const db = ctx.env.DB;
    const p = await db
        .prepare(
            `SELECT p.id, p.username, p.role, p.account_status, p.presence_state, p.presence_at, p.presence_visible,
                    EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id = ?2) OR (b.player_id = ?2 AND b.blocked_id = ?1)) AS blocked
             FROM players p WHERE p.id = ?2`,
        )
        .bind(me, target)
        .first<{ id: string; username: string; role: string | null; account_status: string; presence_state: string | null; presence_at: string | null; presence_visible: number; blocked: number }>();
    if (!p || p.account_status !== "active") throw Errors.notFound("PLAYER_NOT_FOUND", "Joueur introuvable.");
    if (p.blocked) throw Errors.forbidden("RAID_TEST_BLOCKED", "Ce joueur ne peut pas être invité.");
    const presence = presenceOf(p);
    if (presence !== "online" && presence !== "away") throw Errors.conflict("PLAYER_OFFLINE", "Ce joueur n'est plus connecté.");
    await checkRoom(ctx, t, group, target);
    const now = nowIso();
    // 2.144: in the test's lobby an invitation lasts until the launch (LOBBY_TTL_MS at most). A test its relay started
    // without /launch (a game before 2.144 starts it at once) is launched.
    let started = !!t.started_at;
    if (!started && (await ask<{ started: boolean }>(ctx.env, t.id, "/status")).started) {
        started = true;
        await db.prepare("UPDATE raid_tests SET started_at = ?2 WHERE id = ?1 AND started_at IS NULL").bind(t.id, now).run();
    }
    const expires = new Date(Date.now() + (started ? INVITE_TTL_MS : LOBBY_TTL_MS)).toISOString();
    // Once per player and test: again after a refusal, a cancellation or an expiry, never over a valid one.
    const res = await db
        .prepare(
            `INSERT INTO raid_test_invitations (test_id, player_id, group_no, invincible, status, created_at, expires_at)
             VALUES (?1, ?2, ?3, ?4, 'pending', ?5, ?6)
             ON CONFLICT (test_id, player_id) DO UPDATE SET group_no = ?3, invincible = ?4, status = 'pending', created_at = ?5, expires_at = ?6, answered_at = NULL, seen_at = NULL
             WHERE raid_test_invitations.status IN ('declined', 'expired', 'cancelled')
                OR (raid_test_invitations.status = 'pending' AND raid_test_invitations.expires_at < ?5)`,
        )
        .bind(t.id, target, group, invincible ? 1 : 0, now, expires)
        .run();
    if (!res.meta.changes) throw Errors.conflict("RAID_TEST_ALREADY_INVITED", "Ce joueur est déjà invité à ce test.");
    await ask(ctx.env, t.id, "/test-place", { player_id: target, group, invincible });
    // Told within seconds (its game's pulse), even when it muted the notifications of the raids: the invitation is
    // answered from the game (its banner, its pause menu, COOPÉRATION), the notification is only its trace in the list.
    await stampInvited(ctx, [target], now);
    const raid = raidOfTest(t.mode, JSON.parse(t.config) as Record<string, unknown>);
    await notify(ctx, target, "raid", { actor: me, data: { event: "test_invite", test_id: t.id, mode: t.mode, raid, title: summary(t.mode, raid) } });
    const row = (await invitationsOf(ctx, t.id)).find((r) => r.player_id === target)!;
    return json(ctx, { invitation: invitationJson(row, now) }, { status: 201 });
}

/**
 * PATCH /admin/raid-tests/{testId}/invitations/{playerId} {invincible?, group?}: a player's « Invincible »
 * or group, before or during the test: the relay gives it to every computer from its next step.
 */
export async function update(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const t = await ownOpenTest(ctx, me);
    await rateLimit(ctx, RULES.adminWrite, "player:" + me);
    const target = ctx.params.playerId ?? "";
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["invincible", "group"]);
    const invincible = v.bool("invincible", { optional: true });
    const group = v.int("group", { min: 0, max: t.groups - 1, optional: true });
    v.done();
    const now = nowIso();
    const cur = (await invitationsOf(ctx, t.id)).find((r) => r.player_id === target);
    const st = cur ? statusOf(cur, now) : "";
    if (!cur || (st !== "pending" && st !== "accepted")) throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    const g = group ?? cur.group_no;
    const inv = invincible ?? cur.invincible === 1;
    if (g !== cur.group_no) await checkRoom(ctx, t, g, target);
    await ctx.env.DB.prepare("UPDATE raid_test_invitations SET group_no = ?3, invincible = ?4 WHERE test_id = ?1 AND player_id = ?2")
        .bind(t.id, target, g, inv ? 1 : 0)
        .run();
    await ask(ctx.env, t.id, "/test-place", { player_id: target, group: g, invincible: inv });
    return json(ctx, { invitation: invitationJson({ ...cur, group_no: g, invincible: inv ? 1 : 0 }, now) });
}

/**
 * DELETE /admin/raid-tests/{testId}/invitations/{playerId}: cancels an invitation (waiting or accepted):
 * a player in the test leaves it at once, a simulated player takes the seat back.
 */
export async function cancel(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const t = await ownOpenTest(ctx, me);
    await rateLimit(ctx, RULES.adminWrite, "player:" + me);
    const target = ctx.params.playerId ?? "";
    const now = nowIso();
    const res = await ctx.env.DB.prepare(
        "UPDATE raid_test_invitations SET status = 'cancelled', answered_at = ?3 WHERE test_id = ?1 AND player_id = ?2 AND status IN ('pending', 'accepted')",
    )
        .bind(t.id, target, now)
        .run();
    if (!res.meta.changes) throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    await ask(ctx.env, t.id, "/test-kick", { player_id: target });
    const row = (await invitationsOf(ctx, t.id)).find((r) => r.player_id === target)!;
    return json(ctx, { invitation: invitationJson(row, now) });
}

/**
 * POST /admin/raid-tests/{testId}/seat {group}: the administrator's own place in the whole raid's
 * simulation (a group's free place, or -1: watching), given to every computer from the next step.
 */
export async function seat(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const me = auth.player.id;
    const t = await ownOpenTest(ctx, me);
    await rateLimit(ctx, RULES.adminWrite, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["group"]);
    const group = v.int("group", { min: -1, max: t.mode === "zone" ? 0 : t.groups - 1 })!;
    v.done();
    const config = JSON.parse(t.config) as { invincible?: boolean };
    await ask(ctx.env, t.id, "/test-place", { player_id: me, group, invincible: config.invincible === true });
    return json(ctx, { group });
}

/** POST /admin/raid-tests/{testId}/end: the administrator ends the test (they left it): every game is told. */
export async function end(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const t = await testOf(ctx, ctx.params.testId ?? "");
    if (!t || t.admin_id !== auth.player.id) throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    if (t.status === "open") await endTestNow(ctx, t.id);
    return json(ctx, { ended: true });
}

// ------------------------------------------------------------------ the invited players

interface PendingRow {
    test_id: string;
    mode: Mode;
    config: string;
    fingerprint: string;
    group_no: number;
    invincible: number;
    created_at: string;
    expires_at: string;
    admin_id: string;
    admin_name: string | null;
    status: "pending" | "accepted";
    seen_at: string | null;
}

/**
 * My invitations still to answer (valid, their test open), newest first; and those I accepted of a test still
 * open (a game that lost its link, or was closed, comes back to it from the same window).
 */
export async function pendingFor(db: D1Database, me: string, limit = 5): Promise<PendingRow[]> {
    let rows: PendingRow[];
    const now = nowIso();
    try {
        rows = (
            await db
                .prepare(
                    `SELECT i.test_id, t.mode, t.config, t.fingerprint, i.group_no, i.invincible, i.created_at, i.expires_at, i.status, i.seen_at, t.admin_id,
                            p.username AS admin_name
                     FROM raid_test_invitations i JOIN raid_tests t ON t.id = i.test_id LEFT JOIN players p ON p.id = t.admin_id
                     WHERE i.player_id = ?1 AND ((i.status = 'pending' AND i.expires_at >= ?2) OR i.status = 'accepted') AND t.status = 'open'
                     ORDER BY i.created_at DESC LIMIT ?3`,
                )
                .bind(me, now, limit)
                .all<PendingRow>()
        ).results;
    } catch {
        return []; // before migrations 0195 / 0305
    }
    // 0305: my game has them now (only ever my own game asks for my invitations): the administrator sees
    // « reçue par son jeu ». Written once per invitation.
    const unseen = rows.filter((r) => r.status === "pending" && !r.seen_at).map((r) => r.test_id);
    if (unseen.length) {
        try {
            await db
                .prepare(
                    `UPDATE raid_test_invitations SET seen_at = ?3 WHERE player_id = ?1 AND test_id IN (SELECT value FROM json_each(?2))
                       AND status = 'pending' AND seen_at IS NULL`,
                )
                .bind(me, JSON.stringify(unseen), now)
                .run();
            for (const r of rows) if (unseen.includes(r.test_id)) r.seen_at = now;
        } catch {
            // the invitations are given all the same
        }
    }
    return rows;
}

function pendingJson(r: PendingRow) {
    const config = JSON.parse(r.config) as Record<string, unknown>;
    const raid = raidOfTest(r.mode, config);
    return {
        test_id: r.test_id,
        mode: r.mode,
        raid,
        title: summary(r.mode, raid),
        config,
        fingerprint: r.fingerprint,
        group: r.group_no,
        invincible: r.invincible === 1,
        admin: { id: r.admin_id, username: r.admin_name ?? "" },
        created_at: r.created_at,
        expires_at: r.expires_at,
        status: r.status,
    };
}

/** For GET /social/unread: my invitations to answer (the game tells them at once). */
export async function pendingSummary(db: D1Database, me: string) {
    return (await pendingFor(db, me)).map(pendingJson);
}

/** GET /raid-tests/invitations: my invitations to a test still to answer. */
export async function invitations(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    return json(ctx, { server_time: nowIso(), invitations: (await pendingFor(ctx.env.DB, auth.player.id, 10)).map(pendingJson) });
}

async function myInvitation(ctx: Ctx, me: string): Promise<{ t: TestRow; inv: InvitationRow }> {
    const t = await testOf(ctx, ctx.params.testId ?? "");
    const inv = t ? (await invitationsOf(ctx, t.id)).find((r) => r.player_id === me) : undefined;
    if (!t || !inv || inv.status === "cancelled") throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    if (t.status !== "open") throw Errors.conflict("RAID_TEST_ENDED", "Ce test est terminé.");
    return { t, inv };
}

/**
 * POST /raid-tests/{testId}/accept {fingerprint}: I accept (an administrator or not). My game must
 * have the test's fingerprint (the same version and rules); then I may reach the test's relay.
 */
export async function accept(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.raidWrite, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["fingerprint"]);
    const fingerprint = v.str("fingerprint", { min: 8, max: 64, pattern: FINGERPRINT_RE })!;
    v.done();
    const { t, inv } = await myInvitation(ctx, me);
    const now = nowIso();
    const st = statusOf(inv, now);
    if (st === "expired") throw Errors.conflict("RAID_TEST_INVITATION_EXPIRED", "Cette invitation a expiré.");
    if (st !== "pending" && st !== "accepted") throw Errors.conflict("RAID_TEST_INVITATION_ANSWERED", "Vous avez déjà refusé cette invitation.");
    if (fingerprint !== t.fingerprint)
        throw Errors.conflict(
            "RAID_TEST_VERSION",
            "Ce test se joue avec une autre version du jeu ou de ses règles : mettez le jeu à jour (vous et l'administrateur devez avoir la même version).",
            { test: t.fingerprint, yours: fingerprint },
        );
    const room = await ask<{ exists: boolean; started: boolean; test: { ended: boolean } | null }>(ctx.env, t.id, "/status");
    if (!room.exists || !room.test || room.test.ended) throw Errors.conflict("RAID_TEST_ENDED", "Ce test est terminé.");
    // 2.144: before the launch too (its lobby): the player waits in it and starts with everyone.
    await ctx.env.DB.prepare("UPDATE raid_test_invitations SET status = 'accepted', answered_at = ?3 WHERE test_id = ?1 AND player_id = ?2 AND status IN ('pending', 'accepted')")
        .bind(t.id, me, now)
        .run();
    await ask(ctx.env, t.id, "/invite", { player_id: me });
    await ask(ctx.env, t.id, "/test-place", { player_id: me, group: inv.group_no, invincible: inv.invincible === 1 });
    const admin = await ctx.env.DB.prepare("SELECT username FROM players WHERE id = ?1").bind(t.admin_id).first<{ username: string }>();
    return json(ctx, {
        test: { ...testJson(t), admin: { id: t.admin_id, username: admin?.username ?? "" }, started: room.started || !!t.started_at },
        invitation: invitationJson({ ...inv, status: "accepted", answered_at: now }, now),
    });
}

/**
 * GET /raid-tests/{testId}/lobby: 2.144, the test I accepted as its waiting room shows it — its raid and settings, its
 * administrator, the players invited (their names, groups and states, never their accounts), whether it started.
 */
export async function lobby(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.reads, "player:" + me);
    const { t, inv } = await myInvitation(ctx, me);
    if (inv.status !== "accepted") throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    const view = await testView(ctx, t, false);
    return json(ctx, { ...view, me: { group: inv.group_no, invincible: inv.invincible === 1 } });
}

/** POST /raid-tests/{testId}/leave: 2.144, I leave the test I accepted (its lobby, its waiting room): the administrator sees it. */
export async function leave(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.raidWrite, "player:" + me);
    const t = await testOf(ctx, ctx.params.testId ?? "");
    if (!t) throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    const res = await ctx.env.DB.prepare(
        "UPDATE raid_test_invitations SET status = 'declined', answered_at = ?3 WHERE test_id = ?1 AND player_id = ?2 AND status IN ('pending', 'accepted')",
    )
        .bind(t.id, me, nowIso())
        .run();
    if (!res.meta.changes) throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    if (t.status === "open") await ask(ctx.env, t.id, "/test-kick", { player_id: me });
    return json(ctx, { left: true });
}

/** POST /raid-tests/{testId}/decline: I decline (the administrator sees it). */
export async function decline(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.raidWrite, "player:" + me);
    const t = await testOf(ctx, ctx.params.testId ?? "");
    if (!t) throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    const res = await ctx.env.DB.prepare(
        "UPDATE raid_test_invitations SET status = 'declined', answered_at = ?3 WHERE test_id = ?1 AND player_id = ?2 AND status = 'pending'",
    )
        .bind(t.id, me, nowIso())
        .run();
    if (!res.meta.changes) throw Errors.notFound("RAID_TEST_INVITATION_NOT_FOUND", "Invitation introuvable.");
    return json(ctx, { declined: true });
}

/**
 * GET /raid-tests/{testId}/socket: the WebSocket of the test's game — its administrator, or a player
 * who accepted (never anyone else, the relay checks it again).
 */
export async function socket(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    if (ctx.request.headers.get("upgrade")?.toLowerCase() !== "websocket") throw new ApiError(426, "UPGRADE_REQUIRED", "Connexion WebSocket attendue.");
    const t = await testOf(ctx, ctx.params.testId ?? "");
    if (!t || t.status !== "open") throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    if (t.admin_id !== me) {
        const inv = await ctx.env.DB.prepare("SELECT status FROM raid_test_invitations WHERE test_id = ?1 AND player_id = ?2")
            .bind(t.id, me)
            .first<{ status: string }>();
        if (inv?.status !== "accepted") throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    } else if (auth.player.role !== "admin" || auth.player.account_status !== "active") {
        throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    }
    const headers = new Headers(ctx.request.headers);
    headers.set("x-player-id", me);
    headers.set("x-player-name", auth.player.username);
    headers.delete("x-raid-watch");
    setChatHeaders(headers, { label: "", member: true }); // 2.95: a test's chat (its « Groupe »: the group placed in)
    const res = await stub(ctx.env, t.id).fetch(new Request("https://coop/socket", { headers }));
    if (res.status === 403 || res.status === 404) throw Errors.notFound("RAID_TEST_NOT_FOUND", "Test introuvable.");
    return res;
}

/** Whether `id` names an administrator's test (raidZones.ts refuses any report naming one). */
export async function isTest(db: D1Database, id: string): Promise<boolean> {
    try {
        return !!(await db.prepare("SELECT 1 AS x FROM raid_tests WHERE id = ?1").bind(id).first());
    } catch {
        return false; // before migration 0195
    }
}
