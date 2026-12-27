// 2.222: each ordinary creature of L'Outremonde by its band of distance from the Seuil (health, blows, attacks),
// changed on the management site (Config › Créatures selon la distance, site session only), read by every game
// (public) and part of the content stamp.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

describe("outremonde creatures", () => {
    it("lists the creatures and their attacks, changes and resets a band on the site only; the games read it", async () => {
        const p = await registerPlayer("creatureplayer");
        expect((await site("GET", "/config/creatures", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/creatures`, { token: p.token })).status).toBe(401);
        expect((await api("GET", `${V}/outremonde/creatures`)).body.data).toEqual({ creatures: {} });
        const stamp = async () => (await api("GET", `${V}/social/unread`, { token: p.token })).body.data.contentStamp;
        const before = await stamp();

        const admin = await newAdmin("creatureadmin");
        const cookie = await siteLogin(admin);
        const list = (await site("GET", "/config/creatures", cookie)).body.data;
        expect(list.bands).toHaveLength(5);
        const souchard = list.creatures.find((c: any) => c.id === "souchard");
        expect(souchard).toMatchObject({ region: "racines", set: {} });
        expect(souchard.attacks.map((a: any) => [a.id, a.des])).toEqual([["coup_de_souche", 0], ["souche_tremblante", 3]]);
        expect(list.creatures.some((c: any) => c.id === "aieule_racine")).toBe(false); // bosses: Boss et gardiens

        const put = (body: unknown) => site("PUT", "/config/creatures", cookie, { body });
        expect((await put({ enemy: "nobody", bands: { "1": { pv: 10 } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: { "5": { pv: 10 } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: { "1": { pv: 301 } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: { "1": { coups: 2.5 } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: { "1": { attaques: ["volute"] } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: { "1": { attaques: ["coup_de_souche", "coup_de_souche"] } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: {} })).status).toBe(400);
        const changed = await put({ enemy: "souchard", bands: { "1": { pv: 40, coups: null, attaques: ["souche_tremblante"] }, "4": { pv: null, coups: 0, attaques: [] } } });
        expect(changed.status).toBe(200);
        const set = changed.body.data.creatures.find((c: any) => c.id === "souchard").set;
        expect(set["1"]).toMatchObject({ pv: 40, coups: null, attaques: ["souche_tremblante"], updated_by: "creatureadmin" });
        expect((await api("GET", `${V}/outremonde/creatures`)).body.data).toEqual({
            creatures: { souchard: { "1": { pv: 40, attaques: ["souche_tremblante"] }, "4": { coups: 0, attaques: [] } } },
        });
        const after = await stamp();
        expect(after).not.toBe(before);

        expect((await put({ enemy: "souchard", bands: { "1": null, "4": { pv: null, coups: null, attaques: null } } })).status).toBe(200);
        expect((await api("GET", `${V}/outremonde/creatures`)).body.data).toEqual({ creatures: {} });
        expect(await stamp()).not.toBe(after);
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_outremonde_creatures'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });

    // 2.223: an attack of another creature (« creature:attack »), checked against the catalogue; the attacks come whole.
    it("takes an attack borrowed from another creature, refuses one that does not exist or its own written so", async () => {
        const cookie = await siteLogin(await newAdmin("creatureheir"));
        const list = (await site("GET", "/config/creatures", cookie)).body.data;
        const akene = list.creatures.find((c: any) => c.id === "akene");
        expect(akene).toMatchObject({ animation: "animations/akene.json", size: [12, 44] });
        expect(list.types).toMatchObject({ projectile: "Projectile visé", melee: "Corps à corps" });
        expect(akene.attacks[0]).toMatchObject({ id: "aigrette", type: "projectile", damage: 1, range: 190, projectile: "aigrette", projectileSheet: "animations/outremonde_projectiles.json" });
        const put = (body: unknown) => site("PUT", "/config/creatures", cookie, { body });
        for (const bad of [["akene:nope"], ["nobody:aigrette"], ["souchard:coup_de_souche"], ["aieule_racine:" + "x"], ["akene:aigrette", "akene:aigrette"]])
            expect((await put({ enemy: "souchard", bands: { "2": { attaques: bad } } })).status).toBe(400);
        const many = list.creatures.filter((c: any) => c.id !== "souchard").flatMap((c: any) => c.attacks.map((a: any) => `${c.id}:${a.id}`));
        expect((await put({ enemy: "souchard", bands: { "2": { attaques: many.slice(0, 25) } } })).status).toBe(400);
        expect((await put({ enemy: "souchard", bands: { "2": { pv: null, coups: null, attaques: ["coup_de_souche", "akene:aigrette", "murelle:averse_de_mures"] } } })).status).toBe(200);
        expect((await api("GET", `${V}/outremonde/creatures`)).body.data).toEqual({
            creatures: { souchard: { "2": { attaques: ["coup_de_souche", "akene:aigrette", "murelle:averse_de_mures"] } } },
        });
    });
});
