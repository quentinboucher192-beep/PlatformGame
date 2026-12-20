// Site de gestion, step 1 (site.ts, assetPack.ts, docs/online/SITE.md): the login link made by the game
// (its session, the admin role), the site's session (cookie cosmic_site, re-checked on each request),
// CSRF, the asset pack read by range from R2 (a fixture pack built here with the manifest's format), the
// ZIP of a folder (checked with the server's own reader, zip.ts), the favourites, the Journal, the state
// of the server, and the site's static files under /site/.

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { listZip, readEntry } from "../src/zip";
import { sha256Hex } from "../src/crypto";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

const V = "/api/v1";
const ORIGIN = "http://cosmic.test";
const SITE = { origin: ORIGIN, "x-cosmic-site": "1" };

beforeEach(async () => {
    await seedAll();
    await env.DB.batch(["asset_packs", "site_favorites", "site_sessions", "site_login_links"].map((t) => env.DB.prepare(`DELETE FROM ${t}`)));
});

async function makeAdmin(p: TestPlayer): Promise<void> {
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
}

async function newAdmin(name: string): Promise<TestPlayer> {
    const p = await registerPlayer(name);
    await makeAdmin(p);
    return p;
}

/** The token of a login link made by the game. */
async function linkToken(admin: TestPlayer): Promise<string> {
    const res = await api("POST", `${V}/admin/site/link`, { token: admin.token, body: {} });
    expect(res.status, JSON.stringify(res.body)).toBe(200);
    const url = new URL(res.body.data.url);
    expect(url.origin).toBe(ORIGIN);
    expect(url.pathname).toBe("/site/admin");
    expect(url.hash.startsWith("#login=")).toBe(true);
    return url.hash.slice("#login=".length);
}

/** Logs `admin` in on the site; the cookie to send back. */
async function siteLogin(admin: TestPlayer): Promise<string> {
    const res = await api("POST", `${V}/site/session`, { body: { token: await linkToken(admin) }, headers: SITE });
    expect(res.status, JSON.stringify(res.body)).toBe(200);
    return res.headers.get("set-cookie")!.split(";")[0]!;
}

const site = (method: string, path: string, cookie: string | null, opts: { body?: unknown; headers?: Record<string, string> } = {}) =>
    api(method, `${V}/site${path}`, { ...opts, headers: { ...(method === "GET" ? {} : SITE), ...(cookie ? { cookie } : {}), ...opts.headers } });

// ------------------------------------------------------------------ fixture pack

const CRC_TABLE = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; ++n) {
        let c = n;
        for (let k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
        t[n] = c >>> 0;
    }
    return t;
})();
function crc32(b: Uint8Array): number {
    let c = 0xffffffff;
    for (const x of b) c = CRC_TABLE[(c ^ x) & 0xff]! ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
}

const PNG_MAGIC = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
/** Bytes that look like a PNG, distinct per seed. */
function fakePng(seed: number, size: number): Uint8Array {
    const b = new Uint8Array(size);
    b.set(PNG_MAGIC);
    for (let i = PNG_MAGIC.length; i < size; ++i) b[i] = (i * 31 + seed * 7) & 0xff;
    return b;
}

interface FixtureFile {
    path: string;
    folder: string;
    type: string;
    data: Uint8Array;
    thumb?: Uint8Array;
    extra?: Record<string, unknown>;
}

const FOLDERS = [
    { id: "characters", name: "Personnages", parent: "", order: 0 },
    { id: "characters/nova", name: "Nova", parent: "characters", order: 0 },
    { id: "boss", name: "Boss", parent: "", order: 1 },
    { id: "boss/confins/kraken", name: "Kraken", parent: "boss", order: 0 },
    { id: "sounds", name: "Sons", parent: "", order: 2 },
];

const FILES: FixtureFile[] = [
    { path: "sprites/player/nova.png", folder: "characters/nova", type: "image", data: fakePng(1, 300), thumb: fakePng(9, 40), extra: { width: 32, height: 96 } },
    {
        path: "sprites/player/nova_anim.json",
        folder: "characters/nova",
        type: "animation",
        data: new TextEncoder().encode('{"frames":6}'),
        extra: { width: 32, height: 48, sheet: "sprites/player/nova.png", frames: 6, clips: [{ name: "idle", frames: 6, seconds: 0.86, loop: true }] },
    },
    { path: "sprites/characters/guide.png", folder: "characters", type: "image", data: fakePng(2, 120) },
    { path: "sprites/boss/kraken.png", folder: "boss/confins/kraken", type: "image", data: fakePng(3, 500), extra: { uses: [{ kind: "Boss", name: "Kraken", count: 1 }] } },
    { path: "audio/sfx/jump.wav", folder: "sounds", type: "sound", data: new Uint8Array(Array.from({ length: 64 }, (_v, i) => (i * 5) & 0xff)), extra: { durationMs: 120 } },
    { path: "audio/sfx/empty.ogg", folder: "sounds", type: "sound", data: new Uint8Array(0) },
];

interface Published {
    sha: string;
    pack: Uint8Array;
    manifest: any;
}

/**
 * Builds pack.bin (the files, then the thumbnails) and its manifest like the release tool, puts both in R2 and
 * the row in asset_packs. `tamper` changes the manifest before it is stored; `declaredBytes` overrides packBytes.
 */
async function publishPack(
    files: FixtureFile[] = FILES,
    opts: { publishedAt?: string; tamper?: (m: any) => void; declaredBytes?: number; gameVersion?: string } = {},
): Promise<Published> {
    const parts: Uint8Array[] = [];
    let at = 0;
    const assets: any[] = [];
    for (const f of files) {
        assets.push({
            path: f.path,
            name: f.path.slice(f.path.lastIndexOf("/") + 1),
            folder: f.folder,
            type: f.type,
            bytes: f.data.byteLength,
            sha256: await sha256Hex(f.data),
            crc32: crc32(f.data),
            offset: at,
            length: f.data.byteLength,
            width: 0,
            height: 0,
            sheet: "",
            frames: 0,
            clips: [],
            durationMs: 0,
            uses: [],
            unused: false,
            thumb: null,
            ...f.extra,
        });
        parts.push(f.data);
        at += f.data.byteLength;
    }
    files.forEach((f, i) => {
        if (!f.thumb) return;
        assets[i].thumb = { offset: at, length: f.thumb.byteLength, width: 96, height: 96 };
        parts.push(f.thumb);
        at += f.thumb.byteLength;
    });
    const pack = new Uint8Array(at);
    let o = 0;
    for (const p of parts) {
        pack.set(p, o);
        o += p.byteLength;
    }
    const sha = await sha256Hex(pack);
    const folders = FOLDERS.map((f) => ({ ...f, count: 0, bytes: 0 }));
    const manifest: any = {
        format: "cosmic.asset_pack",
        formatVersion: 1,
        gameVersion: opts.gameVersion ?? "2.148.0",
        packSha256: sha,
        packBytes: opts.declaredBytes ?? pack.byteLength,
        folders,
        assets,
    };
    opts.tamper?.(manifest);
    await env.STORAGE.put(`assetpacks/${sha}/pack.bin`, pack);
    await env.STORAGE.put(`assetpacks/${sha}/manifest.json`, JSON.stringify(manifest));
    await env.DB.prepare(
        "INSERT INTO asset_packs (sha256, game_version, pack_key, manifest_key, pack_bytes, asset_count, published_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)",
    )
        .bind(sha, manifest.gameVersion, `assetpacks/${sha}/pack.bin`, `assetpacks/${sha}/manifest.json`, manifest.packBytes, assets.length, opts.publishedAt ?? new Date().toISOString())
        .run();
    return { sha, pack, manifest };
}

const bytesOf = (body: unknown) => new Uint8Array(body as ArrayBuffer);

// ------------------------------------------------------------------ login

describe("Site de gestion › connexion", () => {
    it("an administrator signed in on the public site opens the management site from there; anyone else is refused", async () => {
        const webLogin = async (p: TestPlayer) => {
            const r = await api("POST", `${V}/web/login`, { body: { username: p.username, password: p.password }, headers: SITE });
            expect(r.status, JSON.stringify(r.body)).toBe(200);
            return r.headers.get("set-cookie")!.split(";")[0]!;
        };
        expect((await site("POST", "/session/web", null, { body: {} })).status).toBe(401);
        const player = await registerPlayer("webplain");
        expect((await site("POST", "/session/web", await webLogin(player), { body: {} })).status).toBe(404);
        const admin = await newAdmin("webadmin");
        const web = await webLogin(admin);
        expect((await site("POST", "/session/web", web, { body: {}, headers: { "x-cosmic-site": "" } })).status).toBe(403);
        const res = await site("POST", "/session/web", web, { body: {} });
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        const cookie = res.headers.get("set-cookie")!;
        expect(cookie).toMatch(/^cosmic_site=/);
        expect(cookie).toContain("HttpOnly");
        expect((await site("GET", "/me", cookie.split(";")[0]!)).status).toBe(200);
    });

    it("the login link needs the game's session and the admin role; only its hash is stored; journaled", async () => {
        const player = await registerPlayer("Kestrel");
        expect((await api("POST", `${V}/admin/site/link`, { body: {} })).status).toBe(401);
        const refused = await api("POST", `${V}/admin/site/link`, { token: player.token, body: {} });
        expect(refused.status).toBe(404);
        expect(refused.body.error.code).toBe("NOT_FOUND");
        const admin = await newAdmin("NovaAdmin");
        const res = await api("POST", `${V}/admin/site/link`, { token: admin.token, body: {} });
        expect(res.status).toBe(200);
        expect(res.body.data.expiresInSec).toBe(300);
        const token = new URL(res.body.data.url).hash.slice("#login=".length);
        expect(token).toMatch(/^[A-Za-z0-9_-]{43}$/); // 32 random bytes
        const rows = (await env.DB.prepare("SELECT * FROM site_login_links").all<any>()).results;
        expect(rows).toHaveLength(1);
        expect(rows[0].token_hash).toBe(await sha256Hex(token));
        expect(JSON.stringify(rows)).not.toContain(token);
        expect(Date.parse(rows[0].expires_at) - Date.parse(rows[0].created_at)).toBe(300_000);
        // A body with a field is refused (the body is {}).
        expect((await api("POST", `${V}/admin/site/link`, { token: admin.token, body: { player: player.id } })).status).toBe(400);
        const log = await api("GET", `${V}/admin/log?kind=site`, { token: admin.token });
        expect(log.body.data.entries.map((e: any) => e.action)).toEqual(["admin_site_link"]);
    });

    it("a link opens one session of 8 hours (cookie HttpOnly, Secure, SameSite=Strict), once, journaled", async () => {
        const admin = await newAdmin("NovaAdmin");
        const token = await linkToken(admin);
        const res = await api("POST", `${V}/site/session`, { body: { token }, headers: SITE });
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        expect(res.body.data.player).toMatchObject({ id: admin.id, username: "NovaAdmin", role: "admin" });
        expect(res.body.data.environment).toBe("development");
        expect(res.body.data.server.api_version).toBe("1.0.0");
        const cookie = res.headers.get("set-cookie")!;
        expect(cookie).toMatch(/^cosmic_site=[A-Za-z0-9_-]{43}; HttpOnly; Secure; SameSite=Strict; Path=\/api\/v1\/site; Max-Age=28800$/);
        const value = cookie.split(";")[0]!.split("=")[1]!;
        const session = await env.DB.prepare("SELECT * FROM site_sessions").first<any>();
        expect(session.token_hash).toBe(await sha256Hex(value));
        expect(Date.parse(session.expires_at) - Date.parse(session.created_at)).toBeGreaterThan(8 * 3600_000 - 5000);
        // Single use.
        const again = await api("POST", `${V}/site/session`, { body: { token }, headers: SITE });
        expect(again.status).toBe(401);
        expect(again.body.error.code).toBe("LINK_USED");
        const me = await site("GET", "/me", cookie.split(";")[0]!);
        expect(me.status).toBe(200);
        expect(me.body.data.player.username).toBe("NovaAdmin");
        const log = await api("GET", `${V}/admin/log?kind=site`, { token: admin.token });
        expect(log.body.data.entries.map((e: any) => e.action)).toEqual(["site_login", "admin_site_link"]);
    });

    it("refuses an unknown, expired or malformed link, and a link whose account lost the role", async () => {
        const admin = await newAdmin("NovaAdmin");
        const unknown = await api("POST", `${V}/site/session`, { body: { token: "A".repeat(43) }, headers: SITE });
        expect(unknown.status).toBe(401);
        expect(unknown.body.error.code).toBe("LINK_INVALID");
        expect((await api("POST", `${V}/site/session`, { body: { token: "../../x" }, headers: SITE })).body.error.code).toBe("LINK_INVALID");
        expect((await api("POST", `${V}/site/session`, { body: {}, headers: SITE })).status).toBe(400);
        const expired = await linkToken(admin);
        await env.DB.prepare("UPDATE site_login_links SET expires_at = ?1").bind(new Date(Date.now() - 1000).toISOString()).run();
        const late = await api("POST", `${V}/site/session`, { body: { token: expired }, headers: SITE });
        expect(late.status).toBe(401);
        expect(late.body.error.code).toBe("LINK_EXPIRED");
        const token = await linkToken(admin);
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(admin.id).run();
        const lost = await api("POST", `${V}/site/session`, { body: { token }, headers: SITE });
        expect(lost.status).toBe(401);
        expect(lost.headers.get("set-cookie")).not.toMatch(/Max-Age=28800/);
        expect(await env.DB.prepare("SELECT COUNT(*) AS n FROM site_sessions").first("n")).toBe(0);
    });

    it("CSRF: every request that changes something needs X-Cosmic-Site: 1 and the Worker's own origin", async () => {
        const admin = await newAdmin("NovaAdmin");
        const token = await linkToken(admin);
        const tries: Record<string, string>[] = [{ origin: ORIGIN }, { "x-cosmic-site": "1" }, { origin: "https://evil.example", "x-cosmic-site": "1" }, { origin: "null", "x-cosmic-site": "1" }];
        for (const headers of tries) {
            const res = await api("POST", `${V}/site/session`, { body: { token }, headers });
            expect(res.status).toBe(403);
            expect(res.body.error.code).toBe("CSRF_REJECTED");
        }
        // The link was not spent by the refused requests.
        const cookie = (await api("POST", `${V}/site/session`, { body: { token }, headers: SITE })).headers.get("set-cookie")!.split(";")[0]!;
        await publishPack();
        const put = await api("PUT", `${V}/site/favorites`, { body: { path: "sprites/player/nova.png" }, headers: { cookie, origin: "https://evil.example", "x-cosmic-site": "1" } });
        expect(put.status).toBe(403);
        const del = await api("DELETE", `${V}/site/favorites?path=sprites/player/nova.png`, { headers: { cookie, origin: ORIGIN } });
        expect(del.status).toBe(403);
        const out = await api("POST", `${V}/site/logout`, { headers: { cookie } });
        expect(out.status).toBe(403);
        expect((await site("GET", "/me", cookie)).status).toBe(200);
    });
});

describe("Site de gestion › session", () => {
    const ROUTES = ["/me", "/assets/manifest", "/assets/file?path=x", "/assets/thumb?path=x", "/assets/zip?folder=x", "/favorites", "/journal", "/status"];

    it("every route needs the site's cookie (the game's bearer token is not one)", async () => {
        const admin = await newAdmin("NovaAdmin");
        for (const path of ROUTES) {
            const res = await site("GET", path, null);
            expect(res.status, path).toBe(401);
            expect(res.body.error.code).toBe("SITE_SESSION_REQUIRED");
            expect((await api("GET", `${V}/site${path}`, { token: admin.token })).status, path).toBe(401);
        }
        const bad = await site("GET", "/me", "cosmic_site=" + "B".repeat(43));
        expect(bad.status).toBe(401);
        expect(bad.body.error.code).toBe("SITE_SESSION_EXPIRED");
        expect(bad.headers.get("set-cookie")).toMatch(/^cosmic_site=; .*Max-Age=0$/);
        expect((await site("PUT", "/favorites", null, { body: { path: "a" } })).status).toBe(401);
    });

    it("the role is checked on each request: lost mid-session, the routes vanish and the sessions end", async () => {
        const admin = await newAdmin("NovaAdmin");
        const other = await newAdmin("Orion");
        const cookie = await siteLogin(admin);
        const otherCookie = await siteLogin(other);
        expect((await site("GET", "/status", cookie)).status).toBe(200);
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(admin.id).run();
        for (const path of ROUTES) {
            const res = await site("GET", path, cookie);
            if (res.status === 404) expect(res.body.error.code).toBe("NOT_FOUND");
            else expect(res.status, path).toBe(401); // the first 404 ended the session
        }
        // Made admin again: the old session stays ended.
        await makeAdmin(admin);
        expect((await site("GET", "/me", cookie)).status).toBe(401);
        // A suspended account: the same.
        await env.DB.prepare("UPDATE players SET account_status = 'suspended' WHERE id = ?1").bind(other.id).run();
        expect((await site("GET", "/me", otherCookie)).status).toBe(404);
    });

    it("expires after 8 hours; logout ends it and clears the cookie", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await env.DB.prepare("UPDATE site_sessions SET expires_at = ?1").bind(new Date(Date.now() - 1).toISOString()).run();
        expect((await site("GET", "/me", cookie)).body.error.code).toBe("SITE_SESSION_EXPIRED");
        const cookie2 = await siteLogin(admin);
        const out = await site("POST", "/logout", cookie2);
        expect(out.status).toBe(200);
        expect(out.body.data.logged_out).toBe(true);
        expect(out.headers.get("set-cookie")).toMatch(/^cosmic_site=; HttpOnly; Secure; SameSite=Strict; Path=\/api\/v1\/site; Max-Age=0$/);
        expect((await site("GET", "/me", cookie2)).status).toBe(401);
    });
});

// ------------------------------------------------------------------ assets

describe("Site de gestion › assets", () => {
    it("says honestly that no pack is published yet", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        const res = await site("GET", "/assets/manifest", cookie);
        expect(res.status).toBe(200);
        expect(res.body.data).toMatchObject({ pack: null, folders: [], assets: [] });
        expect((await site("GET", "/assets/file?path=sprites/player/nova.png", cookie)).body.error.code).toBe("NO_ASSET_PACK");
        expect((await site("GET", "/status", cookie)).body.data.asset_pack).toBeNull();
    });

    it("gives the current pack's manifest without its offsets, validated, with an ETag", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack(FILES.slice(0, 2), { publishedAt: "2026-12-01T00:00:00.000Z", gameVersion: "2.147.0" });
        const p = await publishPack(FILES, {
            publishedAt: "2026-12-10T00:00:00.000Z",
            tamper: (m) => {
                m.assets.push({ ...m.assets[0], path: "../secret.png" });
                m.assets.push({ ...m.assets[0], path: "sprites/out.png", offset: m.packBytes - 2 });
                m.assets.push({ ...m.assets[0] }); // duplicate path
                m.assets.push({ ...m.assets[0], path: "sprites/odd.png", crc32: -1 });
            },
        });
        const res = await site("GET", "/assets/manifest", cookie);
        expect(res.status).toBe(200);
        const d = res.body.data;
        expect(d.pack).toMatchObject({ sha256: p.sha, game_version: "2.148.0", bytes: p.pack.byteLength, asset_count: FILES.length, dropped: 4 });
        expect(d.folders.map((f: any) => f.id)).toEqual(FOLDERS.map((f) => f.id));
        expect(d.assets.map((a: any) => a.path)).toEqual(FILES.map((f) => f.path));
        const nova = d.assets[0];
        expect(nova).not.toHaveProperty("offset");
        expect(nova).not.toHaveProperty("length");
        expect(nova.thumb).toEqual({ width: 96, height: 96 });
        expect(d.assets[1].clips).toEqual([{ name: "idle", frames: 6, seconds: 0.86, loop: true }]);
        expect(d.zip.max_bytes).toBe(300 * 1024 * 1024);
        const etag = res.headers.get("etag")!;
        expect(etag).toBe(`"m-${p.sha}"`);
        const again = await SELF.fetch(`${ORIGIN}${V}/site/assets/manifest`, { headers: { cookie, "if-none-match": etag, "cf-connecting-ip": "10.9.9.9" } });
        expect(again.status).toBe(304);
    });

    it("a manifest that does not match its pack is refused", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack(FILES, { tamper: (m) => (m.packSha256 = "0".repeat(64)) });
        const res = await site("GET", "/assets/manifest", cookie);
        expect(res.status).toBe(503);
        expect(res.body.error.code).toBe("ASSET_PACK_UNAVAILABLE");
    });

    it("serves an asset's bytes by a range read of pack.bin, with its type, as a download, and by HTTP Range", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        for (const f of FILES) {
            const res = await SELF.fetch(`${ORIGIN}${V}/site/assets/file?path=${encodeURIComponent(f.path)}`, { headers: { cookie } });
            expect(res.status, f.path).toBe(200);
            expect(new Uint8Array(await res.arrayBuffer())).toEqual(f.data);
        }
        const png = await site("GET", "/assets/file?path=sprites/player/nova.png", cookie);
        expect(png.headers.get("content-type")).toBe("image/png");
        expect(png.headers.get("content-disposition")).toMatch(/^inline; filename="nova.png"/);
        expect(png.headers.get("content-security-policy")).toContain("sandbox");
        expect(png.headers.get("x-content-type-options")).toBe("nosniff");
        expect(png.headers.get("accept-ranges")).toBe("bytes");
        const wav = await site("GET", "/assets/file?path=audio/sfx/jump.wav&download=1", cookie);
        expect(wav.headers.get("content-type")).toBe("audio/wav");
        expect(wav.headers.get("content-disposition")).toMatch(/^attachment; filename="jump.wav"/);
        const json = await SELF.fetch(`${ORIGIN}${V}/site/assets/file?path=sprites/player/nova_anim.json`, { headers: { cookie } });
        expect(json.headers.get("content-type")).toBe("application/json");
        expect(await json.text()).toBe('{"frames":6}');
        // Range: the bytes asked, inside the asset only.
        const data = FILES[4]!.data;
        const part = await site("GET", "/assets/file?path=audio/sfx/jump.wav", cookie, { headers: { range: "bytes=2-5" } });
        expect(part.status).toBe(206);
        expect(part.headers.get("content-range")).toBe(`bytes 2-5/${data.byteLength}`);
        expect(bytesOf(part.body)).toEqual(data.subarray(2, 6));
        const tail = await site("GET", "/assets/file?path=audio/sfx/jump.wav", cookie, { headers: { range: "bytes=-10" } });
        expect(bytesOf(tail.body)).toEqual(data.subarray(data.byteLength - 10));
        const open = await site("GET", "/assets/file?path=audio/sfx/jump.wav", cookie, { headers: { range: "bytes=60-" } });
        expect(bytesOf(open.body)).toEqual(data.subarray(60));
        const beyond = await site("GET", "/assets/file?path=audio/sfx/jump.wav", cookie, { headers: { range: "bytes=64-70" } });
        expect(beyond.status).toBe(416);
        expect(beyond.headers.get("content-range")).toBe(`bytes */${data.byteLength}`);
        // An empty file.
        const empty = await site("GET", "/assets/file?path=audio/sfx/empty.ogg", cookie);
        expect(empty.status).toBe(200);
        expect(bytesOf(empty.body).byteLength).toBe(0);
        // ETag: the asset's hash.
        const etag = png.headers.get("etag")!;
        const cached = await SELF.fetch(`${ORIGIN}${V}/site/assets/file?path=sprites/player/nova.png`, { headers: { cookie, "if-none-match": etag } });
        expect(cached.status).toBe(304);
    });

    it("only exact paths of the current manifest: never another R2 key, never a path of its own", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        const p = await publishPack();
        await env.STORAGE.put("releases/secret.exe", new Uint8Array([1, 2, 3]));
        for (const path of [
            "../secret.png",
            "sprites/player/../player/nova.png",
            "/sprites/player/nova.png",
            "sprites/player/NOVA.png",
            `assetpacks/${p.sha}/manifest.json`,
            `assetpacks/${p.sha}/pack.bin`,
            "releases/secret.exe",
            "sprites/player/nova.png%00",
        ]) {
            const res = await site("GET", `/assets/file?path=${encodeURIComponent(path)}`, cookie);
            expect(res.status, path).toBe(404);
            expect(res.body.error.code).toBe("ASSET_NOT_FOUND");
        }
        expect((await site("GET", "/assets/file", cookie)).status).toBe(400);
        expect((await site("GET", `/assets/file?path=${"a".repeat(301)}`, cookie)).status).toBe(400);
    });

    it("serves the thumbnails, 404 for an asset without one", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        const p = await publishPack();
        const res = await site("GET", `/assets/thumb?path=sprites/player/nova.png&v=${p.sha}`, cookie);
        expect(res.status).toBe(200);
        expect(res.headers.get("content-type")).toBe("image/png");
        expect(res.headers.get("cache-control")).toContain("immutable");
        expect(bytesOf(res.body)).toEqual(FILES[0]!.thumb);
        const none = await site("GET", "/assets/thumb?path=sprites/boss/kraken.png", cookie);
        expect(none.status).toBe(404);
        expect(none.body.error.code).toBe("THUMB_NOT_FOUND");
    });

    it("streams a valid STORED ZIP of a folder and its sub-folders (read back with zip.ts)", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        const res = await site("GET", "/assets/zip?folder=characters", cookie);
        expect(res.status).toBe(200);
        expect(res.headers.get("content-type")).toBe("application/zip");
        expect(res.headers.get("content-disposition")).toMatch(/^attachment; filename="cosmic-assets-characters.zip"/);
        const zip = bytesOf(res.body);
        expect(Number(res.headers.get("content-length"))).toBe(zip.byteLength);
        const entries = listZip(zip, 100);
        const expected = FILES.filter((f) => f.folder.startsWith("characters"));
        expect(entries.map((e) => e.name).sort()).toEqual(expected.map((f) => f.path).sort());
        for (const e of entries) {
            expect(e.method).toBe(0);
            const data = await readEntry(zip, e);
            const f = expected.find((x) => x.path === e.name)!;
            expect(data).toEqual(f.data);
            // The CRC-32 written up front is the data's.
            const cd = new DataView(zip.buffer, zip.byteOffset);
            expect(cd.getUint32(e.localOffset + 14, true)).toBe(crc32(f.data));
        }
        // A folder with an empty file, and a deep one.
        const sounds = listZip(bytesOf((await site("GET", "/assets/zip?folder=sounds", cookie)).body), 10);
        expect(sounds.map((e) => [e.name, e.size])).toEqual([
            ["audio/sfx/jump.wav", 64],
            ["audio/sfx/empty.ogg", 0],
        ]);
        const boss = bytesOf((await site("GET", "/assets/zip?folder=boss", cookie)).body);
        const be = listZip(boss, 10);
        expect(be.map((e) => e.name)).toEqual(["sprites/boss/kraken.png"]);
        expect(await readEntry(boss, be[0]!)).toEqual(FILES[3]!.data);
        const unknown = await site("GET", "/assets/zip?folder=nope", cookie);
        expect(unknown.status).toBe(404);
        expect(unknown.body.error.code).toBe("FOLDER_NOT_FOUND");
    });

    it("refuses a ZIP above 300 MB with a clear message, before reading anything", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        const big = 301 * 1024 * 1024;
        await publishPack(FILES.slice(0, 1), {
            declaredBytes: big + 1000,
            tamper: (m) => m.assets.push({ ...m.assets[0], path: "music/huge.ogg", folder: "characters", type: "music", offset: 1000, length: big, bytes: big, thumb: null }),
        });
        const res = await site("GET", "/assets/zip?folder=characters", cookie);
        expect(res.status).toBe(413);
        expect(res.body.error.code).toBe("ZIP_TOO_LARGE");
        expect(res.body.error.message).toMatch(/300 Mo/);
    });
});

// ------------------------------------------------------------------ favourites, Journal, state

describe("Site de gestion › favoris, journal, état", () => {
    it("adds, lists and removes favourites: paths of the current manifest only, 1000 at most", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack();
        const add = await site("PUT", "/favorites", cookie, { body: { path: "sprites/player/nova.png" } });
        expect(add.status).toBe(200);
        expect(add.body.data.added).toBe(true);
        expect((await site("PUT", "/favorites", cookie, { body: { path: "sprites/player/nova.png" } })).body.data.added).toBe(false);
        expect((await site("PUT", "/favorites", cookie, { body: { path: "sprites/unknown.png" } })).body.error.code).toBe("ASSET_NOT_FOUND");
        expect((await site("PUT", "/favorites", cookie, { body: { path: "../x" } })).status).toBe(404);
        expect((await site("PUT", "/favorites", cookie, { body: {} })).status).toBe(400);
        expect((await site("PUT", "/favorites", cookie, { body: { path: "a", other: 1 } })).status).toBe(400);
        await site("PUT", "/favorites", cookie, { body: { path: "audio/sfx/jump.wav" } });
        const list = await site("GET", "/favorites", cookie);
        expect(list.body.data.favorites.map((f: any) => f.path).sort()).toEqual(["audio/sfx/jump.wav", "sprites/player/nova.png"]);
        expect(list.body.data.missing).toEqual([]);
        // Another account's favourites are its own.
        const otherCookie = await siteLogin(await newAdmin("Orion"));
        expect((await site("GET", "/favorites", otherCookie)).body.data.favorites).toEqual([]);
        // A new pack without the asset: the favourite is listed as missing, and can still be removed.
        await publishPack(FILES.slice(1), { publishedAt: new Date(Date.now() + 1000).toISOString() });
        const after = await site("GET", "/favorites", cookie);
        expect(after.body.data.favorites.map((f: any) => f.path)).toEqual(["audio/sfx/jump.wav"]);
        expect(after.body.data.missing.map((f: any) => f.path)).toEqual(["sprites/player/nova.png"]);
        expect((await site("DELETE", "/favorites?path=sprites/player/nova.png", cookie)).body.data.removed).toBe(true);
        expect((await site("DELETE", "/favorites?path=sprites/player/nova.png", cookie)).status).toBe(404);
        expect((await site("DELETE", "/favorites?path=audio/sfx/empty.ogg", cookie)).body.data.removed).toBe(false);
        // The cap.
        await env.DB.prepare(
            `WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 999)
             INSERT INTO site_favorites (player_id, asset_path, created_at) SELECT ?1, 'old/' || i || '.png', '2026-01-01T00:00:00.000Z' FROM n`,
        )
            .bind(admin.id)
            .run();
        const full = await site("PUT", "/favorites", cookie, { body: { path: "sprites/boss/kraken.png" } });
        expect(full.status).toBe(409);
        expect(full.body.error.code).toBe("FAVORITES_FULL");
    });

    it("gives the admin Journal like the game's, with its filters", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        const all = await site("GET", "/journal?limit=10", cookie);
        expect(all.status).toBe(200);
        expect(all.body.data.entries[0]).toMatchObject({ action: "site_login", actor: { id: admin.id, username: "NovaAdmin" } });
        expect(all.body.data.entries[0]).not.toHaveProperty("ip_hash");
        const game = await api("GET", `${V}/admin/log?limit=10`, { token: admin.token });
        expect(all.body.data.entries).toEqual(game.body.data.entries);
        expect((await site("GET", "/journal?kind=role", cookie)).body.data.entries).toEqual([]);
        expect((await site("GET", "/journal?kind=nope", cookie)).status).toBe(400);
    });

    it("gives the real state of the server", async () => {
        const admin = await newAdmin("NovaAdmin");
        await registerPlayer("Kestrel");
        const cookie = await siteLogin(admin);
        const p = await publishPack();
        await env.DB.prepare(
            "INSERT INTO client_releases (version, version_key, platform, file_key, file_name, size, sha256, notes, notes_en, published_at) VALUES ('2.148.0', 2148000, 'windows', 'releases/x.exe', 'x.exe', 10, ?1, '', '', '2026-12-12T00:00:00.000Z')",
        )
            .bind("e".repeat(64))
            .run();
        const res = await site("GET", "/status", cookie);
        expect(res.status).toBe(200);
        const d = res.body.data;
        expect(d.server).toMatchObject({ api_version: "1.0.0", environment: "development" });
        expect(d.database.ok).toBe(true);
        expect(d.asset_pack).toMatchObject({ sha256: p.sha, game_version: "2.148.0", asset_count: FILES.length, published_count: 1 });
        expect(d.asset_pack.storage).toEqual({ pack_present: true, pack_size_matches: true, manifest_present: true });
        expect(d.latest_release).toMatchObject({ version: "2.148.0" });
        expect(d.players).toMatchObject({ players_total: 2, admins_total: 1, latest_client_version: "2.148.0" });
        expect(d.moderation).toEqual({ comments_reported: 0, comments_hidden: 0, records_pending: 0 });
        expect(d.backups).toMatchObject({ count: 0, latest_ready: null, running: false, imports_waiting: 0, maintenance: null });
        // R2 without the pack: said, not hidden.
        await env.STORAGE.delete(`assetpacks/${p.sha}/pack.bin`);
        expect((await site("GET", "/status", cookie)).body.data.asset_pack.storage.pack_present).toBe(false);
    });
});

// ------------------------------------------------------------------ static files

describe("Site de gestion › pages", () => {
    it("serves the site under /site/ with its security headers; the API is untouched", async () => {
        const root = await SELF.fetch(`${ORIGIN}/site`, { redirect: "manual" });
        expect(root.status).toBe(308);
        expect(root.headers.get("location")).toBe("/site/");
        // The public site is at /site/, the management site at /site/admin.
        expect(await (await SELF.fetch(`${ORIGIN}/site/`)).text()).toContain("communaute.js");
        const page = await SELF.fetch(`${ORIGIN}/site/admin`);
        expect(page.status).toBe(200);
        expect(page.headers.get("content-type")).toMatch(/^text\/html/);
        const csp = page.headers.get("content-security-policy")!;
        for (const d of ["default-src 'self'", "script-src 'self'", "style-src 'self'", "frame-ancestors 'none'", "base-uri 'none'", "img-src 'self' blob: data:", "media-src 'self'", "connect-src 'self'"])
            expect(csp).toContain(d);
        expect(page.headers.get("x-content-type-options")).toBe("nosniff");
        expect(page.headers.get("referrer-policy")).toBe("no-referrer");
        const html = await page.text();
        expect(html).toContain('<script type="module" src="app.js"></script>');
        const js = await SELF.fetch(`${ORIGIN}/site/app.js`);
        expect(js.status).toBe(200);
        expect(js.headers.get("content-type")).toMatch(/javascript/);
        // The files are never served at the root, and an unknown file is a 404.
        expect((await SELF.fetch(`${ORIGIN}/app.js`)).status).toBe(404);
        expect((await SELF.fetch(`${ORIGIN}/site/nope.js`)).status).toBe(404);
        expect((await SELF.fetch(`${ORIGIN}/site/`, { method: "POST" })).status).toBe(405);
        const health = await api("GET", `${V}/health`);
        expect(health.status).toBe(200);
    });
});

describe("Site de gestion › pages", () => {
    // The Worker carries the site's files itself (src/siteFiles.generated.ts, written by scripts/site-i18n.mjs).
    it("serves /site/ and its files with the site's headers, an ETag (304) and 404 for anything else", async () => {
        const page = await SELF.fetch(`${ORIGIN}/site/`);
        expect(page.status).toBe(200);
        expect(page.headers.get("content-type")).toBe("text/html; charset=utf-8");
        expect(page.headers.get("content-security-policy")).toContain("default-src 'self'");
        expect(page.headers.get("x-frame-options")).toBe("DENY");
        expect(await page.text()).toContain("<html");
        const js = await SELF.fetch(`${ORIGIN}/site/app.js`);
        expect(js.status).toBe(200);
        expect(js.headers.get("content-type")).toBe("text/javascript; charset=utf-8");
        const etag = js.headers.get("etag")!;
        expect(etag).toMatch(/^"[0-9a-f]{32}"$/);
        await js.arrayBuffer();
        const again = await SELF.fetch(`${ORIGIN}/site/app.js`, { headers: { "if-none-match": etag } });
        expect(again.status).toBe(304);
        const en = await SELF.fetch(`${ORIGIN}/site/i18n.en.json`);
        expect(en.status).toBe(200);
        expect(en.headers.get("content-type")).toBe("application/json; charset=utf-8");
        await en.arrayBuffer();
        for (const [p, to] of [["/site", "/site/"], ["/site/index.html", "/site/admin"]]) {
            const r = await SELF.fetch(`${ORIGIN}${p}`, { redirect: "manual" });
            expect(r.status).toBe(308);
            expect(r.headers.get("location")).toBe(to);
        }
        const root = await SELF.fetch(`${ORIGIN}/`, { redirect: "manual" });
        expect(root.status).toBe(302);
        expect(root.headers.get("location")).toBe("/site/");
        for (const p of ["/site/nope.js", "/site/../wrangler.jsonc", "/site/constructor", "/site/__proto__"]) {
            const r = await SELF.fetch(`${ORIGIN}${p}`);
            expect(r.status).toBe(404);
            await r.arrayBuffer();
        }
        const post = await SELF.fetch(`${ORIGIN}/site/`, { method: "POST" });
        expect(post.status).toBe(405);
        await post.arrayBuffer();
    });
});
