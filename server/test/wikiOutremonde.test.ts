/// <reference types="vite/client" />
// The wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md) is never late on the game: these tests count the world's
// own file (data/outremonde/outremonde.json) again, by themselves, and compare with what the site serves. A room, a
// chest, a creature, a beacon, an object or a type of object the wiki does not know fails here.
import { describe, expect, it } from "vitest";
import cmake from "../../CMakeLists.txt?raw";
import { outremondeWorld, publicWorld } from "./outremondeWorld";
import objetsText from "../../data/outremonde/objets.json?raw";
import registre from "../src/outremondeRegistre.json";
import { HIDDEN_TYPES, MECHANIC_TYPES, SHOWN_TYPES } from "../scripts/outremonde-types.mjs";
import { api } from "./helpers";

const site = Object.values(import.meta.glob("../site/outremonde-data.js", { eager: true }))[0] as any;
const enemies = Object.values(import.meta.glob("../../data/enemies/*.json", { query: "?raw", import: "default", eager: true }) as Record<string, string>).map((s) => JSON.parse(s));
const world = outremondeWorld();
const om = world.metadata.outremonde;
// Les passages cachés: the public wiki tells neither a nook of a form (« secret »: 1) nor what the game camouflages as
// rock (« camoufle »); what the tests below count is the world without them.
const allPassages: any[] = om.passages ?? [];
const allObjects: any[] = world.objects;
publicWorld(world);
const objets = JSON.parse(objetsText);
const ofType = (type: string) => world.objects.filter((o: any) => o.type === type);
const sum = (list: any[], f: (x: any) => number) => list.reduce((s, x) => s + f(x), 0);
/** The room of a point as the GAME decides it (Layout::roomAt, game/outremonde/Outremonde.cpp): the smallest room that
 *  holds it, a « recoin » going on under its floor by the depth of its pit (the registry, probed on the game). */
function gameRoomAt(x: number, y: number): string | null {
    let best: any = null, bestArea = 0;
    for (const r of om.rooms) {
        const h = r.rect[3] + (r.id.startsWith("recoin_") ? registre.recoinFosse : 0);
        if (x >= r.rect[0] && x < r.rect[0] + r.rect[2] && y >= r.rect[1] && y < r.rect[1] + h && (!best || r.rect[2] * h < bestArea)) [best, bestArea] = [r, r.rect[2] * h];
    }
    return best?.id ?? null;
}
// The wiki's one addition (2.210): a thing in the thickness of a floor with no room below (the sap of « La montée »,
// which the game reaches by its id) is the room's above.
// Each object's room worked out once: the tests ask again for 130 000 objects of 4 500 rooms (2.246: cut at 120 s on the CI).
const roomCache = new Map<any, string | null>();
const roomOf = (o: any): string | null => {
    if (!roomCache.has(o)) roomCache.set(o, gameRoomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] + o.rect[3] / 2) ?? gameRoomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] - 32));
    return roomCache.get(o)!;
};
// The room of each object, worked out once (a grown world has hundreds of rooms and thousands of objects).
const byRoom = new Map<string, any[]>();
for (const o of world.objects) {
    const key = `${o.type} ${roomOf(o)}`;
    byRoom.get(key)?.push(o) ?? byRoom.set(key, [o]);
}
const inRoom = (type: string, id: string): any[] => byRoom.get(`${type} ${id}`) ?? [];

async function catalogue() {
    const index = (await api("GET", "/api/v1/web/wiki/outremonde")).body.data;
    const rooms: any[] = [];
    for (const g of index.regions.filter((g: any) => g.open)) {
        const res = await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}`);
        expect(res.status).toBe(200);
        expect(res.body.data.id).toBe(g.id);
        rooms.push(...res.body.data.rooms);
    }
    return { index, rooms };
}

const pageText = Object.values(import.meta.glob("../site/outremonde.js", { query: "?raw", import: "default", eager: true }) as Record<string, string>)[0]!;

describe("wiki de l'Outremonde", () => {
    it("describes the game's real version and answers 404 for a region that does not exist", async () => {
        const { index } = await catalogue();
        expect(index.game_version).toBe(/project\(CosmicPlatformer\s+VERSION\s+([0-9.]+)/.exec(cmake)![1]);
        expect(index.world.revision).toBe(world.metadata.revision);
        expect((await api("GET", "/api/v1/web/wiki/outremonde/regions/%")).status).toBe(404); // a malformed escape: not found, not a crash
        for (const id of ["nope", "toString", "__proto__", "region_qui_n_existe_pas"]) {
            const res = await api("GET", `/api/v1/web/wiki/outremonde/regions/${id}`);
            expect(res.status, id).toBe(404);
            expect(res.body.error.code).toBe("WIKI_REGION_NOT_FOUND");
        }
    });

    it("holds every room of the world, at its place, under a name of its own", async () => {
        const { index, rooms } = await catalogue();
        expect(rooms.length).toBe(om.rooms.length);
        expect(index.world.rooms).toBe(om.rooms.length);
        // Named from the Seuil, not from the file's corner (« origine » of the grand monde moves, the names do not).
        const seuil = om.rooms.find((r: any) => r.kind === "seuil");
        const under = rooms.find((r) => r.rect[0] === seuil.rect[0] && r.rect[1] === seuil.rect[1] + seuil.rect[3]);
        expect([under.col, under.row]).toEqual([0, 1]);
        expect(under.name.endsWith(" 0·1")).toBe(true);
        expect(index.world.offset).toEqual(om.origine ?? [0, 0]);
        expect(rooms.map((r) => [r.id, r.rect, r.kind, r.region]).sort()).toEqual(om.rooms.map((r: any) => [r.id, r.rect, r.kind, r.region]).sort());
        expect(new Set(rooms.map((r) => r.name)).size).toBe(rooms.length);
        expect(new Set(rooms.map((r) => r.name_en)).size).toBe(rooms.length);
        expect(rooms.find((r) => r.id === "r3_4")).toMatchObject({ name: "Racines suspendues E3·4", name_en: "Hanging Roots E3·4", kind: "sanctuaire" });
        expect(rooms.find((r) => r.id === "r-5_3")).toMatchObject({ name: "Racines suspendues O5·3", name_en: "Hanging Roots W5·3" });
        expect(rooms.find((r) => r.kind === "seuil")).toMatchObject({ name: "Le Seuil", name_en: "The Threshold" });
        // The regions of the world are open; a region known by its bestiary alone has no room, made up or not.
        expect(index.regions.filter((g: any) => g.open).map((g: any) => g.id)).toEqual(om.regions.map((g: any) => g.id));
        for (const g of index.regions) {
            expect(g.rooms, g.id).toBe(om.rooms.filter((r: any) => r.region === g.id).length);
            expect(g.name, g.id).not.toBe(g.id);
            expect(g.name_en, g.id).toBeTruthy();
        }
        expect(index.regions.filter((g: any) => !g.open).every((g: any) => g.rooms === 0)).toBe(true);
    });

    it("never tells the nooks of the forms nor what is camouflaged (they are the player's to find)", async () => {
        const { index, rooms } = await catalogue();
        const secret = allPassages.filter((p: any) => p.secret);
        expect(index.world.passages).toBe(allPassages.length - secret.length);
        // A room that only a secret passage reaches tells no passage of that form leading into it.
        const told = sum(rooms, (r) => sum(r.passages, (p: any) => p.n));
        const ends = sum(om.passages, (p) => new Set([gameRoomAt(p.mouth[0], p.mouth[1] - 1), gameRoomAt(p.rect[0] + p.rect[2] / 2, p.rect[1] + p.rect[3] / 2)].filter(Boolean)).size);
        expect(told).toBe(ends);
        const camo = allObjects.filter((o: any) => o.props?.camoufle).map((o: any) => o.id);
        expect(JSON.stringify(index)).not.toMatch(new RegExp(camo.length ? camo.map((id: string) => `"${id}"`).join("|") : "^$x"));
    });

    it("counts as many chests, creatures, beacons and everything else as the world's file", async () => {
        const { index, rooms } = await catalogue();
        expect(sum(rooms, (r) => r.chests.length)).toBe(ofType("om_coffre").length);
        expect(sum(rooms, (r) => sum(r.creatures, (c) => c.n))).toBe(ofType("enemy").length);
        expect(rooms.filter((r) => r.beacon).length).toBe(ofType("checkpoint").length);
        expect(sum(rooms, (r) => r.shards)).toBe(ofType("shard").length);
        expect(sum(rooms, (r) => r.hearts)).toBe(sum(ofType("heart_container"), (o) => o.props?.hearts ?? 1));
        expect(sum(rooms, (r) => r.orbs)).toBe(ofType("health_orb").length);
        expect(sum(rooms, (r) => sum(r.items, (i) => i.n))).toBe(sum(ofType("om_objet"), (o) => o.props?.n ?? 1));
        expect(sum(rooms, (r) => r.shops.length)).toBe(ofType("om_marchand").length);
        expect(sum(rooms, (r) => r.tablets.length)).toBe(ofType("power_unlock").length);
        // A wall of power between two rooms is told in both.
        const touches = (o: any, r: any) => o.rect[0] - 1 < r.rect[0] + r.rect[2] && r.rect[0] < o.rect[0] + o.rect[2] + 1 && o.rect[1] < r.rect[1] + r.rect[3] && r.rect[1] < o.rect[1] + o.rect[3];
        for (const r of rooms) expect(sum(r.gates, (g) => g.n), r.id).toBe(ofType("power_gate").filter((o: any) => touches(o, r)).length);
        expect(sum(rooms, (r) => sum(r.gates, (g) => g.n))).toBeGreaterThanOrEqual(ofType("power_gate").length);
        expect(sum(rooms, (r) => r.signs.length)).toBe(ofType("sign").length);
        expect(sum(rooms, (r) => r.secrets.length)).toBe(ofType("secret_area").length);
        expect(rooms.filter((r) => r.arena).length).toBe(ofType("combat_zone").length);
        expect(sum(rooms, (r) => sum(r.mechanics, (m) => m.n))).toBe(MECHANIC_TYPES.reduce((s, t) => s + ofType(t).length, 0));
        expect(index.world.passages).toBe(om.passages.length);
        // A passage is told once in the room it starts from and once in the nook it leads to: a cage stays in its room.
        for (const kind of new Set<string>(om.passages.map((p: any) => p.kind))) {
            const own = om.passages.filter((p: any) => p.kind === kind);
            const ends = sum(own, (p) => new Set([gameRoomAt(p.mouth[0], p.mouth[1] - 1), gameRoomAt(p.rect[0] + p.rect[2] / 2, p.rect[1] + p.rect[3] / 2)]).size);
            expect(sum(rooms, (r) => sum(r.passages.filter((p: any) => p.kind === kind), (p) => p.n)), kind).toBe(ends);
        }
        for (const p of om.passages) for (const id of [gameRoomAt(p.mouth[0], p.mouth[1] - 1), gameRoomAt(p.rect[0] + p.rect[2] / 2, p.rect[1] + p.rect[3] / 2)]) expect(rooms.find((r) => r.id === id).passages.some((x: any) => x.kind === p.kind && x.form === p.forme), `${p.kind} ${id}`).toBe(true);
        // The regions' own figures are the rooms'.
        for (const g of index.regions.filter((g: any) => g.open)) {
            const own = rooms.filter((r) => r.region === g.id);
            expect([g.chests, g.beacons, g.creatures, g.shards], g.id).toEqual([sum(own, (r) => r.chests.length), own.filter((r) => r.beacon).length, sum(own, (r) => sum(r.creatures, (c) => c.n)), sum(own, (r) => r.shards)]);
        }
    });

    it("puts every thing in the room the game puts it in", async () => {
        const { index, rooms } = await catalogue();
        // No object the wiki shows is outside every room.
        for (const o of world.objects.filter((o: any) => SHOWN_TYPES.includes(o.type))) expect(roomOf(o), o.id).toBeTruthy();
        for (const r of rooms) {
            const count = (list: any[], key: string) => Object.fromEntries(list.map((x) => [x[key], x.n]).sort());
            const tally = (ids: string[], n: number[] = []) => ids.reduce((m: Record<string, number>, id, i) => ((m[id] = (m[id] ?? 0) + (n[i] ?? 1)), m), {});
            const foes = inRoom("enemy", r.id);
            expect(count(r.creatures, "id"), `${r.id} creatures`).toEqual(tally(foes.map((o: any) => o.props.enemy)));
            expect(r.chests.map((c: any) => JSON.stringify(c.loot.map((l: any) => [l.id, l.n]))).sort(), `${r.id} chests`).toEqual(inRoom("om_coffre", r.id).map((o: any) => JSON.stringify(o.props.butin)).sort());
            const lying = inRoom("om_objet", r.id);
            expect(count(r.items, "id"), `${r.id} items`).toEqual(tally(lying.map((o: any) => o.props.objet), lying.map((o: any) => o.props.n ?? 1)));
            expect([r.shards, r.hearts, r.orbs, !!r.beacon, r.shops.length, r.signs.length, r.secrets.length], r.id).toEqual([
                inRoom("shard", r.id).length, sum(inRoom("heart_container", r.id), (o) => o.props?.hearts ?? 1), inRoom("health_orb", r.id).length,
                inRoom("checkpoint", r.id).length > 0, inRoom("om_marchand", r.id).length, inRoom("sign", r.id).length, inRoom("secret_area", r.id).length,
            ]);
            expect(r.tablets.map((x: any) => x.power).sort(), `${r.id} tablets`).toEqual(inRoom("power_unlock", r.id).map((o: any) => o.props.power).sort());
            expect(sum(r.mechanics, (m) => m.n), `${r.id} mechanics`).toBe(MECHANIC_TYPES.reduce((s, t) => s + inRoom(t, r.id).length, 0));
            // Its guardian is the creature the world places there as one (« boss »), and the form it gives is its room's.
            const bosses = foes.filter((o: any) => o.props.boss).map((o: any) => o.props.enemy);
            expect(r.guardian, `${r.id} guardian`).toBe(bosses[0] ?? null);
            const metaRoom = om.rooms.find((x: any) => x.id === r.id);
            // A hidden room the world leaves without « acces » (2.243) is entered by its nook: the form of the one whose mouth is outside it.
            const [rx, ry, rw, rh] = metaRoom.rect;
            const nook = allPassages.find((p) => p.secret && p.salle === r.id && !(p.mouth[0] >= rx && p.mouth[0] < rx + rw && p.mouth[1] >= ry && p.mouth[1] < ry + rh));
            expect([r.reward, r.access], r.id).toEqual([metaRoom.forme ?? null, metaRoom.acces ?? (metaRoom.kind === "cachee" ? nook?.forme : null) ?? null]);
            if (r.reward && r.guardian) expect(index.forms.find((f: any) => f.id === r.reward).guardian, r.id).toBe(r.guardian);
        }
        // The beacon keeps its label; a nook is named after the room it is reached from.
        for (const o of ofType("checkpoint")) expect(rooms.find((r) => r.id === roomOf(o)).beacon.label, o.id).toBe(o.props.label);
        const nook = rooms.find((r) => r.id === "recoin_288_34");
        expect(nook).toMatchObject({ name: "Racines suspendues E3·0, recoin", name_en: "Hanging Roots E3·0, nook", from: "r3_0", access: "mini" });
        expect(nook.mechanics).toEqual([]);
        // The pit under a nook is the nook's (the game's rule): its spikes are not the room's below.
        expect(rooms.find((r) => r.id === "recoin_-308_114").mechanics.map((m: any) => [m.type, m.n])).toEqual([["spikes", 1]]);
        // What a guardian beaten gives is told on the objects, with the lairs.
        const lairs = rooms.filter((r) => r.guardian).map((r) => r.id);
        expect(lairs.length).toBe(ofType("enemy").filter((o: any) => o.props.boss).length);
        for (const id of registre.gardienRecompense) expect(index.objects.find((o: any) => o.id === id).guardians, id).toEqual(lairs);
        expect(index.objects.filter((o: any) => o.guardians.length).map((o: any) => o.id).sort()).toEqual([...registre.gardienRecompense].sort());
    });

    it("writes the exact loot of every chest and the stall of every shop, with the game's prices", async () => {
        const { index, rooms } = await catalogue();
        const told = rooms.flatMap((r) => r.chests.map((c: any) => JSON.stringify([c.kind, c.loot.map((l: any) => [l.id, l.n])]))).sort();
        const real = ofType("om_coffre").map((o: any) => JSON.stringify([["fer", "cristal"].includes(o.props.sorte) ? o.props.sorte : "bois", o.props.butin])).sort();
        expect(told).toEqual(real);
        const ready = new Map<string, any>(objets.objets.filter((o: any) => o.pret).map((o: any) => [o.id, o]));
        for (const b of objets.boutiques) {
            const shop = index.shops.find((s: any) => s.id === b.id);
            expect(shop.articles, b.id).toEqual(b.articles.filter((id: string) => ready.has(id) && ready.get(id).prix > 0).map((id: string) => ({ id, price: ready.get(id).prix ?? 0 })));
            expect([...shop.rooms].sort(), b.id).toEqual([...new Set(ofType("om_marchand").filter((o: any) => o.props.boutique === b.id).map(roomOf))].sort());
        }
        // Every chest kind of the world has its key in the game's registry, and the key is an object of the wiki.
        for (const c of rooms.flatMap((r) => r.chests)) expect(index.objects.some((o: any) => o.id === index.chests.find((k: any) => k.kind === c.kind)?.key), c.kind).toBe(true);
    });

    it("gives a page to every creature of L'Outremonde and to every object that is ready, and to those only", async () => {
        const { index, rooms } = await catalogue();
        const natives = enemies.filter((e) => e.outremonde);
        expect(index.creatures.map((c: any) => c.id).sort()).toEqual(natives.map((e) => e.id).sort());
        expect(index.creatures.filter((c: any) => c.guardian).map((c: any) => c.id).sort()).toEqual(natives.filter((e) => e.boss).map((e) => e.id).sort());
        for (const c of index.creatures) {
            const e = natives.find((x) => x.id === c.id);
            expect([c.hp, c.damage, c.attacks.map((a: any) => [a.id, a.damage]), c.phases.map((p: any) => p.attacks.map((a: any) => a.id))], c.id).toEqual([
                e.hp, e.contactDamage ?? 1, (e.attacks ?? []).map((a: any) => [a.id, a.damage ?? 0]), (e.boss?.phases ?? []).map((p: any) => p.attacks ?? []),
            ]);
            expect(c.rooms.map((r: any) => [r.id, r.n]).sort(), c.id).toEqual(Object.entries(ofType("enemy").filter((o: any) => o.props.enemy === c.id).reduce((m: Record<string, number>, o: any) => ((m[roomOf(o)!] = (m[roomOf(o)!] ?? 0) + 1), m), {})).sort());
            expect(c.placed, c.id).toBe(ofType("enemy").filter((o: any) => o.props.enemy === c.id).length);
            expect(sum(c.rooms, (r) => r.n), c.id).toBe(c.placed);
            // A creature whose region is not in the world is in no room.
            if (!index.regions.find((g: any) => g.id === c.region).open) expect(c.rooms, c.id).toEqual([]);
        }
        // Every creature placed in the world is a creature of the wiki.
        for (const id of new Set<string>(ofType("enemy").map((o: any) => o.props.enemy))) expect(index.creatures.some((c: any) => c.id === id), id).toBe(true);
        expect(index.objects.map((o: any) => o.id)).toEqual(objets.objets.filter((o: any) => o.pret).map((o: any) => o.id));
        expect(index.upcoming_objects.map((o: any) => o.id)).toEqual(objets.objets.filter((o: any) => !o.pret).map((o: any) => o.id));
        // Nothing that is not in the game is told as found somewhere: every loot, object lying and article is ready.
        const ready = new Set(index.objects.map((o: any) => o.id));
        for (const id of [...rooms.flatMap((r) => [...r.chests.flatMap((c: any) => c.loot.map((l: any) => l.id)), ...r.items.map((i: any) => i.id)]), ...index.shops.flatMap((s: any) => s.articles.map((a: any) => a.id))]) expect(ready.has(id), id).toBe(true);
        // « Where to find it » is computed: the chests and the rooms of an object are the world's.
        for (const o of index.objects) {
            expect(sum(o.chests, (c) => c.n), o.id).toBe(sum(ofType("om_coffre"), (c) => sum((c.props.butin ?? []).filter((l: any) => l[0] === o.id), (l) => l[1])));
            // A crystal heart is a receptacle lying in its room, a shard to pick up is a shard: their « where » counts them.
            const more = o.id === "recep" ? sum(ofType("heart_container"), (x) => x.props?.hearts ?? 1) : o.id === "eclat" ? ofType("shard").length : 0;
            expect(sum(o.rooms, (r) => r.n), o.id).toBe(more + sum(ofType("om_objet").filter((x: any) => x.props.objet === o.id), (x) => x.props.n ?? 1));
            if (more) expect(o.rooms.length, o.id).toBeGreaterThan(0);
            expect(o.shops.map((s: any) => s.id), o.id).toEqual(objets.boutiques.filter((b: any) => b.articles.includes(o.id)).map((b: any) => b.id));
        }
    });

    it("shows every type of object of the world, or leaves it out by an explicit list", () => {
        const types = [...new Set<string>(world.objects.map((o: any) => o.type))];
        expect(types.filter((t) => !SHOWN_TYPES.includes(t) && !HIDDEN_TYPES.includes(t)), "types ni montrés ni écartés : scripts/outremonde-types.mjs").toEqual([]);
        expect(SHOWN_TYPES.filter((t) => HIDDEN_TYPES.includes(t))).toEqual([]);
    });

    it("tells where each power and each form is won, from the world and the game's registry", async () => {
        const { index, rooms } = await catalogue();
        for (const o of ofType("power_unlock")) {
            const p = index.powers.find((x: any) => x.id === o.props.power);
            expect(p, o.props.power).toBeTruthy();
            expect(p.tablets.length, p.id).toBe(ofType("power_unlock").filter((x: any) => x.props.power === p.id).length);
        }
        for (const p of index.powers) {
            expect([...p.tablets].sort(), p.id).toEqual(ofType("power_unlock").filter((o: any) => o.props.power === p.id).map(roomOf).sort());
            expect([...p.gates].sort(), p.id).toEqual(rooms.filter((r) => r.gates.some((g: any) => g.power === p.id)).map((r) => r.id).sort());
        }
        for (const o of ofType("power_gate")) expect(index.powers.find((x: any) => x.id === o.props.power)?.gates.length, o.props.power).toBeGreaterThan(0);
        // The forms are the game's (the registry), every form the world names is one of them.
        expect(index.forms.map((f: any) => f.id)).toEqual(registre.formes.map((f) => f.id));
        const forms = new Set(index.forms.map((f: any) => f.id));
        for (const id of [...om.rooms.flatMap((r: any) => [r.forme, r.acces]), ...om.passages.map((p: any) => p.forme)].filter(Boolean)) expect(forms.has(id), id).toBe(true);
        // A form is given where the game gives it: a room that names it AND holds a guardian (FormesMonde.cpp).
        for (const f of index.forms) expect([...f.given_in].sort(), f.id).toEqual(om.rooms.filter((r: any) => r.forme === f.id && inRoom("enemy", r.id).some((o: any) => o.props.boss)).map((r: any) => r.id).sort());
        for (const r of om.rooms.filter((r: any) => r.acces)) expect(index.forms.find((f: any) => f.id === r.acces).rooms, r.id).toContain(r.id);
        // A form's guardian named by the game is the creature of the wiki when its bestiary exists.
        const mini = index.forms.find((f: any) => f.id === "mini");
        expect(mini).toMatchObject({ guardian: "aieule_racine", ready: true });
        expect(rooms.find((r) => r.id === mini.given_in[0])).toMatchObject({ kind: "gardien", guardian: "aieule_racine", reward: "mini" });
        expect(index.armours.map((a: any) => a.id)).toEqual(registre.armures.map((a) => a.id));
        expect(index.companions.length).toBe(registre.roles.length);
    });

    it("has the English of every text of the game it shows", async () => {
        const { index, rooms } = await catalogue();
        const walk = (o: any, path: string) => {
            if (Array.isArray(o)) return o.forEach((x, i) => walk(x, `${path}[${i}]`));
            if (!o || typeof o !== "object") return;
            for (const [k, v] of Object.entries(o)) {
                if (typeof v === "string" && v && Object.hasOwn(o, k + "_en")) expect((o as any)[k + "_en"], `${path}.${k}_en`).toBeTruthy();
                else walk(v, `${path}.${k}`);
            }
        };
        walk(index, "index");
        walk(rooms, "rooms");
        expect(index.creatures.find((c: any) => c.id === "bogue").name_en).toBe("Burr");
        expect(index.objects.find((o: any) => o.id === "fiole").name_en).toBe("Healing vial");
    });

    it("leads somewhere with every internal link", async () => {
        const { index, rooms } = await catalogue();
        const maps = site.omMaps(index, rooms);
        const check = (type: string, id: string, region = "") => expect(site.omResolve(site.omHref(type, id, region), maps), `${type} ${id}`).toBe(true);
        const room = (id: string) => check("salle", id, rooms.find((r) => r.id === id)?.region ?? "?");
        for (const r of rooms) {
            room(r.id);
            for (const [type, id] of site.omRoomLinks(r)) check(type === "creature" ? site.omCreatureType(maps.creature.get(id)) : type, id);
            if (r.guardian) check("gardien", r.guardian);
        }
        for (const g of index.regions.filter((g: any) => g.open)) check("region", g.id);
        for (const c of index.creatures) {
            check(site.omCreatureType(c), c.id);
            c.rooms.forEach((r: any) => room(r.id));
            c.summoned_by.forEach((id: string) => check(site.omCreatureType(maps.creature.get(id)), id));
            c.attacks.filter((a: any) => a.summons).forEach((a: any) => check(site.omCreatureType(maps.creature.get(a.summons)), a.summons));
        }
        for (const o of index.objects) {
            check("objet", o.id);
            o.chests.forEach((c: any) => room(c.room));
            o.rooms.forEach((r: any) => room(r.room));
            o.shops.forEach((s: any) => check("boutique", s.id));
        }
        for (const s of index.shops) {
            check("boutique", s.id);
            s.rooms.forEach(room);
            s.articles.forEach((a: any) => check("objet", a.id));
        }
        for (const p of index.powers) [check("pouvoir", p.id), ...p.tablets.map(room), ...p.gates.map(room)];
        for (const f of index.forms) {
            check("forme", f.id);
            [...f.given_in, ...f.rooms].forEach(room);
            if (f.guardian) check("gardien", f.guardian);
        }
        for (const g of index.regions) if (g.guardian) check("gardien", g.guardian);
        index.chests.forEach((c: any) => check("objet", c.key));
        index.armours.forEach((a: any) => check("armure", a.id));
        index.companions.forEach((c: any) => check("compagnon", c.species));
        for (const href of ["#/wiki/outremonde/salles/racines?salle=r3_1", "#/wiki/outremonde/tout?salle=r3_1", "#/wiki/outremonde/formes?voir=armure-ramure", "#/wiki/outremonde/formes?voir=compagnon-lumi"]) expect(site.omResolve(href, maps), href).toBe(true);
        // An address of nothing leads nowhere.
        for (const href of ["#/wiki/outremonde/creatures?voir=nope", "#/wiki/outremonde/tout/region_qui_n_existe_pas", "#/wiki/outremonde/tout/racines?salle=nope", "#/wiki/outremonde/tout/seuil?salle=r3_4", "#/wiki/outremonde/formes?voir=ramure", "#/wiki/ailleurs"]) expect(site.omResolve(href, maps), href).toBe(false);
    });

    it("searches everything: rooms by what they hold, objects with the rooms to light, without accents, in both languages", async () => {
        const { index, rooms } = await catalogue();
        const maps = site.omMaps(index, rooms);
        const fiole = site.omSearch(index, rooms, "fiole de soin");
        const withVial = rooms.filter((r) => r.chests.some((c: any) => c.loot.some((l: any) => l.id === "fiole"))).map((r) => r.id);
        expect(withVial.length).toBeGreaterThan(0);
        const object = fiole.find((r: any) => r.type === "objet" && r.id === "fiole");
        expect(object.rooms).toEqual(expect.arrayContaining([...withVial, ...index.shops.find((s: any) => s.id === "epicerie").rooms]));
        for (const id of withVial) expect(fiole.some((r: any) => r.type === "salle" && r.id === id), id).toBe(true);
        expect(fiole.some((r: any) => r.type === "boutique" && r.id === "epicerie")).toBe(true);
        expect(site.omSearch(index, rooms, "AIEULE")[0]).toMatchObject({ type: "gardien", id: "aieule_racine" });
        expect(site.omSearch(index, rooms, "healing vial").some((r: any) => r.id === "fiole")).toBe(true);
        expect(site.omSearch(index, rooms, "epicerie lumen").some((r: any) => r.type === "boutique")).toBe(true);
        expect(site.omSearch(index, rooms, "E3·4").map((r: any) => r.id)).toContain("r3_4");
        expect(site.omSearch(index, rooms, "dash").some((r: any) => r.type === "pouvoir" && r.rooms.length > 1)).toBe(true);
        expect(site.omSearch(index, rooms, "mini").some((r: any) => r.type === "forme")).toBe(true);
        expect(site.omSearch(index, rooms, "zzzz")).toEqual([]);
        // « coeur » typed without its ligature is « cœur »; the words the pages show are found, in both languages.
        const ids = (q: string, tr?: (s: string) => string) => site.omSearch(index, rooms, q, tr).map((r: any) => `${r.type} ${r.id}`).sort();
        expect(ids("coeur")).toEqual(ids("cœur"));
        const withHeart = rooms.filter((r) => r.hearts).map((r) => `salle ${r.id}`);
        expect(withHeart.length).toBeGreaterThan(0);
        expect(ids("coeur de cristal")).toEqual(expect.arrayContaining(withHeart));
        expect(ids("tablette")).toEqual(expect.arrayContaining(rooms.filter((r) => r.tablets.length).map((r) => `salle ${r.id}`)));
        expect(ids("gardien").filter((x: string) => x.startsWith("gardien ")).length).toBe(index.creatures.filter((c: any) => c.guardian).length);
        expect(ids("boutique").some((x: string) => x.startsWith("boutique "))).toBe(true);
        const en: Record<string, string> = { "Cage de pierre": "Stone cage", "Coffre en bois": "Wooden chest", "Antre du gardien": "Guardian's lair" };
        const tr = (s: string) => en[s] ?? s;
        expect(ids("stone cage", tr)).toEqual(expect.arrayContaining(rooms.filter((r) => r.passages.some((p: any) => p.kind === "cage")).map((r) => `salle ${r.id}`)));
        expect(ids("wooden chest", tr)).toEqual(expect.arrayContaining(rooms.filter((r) => r.chests.some((c: any) => c.kind === "bois")).map((r) => `salle ${r.id}`)));
        expect(ids("guardian's lair", tr)).toContain(`salle ${rooms.find((r) => r.kind === "gardien")!.id}`);
        expect(rooms.some((r) => r.passages.some((p: any) => p.kind === "cage"))).toBe(true);
        // A form no guardian of the world gives cannot be had: the pages never call it playable (outremonde.js playable()).
        for (const f of index.forms) expect(site.omPlayable(f), f.id).toBe(f.ready && (f.id === "nova" || om.rooms.some((r: any) => r.forme === f.id && inRoom("enemy", r.id).some((o: any) => o.props.boss))));
        expect(site.omPlayable(index.forms.find((f: any) => f.id === "foreuse"))).toBe(true); // 2.240: Le Ver des conduits gives it
        expect(pageText).not.toMatch(/\.ready \?/); // the pages ask omPlayable, never the registry's flag alone
        expect(site.omSearch(index, rooms, "  ")).toEqual([]);
        // Every result has a page, and the rooms it lights exist.
        for (const r of site.omSearch(index, rooms, "a")) {
            if (r.type !== "region" || maps.region.get(r.id).open) expect(site.omResolve(site.omHref(r.type, r.id, r.region), maps), `${r.type} ${r.id}`).toBe(true);
            for (const id of r.rooms) expect(maps.salle.has(id), id).toBe(true);
        }
    });
});
