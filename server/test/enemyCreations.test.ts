// The entities made by an administrator (ADMINISTRATION › Ennemis: « Créer », « Dupliquer », « Importer »,
// docs/ENEMY_FORMAT.md): published online first (POST /admin/enemies), each file checked again with the game's
// rules (enemyFormat.ts), then listed by the public manifest with their animation and sheet for every game to
// download; their next revisions (« Remplacer », « Modifier le code », the editor), never a native replaced,
// never an id taken twice, the Journal. The route does not exist for a player.

import { SELF, env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { sha256Hex, toBase64 } from "../src/crypto";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";

async function makeAdmin(p: TestPlayer): Promise<void> {
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
}

function crc32(d: Uint8Array): number {
    let c = 0xffffffff;
    for (const b of d) {
        c ^= b;
        for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    }
    return (c ^ 0xffffffff) >>> 0;
}

/** A PNG's chunks (the server reads its header and its chunks, never its pixels). */
function png(width: number, height: number, color = 6, depth = 8): Uint8Array {
    const chunk = (type: string, data: Uint8Array) => {
        const out = new Uint8Array(12 + data.length);
        const dv = new DataView(out.buffer);
        dv.setUint32(0, data.length);
        for (let i = 0; i < 4; i++) out[4 + i] = type.charCodeAt(i);
        out.set(data, 8);
        dv.setUint32(8 + data.length, crc32(out.subarray(4, 8 + data.length)));
        return out;
    };
    const ihdr = new Uint8Array(13);
    const dv = new DataView(ihdr.buffer);
    dv.setUint32(0, width);
    dv.setUint32(4, height);
    ihdr[8] = depth;
    ihdr[9] = color;
    const parts = [new Uint8Array([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), chunk("IHDR", ihdr), chunk("IDAT", new Uint8Array([1, 2, 3, 4])), chunk("IEND", new Uint8Array())];
    const out = new Uint8Array(parts.reduce((n, p) => n + p.length, 0));
    let at = 0;
    for (const p of parts) {
        out.set(p, at);
        at += p.length;
    }
    return out;
}

const ANIMATION = {
    frameWidth: 16,
    frameHeight: 16,
    pivot: [8, 16],
    clips: {
        idle: { row: 0, count: 4, fps: 6, loop: true },
        walk: { row: 1, count: 6, fps: 12, loop: true },
        telegraph: { row: 2, count: 2, durations: [0.1, 0.12], loop: false },
        attack: { row: 3, count: 3, fps: 12, loop: false, events: [{ frame: 1, name: "hit" }] },
        hurt: { row: 4, count: 2, fps: 10, loop: false },
        death: { row: 5, count: 5, fps: 10, loop: false },
    },
};

function definition(id: string, animation: string, extra: Record<string, unknown> = {}): string {
    return (
        JSON.stringify(
            {
                format: "cosmic.enemy",
                id,
                name: "Mob de test",
                family: "ground",
                animation,
                size: [12, 12],
                hp: 3,
                movement: "patrol",
                attacks: [{ id: "bite", name: "Morsure", type: "melee", damage: 1, range: 20, projectile: "drone_bolt", sound: "", telegraphSound: "sounds/enemy_telegraph.wav" }],
                ...extra,
            },
            null,
            2,
        ) + "\n"
    );
}

/** The three files of an entity in their online form (the game's own paths: <id>_<sha12>). */
async function files(id: string, opts: { sprite?: Uint8Array; animation?: Record<string, unknown>; extra?: Record<string, unknown> } = {}) {
    const sprite = opts.sprite ?? png(96, 96);
    const spriteSha = await sha256Hex(sprite);
    const spritePath = `sprites/enemies/online/${id}_${spriteSha.slice(0, 12)}.png`;
    const animation = JSON.stringify({ texture: spritePath, ...ANIMATION, ...opts.animation }, null, 2);
    const animSha = await sha256Hex(animation);
    const animPath = `animations/online/${id}_${animSha.slice(0, 12)}.json`;
    return { definition: definition(id, animPath, opts.extra), animation, sprite: toBase64(sprite), spritePath, animPath, spriteBytes: sprite };
}

async function create(admin: TestPlayer, body: Record<string, unknown>) {
    return api("POST", `${V}/admin/enemies`, { token: admin.token, body: { base_revision: 0, origin: "import", game_version: "2.103.0", ...body } });
}

describe("entities made online (admin)", () => {
    it("does not exist for a player, and needs a session", async () => {
        const p = await registerPlayer("Kestrel");
        const f = await files("net_mob");
        expect((await api("POST", `${V}/admin/enemies`, { body: f })).status).toBe(401);
        const res = await create(p, f);
        expect(res.status).toBe(404);
        expect(res.body.error.code).toBe("NOT_FOUND");
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM enemy_creations").first<{ n: number }>())?.n).toBe(0);
    });

    it("publishes an entity with its animation and sheet, listed by the manifest for every game", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const f = await files("net_mob");
        const res = await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        expect(res.body.data).toMatchObject({ enemy_id: "net_mob", revision: 1, animation: f.animPath, path: `${V}/enemies/net_mob/revisions/1/file` });
        expect(res.body.data.assets.map((a: any) => a.path).sort()).toEqual([f.animPath, f.spritePath].sort());
        // The manifest: the entity made online, its revision with its animation, its files.
        const m = await api("GET", `${V}/enemies/revisions`);
        expect(m.status).toBe(200);
        const e = m.body.data.enemies.find((x: any) => x.enemy_id === "net_mob");
        expect(e).toMatchObject({ created: true, name: "Mob de test", current: 1 });
        expect(e.revisions[0]).toMatchObject({ revision: 1, animation: f.animPath, sha256: await sha256Hex(f.definition) });
        const sprite = m.body.data.assets.find((a: any) => a.kind === "sprite");
        const anim = m.body.data.assets.find((a: any) => a.kind === "animation");
        expect(anim).toMatchObject({ path: f.animPath, texture: f.spritePath, sha256: await sha256Hex(f.animation) });
        expect(sprite).toMatchObject({ path: f.spritePath, sha256: await sha256Hex(f.spriteBytes), size: f.spriteBytes.length });
        // Each file served as it was sent, with its SHA-256.
        for (const a of [anim, sprite]) {
            const r = await SELF.fetch(`http://localhost${a.file}`);
            expect(r.status).toBe(200);
            const bytes = new Uint8Array(await r.arrayBuffer());
            expect(await sha256Hex(bytes)).toBe(a.sha256);
            expect(r.headers.get("x-content-sha256")).toBe(a.sha256);
        }
        const def = await SELF.fetch(`http://localhost${V}/enemies/net_mob/revisions/1/file`);
        expect(await def.text()).toBe(f.definition);
        expect((await SELF.fetch(`http://localhost${V}/enemies/assets/sprite/nope_000000000000.png`)).status).toBe(404);
        // The administration's list, with who made it; the Journal.
        const list = await api("GET", `${V}/admin/enemies`, { token: admin.token });
        expect(list.body.data.enemies.find((x: any) => x.enemy_id === "net_mob")).toMatchObject({
            name: "Mob de test",
            current: { revision: 1 },
            created: { origin: "import", by: { username: "NovaRider" } },
        });
        const hist = await api("GET", `${V}/admin/enemies/net_mob/revisions`, { token: admin.token });
        expect(hist.body.data).toMatchObject({ enemy_id: "net_mob", created: true, current_revision: 1 });
        const log = await api("GET", `${V}/admin/log?kind=enemy`, { token: admin.token });
        expect(log.body.data.entries[0]).toMatchObject({ action: "admin_enemy_created", enemy: { enemy_id: "net_mob", revision: 1, origin: "import" } });
    });

    it("publishes an entity with an egg (2.107): hatching into itself (its rage clip) or into another entity", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const egg = { hatchSeconds: 6, hp: 3, anim: "egg", size: [10, 12], rage: { hp: 5, speedMultiplier: 1.35, cooldownMultiplier: 0.6, light: { color: "#ffd23c", radius: 40 }, score: 300, anim: "rage" } };
        const clips = { ...ANIMATION.clips, egg: { row: 6, count: 5, fps: 1, loop: false }, rage: { row: 7, count: 6, fps: 12, loop: true } };
        const f = await files("egg_mob", { sprite: png(96, 128), animation: { clips }, extra: { egg } });
        const res = await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        // Another entity hatching into it: its rage plays that entity's sheet (no rage clip of its own needed).
        const g = await files("egg_mob_2", { extra: { egg: { anim: "idle", rageId: "egg_mob" } } });
        const res2 = await create(admin, { definition: g.definition, animation: g.animation, sprite: g.sprite });
        expect(res2.status, JSON.stringify(res2.body)).toBe(201);
        const unknown = await files("egg_mob_3", { extra: { egg: { anim: "idle", rageId: "nope" } } });
        const res3 = await create(admin, { definition: unknown.definition, animation: unknown.animation, sprite: unknown.sprite });
        expect(res3.status).toBe(422);
        expect(res3.body.error.details.join(" ")).toContain("egg.rageId : entité « nope » inconnue");
    });

    it("publishes an entity with the opt-in mechanics (2.109), every block of them", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const extra = {
            movement: "bounce",
            bounce: { angle: 50, gain: 6, maxSpeed: 150, bouncyTop: true, boost: 400 },
            enrage: { hpRatio: 0.4, speedMultiplier: 1.3, tint: "#ff9080", anim: "walk" },
            fuse: { seconds: 3, trigger: "sight", radius: 56, damage: 2, knockback: 300, effect: "explosion", chain: true },
            link: { reviveSeconds: 3, beamDamage: 1, beamColor: "#b48cff", range: 360 },
            frontShield: { angle: 120, turnSpeed: 1.6, sound: "sounds/shield_block.wav" },
            disguise: { as: "shard", revealRange: 44, anim: "idle" },
            totem: { id: "glowmite", offset: [-44, 0], stun: 2, beamColor: "#9dff3a" },
            shadow: { delay: 1.5, destructible: true },
            packLeader: { packId: "bande", effect: "flee", seconds: 5 },
            packId: "bande",
            stealPower: { seconds: 6 },
            armorPlates: { plates: 2, plateHp: 1, weakBack: true },
            phase: { phaseSeconds: 1.2, cycleSeconds: 5, telegraph: 0.6 },
            pullAura: { radius: 140, strength: -60, coreRadius: 14, coreDamage: 1 },
            damageMultipliers: { projectile: -1 },
        };
        const f = await files("mech_mob", { extra });
        const res = await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
    });

    it("creates one on an animation of the game, without files of its own", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const res = await create(admin, { definition: definition("new_mob", "animations/glowmite.json", { attacks: [] }), origin: "new" });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        expect(res.body.data.assets).toEqual([]);
        // An animation nobody has: refused.
        const bad = await create(admin, { definition: definition("new_mob_2", "animations/nope.json", { attacks: [] }), origin: "new" });
        expect(bad.status).toBe(422);
        expect(bad.body.error.details.join(" ")).toContain("introuvable dans le jeu");
        // Its own animation, reused by another entity made online.
        const f = await files("net_mob");
        expect((await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite })).status).toBe(201);
        const reuse = await create(admin, { definition: definition("reuse_mob", f.animPath), origin: "new" });
        expect(reuse.status, JSON.stringify(reuse.body)).toBe(201);
    });

    it("refuses every file the game would refuse, with its reasons", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const stored = async (prefix: string) => (await env.STORAGE.list({ prefix })).objects.length;
        const assetsBefore = await stored("enemy-assets/");
        const filesBefore = await stored("enemies/bad_mob");
        const cases: [Parameters<typeof files>[1], string][] = [
            [{ extra: { hp: 0 } }, "hp : 0 hors de [1 ; 10000]"],
            [{ extra: { family: "dragon" } }, "family : valeur « dragon » inconnue"],
            [{ extra: { colour: "#ff0000" } }, "colour : champ inconnu"],
            [{ extra: { attacks: [{ id: "a", type: "projectile", projectile: "nope" }] } }, "projectile « nope » introuvable"],
            [{ extra: { attacks: [{ id: "a", type: "summon", summonId: "nope" }] } }, "entité « nope » inconnue"],
            [{ extra: { sounds: { hurt: "sounds/nope.wav" } } }, "son « sounds/nope.wav » introuvable"],
            [{ sprite: png(96, 96, 2) }, "image RGBA 8 bits attendue"],
            [{ sprite: png(95, 96) }, "96 × 96 attendus"],
            [{ animation: { pivot: [20, 16] } }, "pivot : [20, 16] hors de l'image"],
            [{ animation: { clips: { walk: { row: 0, count: 6 }, hurt: { row: 1, count: 2 }, death: { row: 2, count: 5 }, telegraph: { row: 3, count: 2 }, attack: { row: 4, count: 3 } } } }, "clip « idle » manquant"],
            [{ animation: { frameWidth: 300 } }, "frameWidth : 300 hors de [1 ; 256]"],
            // Projectiles à comportement (docs/ENEMY_FORMAT.md § 3.2): their ranges, their lists, the rules that cannot go together.
            [{ extra: { attacks: [{ id: "a", type: "arc", fuse: 11 }] } }, "fuse : 11 hors de [0 ; 10]"],
            [{ extra: { attacks: [{ id: "a", type: "projectile", trail: "lava" }] } }, "trail : valeur « lava » inconnue"],
            [{ extra: { attacks: [{ id: "a", type: "projectile", split: 3, splitProjectile: "nope" }] } }, "projectile « nope » introuvable"],
            [{ extra: { attacks: [{ id: "a", type: "projectile", pierceWalls: true, fuse: 2 }] } }, "attacks[0].pierceWalls : incompatible avec bounces"],
            [{ extra: { attacks: [{ id: "a", type: "projectile", boomerang: true, sticky: 1 }] } }, "attacks[0].boomerang : incompatible avec fuse"],
            // 2.107, « L'œuf »: its clips, never into itself, never on a boss, its ranges.
            [{ extra: { egg: { hp: 2 } } }, "clip « egg » manquant"],
            [{ extra: { egg: { anim: "idle" } } }, "clip « rage » manquant"],
            [{ extra: { egg: { anim: "idle", rageId: "bad_mob" } } }, "egg.rageId : une entité ne peut pas éclore en elle-même"],
            [{ extra: { egg: { anim: "idle", rage: { anim: "walk" } }, boss: {} } }, "egg : un boss ne laisse pas d'œuf"],
            [{ extra: { egg: { anim: "idle", hatchSeconds: 0, rage: { anim: "walk" } } } }, "egg.hatchSeconds : 0 hors de [1 ; 60]"],
            [{ extra: { egg: { anim: "idle", rage: { anim: "walk", sparkle: true } } } }, "egg.rage.sparkle : champ inconnu"],
            // 2.109: the other opt-in mechanics: their ranges, their lists, their names, their own rules, their clips.
            [{ extra: { fuse: { trigger: "touch" } } }, "fuse.trigger : valeur « touch » inconnue"],
            [{ extra: { fuse: { seconds: 0.1 } } }, "fuse.seconds : 0,1 hors de [0,5 ; 60]"],
            [{ extra: { bounce: { gain: 5 } } }, "bounce : seulement avec « movement » : « bounce »"],
            [{ extra: { totem: {} } }, "totem.id : champ obligatoire manquant"],
            [{ extra: { totem: { id: "bad_mob" } } }, "totem.id : une entité ne peut pas être son propre totem"],
            [{ extra: { totem: { id: "nope" } } }, "totem.id : entité « nope » inconnue"],
            [{ extra: { phase: { phaseSeconds: 4, cycleSeconds: 3 } } }, "phase.phaseSeconds : plus court que cycleSeconds attendu"],
            [{ extra: { pullAura: { strength: 200 } } }, "pullAura.strength : 200 hors de [-140 ; 140]"],
            [{ extra: { disguise: { as: "relic", anim: "idle" } } }, "disguise.as : valeur « relic » inconnue"],
            [{ extra: { packLeader: { effect: "flee" } } }, "packLeader.packId : champ obligatoire manquant"],
            [{ extra: { damageMultipliers: { melee: -5 } } }, "damageMultipliers.melee : -5 hors de [-4 ; 10]"],
            [{ extra: { fuse: {}, boss: {} } }, "fuse : pas sur un boss"],
            [{ extra: { egg: { anim: "idle", rage: { anim: "walk" } }, link: {} } }, "egg : un œuf ou des jumeaux liés, pas les deux"],
            [{ extra: { enrage: { hpRatio: 0.5 } } }, "clip « rage » manquant"],
            [{ extra: { disguise: {} } }, "clip « reveal » manquant"],
        ];
        for (const [opts, reason] of cases) {
            const f = await files("bad_mob", opts);
            const res = await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite });
            expect(res.status, reason).toBe(422);
            expect(res.body.error.code).toBe("DEFINITION_INVALID");
            expect(res.body.error.details.join(" · "), reason).toContain(reason);
        }
        // Paths that are not the files' own: refused.
        const f = await files("bad_mob");
        const wrongAnim = await create(admin, { definition: definition("bad_mob", "animations/online/bad_mob_000000000000.json"), animation: f.animation, sprite: f.sprite });
        expect(wrongAnim.status).toBe(422);
        expect(wrongAnim.body.error.details.join(" ")).toContain("animation : « animations/online/bad_mob_");
        // An id that is not one: refused.
        const badId = await create(admin, { definition: definition("AB", "animations/glowmite.json") });
        expect(badId.status).toBe(422);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM enemy_creations").first<{ n: number }>())?.n).toBe(0);
        expect(await stored("enemy-assets/")).toBe(assetsBefore); // nothing kept of a refused entity
        expect(await stored("enemies/bad_mob")).toBe(filesBefore);
    });

    it("accepts the projectiles à comportement (fuse, bounces, split, boomerang, mine, wave, accel, trail, pierce, orbit, shotHp, sticky)", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const attacks = [
            { id: "grenade", type: "arc", projectile: "grenade", explosionRadius: 40, fuse: 2.4, bounces: 3, bounceSpeed: 0.8, bounceDamping: 0.45 },
            { id: "orbe", type: "projectile", projectile: "wave_orb", bounces: 4, bounceOnPlayerAttack: true, split: 6, splitSpread: 30, splitSpeed: 150, splitProjectile: "shard_small", splitDamage: 1 },
            { id: "lame", type: "projectile", projectile: "blade_boomerang", boomerang: true, orbitFirst: 1.4, orbitRadius: 24, pierce: 1 },
            { id: "mine", type: "arc", projectile: "mine", mine: true, armSeconds: 0.8, triggerRadius: 34 },
            { id: "comete", type: "projectile", projectile: "comet", accel: 420, maxSpeed: 300, trail: "fire", trailDuration: 2.4, trailSpacing: 16, trailDamage: 1 },
            { id: "bulles", type: "spread", projectile: "bubble", wave: 14, waveFrequency: 1.2, shotHp: 2, pierceWalls: true },
            { id: "glu", type: "projectile", projectile: "sticky_glob", sticky: 2, fuse: 2.2 },
        ];
        const f = await files("shot_mob", { extra: { attacks } });
        const res = await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite });
        expect(res.status, JSON.stringify(res.body)).toBe(201);
    });

    it("never replaces a native, never takes an id twice; « Remplacer » adds the next revision", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        const native = await create(admin, { definition: definition("bomber", "animations/glowmite.json", { attacks: [] }) });
        expect(native.status).toBe(409);
        expect(native.body.error.code).toBe("NATIVE_ENTITY");
        const nativeReplace = await create(admin, { definition: definition("bomber", "animations/glowmite.json", { attacks: [] }), base_revision: 1 });
        expect(nativeReplace.body.error.code).toBe("NATIVE_ENTITY");
        const f = await files("net_mob");
        expect((await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite })).status).toBe(201);
        const twice = await create(admin, { definition: f.definition, animation: f.animation, sprite: f.sprite });
        expect(twice.status).toBe(409);
        expect(twice.body.error.code).toBe("ENEMY_EXISTS");
        // « Remplacer »: its current revision as the base, new files.
        const g = await files("net_mob", { sprite: png(96, 96), extra: { hp: 7 } });
        const replaced = await create(admin, { definition: g.definition, animation: g.animation, sprite: g.sprite, base_revision: 1 });
        expect(replaced.status, JSON.stringify(replaced.body)).toBe(201);
        expect(replaced.body.data.revision).toBe(2);
        const stale = await create(admin, { definition: g.definition, base_revision: 1 });
        expect(stale.status).toBe(409);
        expect(stale.body.error.code).toBe("BASE_CHANGED");
        // « Modifier le code »: the editor's route publishes its next revision too, checked with every rule.
        const code = await api("POST", `${V}/admin/enemies/net_mob/revisions`, {
            token: admin.token,
            body: { definition: definition("net_mob", g.animPath, { hp: 9 }), base_revision: 2, game_version: "2.103.0", levels: [] },
        });
        expect(code.status, JSON.stringify(code.body)).toBe(201);
        expect(code.body.data.revision).toBe(3);
        const badCode = await api("POST", `${V}/admin/enemies/net_mob/revisions`, {
            token: admin.token,
            body: { definition: definition("net_mob", g.animPath, { hp: 0 }), base_revision: 3, game_version: "2.103.0", levels: [] },
        });
        expect(badCode.status).toBe(422);
        const m = await api("GET", `${V}/enemies/revisions`);
        const e = m.body.data.enemies.find((x: any) => x.enemy_id === "net_mob");
        expect(e.current).toBe(3);
        expect(e.revisions.map((r: any) => r.revision)).toEqual([1, 2, 3]);
        expect(m.body.data.assets).toHaveLength(2); // the same sheet and animation (the same bytes): kept once
    });
});
