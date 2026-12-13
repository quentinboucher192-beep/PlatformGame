// Site de gestion, step 4 (2.151, assetComments.ts, docs/online/SITE.md « Avis »): the comments under an asset.
// Text limits (plain text, 1 to 4000 characters), replies one level deep, the screenshots (checked PNGs, 4 at most,
// private), a comment through a key shown « Automatique » with the key's name, the Journal, and a comment never
// changing a revision's status.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { pruneOrphanImages } from "../src/assetComments";
import { api } from "./helpers";
import { chunk, makePng } from "./png";
import { ICON, NOVA, V, bytesOf, createKey, journal, newAdmin, publishPack, resetSite, site, siteLogin, upload, withKey } from "./siteFixture";

beforeEach(resetSite);

const post = (cookie: string, body: unknown) => site("POST", "/assets/comments", cookie, { body });
const comments = (cookie: string, path = NOVA) => site("GET", `/assets/comments?path=${encodeURIComponent(path)}`, cookie);
const sendImage = (cookie: string, png: Uint8Array, type = "image/png") => site("POST", "/assets/comment-images", cookie, { raw: png, headers: { "content-type": type } });

describe("Avis › text", () => {
    it("a comment is plain text, kept with its author; newest first", async () => {
        const cookie = await siteLogin(await newAdmin("Critic"));
        await publishPack();
        const a = await post(cookie, { path: NOVA, text: "  Premier avis\r\nsur deux lignes  " });
        expect(a.status, JSON.stringify(a.body)).toBe(201);
        expect(a.body.data.comment).toMatchObject({ path: NOVA, text: "Premier avis\nsur deux lignes", parent_id: null, automatic: false, key: null, author: { username: "Critic" }, images: [], replies: [] });
        await post(cookie, { path: NOVA, text: "<b>Second</b>" });
        const list = await comments(cookie);
        expect(list.status).toBe(200);
        expect(list.body.data.comments.map((c: any) => c.text)).toEqual(["<b>Second</b>", "Premier avis\nsur deux lignes"]);
        expect(list.body.data).toMatchObject({ total: 2, max_text: 4000, max_images: 4 });
        const [entry] = await journal("admin_asset_commented");
        expect(entry!.details).toMatchObject({ by_username: "Critic", asset: { path: NOVA, revision: null }, asset_comment: { images: 0, excerpt: "<b>Second</b>" } });
        // The site's Journal shows it among « Textures ».
        const log = await site("GET", "/journal?kind=asset", cookie);
        expect(log.body.data.entries[0]).toMatchObject({ action: "admin_asset_commented", asset: { path: NOVA }, asset_comment: { excerpt: "<b>Second</b>" } });
    });

    it("refuses an empty or too long text, an unknown path, a bad field", async () => {
        const cookie = await siteLogin(await newAdmin("Strict"));
        await publishPack();
        for (const body of [{ path: NOVA, text: "" }, { path: NOVA, text: "   \n " }, { path: NOVA, text: "x".repeat(4001) }, { path: NOVA }, { path: NOVA, text: "ok", other: 1 }, { path: NOVA, text: "ok", images: [1, 1] }, { path: NOVA, text: "ok", images: [1, 2, 3, 4, 5] }])
            expect((await post(cookie, body)).status, JSON.stringify(body).slice(0, 80)).toBe(400);
        expect((await post(cookie, { path: NOVA, text: "x".repeat(4000) })).status).toBe(201);
        const unknown = await post(cookie, { path: "sprites/none.png", text: "?" });
        expect(unknown.status).toBe(404);
        expect(unknown.body.error.code).toBe("ASSET_NOT_FOUND");
        // CSRF for a cookie.
        const noCsrf = await api("POST", `${V}/site/assets/comments`, { body: { path: NOVA, text: "x" }, headers: { cookie } });
        expect(noCsrf.status).toBe(403);
    });

    it("replies one level deep, under a comment of the same path", async () => {
        const cookie = await siteLogin(await newAdmin("Replier"));
        await publishPack();
        const top = (await post(cookie, { path: NOVA, text: "Avis" })).body.data.comment.id;
        const reply = await post(cookie, { path: NOVA, text: "Réponse", parent: top });
        expect(reply.status).toBe(201);
        const deeper = await post(cookie, { path: NOVA, text: "Trop profond", parent: reply.body.data.comment.id });
        expect(deeper.status).toBe(409);
        expect(deeper.body.error.code).toBe("COMMENT_REPLY_DEPTH");
        const elsewhere = await post(cookie, { path: ICON, text: "Ailleurs", parent: top });
        expect(elsewhere.status).toBe(404);
        expect(elsewhere.body.error.code).toBe("COMMENT_NOT_FOUND");
        const list = (await comments(cookie)).body.data;
        expect(list.total).toBe(1);
        expect(list.comments[0].replies.map((r: any) => r.text)).toEqual(["Réponse"]);
    });

    it("names the revision it is about, and never changes its status", async () => {
        const cookie = await siteLogin(await newAdmin("Reviewer"));
        await publishPack();
        const rev = (await upload(cookie, NOVA, await makePng({ width: 64, height: 48, seed: 5 }))).body.data.revision;
        const before = await env.DB.prepare("SELECT generation FROM asset_override_state").first<number>("generation");
        const res = await post(cookie, { path: NOVA, text: "Les pieds dépassent de la case 3.", revision_id: rev.id });
        expect(res.status).toBe(201);
        expect(res.body.data.comment.revision).toEqual({ id: rev.id, revision: 1 });
        const row = await env.DB.prepare("SELECT status FROM asset_overrides WHERE id = ?1").bind(rev.id).first<string>("status");
        expect(row).toBe("proposed");
        expect(await env.DB.prepare("SELECT generation FROM asset_override_state").first<number>("generation")).toBe(before);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM asset_override_trials").first<number>("n"))!).toBe(0);
        const wrong = await post(cookie, { path: ICON, text: "x", revision_id: rev.id });
        expect(wrong.status).toBe(404);
        expect(wrong.body.error.code).toBe("REVISION_NOT_FOUND");
    });

    it("through a key: « Automatique », the key's name, the Journal says which key", async () => {
        const cookie = await siteLogin(await newAdmin("Owner"));
        await publishPack();
        const { key } = await createKey(cookie, ["read", "comment"], "Claude — avis automatique");
        const res = await withKey("POST", "/assets/comments", key, { body: { path: NOVA, text: "Avis automatique." } });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        expect(res.body.data.comment).toMatchObject({ automatic: true, key: { name: "Claude — avis automatique" }, author: { username: "Owner" } });
        const listed = await withKey("GET", `/assets/comments?path=${encodeURIComponent(NOVA)}`, key);
        expect(listed.body.data.comments[0].automatic).toBe(true);
        const [entry] = await journal("admin_asset_commented");
        expect(entry!.details).toMatchObject({ by_username: "Owner", key: { name: "Claude — avis automatique" } });
    });
});

describe("Avis › screenshots", () => {
    it("a checked PNG, attached to the next comment, served only to the site or a key with « read »", async () => {
        const admin = await newAdmin("Shooter");
        const cookie = await siteLogin(admin);
        await publishPack();
        const png = await makePng({ width: 320, height: 180, seed: 11 });
        const up = await sendImage(cookie, png);
        expect(up.status, JSON.stringify(up.body)).toBe(201);
        const id = up.body.data.image.id;
        expect(up.body.data.image).toMatchObject({ width: 320, height: 180, bytes: png.byteLength });
        expect((await env.STORAGE.head(`assetcomments/${up.body.data.image.sha256}.png`))?.size).toBe(png.byteLength);
        const res = await post(cookie, { path: NOVA, text: "Capture en jeu.", images: [id] });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        expect(res.body.data.comment.images.map((i: any) => i.id)).toEqual([id]);
        // Served: the site's session, a key with « read »; never without one, nor to a key without « read ».
        const file = await site("GET", `/assets/comment-images/file?id=${id}`, cookie);
        expect(file.status).toBe(200);
        expect(file.headers.get("content-type")).toBe("image/png");
        expect(file.headers.get("cache-control")).toContain("private");
        expect(bytesOf(file.body)).toEqual(png);
        expect((await api("GET", `${V}/site/assets/comment-images/file?id=${id}`)).status).toBe(401);
        const reader = (await createKey(cookie, ["read"], "reader")).key;
        const writer = (await createKey(cookie, ["comment"], "writer")).key;
        expect((await withKey("GET", `/assets/comment-images/file?id=${id}`, reader)).status).toBe(200);
        expect((await withKey("GET", `/assets/comment-images/file?id=${id}`, writer)).status).toBe(403);
        // Attached once only.
        const again = await post(cookie, { path: NOVA, text: "Encore", images: [id] });
        expect(again.status).toBe(409);
        expect(again.body.error.code).toBe("COMMENT_IMAGE_UNKNOWN");
    });

    it("refuses what is not a readable PNG, more than 3840 × 2160, more than 2 MB", async () => {
        const cookie = await siteLogin(await newAdmin("BadShots"));
        const notPng = await sendImage(cookie, new TextEncoder().encode("not a png at all"));
        expect(notPng.status).toBe(422);
        expect(notPng.body.error.code).toBe("COMMENT_IMAGE_REFUSED");
        expect(notPng.body.error.details.checks.some((c: any) => !c.ok)).toBe(true);
        const wide = await sendImage(cookie, await makePng({ width: 3841, height: 2, seed: 1 }));
        expect(wide.status).toBe(422);
        expect(wide.body.error.details.checks.at(-1)).toMatchObject({ id: "dimensions", ok: false, args: [3841, 2, 3840, 2160] });
        const heavy = await sendImage(cookie, await makePng({ width: 4, height: 4, after: [chunk("tEXt", new Uint8Array(2 * 1024 * 1024).fill(65))] }));
        expect(heavy.status).toBe(422);
        expect(heavy.body.error.details.checks[0]).toMatchObject({ id: "weight", ok: false });
        const jpeg = await sendImage(cookie, await makePng({ width: 4, height: 4 }), "image/jpeg");
        expect(jpeg.status).toBe(415);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM asset_comment_images").first<number>("n"))!).toBe(0);
    });

    it("another account cannot use or see a screenshot not attached yet", async () => {
        const mine = await siteLogin(await newAdmin("ShotMine"));
        const other = await siteLogin(await newAdmin("ShotOther"));
        await publishPack();
        const id = (await sendImage(mine, await makePng({ width: 4, height: 4, seed: 2 }))).body.data.image.id;
        expect((await site("GET", `/assets/comment-images/file?id=${id}`, other)).status).toBe(404);
        expect((await site("GET", `/assets/comment-images/file?id=${id}`, mine)).status).toBe(200);
        const res = await post(other, { path: NOVA, text: "Pas à moi", images: [id] });
        expect(res.status).toBe(409);
    });

    it("the daily maintenance deletes a screenshot never attached, a day later", async () => {
        const cookie = await siteLogin(await newAdmin("ShotPrune"));
        await publishPack();
        const kept = (await sendImage(cookie, await makePng({ width: 4, height: 4, seed: 21 }))).body.data.image;
        const lost = (await sendImage(cookie, await makePng({ width: 4, height: 4, seed: 22 }))).body.data.image;
        await post(cookie, { path: NOVA, text: "Avec une capture", images: [kept.id] });
        await env.DB.prepare("UPDATE asset_comment_images SET created_at = ?1").bind(new Date(Date.now() - 2 * 86400000).toISOString()).run();
        expect(await pruneOrphanImages(env)).toBe(1);
        const ids = (await env.DB.prepare("SELECT id FROM asset_comment_images").all<{ id: number }>()).results.map((r) => r.id);
        expect(ids).toEqual([kept.id]);
        expect(await env.STORAGE.head(`assetcomments/${lost.sha256}.png`)).toBeNull();
        expect(await env.STORAGE.head(`assetcomments/${kept.sha256}.png`)).not.toBeNull();
    });
});
