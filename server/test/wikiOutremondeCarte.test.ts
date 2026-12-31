/// <reference types="vite/client" />
// The map of the wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md, « La carte ») is never late on the game: every
// piece of ground, every branch, every piece of decor and every thing a player meets in the world's own file
// (data/outremonde/outremonde.json) is on the map, at its place — and the map's sheet (site/outremonde-art.js, cut from
// the game's by tools/site/outremonde_art.py) holds every picture the world asks for.
import { describe, expect, it } from "vitest";
import { outremondeWorld, publicWorld } from "./outremondeWorld";
import registre from "../src/outremondeRegistre.json";
import { GATE_PICTURES, MECHANIC_TYPES, missingPictures } from "../scripts/outremonde-types.mjs";
import { api } from "./helpers";

const site = Object.values(import.meta.glob("../site/outremonde-data.js", { eager: true }))[0] as any;
const art = Object.values(import.meta.glob("../site/outremonde-art.js", { eager: true }))[0] as any;
const pagesArt = Object.values(import.meta.glob("../site/outremonde-fiches-art.js", { eager: true }))[0] as any;
const pageText = Object.values(import.meta.glob("../site/outremonde.js", { query: "?raw", import: "default", eager: true }) as Record<string, string>)[0]!;
const world = publicWorld(outremondeWorld()); // without the nooks of the forms nor what is camouflaged
const om = world.metadata.outremonde;
const ofType = (type: string) => world.objects.filter((o: any) => o.type === type);
const key = (r: number[]) => r.slice(0, 4).map((v) => Math.round(v)).join(",");
/** The room of a point as the game decides it (see wikiOutremonde.test.ts). */
function gameRoomAt(x: number, y: number): any {
    let best: any = null, bestArea = 0;
    for (const r of om.rooms) {
        const h = r.rect[3] + (r.id.startsWith("recoin_") ? registre.recoinFosse : 0);
        if (x >= r.rect[0] && x < r.rect[0] + r.rect[2] && y >= r.rect[1] && y < r.rect[1] + h && (!best || r.rect[2] * h < bestArea)) [best, bestArea] = [r, r.rect[2] * h];
    }
    return best;
}
/** The two rooms a wall parts: the ones a step before and a step behind it, by its two faces. */
const facing = ([x, y, w, h]: number[]) => {
    const ids = (w! > h! ? [[x! + w! / 2, y! - 2], [x! + w! / 2, y! + h! + 2]] : [[x! - 2, y! + h! / 2], [x! + w! + 2, y! + h! / 2]]).map(([px, py]) => gameRoomAt(px!, py!)?.id);
    // A wall at the edge of the world (2.202: a niche in the floor of the last row) has no room behind it: it faces its own room.
    const faces = ids.map((id) => id ?? ids.find(Boolean)).sort();
    // A wall across the edge of two rooms (2.244: the façade of a nook that leads into a hidden room) parts the rooms at its ends.
    const ends = [...new Set((w! > h! ? [[x! + 1, y! + h! / 2], [x! + w! - 1, y! + h! / 2]] : [[x! + w! / 2, y! + 1], [x! + w! / 2, y! + h! - 1]]).map(([px, py]) => gameRoomAt(px!, py!)?.id))];
    return faces[0] === faces[1] && ends.length === 2 && ends.every(Boolean) ? ends.sort() : faces;
};
/** The picture of a piece of decor: its tint, when it has one, is baked in it. */
const picture = (o: any) => o.props.sprite + (o.props.tint === "#ffffff" ? "" : "@" + o.props.tint.slice(1));
/** The objects of a type by their place: a search through the list for each one would grow with the square of the world. */
const byPlace = (type: string) => new Map<string, any>(ofType(type).map((o: any) => [key(o.rect), o]));
/** The types the map shows as things (the others are its ground, its decor, or say nothing a visitor meets). */
const THINGS = ["enemy", "om_coffre", "om_objet", "om_marchand", "checkpoint", "power_unlock", "power_gate", "heart_container", "health_orb", "shard", "sign", "spikes", "bounce_pad", "moving_platform", "door", "om_terrain", "player_start"];

async function maps() {
    const index = (await api("GET", "/api/v1/web/wiki/outremonde")).body.data;
    const list: any[] = [];
    for (const g of index.regions.filter((g: any) => g.open)) {
        const res = await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}/carte`);
        expect(res.status).toBe(200);
        expect(res.body.data.id).toBe(g.id);
        list.push(res.body.data);
    }
    return { index, list };
}

describe("carte du wiki de l'Outremonde", () => {
    it("answers 404 for the map of a region that does not exist or is not open", async () => {
        for (const id of ["nope", "constructor", "ciel"]) { // 2.240: the Conduits open, the Ciel des épaves not yet
            const res = await api("GET", `/api/v1/web/wiki/outremonde/regions/${id}/carte`);
            expect(res.status, id).toBe(404);
            expect(res.body.error.code).toBe("WIKI_REGION_NOT_FOUND");
        }
    });

    it("draws every piece of the world's ground, branches, decor and lights, once, at its place", async () => {
        const { list } = await maps();
        const all = (k: string) => list.flatMap((m) => m[k]);
        expect(all("solids").map(key).sort()).toEqual(ofType("solid").map((o: any) => key(o.rect)).sort());
        expect(all("plats").map(key).sort()).toEqual(ofType("oneway").map((o: any) => key(o.rect)).sort());
        expect(all("decor").map(key).sort()).toEqual(ofType("decor").map((o: any) => key(o.rect)).sort());
        const centre = (o: any) => [Math.round(o.rect[0] + o.rect[2] / 2), Math.round(o.rect[1] + o.rect[3] / 2), o.props.radius, o.props.color].join(",");
        expect(all("lights").map((l: any[]) => l.join(",")).sort()).toEqual(ofType("light").map(centre).sort());
        // Each with the material, the style and the picture the world gives it.
        const ground = byPlace("solid"), branches = byPlace("oneway");
        for (const m of list) {
            for (const s of m.solids) expect(m.materials[s[4]]).toBe(ground.get(key(s)).props.material);
            for (const s of m.solids) expect(!!s[5]).toBe(ground.get(key(s)).props.decorTop !== false);
            for (const p of m.plats) expect(m.styles[p[4]]).toBe(branches.get(key(p)).props.style);
        }
        // … its picture, its opacity, its side, and whether the game draws it in front of everything (fg_decor).
        const sprites = (m: any) => m.decor.map((d: number[]) => [key(d), m.sprites[d[4]!], d[5], d[6], d[7]].join("|"));
        expect(list.flatMap(sprites).sort()).toEqual(ofType("decor").map((o: any) => [key(o.rect), picture(o), Math.round((o.props.alpha ?? 1) * 100), o.flipX ? 1 : 0, o.layer === "fg_decor" ? 1 : 0].join("|")).sort());
        expect(new Set(ofType("decor").map((o: any) => o.layer))).toEqual(new Set(["bg_decor", "fg_decor"]));
        // Each piece on the map of its own region (a region's map is loaded when the view reaches THAT region).
        for (const m of list)
            for (const r of [...m.solids, ...m.plats, ...m.decor]) {
                const room = gameRoomAt(r[0] + r[2] / 2, r[1] + r[3] / 2);
                if (room) expect(room.region, `${m.id} ${key(r)}`).toBe(m.id);
            }
    });

    it("puts every thing a player meets on the map, at its place, with what the world says of it", async () => {
        const { list } = await maps();
        const things = list.flatMap((m) => m.things);
        for (const type of THINGS) {
            expect(things.filter((o) => o.t === type).map((o) => key(o.r)).sort(), type).toEqual(ofType(type).map((o: any) => key(o.rect)).sort());
        }
        // Nothing else of the world is a thing left out without a word: every type is drawn, a thing, or set aside.
        // The mechanics of the rooms of 2.200 (levers, ladders, lasers…) are told on the room's page, not drawn (MECHANIC_TYPES).
        // The pieces of the nooks only a form reaches (2.240: earth for the Foreuse, flaps, gutters, dust) stay off the map: secrets.
        const aside = ["solid", "oneway", "decor", "light", "emitter", "camera_zone", "trigger", "secret_area", "combat_zone", "crevice", "wire", "soft_earth", "om_battant", "om_gouttiere", "om_poussiere", ...MECHANIC_TYPES];
        expect([...new Set(world.objects.map((o: any) => o.type))].filter((t: any) => !THINGS.includes(t) && !aside.includes(t))).toEqual([]);
        // Two waves of an embuscade may rise from the same place (the second once the first is beaten): a list per place.
        const placed = new Map<string, any[]>();
        for (const x of things) placed.set(`${x.t} ${key(x.r)}`, [...(placed.get(`${x.t} ${key(x.r)}`) ?? []), x]);
        const at = (type: string, o: any) => placed.get(`${type} ${key(o.rect)}`)?.[0];
        const creatures = new Map([...placed].filter(([k]) => k.startsWith("enemy ")).map(([k, v]) => [k, [...v]]));
        for (const o of ofType("enemy")) {
            const here = creatures.get(`enemy ${key(o.rect)}`) ?? [];
            const i = here.findIndex((x) => x.id === o.props.enemy && !!x.boss === !!o.props.boss && !!x.left === !!o.props.faceLeft);
            expect(i, o.id).toBeGreaterThanOrEqual(0);
            here.splice(i, 1);
        }
        for (const o of ofType("om_coffre")) expect(at("om_coffre", o).loot).toEqual(o.props.butin.map(([id, n]: [string, number]) => ({ id, n })));
        for (const o of ofType("om_objet")) expect(at("om_objet", o)).toMatchObject({ id: o.props.objet, n: o.props.n ?? 1 });
        for (const o of ofType("om_marchand")) expect(at("om_marchand", o).id).toBe(o.props.boutique);
        for (const o of ofType("power_unlock")) expect(at("power_unlock", o)).toMatchObject({ id: o.props.power, text: o.props.message });
        for (const o of ofType("power_gate")) expect(at("power_gate", o).id).toBe(o.props.power);
        for (const o of ofType("sign")) expect(at("sign", o).text).toBe(o.props.text);
        for (const o of ofType("moving_platform")) expect(at("moving_platform", o)).toMatchObject({ dx: o.props.dx, dy: o.props.dy });
        for (const o of ofType("shard")) expect(at("shard", o).n).toBe(o.props.value);
        for (const o of ofType("health_orb")) expect(at("health_orb", o).n).toBe(o.props.amount);
        for (const o of ofType("spikes")) expect(at("spikes", o).n).toBe(o.props.damage);
        for (const o of ofType("heart_container")) {
            expect(at("heart_container", o).n).toBe(o.props.hearts);
            // Hidden until a guardian falls: the world's own event says so, the map too.
            const spawned = world.events.some((e: any) => e.trigger === "bossDefeated" && e.actions.some((a: any) => a.type === "spawn" && a.target === o.id));
            expect(!!at("heart_container", o).hidden, o.id).toBe(!!o.props.hidden);
            expect(at("heart_container", o).after, o.id).toBe(o.props.hidden && spawned ? "boss" : undefined);
        }
        const arena = new Set(ofType("combat_zone").flatMap((o: any) => String(o.props.doors).split(",")));
        for (const o of ofType("door")) expect(at("door", o)).toMatchObject({ open: !!o.props.open, ...(arena.has(o.id) ? { arena: true } : {}) });
        for (const p of om.passages) expect(things.find((o) => o.t === "passage" && key(o.r) === key(p.rect))).toMatchObject({ mouth: p.mouth.map(Math.round), dir: p.dir });
        // The narrow passages: all of them, with the form that takes them.
        expect(things.filter((o) => o.t === "passage").map((o) => key(o.r) + o.kind + o.form).sort()).toEqual(om.passages.map((p: any) => key(p.rect) + p.kind + p.forme).sort());
    });

    it("names the room of each thing as the catalogue does, and only rooms that exist", async () => {
        const { index, list } = await maps();
        const rooms = new Map<string, any>();
        for (const g of index.regions.filter((g: any) => g.open)) for (const r of (await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}`)).body.data.rooms) rooms.set(r.id, r);
        const things = list.flatMap((m) => m.things);
        for (const m of list)
            for (const o of m.things) {
                const room = gameRoomAt(o.r[0] + o.r[2] / 2, o.r[1] + o.r[3] / 2);
                expect(o.room, JSON.stringify(o)).toBe(room?.id ?? null);
                if (room) expect(room.region, JSON.stringify(o)).toBe(m.id);
                for (const id of o.rooms ?? []) expect(rooms.has(id), id).toBe(true);
            }
        for (const [id, r] of rooms) {
            const here = things.filter((o) => o.room === id);
            expect(here.filter((o) => o.t === "om_coffre").length, id).toBe(r.chests.length);
            expect(here.filter((o) => o.t === "enemy").length, id).toBe(r.creatures.reduce((s: number, c: any) => s + c.n, 0));
            expect(here.filter((o) => o.t === "shard").length, id).toBe(r.shards);
            expect(here.filter((o) => o.t === "checkpoint").length, id).toBe(r.beacon ? 1 : 0);
            expect(here.filter((o) => o.t === "om_marchand").map((o) => o.id).sort(), id).toEqual([...r.shops].sort());
        }
    });

    it("shows every secret wall over its rock, and tells it in the two rooms it parts", async () => {
        const { index, list } = await maps();
        const walls = ofType("solid").filter((o: any) => o.props.secret && o.props.collision === false);
        const things = list.flatMap((m) => m.things);
        expect(things.filter((o) => o.t === "faux_mur").map((o) => key(o.r)).sort()).toEqual(walls.map((o: any) => key(o.rect)).sort());
        const rooms: any[] = [];
        for (const g of index.regions.filter((g: any) => g.open)) rooms.push(...(await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}`)).body.data.rooms);
        // What stands between two rooms is offered by both, so that a room's panel never tells of a wall it cannot show.
        // A wall inside one room (a type of the catalogue, 2.200) faces that room on both sides.
        for (const o of things.filter((o) => o.t === "faux_mur" || o.t === "power_gate")) expect(o.rooms ? [...o.rooms].sort() : [o.room, o.room], key(o.r)).toEqual(facing(o.r));
        for (const r of rooms) {
            const here = things.filter((o) => (o.rooms ?? [o.room]).includes(r.id));
            expect(here.filter((o) => o.t === "power_gate").length, r.id).toBe(r.gates.reduce((s: number, x: any) => s + x.n, 0));
            expect(here.filter((o) => o.t === "passage").length, r.id).toBe(r.passages.reduce((s: number, x: any) => s + x.n, 0));
            expect(here.filter((o) => o.t === "faux_mur").flatMap((o) => (o.rooms ?? []).filter((id: string) => id !== r.id)).sort(), r.id).toEqual([...r.secret_walls].sort());
            // A hidden room is entered by a form's passage or by a secret wall: its page says which.
            if (r.kind === "cachee") expect(!!r.access || r.secret_walls.length > 0, r.id).toBe(true);
        }
    });

    it("opens on any room of the world by its address, and on no room that does not exist", async () => {
        const { index } = await maps();
        const rooms: any[] = [];
        for (const g of index.regions.filter((g: any) => g.open)) rooms.push(...(await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}`)).body.data.rooms);
        const m = site.omMaps(index, rooms);
        expect(site.omResolve("#/wiki/outremonde/carte", m)).toBe(true);
        for (const r of rooms) expect(site.omResolve(`#/wiki/outremonde/carte?salle=${encodeURIComponent(r.id)}`, m), r.id).toBe(true);
        expect(site.omResolve("#/wiki/outremonde/carte?salle=nope", m)).toBe(false);
        expect(site.omResolve("#/wiki/outremonde/carte/racines", m)).toBe(false);
    });

    it("has a picture for everything the world asks the map to draw", async () => {
        const { index, list } = await maps();
        const need = index.art;
        expect(missingPictures(need, art, pagesArt)).toEqual([]);
        // One picture less, on either sheet, is said by its name: site-i18n.mjs stops on it, and the delivery with it.
        const without = (sheet: any, k: string) => ({ ...sheet, ART: Object.fromEntries(Object.entries(sheet.ART).filter(([x]) => x !== k)) });
        for (const k of ["creature/" + need.creatures[0], "decor/" + need.decor[0], "boutique/" + need.shops[0], "mur/dash", "panneau"]) expect(missingPictures(need, without(art, k), pagesArt), k).toEqual([k]);
        const page = "objet/" + need.fiches.objects[0];
        expect(missingPictures(need, art, without(pagesArt, page))).toEqual([page + " (fiches)"]);
        // Every picture lies inside its sheet (the size a PNG writes in its first bytes).
        for (const sheet of [art, pagesArt]) {
            const head = atob(sheet.ATLAS.split(",")[1].slice(0, 32)), size = (i: number) => [0, 1, 2, 3].reduce((v, k) => v * 256 + head.charCodeAt(i + k), 0);
            for (const [k, a] of Object.entries(sheet.ART) as [string, number[]][]) expect(a[2]! > 0 && a[3]! > 0 && a[0]! + a[2]! <= size(16) && a[1]! + a[3]! <= size(20), k).toBe(true);
        }
        expect(need.gates).toEqual([...new Set(ofType("power_gate").map((o: any) => o.props.power))].filter((p: any) => GATE_PICTURES.includes(p)).sort());
        expect(need.materials.sort()).toEqual([...new Set(ofType("solid").map((o: any) => o.props.material))].sort());
        for (const m of need.materials) {
            expect(art.ART["tiles/" + m], m).toBeDefined();
            expect(art.TILES[m]?.tileSize, m).toBe(16);
        }
        for (const s of need.platforms) expect(art.ART["plat/" + s], s).toBeDefined();
        for (const s of need.decor) expect(art.ART["decor/" + s], s).toBeDefined();
        for (const c of need.creatures) expect(art.ART["creature/" + c], c).toHaveLength(6);
        for (const c of need.chests) expect(art.ART["coffre/" + c], c).toBeDefined();
        for (const b of need.shops) expect(art.ART["boutique/" + b], b).toBeDefined();
        for (const p of need.powers) expect(art.ART["tablette/" + p], p).toBeDefined();
        // … and the lists themselves are the world's: a creature placed tomorrow asks for its picture here.
        expect(need.creatures).toEqual([...new Set(ofType("enemy").map((o: any) => o.props.enemy))].sort());
        expect(need.shops).toEqual([...new Set(ofType("om_marchand").map((o: any) => o.props.boutique))].sort());
        expect(need.powers).toEqual([...new Set(ofType("power_unlock").map((o: any) => o.props.power))].sort());
        expect(need.decor).toEqual([...new Set(ofType("decor").map(picture))].sort());
        expect(list.flatMap((m) => m.sprites).every((s: string) => art.ART["decor/" + s])).toBe(true);
        expect(art.ATLAS.startsWith("data:image/png;base64,")).toBe(true);
    });

    it("moves, zooms and finds what lies under the pointer", () => {
        const fit = site.omFitView([0, 0, 1000, 500], [500, 500], 0);
        expect(fit).toEqual({ scale: 0.5, x: 0, y: -250 });
        const z = site.omZoomAt(fit, 2, 250, 250, 0.1, 4);
        expect(z.scale).toBe(1);
        // The point under the pointer stays where it is.
        expect(z.x + 250 / z.scale).toBeCloseTo(fit.x + 250 / fit.scale);
        expect(z.y + 250 / z.scale).toBeCloseTo(fit.y + 250 / fit.scale);
        expect(site.omZoomAt(fit, 100, 0, 0, 0.1, 4).scale).toBe(4);
        expect(site.omZoomAt(fit, 0.001, 0, 0, 0.1, 4).scale).toBe(0.1);
        // The view never loses the world: its centre stays over it.
        const lost = site.omClampView({ scale: 1, x: 99999, y: -99999 }, [0, 0, 1000, 500], [500, 500]);
        expect([lost.x + 250, lost.y + 250]).toEqual([1000, 0]);
        const rooms = [{ id: "big", rect: [0, 0, 1000, 500] }, { id: "nook", rect: [100, 100, 50, 50] }];
        expect(site.omRoomAt(rooms, 120, 120).id).toBe("nook");
        expect(site.omRoomAt(rooms, 500, 120).id).toBe("big");
        expect(site.omRoomAt(rooms, 5000, 120)).toBeNull();
        const things = [{ id: "stall", r: [0, 0, 96, 72] }, { id: "shard", r: [40, 30, 12, 12] }, { id: "far", r: [500, 0, 10, 10] }];
        expect(site.omThingAt(things, 45, 35).id).toBe("shard"); // the small thing in front of the large one
        expect(site.omThingAt(things, 10, 10).id).toBe("stall");
        expect(site.omThingAt(things, 495, 5)).toBeNull();
        expect(site.omThingAt(things, 495, 5, 8).id).toBe("far");
        expect(site.omVisible(things, [450, 0, 100, 100]).map((o: any) => o.id)).toEqual(["far"]);
        const kept = (o: any) => Object.keys(site.MAP_MARKS).filter((k) => site.MAP_MARKS[k](o)).sort();
        expect(kept({ t: "enemy", boss: true })).toEqual(["creature", "gardien"]);
        expect(kept({ t: "enemy" })).toEqual(["creature"]);
        expect(kept({ t: "om_coffre" })).toEqual(["coffre"]);
        expect(kept({ t: "shard" })).toEqual([]);
    });

    it("gives one button per thing worth finding, its homonyms numbered, and says something of each sort of thing", () => {
        expect(site.omNumbered(["Tablette", "Balise", "Tablette"])).toEqual(["Tablette 1/2", "Balise", "Tablette 2/2"]);
        expect(["shard", "health_orb", "spikes", "bounce_pad", "sign", "faux_mur", "power_gate"].filter((t) => site.omListed({ t }))).toEqual(["sign", "faux_mur", "power_gate"]);
        const says = /function thingText\([\s\S]*?\n\}/.exec(pageText)![0];
        for (const t of [...THINGS, "passage", "faux_mur"]) expect(says, t).toContain(`o.t === "${t}"`);
        // What is highlighted is what the boxes show: a highlight names the box that can hide it.
        for (const k of Object.keys(site.MARK_LAYER)) expect(site.MAP_MARKS[k], k).toBeDefined();
        const code = Object.values(import.meta.glob("../site/outremonde-carte.js", { query: "?raw", import: "default", eager: true }) as Record<string, string>)[0]!;
        expect(code).toMatch(/!MAP_MARKS\[mark\]\(o\) \|\| !shownThing\(o\)/);
    });

    it("never mixes two deliveries: one seal on the index, the rooms and the map, everything asked again once", async () => {
        const { index, list } = await maps();
        expect(index.seal).toContain(`${index.game_version}-${world.metadata.revision}-`);
        for (const m of list) expect(m.seal).toBe(index.seal);
        for (const g of index.regions.filter((g: any) => g.open)) expect((await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}`)).body.data.seal).toBe(index.seal);
        // A site whose answers wear the seal of the moment; what the browser kept wears the old one.
        const server = (seals: { index: string; part: string; fresh: string }) => {
            const asked: string[] = [];
            const get = async (path: string, fresh = false) => {
                asked.push((fresh ? "! " : "") + path.replace("/web/wiki/outremonde", ""));
                const seal = path.endsWith("outremonde") ? (fresh ? seals.fresh : seals.index) : seals.part;
                return { seal, rooms: [seal] };
            };
            return { asked, loader: site.omLoader(get) };
        };
        const same = server({ index: "a", part: "a", fresh: "a" });
        await same.loader.index();
        expect(await same.loader.rooms("r")).toEqual(["a"]);
        await same.loader.rooms("r");
        expect(same.asked).toEqual(["", "/regions/r"]); // kept: never asked twice
        const updated = server({ index: "a", part: "b", fresh: "b" });
        await updated.loader.index();
        const both = await Promise.allSettled([updated.loader.rooms("r"), updated.loader.map("s")]);
        for (const r of both) expect((r as PromiseRejectedResult).reason.renewed).toBe(true);
        expect((await updated.loader.index()).seal).toBe("b");
        expect(await updated.loader.rooms("r")).toEqual(["b"]);
        expect(updated.asked.filter((p) => p === "! ")).toHaveLength(1);
        const torn = server({ index: "a", part: "b", fresh: "a" });
        await torn.loader.index();
        await expect(torn.loader.rooms("r")).rejects.toMatchObject({ renewed: true });
        await expect(torn.loader.rooms("r")).rejects.toMatchObject({ mixed: true });
        await expect(torn.loader.rooms("r")).rejects.toMatchObject({ mixed: true });
        expect(torn.asked.filter((p) => p === "! ")).toHaveLength(1); // once, then it is said
    });

    it("gives each sort of dot of the plan a colour of its own, says a failed load and never asks again by itself", () => {
        const code = Object.values(import.meta.glob("../site/outremonde-carte.js", { query: "?raw", import: "default", eager: true }) as Record<string, string>)[0]!;
        const plan = /const PLAN = \{([^}]*)\}/.exec(code)![1]!;
        const colours = [...plan.matchAll(/"(#[0-9a-f]{6})"/gi)].map((m) => m[1]!.toLowerCase());
        colours.push(/const PLAN_BOSS = "(#[0-9a-f]{6})"/i.exec(code)![1]!.toLowerCase());
        expect(colours.length).toBeGreaterThanOrEqual(9);
        // No two alike, nor nearly alike (the distance of two colours, channel by channel).
        const rgb = (c: string) => [1, 3, 5].map((i) => parseInt(c.slice(i, i + 2), 16));
        for (let i = 0; i < colours.length; i++)
            for (let j = i + 1; j < colours.length; j++) expect(Math.hypot(...rgb(colours[i]!).map((v, k) => v - rgb(colours[j]!)[k]!)), `${colours[i]} ${colours[j]}`).toBeGreaterThan(60);
        expect(code).toContain("onError(id, e)");
        expect(code).not.toMatch(/setTimeout|setInterval/);
        expect(code).toContain("!canvas.isConnected");
    });

    it("chooses the tiles of the ground as the game does", () => {
        // engine/core/Random.h hash2, computed by the game's own formula on 64-bit integers.
        const hash2 = (x: number, y: number, seed: number) => {
            const M = 0xffffffffn;
            let h = (BigInt.asUintN(32, BigInt(x)) * 374761393n + BigInt.asUintN(32, BigInt(y)) * 668265263n + BigInt(seed) * 2246822519n) & M;
            h = ((h ^ (h >> 13n)) * 1274126177n) & M;
            return Number(h ^ (h >> 16n));
        };
        for (const [x, y, s] of [[0, 0, 7], [361, 40, 7], [865, 281, 99], [-3, 12, 99], [12345, 678, 0]] as [number, number, number][]) expect(site.omHash2(x, y, s)).toBe(hash2(x, y, s));
        const ts = art.TILES.root;
        const block = (tx: number, ty: number) => (tx >= 0 && tx < 3 && ty >= 0 && ty < 3 ? 1 : 0);
        const tiles = (tx: number, ty: number, deco = true) => site.omTiles(block, () => (deco ? 1 : 0), ts, tx, ty);
        expect(tiles(5, 5)).toEqual([]);
        // A corner: the tile of its two neighbours (below: 4, right: 2), then perhaps its top's dressing.
        expect(tiles(0, 0, false)).toEqual([[6, ts.maskRow, 0]]);
        expect(tiles(2, 2, false)).toEqual([[9, ts.maskRow, 0]]);
        // The middle: a variant of the full tile, no inner corner (all its diagonals are ground).
        const mid = tiles(1, 1);
        expect(mid).toHaveLength(1);
        expect(mid[0][1]).toBe(ts.variantRow);
        expect(mid[0][0]).toBeLessThan(ts.variantCount);
        // A dressed top: only on a tile with nothing above, drawn higher (the sheet's own offset).
        const tops = [0, 1, 2].flatMap((tx) => tiles(tx, 0).filter((d: number[]) => d[2] !== 0));
        for (const d of tops) expect(d.slice(1)).toEqual([ts.topDecorRow, ts.topDecorOffsetY]);
        expect(tiles(1, 2).some((d: number[]) => d[2] !== 0)).toBe(false);
        // Two materials side by side do not join: each closes its own edge, and neither dresses under the other.
        const two = (tx: number, ty: number) => (ty === 0 && tx === 0 ? 1 : ty === 0 && tx === 1 ? 2 : ty === 1 && tx === 0 ? 2 : 0);
        expect(site.omTiles(two, () => 0, ts, 0, 0)).toEqual([[0, ts.maskRow, 0]]);
        expect(site.omTiles(two, () => 1, ts, 0, 1).every((d: number[]) => d[2] === 0)).toBe(true);
        // The wall a power opens is the game's « intact » picture, 32 × 64, paved by the page as the game does.
        expect(art.ART["mur/dash"].slice(2, 4)).toEqual([32, 64]);
    });
});
