// Raid 2 « L'HORLOGER »: its rewards (docs/HORLOGER.md « Les récompenses de l'Horloger », raidHorlogerRewards.ts,
// raidHorlogerGrants.ts). Granted by the server only, from validated results: a guardian's badge only once its shared fall is
// written (never an instance's phase 4 alone, never Pyroclast's badge), the raid's own titles and suit (never Asterion's),
// l'Innommé pushed back (its badge, its « Carillon », the clans' collective title, told once), the tops at the end (once),
// claimed like Asterion's (the items unlocked, the badge then declarable).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import achievementCatalog from "../src/achievementCatalog.json";
import cosmeticCatalog from "../src/cosmeticCatalog.json";
import { FINAL_CATALOG, HORLOGER, WORLD_CATALOGS, worldCatalog } from "../src/raidHorlogerCatalog";
import { HORLOGER_BADGES, HORLOGER_CLAN_TOP_TITLE, HORLOGER_EQUIVALENT, HORLOGER_REWARDS, INNOMME_CLAN_TITLE } from "../src/raidHorlogerRewards";
import { grantEndedInnommeTops, grantInnomme } from "../src/raidHorlogerGrants";
import { GIGABOSS_BADGES, RAID_ACHIEVEMENTS, RAID_REWARDS, badgeOfFight, grantEndedTops, grantFor, rewardFor, type Contribution } from "../src/raidRewards";
import { RAIDS } from "../src/raids";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();
const H1 = "0123456789abcdef";
const H2 = "fedcba9876543210";
const TICK = 150000;
const SERRE = worldCatalog("horloger_serre")!;
const serreArena = SERRE.zones.find((z) => z.boss)!.id;

async function clan(tag: string, n: number) {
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

/** An event of the Horloger running (a world event, published), its clans registered. */
async function horlogerEvent(clans: { id: string; players: TestPlayer[] }[]): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', 'horloger', 'standard', NULL, ?2, 30, ?3, ?4, 1, 0, 50, 3, '', ?5, ?5, ?5)`,
    )
        .bind(id, iso(-30), iso(-60), iso(90), now)
        .run();
    let k = 0;
    for (const c of clans) {
        await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, '', ?4, ?4)")
            .bind(id, c.id, c.players[0]!.id, now)
            .run();
        for (const p of c.players)
            await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)")
                .bind(id, p.id, c.id, new Date(Date.now() - 60000 + ++k * 10).toISOString())
                .run();
    }
    return id;
}

/** Every objective of a world but its guardian's accepted (repaired, its arena open); with `fallen`, its guardian too. */
async function repaired(ev: string, c: (typeof WORLD_CATALOGS)[number], fallen = false, minute = -20) {
    for (const o of c.objectives) {
        if (o.role === "gigaboss" && !fallen) continue;
        await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
            .bind(ev, c.id, o.id, iso(minute))
            .run();
    }
    await env.DB.prepare("INSERT OR IGNORE INTO horloger_world_repairs (event_id, world, instance_id, repaired_at) VALUES (?1, ?2, NULL, ?3)").bind(ev, c.id, iso(minute)).run();
}

/** A clan's group in a world (or the final route), joined through the Dôme, its players seated and active. */
async function worldInstance(ev: string, world: string, c: { players: TestPlayer[] }) {
    const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/${world}/join`, { token: c.players[0]!.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
    let seat = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-25))
            .run();
    const arena = worldCatalog(world)!.zones.find((z) => z.boss)!.id;
    const send = (p: TestPlayer, body: Record<string, unknown>) =>
        api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: arena, tick: TICK, hash: H1, ...body } });
    return { inst, send };
}

/** A plausible row: a player who held seat `seat` from step 0 for `ticks` steps, present at the fall. */
function row(seat: number, over: Partial<Contribution> = {}): Contribution {
    return { seat, from: 0, damage: 4000, boss_damage: 3000, avoided: 600, blocks: 4, rescues: 1, vents: 3, weak_points: 2, objectives: 3, ticks: 120000, gigaboss: 1, ...over };
}

/** Every player of an instance sends the same report (its consensus). */
async function all(players: TestPlayer[], send: (p: TestPlayer, b: Record<string, unknown>) => Promise<{ status: number; body: any }>, body: Record<string, unknown>) {
    const out = [];
    for (const p of players) out.push(await send(p, body));
    return out;
}

async function grantsOf(ev: string) {
    return (
        await env.DB.prepare("SELECT player_id, reward FROM raid_reward_grants WHERE event_id = ?1 ORDER BY player_id, reward").bind(ev).all<{ player_id: string; reward: string }>()
    ).results;
}
const rewardsOf = (grants: { player_id: string; reward: string }[], player: string) => grants.filter((g) => g.player_id === player).map((g) => g.reward);

describe("raid 2: the Horloger's rewards", () => {
    it("its catalog: one badge per guardian and l'Innommé, the raid's own titles, suits and frame, each a real item or achievement", () => {
        // One badge per guardian of the six worlds (their catalog's name) and l'Innommé's.
        const bosses = HORLOGER.worlds.map((w) => w.boss);
        expect(bosses.length).toBe(6);
        for (const b of bosses) expect(HORLOGER_BADGES[b], b).toBeDefined();
        expect(HORLOGER_BADGES["L'Innommé"]).toBe("innomme_badge");
        if (FINAL_CATALOG) expect(HORLOGER_BADGES[FINAL_CATALOG.gigaboss ?? ""]).toBe("innomme_badge");
        for (const c of WORLD_CATALOGS) expect(HORLOGER_BADGES[c.gigaboss ?? ""], c.id).toBeDefined();
        // In the system of every raid (claimed, gifted, recapped) without replacing any of Asterion's.
        const items = new Set((cosmeticCatalog as { items: { id: string }[] }).items.map((i) => i.id));
        const stars = (achievementCatalog as { stars: Record<string, number> }).stars;
        const names = new Set<string>();
        for (const r of Object.values(HORLOGER_REWARDS)) {
            expect(RAID_REWARDS[r.id]).toBe(r);
            expect(r.why.length).toBeGreaterThan(20);
            names.add(r.name);
            if (r.kind === "badge") {
                expect(stars[r.ref], r.ref).toBeGreaterThanOrEqual(3);
                expect(RAID_ACHIEVEMENTS[r.ref]).toBe(r.id);
            } else expect(items.has(r.ref), r.ref).toBe(true);
        }
        expect(names.size).toBe(Object.keys(HORLOGER_REWARDS).length);
        for (const r of Object.values(RAID_REWARDS)) if (!(r.id in HORLOGER_REWARDS)) expect(names.has(r.name), r.name).toBe(false);
        expect(RAID_REWARDS.pyroclast_badge?.ref).toBe("communaute_pyroclast");
        expect(GIGABOSS_BADGES.Pyroclast).toBe("pyroclast_badge");
        // A guardian is never Pyroclast: its own badge, or none.
        expect(badgeOfFight("Le Jardinier", "horloger_serre")).toBe("jardinier_badge");
        expect(badgeOfFight("Inconnu", "horloger_serre")).toBeNull();
        expect(badgeOfFight("Pyroclast", "asterion_bras_droit")).toBe("pyroclast_badge");
        // The same rules, the raid's own rewards.
        for (const [asterion, horloger] of Object.entries(HORLOGER_EQUIVALENT)) {
            expect(rewardFor("horloger", asterion)).toBe(horloger);
            expect(rewardFor("asterion", asterion)).toBe(asterion);
        }
        expect(RAIDS.horloger.rewards_text).toContain("La Septième Aiguille");
        expect(RAIDS.horloger.rewards_text).not.toContain("Pas encore");
    });

    it("a guardian's badge only once its shared fall is written; the Horloger's titles and suit, never Asterion's; claimed once", async () => {
        const a = await clan("HRWA", 2);
        const b = await clan("HRWB", 2);
        const ev = await horlogerEvent([a, b]);
        await repaired(ev, SERRE);
        const A = await worldInstance(ev, SERRE.id, a);
        const B = await worldInstance(ev, SERRE.id, b);
        const [p1, p2] = a.players as [TestPlayer, TestPlayer];
        // A's game says its guardian fell (phase 4) and its table: not enough for the badge, the shared health still up.
        for (const r of await all(a.players, A.send, { kind: "boss", phase: 4 })) expect(r.body.data.status, JSON.stringify(r.body)).not.toBe("rejected");
        const records = [row(0), row(1, { damage: 200, boss_damage: 100, vents: 0, weak_points: 0, ticks: 30000 })];
        expect((await all(a.players, A.send, { kind: "result", zone: 1, records })).map((r) => r.body.data.status)).toEqual(["pending", "accepted"]);
        let g = await grantsOf(ev);
        expect(rewardsOf(g, p1.id)).toEqual(["horloger_laiton", "horloger_participation", "horloger_performance"]);
        expect(rewardsOf(g, p2.id)).toEqual([]); // 4 min 10 s: no participation
        expect(g.some((x) => x.reward.startsWith("pyroclast") || x.reward.startsWith("asterion") || x.reward === "jardinier_badge")).toBe(false);
        // The parts of both instances reach its health: the fall written once, the badge to those present at it.
        for (const r of await all(a.players, A.send, { kind: "world_boss", zone: serreArena, damage: 6000 })) expect(r.status).toBe(200);
        expect((await grantsOf(ev)).some((x) => x.reward === "jardinier_badge")).toBe(false);
        await all(b.players, B.send, { kind: "world_boss", zone: serreArena, damage: 4500, hash: H2 });
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM horloger_boss_falls WHERE event_id = ?1").bind(ev).first<{ n: number }>())?.n).toBe(1);
        g = await grantsOf(ev);
        expect(rewardsOf(g, p1.id)).toEqual(["horloger_laiton", "horloger_participation", "horloger_performance", "jardinier_badge"]);
        expect(rewardsOf(g, p2.id)).toEqual(["jardinier_badge"]);
        // B's players were not in the arena at the fall (no table of theirs): nothing.
        for (const p of b.players) expect(rewardsOf(g, p.id)).toEqual([]);
        // Granted again (a later table, the cron): never twice.
        expect(await grantFor(env.DB, ev)).toBe(0);
        // Claimed: the Horloger's items unlocked, the guardian's badge then declarable (never by someone else).
        const c1 = await api("POST", `${V}/raids/rewards/claim`, { token: p1.token, body: {} });
        expect(c1.status).toBe(200);
        expect(c1.body.data.claimed).toBe(4);
        expect((await api("POST", `${V}/raids/rewards/claim`, { token: p1.token, body: {} })).body.data.claimed).toBe(0);
        const won = (await env.DB.prepare("SELECT reward_ref FROM player_won_rewards WHERE player_id = ?1 ORDER BY reward_ref").bind(p1.id).all<{ reward_ref: string }>()).results;
        expect(won.map((w) => w.reward_ref)).toEqual(["suit_laiton_echappement", "title_maitre_rouages", "title_rhabilleur_six_mondes"]);
        expect((await api("PUT", `${V}/players/me/achievements`, { token: p1.token, body: { unlocked: ["communaute_jardinier"] } })).status).toBe(200);
        const ids = (await env.DB.prepare("SELECT ids FROM player_achievements WHERE player_id = ?1").bind(p1.id).first<{ ids: string }>())!.ids;
        expect(JSON.parse(ids)).toEqual(["communaute_jardinier"]);
        const cheat = b.players[0]!;
        await api("PUT", `${V}/players/me/achievements`, { token: cheat.token, body: { unlocked: ["communaute_jardinier"] } });
        const cheatIds = await env.DB.prepare("SELECT ids FROM player_achievements WHERE player_id = ?1").bind(cheat.id).first<{ ids: string }>();
        expect(JSON.parse(cheatIds?.ids ?? "[]")).toEqual([]);
        // At the end: the top 3 among those present at a guardian's fall, the Horloger's title (once).
        await env.DB.prepare("UPDATE raid_events SET ends_at = ?2 WHERE id = ?1").bind(ev, iso(-1)).run();
        await api("GET", `${V}/raids/events/${ev}/results`, { token: p1.token });
        await api("GET", `${V}/raids/events/${ev}/results`, { token: p1.token });
        expect(await grantEndedTops(env.DB, new Date().toISOString())).toBe(0);
        g = await grantsOf(ev);
        expect(g.filter((x) => x.reward === "horloger_top").map((x) => x.player_id).sort()).toEqual([p1.id, p2.id].sort());
        expect(g.some((x) => x.reward === "pyroclast_top")).toBe(false);
    });

    it.skipIf(!FINAL_CATALOG || WORLD_CATALOGS.length < 6)(
        "l'Innommé pushed back: its badge, its « Carillon », the clans' title (told once), the frame of the top 10 at the end",
        async () => {
            const a = await clan("INNA", 2);
            const b = await clan("INNB", 2);
            const c = await clan("INNC", 1);
            const ev = await horlogerEvent([a, b, c]);
            for (const w of WORLD_CATALOGS) await repaired(ev, w, true, -30);
            const A = await worldInstance(ev, FINAL_CATALOG!.id, a);
            const B = await worldInstance(ev, FINAL_CATALOG!.id, b);
            const [p1, p2] = a.players as [TestPlayer, TestPlayer];
            // Before its fall: nothing of l'Innommé (a table, a phase 4 never enough).
            for (const r of await all(a.players, A.send, { kind: "boss", phase: 4 })) expect(r.body.data.status, JSON.stringify(r.body)).not.toBe("rejected");
            // (The route has fewer objectives than a world: none in these tables.)
            const records = [row(0, { objectives: 0 }), row(1, { damage: 100, boss_damage: 50, avoided: 0, blocks: 0, rescues: 0, vents: 0, weak_points: 0, objectives: 0, ticks: 6000 })];
            for (const r of await all(a.players, A.send, { kind: "result", records })) expect(r.body.data.status, JSON.stringify(r.body)).not.toBe("rejected");
            expect(await grantInnomme(env.DB, ev)).toBe(0);
            expect((await grantsOf(ev)).some((x) => x.reward.startsWith("innomme"))).toBe(false);
            // B's group fought it too (its table), but its players were not at the fall.
            for (const r of await all(b.players, B.send, { kind: "result", records: [row(0, { gigaboss: 0, objectives: 0 }), row(1, { gigaboss: 0, objectives: 0, ticks: 8000 })], hash: H2 }))
                expect(r.body.data.status, JSON.stringify(r.body)).not.toBe("rejected");
            // The shared health reached: pushed back once, for everyone.
            for (const r of await all(a.players, A.send, { kind: "world_boss", damage: 6000 })) expect(r.body.data.status, JSON.stringify(r.body)).not.toBe("rejected");
            for (const r of await all(b.players, B.send, { kind: "world_boss", damage: 4500, hash: H2 })) expect(r.body.data.status, JSON.stringify(r.body)).not.toBe("rejected");
            const g = await grantsOf(ev);
            expect(rewardsOf(g, p1.id)).toEqual(["horloger_laiton", "horloger_participation", "innomme_badge", "innomme_carillon", "innomme_clan"]);
            // p2: 50 s in the route (no « Carillon »), present at the fall (the badge), its clan titled.
            expect(rewardsOf(g, p2.id)).toEqual(["innomme_badge", "innomme_clan"]);
            // B's players: the « Carillon » (a minute in the route), no badge, their clan not at the fall.
            expect(rewardsOf(g, b.players[0]!.id)).toEqual(["horloger_laiton", "horloger_participation", "innomme_carillon"]);
            expect(rewardsOf(g, b.players[1]!.id)).toEqual(["innomme_carillon"]);
            // Clan C never played: nothing.
            expect(rewardsOf(g, c.players[0]!.id)).toEqual([]);
            const titles = await env.DB.prepare("SELECT clan_id, title FROM raid_clan_titles WHERE event_id = ?1").bind(ev).all<{ clan_id: string; title: string }>();
            expect(titles.results).toEqual([{ clan_id: a.id, title: INNOMME_CLAN_TITLE }]);
            // Told once to every registered player.
            for (const p of [p1, b.players[0]!, c.players[0]!]) {
                const told = await env.DB.prepare("SELECT data FROM notifications WHERE player_id = ?1 AND data LIKE '%innomme_pushed%'").bind(p.id).all<{ data: string }>();
                expect(told.results.length).toBe(1);
                expect(JSON.parse(told.results[0]!.data)).toMatchObject({ event: "innomme_pushed", event_id: ev, raid_name: "L'Horloger" });
            }
            const list = await api("GET", `${V}/notifications`, { token: c.players[0]!.token });
            expect(JSON.stringify(list.body)).toContain("L'Innommé est repoussé !");
            // Granted again: never twice; no frame before the end.
            expect(await grantInnomme(env.DB, ev)).toBe(0);
            expect(g.some((x) => x.reward === "innomme_decor")).toBe(false);
            // The end: the frame to the 10 best mixed scores of the route's fighters, once (the results, the cron).
            await env.DB.prepare("UPDATE raid_events SET ends_at = ?2 WHERE id = ?1").bind(ev, iso(-1)).run();
            expect(await grantEndedInnommeTops(env.DB, new Date().toISOString())).toBe(4);
            await api("GET", `${V}/raids/events/${ev}/results`, { token: p1.token });
            expect(await grantEndedInnommeTops(env.DB, new Date().toISOString())).toBe(0);
            const decor = (await grantsOf(ev)).filter((x) => x.reward === "innomme_decor").map((x) => x.player_id);
            expect(decor.sort()).toEqual([p1.id, p2.id, b.players[0]!.id, b.players[1]!.id].sort());
            // The clans' top 10 of an event of the Horloger: its own title.
            expect(HORLOGER_CLAN_TOP_TITLE).toBe("Remonteurs de la montre");
        },
    );

    it("an event of Asterion keeps Asterion's rewards", async () => {
        expect(rewardFor("asterion", "asterion_participation")).toBe("asterion_participation");
        expect(badgeOfFight("Voidworm", "asterion_abdomen")).toBe("voidworm_badge");
    });
});
