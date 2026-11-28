// Clan raids « Asterion », §42 (titan 17, raidWipe.ts, docs/RAIDS.md): a group that beats its Gigaboss before the others
// FINISHED its branch: its players spectate the clan's groups still playing (every branch), until the seventh falls, a
// call for help or the raid's end. The server is the authority: it knows the group finished (its Gigaboss validated), gives
// its players spectator links and refuses anything new from its instance, and answers a call for help itself (a group of
// the clan wiped: the group that finished the earliest replaces it, whole, never where the clan still has a group).

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { Msg, WATCHER_SEAT } from "../src/coop";
import { api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { raidGroups } from "./raidGroups";
import { catalogByPart, HEART } from "../src/raidMap";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();
const H1 = "0123456789abcdef";

interface Clan {
    id: string;
    tag: string;
    players: TestPlayer[];
}

async function clan(tag: string, n: number): Promise<Clan> {
    const chief = await registerPlayer(`${tag}Chef`);
    const r = await api("POST", `${V}/clans`, { token: chief.token, body: { name: `Clan ${tag}`, tag, motto: "Ensemble.", emblem: EMBLEM, join_policy: "open" } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    const id = r.body.data.clan.id as string;
    const players = [chief];
    for (let i = 1; i < n; ++i) {
        const p = await registerPlayer(`${tag}Mem${i}`);
        expect((await api("POST", `${V}/clans/${id}/join`, { token: p.token, body: {} })).status).toBe(200);
        players.push(p);
    }
    return { id, tag, players };
}

async function runningEvent(c: Clan, endsIn = 50): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', 'asterion', 'standard', NULL, ?2, 30, ?3, ?4, 1, 0, 50, 3, '', ?5, ?5, ?5)`,
    )
        .bind(id, iso(-10), iso(-40), iso(endsIn), now)
        .run();
    await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, '', ?4, ?4)")
        .bind(id, c.id, c.players[0]!.id, now)
        .run();
    let k = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(id, p.id, c.id, new Date(Date.now() - 60000 + ++k * 10).toISOString())
            .run();
    return id;
}

/** `players` active in an instance (as its relay writes them), started 10 min ago. */
async function seat(id: string, players: TestPlayer[]) {
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(id, iso(-10), players.length).run();
    let s = 0;
    for (const p of players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at) VALUES (?1, ?2, ?3, 1, ?4, NULL)")
            .bind(id, p.id, s++, iso(-10))
            .run();
}

const report = (p: TestPlayer, instance: string, body: Record<string, unknown>) =>
    api("POST", `${V}/raids/instances/${instance}/reports`, { token: p.token, body: { kind: "objective", zone: 1, tick: 6000, hash: H1, ...body } });
const watch = (p: TestPlayer, instance: string) => api("GET", `${V}/raids/instances/${instance}/watch`, { token: p.token });

/** Every objective of a branch before its Gigaboss validated (as other groups would have done them), the Gigaboss standing. */
async function upToLair(ev: string, part: string) {
    const c = catalogByPart(part)!;
    for (const o of c.objectives)
        if (!o.optional && o.role !== "gigaboss")
            await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
                .bind(ev, c.id, o.id, new Date().toISOString())
                .run();
}

/** The Gigaboss of `part` reported by the players of `instance` (the consensus): its lair zone, its objective. */
async function beatGigaboss(ev: string, part: string, instance: string, players: TestPlayer[]) {
    await upToLair(ev, part);
    const c = catalogByPart(part)!;
    const giga = c.objectives.find((o) => o.role === "gigaboss")!;
    let last = "";
    for (const p of players) last = (await report(p, instance, { objective: giga.id, zone: giga.zone, tick: 8000 })).body.data.status;
    expect(last).toBe("accepted");
}

async function placedIn(instance: string): Promise<number> {
    return (await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_placements WHERE instance_id = ?1").bind(instance).first<{ n: number }>())!.n;
}

async function socketSeat(p: TestPlayer, instance: string): Promise<number> {
    const res = await SELF.fetch(`http://cosmic.test${V}/raids/instances/${instance}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
    });
    expect(res.status).toBe(101);
    const ws = res.webSocket!;
    const got: Uint8Array[] = [];
    ws.accept();
    ws.binaryType = "arraybuffer";
    ws.addEventListener("message", (ev) => got.push(new Uint8Array(ev.data as ArrayBuffer)));
    ws.send(Uint8Array.from([Msg.Hello, 1, 255, 4, 84, 101, 115, 116]));
    await new Promise((x) => setTimeout(x, 30));
    ws.close();
    return got.find((m) => m[0] === Msg.Welcome)![1]!;
}

describe("raids §42: a group that finished before the others spectates until the seven, a call for help or the end", () => {
    it("finished: spectator links, nothing new counts, the clan's other groups to watch; a wipe's call for help answered by the server", { timeout: 40000 }, async () => {
        const a = await clan("AUBE", 4);
        const ev = await runningEvent(a);
        const [a1, a2, a3, a4] = a.players as [TestPlayer, TestPlayer, TestPlayer, TestPlayer];
        const g = await raidGroups(ev, a.id, { bras_droit: [a1, a2], crane: [a3], bras_gauche: [a4] });
        await seat(g.bras_droit!, [a1, a2]);
        await seat(g.crane!, [a3]);
        await seat(g.bras_gauche!, [a4]);
        // Group 1 (the Crâne) beats Skullmaw first: its branch is finished, the Cœur closed.
        await beatGigaboss(ev, "crane", g.crane!, [a3]);
        // Its players spectate: a join gives a spectator link (finished), its socket only watches.
        const back = await api("POST", `${V}/raids/events/${ev}/join`, { token: a3.token, body: {} });
        expect(back.status, JSON.stringify(back.body)).toBe(200);
        expect(back.body.data.spectator).toBe(true);
        expect(back.body.data.finished).toBe(true);
        expect(back.body.data.instance.id).toBe(g.crane);
        expect(await socketSeat(a3, g.crane!)).toBe(WATCHER_SEAT);
        // Nothing new counts from its instance (its relic, say), what is validated already is no anomaly.
        const crane = catalogByPart("crane")!;
        const relic = crane.objectives.find((o) => o.optional);
        if (relic) {
            const late = await report(a3, g.crane!, { objective: relic.id, zone: relic.zone, tick: 9000 });
            expect(late.body.data.status).toBe("rejected");
            expect(late.body.data.reason).toContain("branche terminée");
        }
        // It watches the clan's groups still playing, every branch (the Bras droit's two players, the Bras gauche's one).
        const w1 = (await watch(a3, g.crane!)).body.data;
        expect(w1.group.state).toBe("spectateur");
        expect(w1.group.number).toBe(1);
        expect(w1.group.instance_id).toBe(g.crane);
        const names = (w1.targets as { name: string; group: number; part: string }[]).map((t) => `${t.group}:${t.part}`).sort();
        expect(names).toEqual(["2:bras_gauche", "3:bras_droit", "3:bras_droit"]);
        expect(w1.calls).toEqual([]);
        expect(w1.heart_open).toBe(false);
        expect(w1.outcome.id).toBe("en_cours");
        // Group 3 (the Bras droit) is wiped: the server answers its call for help with group 1, whole, where it fell.
        const before = await placedIn(g.crane!);
        expect(before).toBeGreaterThanOrEqual(1);
        for (const p of [a1, a2]) await report(p, g.bras_droit!, { kind: "wipe", zone: 1, tick: 9000 });
        const relief = await env.DB.prepare("SELECT * FROM raid_instances WHERE relieves = ?1 AND wiped_zone IS NULL").bind(g.bras_droit).first<{
            id: string;
            group_no: number;
            branch: string;
            start_zone: number;
        }>();
        expect(relief).not.toBeNull();
        expect(relief!.group_no).toBe(1);
        expect(relief!.branch).toBe(catalogByPart("bras_droit")!.id);
        expect(relief!.start_zone).toBe(1);
        expect(await placedIn(g.crane!)).toBe(0);
        expect(await placedIn(relief!.id)).toBe(before);
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_placement_log WHERE to_instance = ?1 AND reason = 'remplacement' AND by_player IS NULL")
            .bind(relief!.id)
            .first<{ n: number }>();
        expect(log!.n).toBe(before);
        // The spectator's next look: its group plays again, in the relief (it leaves the spectator mode and joins it).
        const w2 = (await watch(a3, g.crane!)).body.data;
        expect(w2.group.state).toBe("en_jeu");
        expect(w2.group.instance_id).toBe(relief!.id);
        expect(w2.group.part).toBe("bras_droit");
        expect(w2.group.relieves_group).toBe(3);
        expect(w2.calls).toEqual([]);
        const join = await api("POST", `${V}/raids/events/${ev}/join`, { token: a3.token, body: {} });
        expect(join.body.data.spectator).toBe(false);
        expect(join.body.data.instance.id).toBe(relief!.id);
        // The wiped group's players are spectators of the clan's groups: group 1 now in the Bras droit, group 2.
        const w3 = (await watch(a1, g.bras_droit!)).body.data;
        expect(w3.spectator).toBe(true);
        expect(w3.group.state).toBe("elimine");
        // Group 2 (the Bras gauche) wiped while nobody finished: its call waits, open.
        await report(a4, g.bras_gauche!, { kind: "wipe", zone: 1, tick: 9000 });
        const w4 = (await watch(a4, g.bras_gauche!)).body.data;
        expect((w4.calls as { group: number; part: string; zone: number }[]).map((c) => `${c.group}:${c.part}:${c.zone}`)).toEqual(["2:bras_gauche:1"]);
        // Group 1 finishes the Bras droit (Pyroclast): it answers that waiting call at once, never stays a spectator.
        await seat(relief!.id, [a3]);
        await beatGigaboss(ev, "bras_droit", relief!.id, [a3]);
        const second = await env.DB.prepare("SELECT * FROM raid_instances WHERE relieves = ?1 AND wiped_zone IS NULL").bind(g.bras_gauche).first<{
            id: string;
            group_no: number;
        }>();
        expect(second!.group_no).toBe(1);
        expect(await placedIn(second!.id)).toBe(before);
        expect((await watch(a4, g.bras_gauche!)).body.data.calls).toEqual([]);
    });

    it("never where the clan has a group in play; a manual retake follows the same rules; the outcome and the Cœur's opening are told", { timeout: 40000 }, async () => {
        const a = await clan("NEBU", 3);
        const ev = await runningEvent(a);
        const [n1, n2, n3] = a.players as [TestPlayer, TestPlayer, TestPlayer];
        const g = await raidGroups(ev, a.id, { crane: [n1], bras_gauche: [n2], torse: [n3] });
        await seat(g.crane!, [n1]);
        await seat(g.bras_gauche!, [n2]);
        await seat(g.torse!, [n3]);
        // A wipe in a branch where nobody of the clan is left, but no group finished: nobody moves.
        await report(n2, g.bras_gauche!, { kind: "wipe", zone: 1, tick: 9000 });
        expect(await env.DB.prepare("SELECT 1 AS x FROM raid_instances WHERE relieves = ?1").bind(g.bras_gauche).first()).toBeNull();
        // A group still playing never answers it (only a finished one): refused, as before.
        const early = await api("POST", `${V}/raids/instances/${g.crane}/retake`, { token: n1.token, body: { zone: 1, branch: "bras_gauche" } });
        expect(early.status).toBe(409);
        expect(early.body.error.code).toBe("RAID_NOT_WAITING");
        // The Torse finishes (Heartbreaker): it answers the call (the Bras gauche) at once.
        await beatGigaboss(ev, "torse", g.torse!, [n3]);
        const relief = await env.DB.prepare("SELECT * FROM raid_instances WHERE relieves = ?1").bind(g.bras_gauche).first<{ group_no: number }>();
        expect(relief!.group_no).toBe(4);
        // The Crâne finishes too: nothing to answer (one group per branch: the Bras gauche has group 4), it spectates.
        await beatGigaboss(ev, "crane", g.crane!, [n1]);
        expect((await watch(n1, g.crane!)).body.data.group.state).toBe("spectateur");
        const twice = await api("POST", `${V}/raids/instances/${g.crane}/retake`, { token: n1.token, body: { zone: 1, branch: "bras_gauche" } });
        expect(twice.status).toBe(409);
        expect(twice.body.error.code).toBe("RAID_BRANCH_TAKEN");
        // The seven fallen: the Cœur opens, no call any more, a finished group's join is its own Cœur instance (it plays).
        for (const part of ["bras_gauche", "bras_droit", "abdomen", "jambe_gauche", "jambe_droite"]) {
            const c = catalogByPart(part)!;
            await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
                .bind(ev, c.id, c.objectives.find((o) => o.role === "gigaboss")!.id, new Date().toISOString())
                .run();
        }
        const w = (await watch(n1, g.crane!)).body.data;
        expect(w.heart_open).toBe(true);
        expect(w.group.state).toBe("en_jeu");
        const heart = await api("POST", `${V}/raids/events/${ev}/join`, { token: n1.token, body: {} });
        expect(heart.status, JSON.stringify(heart.body)).toBe(200);
        expect(heart.body.data.spectator).toBe(false);
        expect(heart.body.data.instance.branch).toBe(HEART!.id);
        // Every group wiped: « Défaite : tous les groupes éliminés », told to the spectators.
        await env.DB.prepare("UPDATE raid_instances SET wiped_zone = 1, wiped_at = ?2 WHERE event_id = ?1 AND wiped_zone IS NULL").bind(ev, new Date().toISOString()).run();
        const lost = (await watch(n1, g.crane!)).body.data;
        expect(lost.outcome.id).toBe("defaite_groupes");
    });

    it("the 60 min over: « Défaite : temps écoulé » told to a spectator", async () => {
        const a = await clan("ORBE", 2);
        const ev = await runningEvent(a, 50);
        const g = await raidGroups(ev, a.id, { crane: [a.players[0]!] });
        await env.DB.prepare("UPDATE raid_events SET ends_at = ?2 WHERE id = ?1").bind(ev, iso(-1)).run();
        const w = (await watch(a.players[0]!, g.crane!)).body.data;
        expect(w.outcome.id).toBe("defaite_temps");
    });
});
