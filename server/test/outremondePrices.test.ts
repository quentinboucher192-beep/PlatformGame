// 2.216: the shop prices of L'Outremonde, changed on the management site (Config › Prix des boutiques, site session
// only), read by every game (public) and part of the content stamp (a game takes them at once).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

describe("outremonde prices", () => {
    it("lists the shops' prices, changes and resets them on the site only; the games read the changes", async () => {
        const p = await registerPlayer("priceplayer");
        expect((await site("GET", "/config/prices", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/prices`, { token: p.token })).status).toBe(401);
        expect((await api("GET", `${V}/outremonde/prices`)).body.data).toEqual({ prices: {} });
        const stamp = async () => (await api("GET", `${V}/social/unread`, { token: p.token })).body.data.contentStamp;
        const before = await stamp();

        const admin = await newAdmin("priceadmin");
        const cookie = await siteLogin(admin);
        const list = (await site("GET", "/config/prices", cookie)).body.data;
        const epicerie = list.shops.find((s: any) => s.id === "epicerie");
        const fiole = epicerie.articles.find((a: any) => a.id === "fiole");
        expect(fiole).toMatchObject({ default: 30, price: null });

        const put = (body: unknown) => site("PUT", "/config/prices", cookie, { body });
        expect((await api("PUT", `${V}/site/config/prices`, { body: { fiole: 40 }, headers: { cookie } })).status).toBe(403);  // no CSRF header
        expect((await put({ nulle_part: 10 })).status).toBe(400);
        expect((await put({ fiole: 0 })).status).toBe(400);
        expect((await put({ fiole: 100000 })).status).toBe(400);
        expect((await put({ fiole: 12.5 })).status).toBe(400);
        expect((await put({})).status).toBe(400);
        const changed = await put({ fiole: 45, bombe: 20 });
        expect(changed.status).toBe(200);
        expect(changed.body.data.shops.find((s: any) => s.id === "epicerie").articles.find((a: any) => a.id === "fiole")).toMatchObject({ price: 45, updated_by: "priceadmin" });
        expect((await api("GET", `${V}/outremonde/prices`)).body.data).toEqual({ prices: { fiole: 45, bombe: 20 } });
        const after = await stamp();
        expect(after).not.toBe(before);

        expect((await put({ fiole: null })).status).toBe(200);
        expect((await api("GET", `${V}/outremonde/prices`)).body.data).toEqual({ prices: { bombe: 20 } });
        expect(await stamp()).not.toBe(after);
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_outremonde_prices'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });
});
