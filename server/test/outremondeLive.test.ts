import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import outremonde from "../src/wikiOutremonde.generated.json";
import { api, registerPlayer, seedAll } from "./helpers";

beforeEach(seedAll);

const ROOMS = Object.values(outremonde.regions).flatMap((r) => r.rooms.map((x) => x.id));
const [A, B, C] = ROOMS as [string, string, string];

describe("L'Outremonde's progress for the wiki's map (PUT/GET /players/me/outremonde)", () => {
    it("keeps what the game sent for this player alone, the rooms of the server's own world only", async () => {
        const nova = await registerPlayer("nova_om");
        const vega = await registerPlayer("vega_om");
        expect((await api("GET", "/api/v1/players/me/outremonde", { token: nova.token })).body.data).toEqual({ progress: null });
        const put = await api("PUT", "/api/v1/players/me/outremonde", {
            token: nova.token,
            body: { room: B, at: [0.25, 0.5], visited: [A, B, "salle_d_un_autre_monde", A, C], done: [A, "salle_d_un_autre_monde", "r9_9"] },
        });
        expect(put.status, JSON.stringify(put.body)).toBe(200);
        // A room of another world is left out, each room once, a room done is a room visited (r9_9 was never entered).
        expect(put.body.data).toMatchObject({ room: B, at: [0.25, 0.5], visited: [A, B, C], done: [A] });
        const got = await api("GET", "/api/v1/players/me/outremonde", { token: nova.token });
        expect(got.body.data.progress).toMatchObject({ room: B, at: [0.25, 0.5], visited: [A, B, C], done: [A] });
        expect(typeof got.body.data.progress.updated_at).toBe("string");
        // Someone else sees only their own (nothing), and nobody without a session.
        expect((await api("GET", "/api/v1/players/me/outremonde", { token: vega.token })).body.data).toEqual({ progress: null });
        expect((await api("GET", "/api/v1/players/me/outremonde")).status).toBe(401);
        expect((await api("PUT", "/api/v1/players/me/outremonde", { body: { visited: [A] } })).status).toBe(401);
        // A room the world does not know: no place on the map.
        const away = await api("PUT", "/api/v1/players/me/outremonde", { token: nova.token, body: { room: "salle_d_un_autre_monde", at: [0.5, 0.5], visited: [A] } });
        expect(away.body.data).toMatchObject({ room: "", at: null, visited: [A], done: [] });
        // The export of the player's data holds it; deleting the account takes it away.
        const exp = await api("GET", "/api/v1/players/me/export", { token: nova.token });
        expect(exp.body.data.outremonde).toHaveLength(1);
        const del = await api("DELETE", "/api/v1/players/me", { token: nova.token, body: { password: "correct horse battery", confirm: "DELETE" } });
        expect(del.status, JSON.stringify(del.body)).toBeLessThan(300);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM player_outremonde").first<{ n: number }>())?.n).toBe(0);
    });

    it("the site's cookie reads one's own progress, and never writes it", async () => {
        const nova = await registerPlayer("nova_om3");
        await api("PUT", "/api/v1/players/me/outremonde", { token: nova.token, body: { room: A, at: [0.5, 0.5], visited: [A] } });
        const SITE = { origin: "http://cosmic.test", "x-cosmic-site": "1" };
        const login = await api("POST", "/api/v1/web/login", { body: { username: nova.username, password: nova.password }, headers: SITE });
        expect(login.status, JSON.stringify(login.body)).toBe(200);
        const cookie = login.headers.get("set-cookie")!.split(";")[0]!;
        const got = await api("GET", "/api/v1/players/me/outremonde", { headers: { cookie } });
        expect(got.status, JSON.stringify(got.body)).toBe(200);
        expect(got.body.data.progress).toMatchObject({ room: A, visited: [A] });
        const put = await api("PUT", "/api/v1/players/me/outremonde", { headers: { ...SITE, cookie }, body: { room: "", visited: [] } });
        expect(put.status).toBe(401);
        expect((await api("GET", "/api/v1/players/me/outremonde", { headers: { cookie } })).body.data.progress).toMatchObject({ room: A });
    });

    it("refuses what is no progress, whole", async () => {
        const nova = await registerPlayer("nova_om2");
        for (const body of [
            { visited: "r0_1" },
            { visited: [A, 3] },
            { visited: [A], done: [{ id: A }] },
            { visited: ["<script>"] },
            { visited: Array.from({ length: 5001 }, (_, i) => `r${i}_0`) },
            { visited: [A], at: [0.5] },
            { visited: [A], at: [2, 0.5] },
            { visited: [A], room: 7 },
            { visited: [A], position_gps: [48.85, 2.35] },
        ]) {
            const r = await api("PUT", "/api/v1/players/me/outremonde", { token: nova.token, body });
            expect(r.status, JSON.stringify(body).slice(0, 80)).toBe(400);
        }
        expect((await api("GET", "/api/v1/players/me/outremonde", { token: nova.token })).body.data).toEqual({ progress: null });
        // A damaged row reads as nothing sent, never as an empty progress.
        await env.DB.prepare("INSERT INTO player_outremonde (player_id, data, updated_at) VALUES (?1, 'pas du JSON', '2026-12-24T00:00:00Z')").bind(nova.id).run();
        expect((await api("GET", "/api/v1/players/me/outremonde", { token: nova.token })).body.data).toEqual({ progress: null });
    });
});
