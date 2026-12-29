// 2.235: the settings of Nova's forms in L'Outremonde, changed on the management site (Config › Formes de Nova, site
// session only), read by every game (public) and part of the content stamp.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { FORMES } from "../src/outremondeFormes";
import { SITE_FILES } from "../src/siteFiles.generated";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

describe("outremonde formes", () => {
    it("every setting has its origin within its bounds, and its French name on the site", () => {
        expect(FORMES.map((f) => f.forme)).toEqual(["mini", "foreuse", "boule", "geante", "poisson", "ressort", "ombre", "helico"]);
        const ids = FORMES.flatMap((f) => f.reglages.map((r) => r.id));
        expect(new Set(ids).size).toBe(ids.length);
        const config = SITE_FILES["config.js"]?.body ?? "";
        for (const f of FORMES)
            for (const r of f.reglages) {
                expect(r.id.startsWith(f.forme + ".")).toBe(true);
                expect(r.min <= r.origine && r.origine <= r.max).toBe(true);
                if (r.entier) expect(Number.isInteger(r.origine)).toBe(true);
                expect(config.includes(`"${r.id}": [N_(`)).toBe(true);
            }
    });

    it("lists the settings, changes and resets them on the site only; the games read the changes", async () => {
        const p = await registerPlayer("formeplayer");
        expect((await site("GET", "/config/formes", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/formes`, { token: p.token })).status).toBe(401);
        expect((await api("GET", `${V}/outremonde/formes`)).body.data).toEqual({ formes: {} });
        const stamp = async () => (await api("GET", `${V}/social/unread`, { token: p.token })).body.data.contentStamp;
        const before = await stamp();

        const admin = await newAdmin("formeadmin");
        const cookie = await siteLogin(admin);
        const list = (await site("GET", "/config/formes", cookie)).body.data;
        expect(list.formes.map((f: any) => f.forme)).toEqual(FORMES.map((f) => f.forme));
        expect(list.formes[0].reglages[0]).toMatchObject({ id: "mini.largeur", origine: 6, min: 2, max: 32, entier: false, value: null });
        expect(list.formes[0].reglages.find((r: any) => r.id === "mini.coups")).toMatchObject({ origine: 2, entier: true });

        const put = (body: unknown) => site("PUT", "/config/formes", cookie, { body });
        expect((await api("PUT", `${V}/site/config/formes`, { body: { "mini.largeur": 7 }, headers: { cookie } })).status).toBe(403); // no CSRF header
        expect((await put({ "mini.inconnu": 1 })).status).toBe(400);
        expect((await put({ "mini.largeur": 1 })).status).toBe(400); // under its bounds
        expect((await put({ "mini.largeur": 33 })).status).toBe(400); // over them
        expect((await put({ "mini.largeur": "7" })).status).toBe(400);
        expect((await put({ "mini.coups": 2.5 })).status).toBe(400); // a whole number
        expect((await put({})).status).toBe(400);
        const changed = await put({ "mini.largeur": 7.5, "helico.vitesse": 150, "mini.coups": 3 });
        expect(changed.status).toBe(200);
        expect(changed.body.data.formes[0].reglages[0]).toMatchObject({ value: 7.5, updated_by: "formeadmin" });
        expect((await api("GET", `${V}/outremonde/formes`)).body.data).toEqual({ formes: { "mini.largeur": 7.5, "helico.vitesse": 150, "mini.coups": 3 } });
        const after = await stamp();
        expect(after).not.toBe(before);

        expect((await put({ "mini.largeur": null })).status).toBe(200);
        expect((await api("GET", `${V}/outremonde/formes`)).body.data).toEqual({ formes: { "helico.vitesse": 150, "mini.coups": 3 } });
        expect(await stamp()).not.toBe(after);
        // A row the game no longer knows (a setting removed) is never given to the games.
        await env.DB.prepare("INSERT INTO outremonde_formes (id, value, updated_by, updated_by_username, updated_at) VALUES ('mini.ancien', 1, 'x', 'x', 'x')").run();
        expect((await api("GET", `${V}/outremonde/formes`)).body.data).toEqual({ formes: { "helico.vitesse": 150, "mini.coups": 3 } });
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_outremonde_formes'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });
});
