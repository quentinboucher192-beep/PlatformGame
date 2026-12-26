// 2.220: the force of L'Outremonde's creatures by their distance from the Seuil, changed on the management site
// (Config › Force selon la distance, site session only), read by every game (public) and part of the content stamp.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

describe("outremonde forces", () => {
    it("lists the bands, changes and resets them on the site only; the games read the changes", async () => {
        const p = await registerPlayer("forceplayer");
        expect((await site("GET", "/config/forces", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/forces`, { token: p.token })).status).toBe(401);
        expect((await api("GET", `${V}/outremonde/forces`)).body.data).toEqual({ forces: {} });
        const stamp = async () => (await api("GET", `${V}/social/unread`, { token: p.token })).body.data.contentStamp;
        const before = await stamp();

        const admin = await newAdmin("forceadmin");
        const cookie = await siteLogin(admin);
        const list = (await site("GET", "/config/forces", cookie)).body.data;
        expect(list.bands.map((b: any) => b.default)).toEqual([0, 25, 50, 75, 100]);
        expect(list.bands[1]).toMatchObject({ band: 1, from: 20, to: 39, percent: null });
        expect(list.bands[4]).toMatchObject({ from: 80, to: null });

        const put = (body: unknown) => site("PUT", "/config/forces", cookie, { body });
        expect((await api("PUT", `${V}/site/config/forces`, { body: { "1": 30 }, headers: { cookie } })).status).toBe(403); // no CSRF header
        expect((await put({ "5": 10 })).status).toBe(400);
        expect((await put({ "1": -1 })).status).toBe(400);
        expect((await put({ "1": 301 })).status).toBe(400);
        expect((await put({ "1": 12.5 })).status).toBe(400);
        expect((await put({})).status).toBe(400);
        const changed = await put({ "0": 10, "3": 200 });
        expect(changed.status).toBe(200);
        expect(changed.body.data.bands[3]).toMatchObject({ percent: 200, updated_by: "forceadmin" });
        expect((await api("GET", `${V}/outremonde/forces`)).body.data).toEqual({ forces: { "0": 10, "3": 200 } });
        const after = await stamp();
        expect(after).not.toBe(before);

        expect((await put({ "0": null })).status).toBe(200);
        expect((await api("GET", `${V}/outremonde/forces`)).body.data).toEqual({ forces: { "3": 200 } });
        expect(await stamp()).not.toBe(after);
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_outremonde_forces'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });
});
