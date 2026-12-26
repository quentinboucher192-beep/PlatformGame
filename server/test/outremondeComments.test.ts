// 2.217: an administrator's comments on the rooms of L'Outremonde, sent from the game's admin mode (game session, role
// admin), copied to R2 for the developer, and listed on the site with the developer's follow-up (Config › Commentaires).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, registerPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";

beforeEach(resetSite);

describe("outremonde comments", () => {
    it("an administrator's game sends a comment; others cannot; the site lists it with its follow-up", async () => {
        const send = (token: string | undefined, body: unknown) => api("POST", `${V}/outremonde/comments`, { token, body });
        const p = await registerPlayer("commentplayer");
        expect((await send(undefined, { room: "r0_1", text: "trop dur", version: "2.217.0" })).status).toBe(401);
        expect((await send(p.token, { room: "r0_1", text: "trop dur", version: "2.217.0" })).status).toBe(404);  // not an admin

        const admin = await newAdmin("commentadmin");
        expect((await send(admin.token, { room: "R0 1", text: "x", version: "2.217.0" })).status).toBe(400);
        expect((await send(admin.token, { room: "r0_1", text: "   ", version: "2.217.0" })).status).toBe(400);
        expect((await send(admin.token, { room: "r0_1", text: "x".repeat(1001), version: "2.217.0" })).status).toBe(400);
        expect((await send(admin.token, { room: "r0_1", text: "x", version: "vieille" })).status).toBe(400);
        const first = await send(admin.token, { room: "r0_1", text: "  La branche du haut est trop loin.  ", version: "2.217.0" });
        expect(first.status).toBe(201);
        const second = await send(admin.token, { room: "seuil", text: "Rien à dire", version: "2.217.0" });
        expect(second.status).toBe(201);

        // The developer's copy in R2: every comment, newest first.
        const copy = JSON.parse(await (await env.STORAGE.get("outremonde/commentaires.json"))!.text());
        expect(copy.comments.map((c: any) => c.room_id)).toEqual(["seuil", "r0_1"]);
        expect(copy.comments[1].text).toBe("La branche du haut est trop loin.");

        // The follow-up, written by the developer; a malformed entry is left out.
        await env.STORAGE.put(
            "outremonde/commentaires_suivi.json",
            JSON.stringify({
                [first.body.data.id]: { status: "corrige", note: { fr: "Branche abaissée.", en: "Branch lowered." }, version: "2.218.0", rooms: ["r0_1", "r1_4", "PAS UNE SALLE"] },
                [second.body.data.id]: { status: "fini" },
            }),
        );
        expect((await site("GET", "/config/comments", null)).status).toBe(401);
        expect((await api("GET", `${V}/site/config/comments`, { token: admin.token })).status).toBe(401);  // the game's session is not the site's
        const cookie = await siteLogin(admin);
        const list = (await site("GET", "/config/comments", cookie)).body.data.comments;
        expect(list).toHaveLength(2);
        expect(list[0]).toMatchObject({ room: "seuil", by: "commentadmin", version: "2.217.0", suivi: null });
        expect(list[1]).toMatchObject({
            room: "r0_1",
            text: "La branche du haut est trop loin.",
            suivi: { status: "corrige", note: { fr: "Branche abaissée.", en: "Branch lowered." }, version: "2.218.0", rooms: ["r0_1", "r1_4"] },
        });
        const log = await env.DB.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE action = 'admin_outremonde_comment'").first<{ n: number }>();
        expect(log?.n).toBe(2);
    });

    it("the preview of the rooms being changed (2.219): the site's only, given as stored, a 404 while there is none", async () => {
        const cookie = await siteLogin(await newAdmin("apercuadmin"));
        expect((await site("GET", "/config/comments/apercu", null)).status).toBe(401);
        expect((await site("GET", "/config/comments/apercu", cookie)).status).toBe(404);
        const preview = { version: "2.219.0", rooms: ["r0_1"], index: { regions: [] }, regions: {} };
        await env.STORAGE.put("outremonde/apercu.json", JSON.stringify(preview));
        const res = await site("GET", "/config/comments/apercu", cookie);
        expect(res.status).toBe(200);
        expect(res.body).toEqual(preview);
    });
});
