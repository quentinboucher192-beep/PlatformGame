import { env } from "cloudflare:test";
import { describe, expect, it } from "vitest";
import { cleanManifest } from "../src/outremondeMonde";
import { api } from "./helpers";

const SHA = "a".repeat(64);
const manifest = (o: Record<string, unknown> = {}) => ({
    revision: 3,
    jeu: "2.216.0",
    simulation: 37,
    published_at: "2026-12-26T10:00:00Z",
    files: [
        { name: "monde.json", sha256: SHA, bytes: 15 },
        { name: "outremonde.json", sha256: "b".repeat(64), bytes: 9 },
    ],
    ...o,
});

describe("L'Outremonde updated without an installer (GET /outremonde/monde)", () => {
    it("serves nothing before a publication, then the manifest and only the files of its revision", async () => {
        expect((await api("GET", "/api/v1/outremonde/monde")).body.data).toEqual({ monde: null });
        expect((await api("GET", "/api/v1/outremonde/monde/3/monde.json")).status).toBe(404);

        await env.STORAGE.put("outremonde/r3/monde.json", '{"format":"x"}\n');
        await env.STORAGE.put("outremonde/r3/outremonde.json", '{"a":1}\n\n');
        await env.STORAGE.put("outremonde/r2/monde.json", '{"old":true}');
        await env.STORAGE.put("outremonde/actuel.json", JSON.stringify(manifest()));

        const got = await api("GET", "/api/v1/outremonde/monde");
        expect(got.status).toBe(200);
        expect(got.body.data.monde).toEqual(manifest());
        const file = await api("GET", "/api/v1/outremonde/monde/3/monde.json");
        expect(file.status).toBe(200);
        expect(file.body).toEqual({ format: "x" });
        expect(file.headers.get("etag")).toBe(`"${SHA}"`);
        // Another revision, a file the manifest does not name, a name that climbs out: nothing.
        expect((await api("GET", "/api/v1/outremonde/monde/2/monde.json")).status).toBe(404);
        expect((await api("GET", "/api/v1/outremonde/monde/3/profondeurs.json")).status).toBe(404);
        expect((await api("GET", "/api/v1/outremonde/monde/3/..%2Factuel.json")).status).toBe(404);
        // The same file again, with its hash: not sent twice.
        const again = await api("GET", "/api/v1/outremonde/monde/3/monde.json", { headers: { "if-none-match": `"${SHA}"` } });
        expect(again.status).toBe(304);

        // A damaged manifest serves nothing: the games keep what they have.
        await env.STORAGE.put("outremonde/actuel.json", "{not json");
        expect((await api("GET", "/api/v1/outremonde/monde")).body.data).toEqual({ monde: null });
        expect((await api("GET", "/api/v1/outremonde/monde/3/monde.json")).status).toBe(404);
    });

    it("reads the manifest defensively", () => {
        expect(cleanManifest(manifest())).not.toBeNull();
        expect(cleanManifest(manifest({ revision: 0 }))).toBeNull();
        expect(cleanManifest(manifest({ jeu: "2.216" }))).toBeNull();
        expect(cleanManifest(manifest({ simulation: "37" }))).toBeNull();
        expect(cleanManifest(manifest({ files: [] }))).toBeNull();
        expect(cleanManifest(manifest({ files: [{ name: "outremonde.json", sha256: SHA, bytes: 9 }] }))).toBeNull(); // no index
        expect(cleanManifest(manifest({ files: [{ name: "../monde.json", sha256: SHA, bytes: 9 }] }))).toBeNull();
        expect(cleanManifest(manifest({ files: [{ name: "monde.json", sha256: "z", bytes: 9 }] }))).toBeNull();
        expect(cleanManifest(manifest({ files: [{ name: "monde.json", sha256: SHA, bytes: 1e9 }] }))).toBeNull();
        const twice = { name: "monde.json", sha256: SHA, bytes: 9 };
        expect(cleanManifest(manifest({ files: [twice, twice] }))).toBeNull();
        expect(cleanManifest(null)).toBeNull();
    });
});
