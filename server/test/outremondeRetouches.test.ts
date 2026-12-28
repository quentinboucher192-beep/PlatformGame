// 2.228: a room of L'Outremonde touched up in the game's level editor (admin session), checked again here, kept in D1
// and R2, and listed on the site with where it is (Config › Retouches des salles).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import outremonde from "../src/wikiOutremonde.generated.json";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

const room = outremonde.regions.racines.rooms.find((r) => r.id === "r0_1")!;
const [rx, ry, rw, rh] = room.rect as [number, number, number, number];
const inside = (id: string, extra: Record<string, unknown> = {}) => ({ id, type: "solid", layer: "gameplay", rect: [rx + 100, ry + rh - 64, 128, 32], ...extra });
const event = (source: string) => ({ id: "ev_" + source, source, trigger: "collected", once: true, actions: [{ type: "activate", target: "x" }] });

describe("outremonde retouches", () => {
    it("an administrator's game sends a room; everything is checked; the site lists it with where it is", async () => {
        const send = (token: string | undefined, body: Record<string, unknown>) =>
            api("POST", `${V}/outremonde/retouches`, { token, body: { room: "r0_1", version: "2.228.0", events: [], ...body } });
        const p = await registerPlayer("retoucheplayer");
        expect((await send(undefined, { objects: [inside("o1")] })).status).toBe(401);
        expect((await send(p.token, { objects: [inside("o1")] })).status).toBe(404); // not an admin

        const admin = await newAdmin("retoucheadmin");
        const code = async (body: Record<string, unknown>) => (await send(admin.token, body)).body.error?.code;
        expect(await code({ room: "pas_une_salle", objects: [inside("o1")] })).toBe("RETOUCHE_SALLE");
        expect(await code({ objects: [] })).toBe("RETOUCHE_OBJETS");
        expect(await code({ objects: [inside("o1"), inside("o1")] })).toBe("RETOUCHE_DOUBLON");
        expect(await code({ objects: [inside("o1", { rect: [rx + rw + 300, ry + 10, 32, 32] })] })).toBe("RETOUCHE_HORS_SALLE");
        expect(await code({ objects: [inside("o1", { layer: "retouche_autour" })] })).toBe("RETOUCHE_OBJET");
        expect(await code({ objects: [inside("retouche_depart")] })).toBe("RETOUCHE_OBJET");
        expect(await code({ objects: [inside("o1", { rect: [rx, ry, -5, 10] })] })).toBe("RETOUCHE_OBJET");
        expect(await code({ objects: [inside("o1")], events: [event("o_ailleurs")] })).toBe("RETOUCHE_EVENEMENT");
        expect((await send(admin.token, { version: "vieille", objects: [inside("o1")] })).status).toBe(400);

        const first = await send(admin.token, { objects: [inside("o1", { secret: "gardé ?" }), inside("o2", { props: { message: "Ici" } })], events: [event("o1")] });
        expect(first.status).toBe(201);
        const id1 = first.body.data.id as number;
        const kept = JSON.parse(await (await env.STORAGE.get(`outremonde/retouches/${id1}.json`))!.text());
        expect(kept).toMatchObject({ format: "cosmic-outremonde-retouche", id: id1, room: "r0_1", version: "2.228.0", by: "retoucheadmin" });
        expect(kept.objects).toHaveLength(2);
        expect(kept.objects[0]).toEqual({ id: "o1", type: "solid", layer: "gameplay", rect: [rx + 100, ry + rh - 64, 128, 32] }); // the unknown field left out
        expect(kept.objects[1].props).toEqual({ message: "Ici" });
        expect(kept.events).toHaveLength(1);
        const second = await send(admin.token, { objects: [inside("o1")] });
        expect(second.status).toBe(201);
        const id2 = second.body.data.id as number;
        const index = JSON.parse(await (await env.STORAGE.get("outremonde/retouches.json"))!.text());
        expect(index.retouches.map((r: any) => r.id)).toEqual([id2, id1]);

        // The site's only: listed newest first, the older one replaced, the newer waiting for the world's next update.
        expect((await site("GET", "/config/retouches", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/retouches`, { token: admin.token })).status).toBe(401);
        const cookie = await siteLogin(admin);
        const list = async () => (await site("GET", "/config/retouches", cookie)).body.data.retouches;
        expect(await list()).toMatchObject([
            { id: id2, room: "r0_1", region: "racines", objects: 1, events: 0, etat: "en_attente", by: "retoucheadmin" },
            { id: id1, room: "r0_1", objects: 2, events: 1, etat: "remplacee" },
        ]);
        // Published in a world revision (tools/release/publish_outremonde.sh writes which): in the world.
        await env.STORAGE.put("outremonde/actuel.json", JSON.stringify({ revision: 3, retouches: { r0_1: id2, pas_une_salle: 9 } }));
        expect((await list())[0].etat).toBe("appliquee");
        const file = await site("GET", `/config/retouches/${id1}`, cookie);
        expect(file.status).toBe(200);
        expect(file.body.objects).toHaveLength(2);
        expect((await site("GET", "/config/retouches/999999", cookie)).status).toBe(404);
        expect((await site("GET", "/config/retouches/abc", cookie)).status).toBe(404);
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_outremonde_retouche'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });
});
