// 2.178: the community wiki (GET /web/wiki, public): the game's content of this version and the live figures.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, seedAll } from "./helpers";

beforeEach(seedAll);

describe("wiki", () => {
    it("serves the campaign, enemies, powers, mechanics and achievements with the relics set on the site", async () => {
        await env.DB.prepare("INSERT INTO campaign_unlocks (key, relics, updated_by, updated_by_username, updated_at) VALUES ('planet:pyralis', 2, 'x', 'x', '2026-01-01')").run();
        const res = await api("GET", "/api/v1/web/wiki");
        expect(res.status).toBe(200);
        const w = res.body.data;
        expect(w.planets.map((p: any) => p.id)).toEqual(["sylvanox", "pyralis", "glacior", "noyau", "confins", "drakonys", "aethra"]);
        expect(w.planets.find((p: any) => p.id === "pyralis").relics).toBe(2);
        const l = w.levels.find((x: any) => x.id === "pyralis_02");
        expect(l).toMatchObject({ planet: "pyralis", order: 2, relics_needed: 5, relics: 3, live: { players: 0, best_ms: null, verified_runs: 0 } });
        expect(l.name_en).toBeTruthy();
        expect(w.enemies.length).toBeGreaterThan(100);
        expect(w.powers.length).toBeGreaterThan(10);
        expect(w.mechanics.find((m: any) => m.type === "solid").name).toBe("Bloc de terrain");
        expect(w.achievements.length).toBeGreaterThan(200);
        expect(w.achievements[0].holders).toBe(0);
    });
});
