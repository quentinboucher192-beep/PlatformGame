// Site de gestion, step 4 (2.150, apiKeys.ts, docs/online/API_KEYS.md): the administrators' API keys. Created on the
// site and shown once (only the SHA-256 is stored, never logged), the rights each route needs, the expiry, the
// revocation, the owner losing the admin role, the Journal (created, revoked, refused: once an hour per key and
// reason), the rate limits, and a key never managing keys.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { sha256Hex } from "../src/crypto";
import { api, holdClock } from "./helpers";
import { makePng } from "./png";
import { NOVA, V, createKey, journal, newAdmin, publishPack, resetSite, site, siteLogin, withKey } from "./siteFixture";

beforeEach(resetSite);

describe("API keys › creation", () => {
    it("shows the key once; the server keeps its SHA-256, its last 4 characters, never the key", async () => {
        const admin = await newAdmin("KeyMaker");
        const cookie = await siteLogin(admin);
        const res = await site("POST", "/keys", cookie, { body: { name: "  Claude — avis automatique ", rights: ["comment", "read"], expires_in_days: 90 } });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        const { key, api_key } = res.body.data;
        expect(key).toMatch(/^cpk_[A-Za-z0-9_-]{43}$/);
        expect(api_key).toMatchObject({ name: "Claude — avis automatique", last4: key.slice(-4), masked: `cpk_••••${key.slice(-4)}`, rights: ["read", "comment"], state: "active", last_used_at: null });
        const days = (Date.parse(api_key.expires_at) - Date.parse(api_key.created_at)) / 86400000;
        expect(days).toBe(90);

        const row = await env.DB.prepare("SELECT * FROM api_keys WHERE id = ?1").bind(api_key.id).first<Record<string, unknown>>();
        expect(row!.key_hash).toBe(await sha256Hex(key));
        expect(JSON.stringify(row)).not.toContain(key.slice(4, 30));
        // Never again: not in the list, not in the Journal.
        const list = await site("GET", "/keys", cookie);
        expect(list.status).toBe(200);
        expect(JSON.stringify(list.body)).not.toContain(key.slice(4, 30));
        expect(list.body.data.keys).toHaveLength(1);
        expect(list.body.data).toMatchObject({ rights: ["read", "comment", "propose", "publish"], rights_allowed: ["read", "comment", "propose", "publish"], expiries: [30, 90, 365], max: 20, name_max: 60 });
        const [created] = await journal("admin_key_created");
        expect(created!.details).toMatchObject({ by_username: "KeyMaker", key: { id: api_key.id, name: "Claude — avis automatique", last4: key.slice(-4), rights: ["read", "comment"] } });
        const all = await env.DB.prepare("SELECT details FROM audit_log").all<{ details: string }>();
        for (const r of all.results) expect(r.details ?? "").not.toContain(key.slice(4, 30));
        // The site's Journal shows it in the kind « Clés API ».
        const log = await site("GET", "/journal?kind=key", cookie);
        expect(log.status).toBe(200);
        expect(log.body.data.entries[0]).toMatchObject({ action: "admin_key_created", key: { name: "Claude — avis automatique", last4: key.slice(-4), rights: ["read", "comment"] } });
    });

    it("refuses a bad name, rights or expiry", async () => {
        const cookie = await siteLogin(await newAdmin("KeyChecker"));
        const bad = [
            { name: "", rights: ["read"], expires_in_days: 30 },
            { name: "x".repeat(61), rights: ["read"], expires_in_days: 30 },
            { name: "ok", rights: [], expires_in_days: 30 },
            { name: "ok", rights: ["admin"], expires_in_days: 30 },
            { name: "ok", rights: ["read", "read"], expires_in_days: 30 },
            { name: "ok", rights: ["read"], expires_in_days: 45 },
            { name: "ok", rights: "read", expires_in_days: 30 },
        ];
        for (const body of bad) {
            const res = await site("POST", "/keys", cookie, { body });
            expect(res.status, JSON.stringify(body)).toBe(400);
        }
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM api_keys").first<number>("n"))!).toBe(0);
    });

    it("needs the site's session and its CSRF headers; a key never manages keys", async () => {
        const cookie = await siteLogin(await newAdmin("KeyGuard"));
        const { key } = await createKey(cookie, ["read", "comment", "propose", "publish"]);
        const noCsrf = await api("POST", `${V}/site/keys`, { body: { name: "x", rights: ["read"], expires_in_days: 30 }, headers: { cookie } });
        expect(noCsrf.status).toBe(403);
        expect(noCsrf.body.error.code).toBe("CSRF_REJECTED");
        expect((await withKey("GET", "/keys", key)).status).toBe(401);
        // A key is not a site session: the cookie routes refuse it (CSRF first for a change).
        expect((await withKey("POST", "/keys", key, { body: { name: "x", rights: ["read"], expires_in_days: 30 } })).status).toBe(403);
        const player = await api("GET", `${V}/site/keys`, {});
        expect(player.status).toBe(401);
    });

    it("an account holds 20 active keys at most", async () => {
        const admin = await newAdmin("KeyHoarder");
        const cookie = await siteLogin(admin);
        const now = new Date().toISOString();
        const later = new Date(Date.now() + 86400000).toISOString();
        await env.DB.batch(
            Array.from({ length: 20 }, (_v, i) =>
                env.DB.prepare("INSERT INTO api_keys (id, player_id, name, key_hash, last4, rights, created_at, expires_at) VALUES (?1, ?2, ?3, ?4, 'abcd', '[\"read\"]', ?5, ?6)").bind(
                    crypto.randomUUID(),
                    admin.id,
                    `k${i}`,
                    "h".repeat(60) + String(i).padStart(4, "0"),
                    now,
                    later,
                ),
            ),
        );
        const res = await site("POST", "/keys", cookie, { body: { name: "one more", rights: ["read"], expires_in_days: 30 } });
        expect(res.status).toBe(409);
        expect(res.body.error.code).toBe("API_KEYS_FULL");
    });

    it("rate-limits the creations of an account", async () => {
        const cookie = await siteLogin(await newAdmin("KeySpammer"));
        holdClock(); // counted in a fixed window of an hour: none ends between the 21 creations
        for (let i = 0; i < 20; i++) {
            const { id } = await createKey(cookie, ["read"], `k${i}`);
            expect((await site("POST", "/keys/revoke", cookie, { body: { id } })).status).toBe(200);
        }
        const res = await site("POST", "/keys", cookie, { body: { name: "k21", rights: ["read"], expires_in_days: 30 } });
        expect(res.status).toBe(429);
    });
});

describe("API keys › use", () => {
    it("/site/keys/me says what the key is, never the key; without a key it is refused", async () => {
        const admin = await newAdmin("KeyUser");
        const cookie = await siteLogin(admin);
        const { key, id } = await createKey(cookie, ["read", "propose"], "Mon PC — cosmic-assets.exe", 365);
        const res = await withKey("GET", "/keys/me", key);
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        expect(res.body.data.key).toMatchObject({ id, name: "Mon PC — cosmic-assets.exe", last4: key.slice(-4), rights: ["read", "propose"] });
        expect(res.body.data.player).toEqual({ id: admin.id, username: "KeyUser" });
        expect(JSON.stringify(res.body)).not.toContain(key.slice(4, 30));
        const none = await site("GET", "/keys/me", cookie);
        expect(none.status).toBe(401);
        expect(none.body.error.code).toBe("API_KEY_REQUIRED");
        const unknown = await withKey("GET", "/keys/me", "cpk_" + "A".repeat(43));
        expect(unknown.status).toBe(401);
        expect(unknown.body.error.code).toBe("API_KEY_INVALID");
        expect((await withKey("GET", "/keys/me", "cpk_short")).body.error.code).toBe("API_KEY_INVALID");
        // last_used_at: written now, not again within the minute.
        const first = await env.DB.prepare("SELECT last_used_at FROM api_keys WHERE id = ?1").bind(id).first<string>("last_used_at");
        expect(first).not.toBeNull();
        await withKey("GET", "/keys/me", key);
        expect(await env.DB.prepare("SELECT last_used_at FROM api_keys WHERE id = ?1").bind(id).first<string>("last_used_at")).toBe(first);
    });

    it("each route asks its right: read, comment, propose, publish; a key needs no CSRF header", async () => {
        const admin = await newAdmin("KeyRights");
        const cookie = await siteLogin(admin);
        await publishPack();
        const read = (await createKey(cookie, ["read"], "read")).key;
        const comment = (await createKey(cookie, ["comment"], "comment")).key;
        const propose = (await createKey(cookie, ["propose"], "propose")).key;
        const publish = (await createKey(cookie, ["read", "publish"], "publish")).key;
        const q = `?path=${encodeURIComponent(NOVA)}`;
        const reads = ["/assets/manifest", `/assets/file${q}`, `/assets/revisions${q}`, "/assets/changes", `/assets/comments${q}`, `/assets/template${q}`];
        for (const path of reads) {
            expect((await withKey("GET", path, read)).status, path).toBe(200);
            const refused = await withKey("GET", path, comment);
            expect(refused.status, path).toBe(403);
            expect(refused.body.error).toMatchObject({ code: "API_KEY_RIGHT_MISSING", details: { right: "read" } });
        }
        const png = await makePng({ width: 64, height: 48, seed: 9 });
        const up = (key: string) => withKey("POST", `/assets/upload${q}`, key, { raw: png, headers: { "content-type": "image/png" } });
        expect((await up(read)).status).toBe(403);
        const proposed = await up(propose);
        expect(proposed.status, JSON.stringify(proposed.body)).toBe(201);
        const revisionId = proposed.body.data.revision.id;
        const post = (key: string) => withKey("POST", "/assets/comments", key, { body: { path: NOVA, text: "Bien." } });
        expect((await post(read)).status).toBe(403);
        expect((await post(comment)).status).toBe(201);
        for (const action of ["try", "publish"]) {
            expect((await withKey("POST", `/assets/revision/${action}`, propose, { body: { id: revisionId } })).status, action).toBe(403);
        }
        const tried = await withKey("POST", "/assets/revision/try", publish, { body: { id: revisionId } });
        expect(tried.status, JSON.stringify(tried.body)).toBe(200);
        // The trial is the key owner's: the game's list shows it to their own game session.
        const game = await api("GET", `${V}/assets/overrides`, { token: admin.token });
        expect(game.status).toBe(200);
        expect(JSON.stringify(game.body)).toContain(NOVA);
        const published = await withKey("POST", "/assets/revision/publish", publish, { body: { id: revisionId } });
        expect(published.status, JSON.stringify(published.body)).toBe(200);
        // The Journal says which key acted.
        const [entry] = await journal("admin_asset_published");
        expect(entry!.details).toMatchObject({ by_username: "KeyRights", key: { name: "publish", rights: ["read", "publish"] } });
    });

    it("a revoked key stops at once; it leaves the list, the Journal keeps it", async () => {
        const cookie = await siteLogin(await newAdmin("KeyRevoker"));
        const { key, id } = await createKey(cookie, ["read"]);
        expect((await withKey("GET", "/keys/me", key)).status).toBe(200);
        const res = await site("POST", "/keys/revoke", cookie, { body: { id } });
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        const after = await withKey("GET", "/keys/me", key);
        expect(after.status).toBe(401);
        expect(after.body.error.code).toBe("API_KEY_REVOKED");
        expect((await site("GET", "/keys", cookie)).body.data.keys).toHaveLength(0);
        expect((await site("POST", "/keys/revoke", cookie, { body: { id } })).status).toBe(404);
        const [revoked] = await journal("admin_key_revoked");
        expect(revoked!.details.key).toMatchObject({ id, last4: key.slice(-4) });
    });

    it("another account cannot revoke someone else's key", async () => {
        const owner = await siteLogin(await newAdmin("KeyOwner"));
        const other = await siteLogin(await newAdmin("KeyOther"));
        const { key, id } = await createKey(owner, ["read"]);
        expect((await site("POST", "/keys/revoke", other, { body: { id } })).status).toBe(404);
        expect((await withKey("GET", "/keys/me", key)).status).toBe(200);
    });

    it("an expired key is refused; the refusal goes to the Journal once an hour per reason", async () => {
        const cookie = await siteLogin(await newAdmin("KeyExpired"));
        const { key, id } = await createKey(cookie, ["read"]);
        await env.DB.prepare("UPDATE api_keys SET expires_at = ?2 WHERE id = ?1").bind(id, new Date(Date.now() - 1000).toISOString()).run();
        for (let i = 0; i < 3; i++) {
            const res = await withKey("GET", "/assets/manifest", key);
            expect(res.status).toBe(401);
            expect(res.body.error.code).toBe("API_KEY_EXPIRED");
        }
        const refusals = await journal("admin_key_refused");
        expect(refusals).toHaveLength(1);
        expect(refusals[0]!.details).toMatchObject({ reason: "expired", key: { id, name: "Test" } });
        // An hour later, one more line.
        await env.DB.prepare("UPDATE api_key_refusals SET logged_at = ?2 WHERE key_id = ?1").bind(id, new Date(Date.now() - 3601000).toISOString()).run();
        await withKey("GET", "/assets/manifest", key);
        expect(await journal("admin_key_refused")).toHaveLength(2);
    });

    it("a missing right is refused and journaled (with the right asked)", async () => {
        const cookie = await siteLogin(await newAdmin("KeyNoRight"));
        await publishPack();
        const { key } = await createKey(cookie, ["read"]);
        const res = await withKey("POST", "/assets/comments", key, { body: { path: NOVA, text: "x" } });
        expect(res.status).toBe(403);
        const [refused] = await journal("admin_key_refused");
        expect(refused!.details).toMatchObject({ reason: "right", key: { right: "comment" } });
    });

    it("the owner losing the admin role stops the key (and refuses creating rights the role lacks)", async () => {
        const admin = await newAdmin("KeyDemoted");
        const cookie = await siteLogin(admin);
        const { key } = await createKey(cookie, ["read", "publish"]);
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(admin.id).run();
        const res = await withKey("GET", "/assets/manifest", key);
        expect(res.status).toBe(403);
        expect(res.body.error.code).toBe("API_KEY_OWNER_NOT_ADMIN");
        const [refused] = await journal("admin_key_refused");
        expect(refused!.details.reason).toBe("role");
        // Back to admin: the key works again (nothing was deleted), and a suspended admin's key does not.
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(admin.id).run();
        expect((await withKey("GET", "/assets/manifest", key)).status).toBe(200);
        await env.DB.prepare("UPDATE players SET account_status = 'suspended' WHERE id = ?1").bind(admin.id).run();
        expect((await withKey("GET", "/assets/manifest", key)).status).toBe(403);
    });

    it("rate-limits each key's calls and the unknown keys of an address", async () => {
        const cookie = await siteLogin(await newAdmin("KeyBusy"));
        const { key } = await createKey(cookie, ["read"]);
        holdClock(); // counted in fixed windows (an hour, 15 minutes): none ends between the calls below
        expect((await withKey("GET", "/keys/me", key)).status).toBe(200);
        await env.DB.prepare("UPDATE rate_limits SET count = 1200 WHERE bucket LIKE 'api\\_key:%' ESCAPE '\\'").run();
        expect((await withKey("GET", "/keys/me", key)).status).toBe(429);
        const ip = "10.250.1.1";
        for (let i = 0; i < 30; i++) expect((await withKey("GET", "/keys/me", "cpk_" + "B".repeat(43), { ip })).status).toBe(401);
        expect((await withKey("GET", "/keys/me", "cpk_" + "B".repeat(43), { ip })).status).toBe(429);
    });

    it("the daily maintenance forgets the keys revoked or expired a month ago", async () => {
        const { pruneStatements } = await import("../src/apiKeys");
        const cookie = await siteLogin(await newAdmin("KeyPruned"));
        const old = await createKey(cookie, ["read"], "old");
        const live = await createKey(cookie, ["read"], "live");
        await env.DB.prepare("UPDATE api_keys SET expires_at = ?2 WHERE id = ?1").bind(old.id, new Date(Date.now() - 31 * 86400000).toISOString()).run();
        await env.DB.batch(pruneStatements(env.DB, Date.now()));
        const ids = (await env.DB.prepare("SELECT id FROM api_keys").all<{ id: string }>()).results.map((r) => r.id);
        expect(ids).toEqual([live.id]);
    });
});
