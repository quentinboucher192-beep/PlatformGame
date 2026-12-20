// 2.178: the secret relics that open the campaign's planets and levels, changed on the management site
// (Config, site session only) and read by every game (public).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

describe("campaign unlocks", () => {
    it("lists the game's numbers, changes and resets them on the site only; the games read the changes", async () => {
        const p = await registerPlayer("relicplayer");
        expect((await site("GET", "/config/unlocks", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/unlocks`, { token: p.token })).status).toBe(401);  // a game session is not the site's
        expect((await api("GET", `${V}/campaign/unlocks`)).body.data).toEqual({ planets: {}, levels: {} });

        const admin = await newAdmin("relicadmin");
        const cookie = await siteLogin(admin);
        const list = (await site("GET", "/config/unlocks", cookie)).body.data;
        const pyralis = list.planets.find((x: any) => x.id === "pyralis");
        expect(pyralis).toMatchObject({ default: 4, relics: null });
        expect(pyralis.levels[1]).toMatchObject({ id: "pyralis_02", default: 5, relics: null, first: false });

        const put = (body: unknown) => site("PUT", "/config/unlocks", cookie, { body });
        expect((await api("PUT", `${V}/site/config/unlocks`, { body: { "planet:pyralis": 2 }, headers: { cookie } })).status).toBe(403);  // no CSRF header
        expect((await put({ "planet:nowhere": 1 })).status).toBe(400);
        expect((await put({ "planet:pyralis": 1000 })).status).toBe(400);
        expect((await put({ "level:pyralis_02": 1.5 })).status).toBe(400);
        expect((await put({})).status).toBe(400);
        const changed = await put({ "planet:pyralis": 2, "level:pyralis_02": 0 });
        expect(changed.status).toBe(200);
        expect(changed.body.data.planets.find((x: any) => x.id === "pyralis")).toMatchObject({ relics: 2, updated_by: "relicadmin" });
        expect((await api("GET", `${V}/campaign/unlocks`)).body.data).toEqual({ planets: { pyralis: 2 }, levels: { pyralis_02: 0 } });

        expect((await put({ "planet:pyralis": null })).status).toBe(200);
        expect((await api("GET", `${V}/campaign/unlocks`)).body.data).toEqual({ planets: {}, levels: { pyralis_02: 0 } });
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_campaign_unlocks'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });
});
