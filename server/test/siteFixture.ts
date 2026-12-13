// Shared by the tests of the site de gestion's step 4 (2.150: API keys, comments, the sheet for an image AI, the
// command-line tool's download): an administrator and their site session, an API key, and a small asset pack
// (real PNG originals, one sheet cut by an animation JSON, a plain image, a locked one, a sound).

import { env } from "cloudflare:test";
import { expect } from "vitest";
import { sha256Hex } from "../src/crypto";
import { crc32 } from "../src/pngCheck";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { concat, makePng } from "./png";

export const V = "/api/v1";
export const ORIGIN = "http://cosmic.test";
export const SITE = { origin: ORIGIN, "x-cosmic-site": "1" };
/** A sheet of 4 × 3 frames of 16 × 16 (animations/nova.json cuts it), the pivot (8, 12). */
export const NOVA = "sprites/player/nova.png";
export const NOVA_ANIM = "animations/nova.json";
export const ICON = "sprites/ui/icon.png";
export const KRAKEN = "sprites/boss/kraken.png";
export const SOUND = "audio/sfx/jump.wav";

export async function resetSite(): Promise<void> {
    await seedAll();
    await env.DB.batch(
        [
            "asset_comment_images",
            "asset_comments",
            "api_key_refusals",
            "api_keys",
            "asset_override_trials",
            "asset_overrides",
            "asset_packs",
            "site_favorites",
            "site_sessions",
            "site_login_links",
            "client_releases",
        ].map((t) => env.DB.prepare(`DELETE FROM ${t}`)),
    );
    await env.DB.prepare("UPDATE asset_override_state SET generation = 0").run();
    // R2 keeps its objects between the tests of a file.
    for (const prefix of ["assetoverrides/", "assetcomments/", "tools/"]) {
        const old = (await env.STORAGE.list({ prefix })).objects.map((o) => o.key);
        if (old.length) await env.STORAGE.delete(old);
    }
}

export async function newAdmin(name: string): Promise<TestPlayer> {
    const p = await registerPlayer(name);
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
    return p;
}

export async function siteLogin(admin: TestPlayer): Promise<string> {
    const link = await api("POST", `${V}/admin/site/link`, { token: admin.token, body: {} });
    const token = new URL(link.body.data.url).hash.slice("#login=".length);
    const res = await api("POST", `${V}/site/session`, { body: { token }, headers: SITE });
    expect(res.status, JSON.stringify(res.body)).toBe(200);
    return res.headers.get("set-cookie")!.split(";")[0]!;
}

/** A request of the site with its cookie (and, for a change, its CSRF headers). */
export const site = (method: string, path: string, cookie: string | null, opts: { body?: unknown; headers?: Record<string, string>; raw?: BodyInit } = {}) =>
    api(method, `${V}/site${path}`, { ...opts, headers: { ...(method === "GET" ? {} : SITE), ...(cookie ? { cookie } : {}), ...opts.headers } });

/** A request made with an API key only: no cookie, no CSRF header. */
export const withKey = (method: string, path: string, key: string, opts: { body?: unknown; headers?: Record<string, string>; raw?: BodyInit; ip?: string } = {}) =>
    api(method, `${V}/site${path}`, { ...opts, headers: { authorization: `Bearer ${key}`, ...opts.headers } });

/** A key of `cookie`'s account, created on the site: the key itself (shown once) and its id. */
export async function createKey(cookie: string, rights: string[], name = "Test", days = 30): Promise<{ key: string; id: string }> {
    const res = await site("POST", "/keys", cookie, { body: { name, rights, expires_in_days: days } });
    expect(res.status, JSON.stringify(res.body)).toBe(201);
    return { key: res.body.data.key, id: res.body.data.api_key.id };
}

export const bytesOf = (body: unknown) => new Uint8Array(body as ArrayBuffer);

// ------------------------------------------------------------------ the pack

export const NOVA_ANIM_JSON = {
    texture: NOVA,
    frameWidth: 16,
    frameHeight: 16,
    pivot: [8, 12],
    clips: {
        idle: { row: 0, count: 2, fps: 6, loop: true },
        walk: { row: 1, start: 1, count: 3, fps: 12, loop: true },
        land: { row: 2, count: 2, durations: [0.05, 0.1], loop: false, next: "idle" },
    },
};

export let ORIGINALS: Record<string, Uint8Array> = {};

export interface FixtureFile {
    path: string;
    folder: string;
    type: string;
    data: Uint8Array;
    extra?: Record<string, unknown>;
}

async function files(anim: unknown): Promise<FixtureFile[]> {
    ORIGINALS = {
        [NOVA]: await makePng({ width: 64, height: 48, seed: 100 }),
        [ICON]: await makePng({ width: 8, height: 8, seed: 200 }),
        [KRAKEN]: await makePng({ width: 16, height: 16, seed: 300 }),
    };
    return [
        { path: NOVA, folder: "characters/nova", type: "image", data: ORIGINALS[NOVA]!, extra: { width: 64, height: 48 } },
        {
            path: NOVA_ANIM,
            folder: "characters/nova",
            type: "animation",
            data: new TextEncoder().encode(JSON.stringify(anim)),
            extra: { width: 16, height: 16, sheet: NOVA, frames: 7, clips: [{ name: "idle", frames: 2, seconds: 0.33, loop: true }] },
        },
        { path: ICON, folder: "ui", type: "image", data: ORIGINALS[ICON]!, extra: { width: 8, height: 8 } },
        { path: KRAKEN, folder: "boss", type: "image", data: ORIGINALS[KRAKEN]!, extra: { width: 16, height: 16, locked: "simulation" } },
        { path: SOUND, folder: "sounds", type: "sound", data: new Uint8Array(64).fill(7), extra: { durationMs: 120 } },
    ];
}

const FOLDERS = [
    { id: "characters", name: "Personnages", parent: "", order: 0 },
    { id: "characters/nova", name: "Nova", parent: "characters", order: 0 },
    { id: "ui", name: "Interface", parent: "", order: 1 },
    { id: "boss", name: "Boss", parent: "", order: 2 },
    { id: "sounds", name: "Sons", parent: "", order: 3 },
];

/** Publishes the fixture pack (the animation JSON of the sheet can be replaced; 2.151: more files after it); its SHA-256. */
export async function publishPack(anim: unknown = NOVA_ANIM_JSON, gameVersion = "2.150.0", more: FixtureFile[] = []): Promise<string> {
    const entries = [...(await files(anim)), ...more];
    let at = 0;
    const assets: any[] = [];
    for (const f of entries) {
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
        at += f.data.byteLength;
    }
    const pack = concat(...entries.map((f) => f.data));
    const sha = await sha256Hex(pack);
    const manifest = {
        format: "cosmic.asset_pack",
        formatVersion: 1,
        gameVersion,
        packSha256: sha,
        packBytes: pack.byteLength,
        folders: FOLDERS.map((f) => ({ ...f, count: 0, bytes: 0 })),
        assets,
    };
    await env.STORAGE.put(`assetpacks/${sha}/pack.bin`, pack);
    await env.STORAGE.put(`assetpacks/${sha}/manifest.json`, JSON.stringify(manifest));
    await env.DB.prepare(
        "INSERT INTO asset_packs (sha256, game_version, pack_key, manifest_key, pack_bytes, asset_count, published_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7) ON CONFLICT (sha256) DO UPDATE SET published_at = excluded.published_at",
    )
        .bind(sha, gameVersion, `assetpacks/${sha}/pack.bin`, `assetpacks/${sha}/manifest.json`, pack.byteLength, assets.length, new Date().toISOString())
        .run();
    return sha;
}

/** The PNG of the import: a valid file of the original's size. */
export const upload = (cookie: string, path: string, png: Uint8Array) =>
    site("POST", `/assets/upload?path=${encodeURIComponent(path)}`, cookie, { raw: png, headers: { "content-type": "image/png" } });

/** The Journal entries of these actions, newest first. */
export async function journal(...actions: string[]): Promise<{ action: string; player_id: string; details: any }[]> {
    const rows = await env.DB.prepare(`SELECT action, player_id, details FROM audit_log WHERE action IN (${actions.map((_a, i) => `?${i + 1}`).join(", ")}) ORDER BY id DESC`)
        .bind(...actions)
        .all<{ action: string; player_id: string; details: string }>();
    return rows.results.map((r) => ({ ...r, details: JSON.parse(r.details) }));
}
