// 2.129, migration 0285: the owner's account « NovaRider » kept (same id, same data, admin role)
// under the username « NovaRiderQB27 », with the password of the new account of that name, which
// is closed. The migration's own statements run here on two registered accounts (their ids
// substituted), then the game's real routes are checked: login, profile, restore, copies.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, deviceOf, registerPlayer, seedAll, verifiedRun, type TestPlayer } from "./helpers";

const V = "/api/v1";
const OLD_ID = "2db0e000-f142-4863-8ae5-f797e0326593";
const NEW_ID = "096a188d-ab9c-4d40-a010-999c4c070bf9";

beforeEach(async () => {
    await seedAll();
});

async function runMigration0285(oldId: string, newId: string): Promise<void> {
    const all = (env as unknown as { TEST_MIGRATIONS: { name: string; queries: string[] }[] }).TEST_MIGRATIONS;
    const m = all.find((x) => x.name.startsWith("0285_"));
    expect(m, "migration 0285").toBeTruthy();
    const queries = m!.queries.map((q) => q.split(OLD_ID).join(oldId).split(NEW_ID).join(newId));
    await env.DB.batch(queries.map((q) => env.DB.prepare(q)));
}

function login(username: string, password: string, device = deviceOf("ordinateur-actuel")) {
    return api("POST", `${V}/auth/login`, { body: { username, password, device } });
}

async function putCopy(p: TestPlayer, levels: number): Promise<void> {
    const r = await api("PUT", `${V}/players/me/progress-copy`, {
        token: p.token,
        body: {
            format: "cosmic.progress_copy",
            game_version: "2.128.0",
            summary: { levels, achievements: 3, stars: 5, play_seconds: 600, bosses: 2 },
            files: { progress: { completed: ["sylvanox_01"], levels } },
        },
    });
    expect(r.status).toBe(201);
}

describe("migration 0285: NovaRider becomes NovaRiderQB27", () => {
    it("keeps the old account (id, records, admin role) with the new username and the new password; closes the new one", async () => {
        const old = await registerPlayer("NovaRider");
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(old.id).run();
        await verifiedRun(old, 61_000);
        await putCopy(old, 7);
        // The new account, made on the computer the owner uses now.
        const fresh = await registerPlayer("NovaRiderQB27", { device: deviceOf("ordinateur-actuel") });
        await runMigration0285(old.id, fresh.id);

        // The old password no longer opens anything; the old username is free.
        expect((await login("NovaRider", old.password)).status).toBe(401);
        expect((await api("GET", `${V}/auth/username-available?username=NovaRider`)).body.data.available).toBe(true);
        // The new username and the new password open the OLD account, from the owner's computer.
        const ok = await login("NovaRiderQB27", fresh.password);
        expect(ok.status, JSON.stringify(ok.body)).toBe(200);
        expect(ok.body.data.player.id).toBe(old.id);
        expect(ok.body.data.player.username).toBe("NovaRiderQB27");
        const token = ok.body.data.session.access_token as string;

        const row = await env.DB.prepare("SELECT role, device_name, account_status, closed_at FROM players WHERE id = ?1").bind(old.id).first<any>();
        expect(row.role).toBe("admin");
        expect(row.account_status).toBe("active");
        expect(row.closed_at).toBeNull();
        expect(row.device_name).toBe(deviceOf("ordinateur-actuel").name);
        // Its records follow it (same id).
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM records WHERE player_id = ?1").bind(old.id).first<{ n: number }>())!.n).toBe(1);

        // The new account is closed, its key freed, merged into the old one; its sessions revoked.
        const gone = await env.DB.prepare("SELECT username_normalized, closed_at, merged_into, account_status, device_id FROM players WHERE id = ?1")
            .bind(fresh.id)
            .first<any>();
        expect(gone.username_normalized).toBe("~" + fresh.id);
        expect(gone.closed_at).toBeTruthy();
        expect(gone.merged_into).toBe(old.id);
        expect(gone.account_status).toBe("suspended");
        expect(gone.device_id).toBeNull();
        expect((await api("GET", `${V}/auth/me`, { token: fresh.token })).status).toBe(401);
        expect((await api("GET", `${V}/auth/me`, { token: old.token })).status).toBe(401);

        // The old computer's progression is offered, and the owner is told.
        const restore = await api("GET", `${V}/players/me/progress-restore`, { token });
        expect(restore.body.data.restore.from_username).toBe("NovaRider");
        const file = await api("GET", `${V}/players/me/progress-restore/file`, { token });
        expect(file.status).toBe(200);
        expect(file.body.files.progress).toEqual({ completed: ["sylvanox_01"], levels: 7 });
        const notes = await env.DB.prepare("SELECT data FROM notifications WHERE player_id = ?1 AND kind = 'security'").bind(old.id).all<{ data: string }>();
        expect(notes.results.map((n) => JSON.parse(n.data)).some((d) => d.reason === "migration_in" && d.action === "progress_restore")).toBe(true);

        // Restored: the restore is forgotten, the copy keeps its file.
        const copyKey = (await env.DB.prepare("SELECT file_key FROM progress_copies WHERE player_id = ?1").bind(old.id).first<{ file_key: string }>())!.file_key;
        expect((await api("POST", `${V}/players/me/progress-restore`, { token, body: { action: "done" } })).status).toBe(200);
        expect(await env.STORAGE.get(copyKey)).not.toBeNull();
        expect((await api("GET", `${V}/players/me/progress-restore`, { token })).body.data.restore).toBeNull();
    });

    it("a copy pruned while a restore names it keeps its file until the restore is done", async () => {
        const old = await registerPlayer("NovaRider");
        await putCopy(old, 2);
        const fresh = await registerPlayer("NovaRiderQB27", { device: deviceOf("ordinateur-actuel") });
        await runMigration0285(old.id, fresh.id);
        const named = (await env.DB.prepare("SELECT file_key FROM progress_restores WHERE player_id = ?1").bind(old.id).first<{ file_key: string }>())!.file_key;
        const ok = await login("NovaRiderQB27", fresh.password);
        const me = { ...old, token: ok.body.data.session.access_token as string };
        for (let i = 0; i < 6; ++i) await putCopy(me, 10 + i); // more than the 5 kept: the named copy's row goes
        expect(await env.DB.prepare("SELECT 1 AS x FROM progress_copies WHERE file_key = ?1").bind(named).first()).toBeNull();
        expect(await env.STORAGE.get(named)).not.toBeNull();
        expect((await api("POST", `${V}/players/me/progress-restore`, { token: me.token, body: { action: "done" } })).status).toBe(200);
        expect(await env.STORAGE.get(named)).toBeNull();
    });

    it("changes nothing when the accounts are not as expected (the new one already used elsewhere)", async () => {
        const old = await registerPlayer("NovaRider");
        const fresh = await registerPlayer("NovaRiderQB27");
        await env.DB.prepare("UPDATE players SET closed_at = '2026-12-09T20:00:00.000Z' WHERE id = ?1").bind(fresh.id).run();
        await runMigration0285(old.id, fresh.id);
        expect((await login("NovaRider", old.password, deviceOf("NovaRider"))).status).toBe(200);
        const row = await env.DB.prepare("SELECT username FROM players WHERE id = ?1").bind(old.id).first<{ username: string }>();
        expect(row!.username).toBe("NovaRider");
    });
});
