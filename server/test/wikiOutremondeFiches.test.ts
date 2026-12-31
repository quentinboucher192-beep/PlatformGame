/// <reference types="vite/client" />
// The pages (« fiches ») of the wiki of L'Outremonde and « Où tout débloquer » (docs/online/WIKI_OUTREMONDE.md): a
// page for everything the game holds, a picture for each, and every « where » counted again from the world's own
// file. A creature, an object, a tablet, a heart or a hidden room the wiki forgets fails here.
import { describe, expect, it } from "vitest";
import { outremondeWorld } from "./outremondeWorld";
import objetsText from "../../data/outremonde/objets.json?raw";
import registre from "../src/outremondeRegistre.json";
import { api } from "./helpers";

const site = Object.values(import.meta.glob("../site/outremonde-data.js", { eager: true }))[0] as any;
const art = Object.values(import.meta.glob("../site/outremonde-fiches-art.js", { eager: true }))[0] as any;
const mapArt = Object.values(import.meta.glob("../site/outremonde-art.js", { eager: true }))[0] as any;
const enemies = Object.values(import.meta.glob("../../data/enemies/*.json", { query: "?raw", import: "default", eager: true }) as Record<string, string>).map((s) => JSON.parse(s)).filter((e) => e.outremonde);
const world = outremondeWorld();
const om = world.metadata.outremonde;
const objets = JSON.parse(objetsText);
const ofType = (type: string) => world.objects.filter((o: any) => o.type === type);
/** The room of a point as the game decides it (see wikiOutremonde.test.ts). */
function roomOf(o: any): string | null {
    const x = o.rect[0] + o.rect[2] / 2, y = o.rect[1] + o.rect[3] / 2;
    let best: any = null, bestArea = 0;
    for (const r of om.rooms) {
        const h = r.rect[3] + (r.id.startsWith("recoin_") ? registre.recoinFosse : 0);
        if (x >= r.rect[0] && x < r.rect[0] + r.rect[2] && y >= r.rect[1] && y < r.rect[1] + h && (!best || r.rect[2] * h < bestArea)) [best, bestArea] = [r, r.rect[2] * h];
    }
    return best?.id ?? null;
}

async function catalogue() {
    const index = (await api("GET", "/api/v1/web/wiki/outremonde")).body.data;
    const rooms: any[] = [];
    for (const g of index.regions.filter((g: any) => g.open)) rooms.push(...(await api("GET", `/api/v1/web/wiki/outremonde/regions/${g.id}`)).body.data.rooms);
    return { index, rooms, maps: site.omMaps(index, rooms) };
}

describe("fiches du wiki de l'Outremonde", () => {
    it("has a page, at its own address, for every creature, object, shop, power, form, region and room", async () => {
        const { index, rooms, maps } = await catalogue();
        const page = (type: string, id: string) => {
            const href = site.omHref(type, id);
            expect(href, `${type} ${id}`).toBe(`#/wiki/outremonde/fiche/${type === "gardien" ? "creature" : type}/${encodeURIComponent(id)}`);
            expect(site.omResolve(href, maps), href).toBe(true);
        };
        for (const e of enemies) page(e.boss ? "gardien" : "creature", e.id);
        expect(index.creatures.length).toBe(enemies.length);
        for (const o of objets.objets.filter((o: any) => o.pret)) page("objet", o.id);
        for (const b of objets.boutiques) page("boutique", b.id);
        for (const p of new Set([...world.startPowers, ...ofType("power_unlock").map((o: any) => o.props.power), ...ofType("power_gate").map((o: any) => o.props.power)])) page("pouvoir", p as string);
        for (const f of registre.formes) page("forme", f.id);
        for (const g of index.regions) page("region", g.id); // an unopened region too: its bestiary is in the game
        expect(index.regions.length).toBeGreaterThan(om.regions.length);
        for (const r of om.rooms) page("salle", r.id);
        // Nothing made up: an object that is not in the game, an unknown id or type has no page.
        for (const o of objets.objets.filter((o: any) => !o.pret)) expect(site.omResolve(`#/wiki/outremonde/fiche/objet/${o.id}`, maps), o.id).toBe(false);
        for (const href of ["#/wiki/outremonde/fiche/creature/nope", "#/wiki/outremonde/fiche/nope/fiole", "#/wiki/outremonde/fiche/creature", "#/wiki/outremonde/fiche/armure/ramure", "#/wiki/outremonde/fiche/salle/toString", "#/wiki/outremonde/debloquer/x"]) expect(site.omResolve(href, maps), href).toBe(false);
        expect(site.omResolve("#/wiki/outremonde/debloquer", maps)).toBe(true);
        expect(rooms.length).toBe(om.rooms.length);
    });

    it("lists, at the foot of a page, every page of the same sort, each once", async () => {
        const { index, rooms, maps } = await catalogue();
        const ids = (type: string, id: string) => site.omNavbox(type, id, index, rooms).flatMap((g: any) => g.items.map((x: any) => x.id));
        const whole = (type: string, id: string, all: string[]) => {
            const got = ids(type, id);
            expect([...got].sort(), type).toEqual([...all].sort());
            expect(new Set(got).size, type).toBe(got.length);
            for (const g of site.omNavbox(type, id, index, rooms)) for (const x of g.items) expect(site.omResolve(site.omHref(x.type, x.id), maps), `${x.type} ${x.id}`).toBe(true);
        };
        whole("creature", "bogue", enemies.map((e) => e.id));
        whole("objet", "fiole", objets.objets.filter((o: any) => o.pret).map((o: any) => o.id));
        whole("boutique", "epicerie", objets.boutiques.map((b: any) => b.id));
        whole("pouvoir", "dash", index.powers.map((p: any) => p.id));
        whole("forme", "mini", registre.formes.map((f: any) => f.id));
        whole("region", "racines", index.regions.map((g: any) => g.id));
        whole("salle", "r1_1", om.rooms.filter((r: any) => r.region === "racines").map((r: any) => r.id));
        // The guardians have a group of their own; every group has a title in both languages or a text of the site.
        const groups = site.omNavbox("creature", "bogue", index, rooms);
        expect(groups.at(-1).items.map((x: any) => x.id).sort()).toEqual(enemies.filter((e) => e.boss).map((e) => e.id).sort());
        expect(site.omNavbox("salle", "nope", index, rooms)).toEqual([]);
    });

    it("says where to unlock everything, counted again from the world", async () => {
        const { index, rooms } = await catalogue();
        const all = site.omUnlocks(index, rooms);
        const of = (group: string, id: string) => all.filter((u: any) => u.group === group && u.id === id);
        // Powers: Nova's own from the start, the others at each tablet of the world.
        for (const p of index.powers) {
            const want = [...(world.startPowers.includes(p.id) ? ["depart"] : []), ...ofType("power_unlock").filter((o: any) => o.props.power === p.id).map((o: any) => "tablette " + roomOf(o))];
            expect(of("pouvoirs", p.id)[0].ways.map((w: any) => (w.how === "depart" ? "depart" : `${w.how} ${w.room}`)).sort(), p.id).toEqual(want.sort());
        }
        // Forms: only those one can play; given by the guardian placed in the lair that carries the form.
        expect(all.filter((u: any) => u.group === "formes").map((u: any) => u.id).sort()).toEqual(registre.formes.filter((f: any) => f.ready).map((f: any) => f.id).sort());
        for (const r of om.rooms.filter((r: any) => r.forme)) {
            const boss = ofType("enemy").find((o: any) => o.props.boss && roomOf(o) === r.id);
            const ways = of("formes", r.forme)[0]?.ways ?? [];
            if (boss && registre.formes.find((f: any) => f.id === r.forme)?.ready) expect(ways).toContainEqual({ how: "gardien", room: r.id, creature: boss.props.enemy });
        }
        // Today's world: the lair of the Roots gives Mini, nothing gives the Drill — said so, and never « playable ».
        expect(of("formes", "mini")[0].ways).toEqual([{ how: "gardien", room: om.rooms.find((r: any) => r.forme === "mini").id, creature: "aieule_racine" }]);
        for (const f of index.forms) if (f.ready && f.id !== "nova" && !f.given_in.length) {
            expect(of("formes", f.id)[0].ways, f.id).toEqual([]);
            expect(site.omPlayable(f), f.id).toBe(false);
        }
        expect(of("formes", "nova")[0].ways).toEqual([{ how: "depart" }]);
        // Objects: every ready one, with each shop that sells it (at its price) and each chest that holds it.
        expect(all.filter((u: any) => u.group === "objets").map((u: any) => u.id).sort()).toEqual(objets.objets.filter((o: any) => o.pret).map((o: any) => o.id).sort());
        for (const c of ofType("om_coffre")) for (const [id, n] of c.props.butin) expect(of("objets", id)[0].ways, `${id} ${c.id}`).toContainEqual({ how: "coffre", room: roomOf(c), kind: ["fer", "cristal"].includes(c.props.sorte) ? c.props.sorte : "bois", n });
        expect(sum(all.filter((u: any) => u.group === "objets"), (u: any) => u.ways.filter((w: any) => w.how === "coffre").length)).toBe(sum(ofType("om_coffre"), (c: any) => c.props.butin.length));
        for (const b of objets.boutiques) for (const id of b.articles) {
            const o = objets.objets.find((x: any) => x.id === id);
            if (o?.pret && o.prix > 0) expect(of("objets", id)[0].ways).toContainEqual({ how: "boutique", shop: b.id, price: o.prix });
        }
        for (const o of ofType("om_objet")) expect(of("objets", o.props.objet)[0].ways.some((w: any) => w.how === "pose" && w.room === roomOf(o) && w.n >= (o.props.n ?? 1)), o.id).toBe(true);
        const lairs = om.rooms.filter((r: any) => ofType("enemy").some((o: any) => o.props.boss && roomOf(o) === r.id));
        for (const id of registre.gardienRecompense) for (const r of lairs) expect(of("objets", id)[0].ways, id).toContainEqual({ how: "gardien", room: r.id, creature: ofType("enemy").find((o: any) => o.props.boss && roomOf(o) === r.id).props.enemy });
        // The shards and the crystal hearts lying in the rooms are ways to get « eclat » and « recep ».
        expect(sum(of("objets", "eclat")[0].ways.filter((w: any) => w.how === "pose"), (w: any) => w.n)).toBe(ofType("shard").length);
        expect(sum(of("objets", "recep")[0].ways.filter((w: any) => w.how === "pose"), (w: any) => w.n)).toBe(sum(ofType("heart_container"), (o: any) => o.props.hearts ?? 1));
        for (const id of registre.gardienRecompense) expect(of("objets", id)[0].ways.filter((w: any) => w.how === "gardien").length).toBe(ofType("enemy").filter((o: any) => o.props.boss).length);
        // Hearts: all of them, room by room; the one a guardian keeps is said so.
        const hearts = all.filter((u: any) => u.group === "coeurs");
        expect(sum(hearts, (u: any) => u.ways[0].n)).toBe(sum(ofType("heart_container"), (o: any) => o.props.hearts ?? 1));
        for (const o of ofType("heart_container")) {
            const boss = ofType("enemy").find((e: any) => e.props.boss && roomOf(e) === roomOf(o));
            expect(hearts.find((u: any) => u.id === roomOf(o)).ways[0], o.id).toMatchObject(boss ? { how: "gardien", creature: boss.props.enemy } : { how: "pose" });
        }
        // Rooms only a form enters: each with its form.
        // A hidden room the world leaves without « acces » (2.243) is entered by its nook: the form of the one whose mouth is outside it.
        const inside = ([x, y, w, h]: number[], [px, py]: number[]) => px! >= x! && px! < x! + w! && py! >= y! && py! < y! + h!;
        const access = (r: any) => r.acces ?? (r.kind === "cachee" ? om.passages.find((p: any) => p.secret && p.salle === r.id && !inside(r.rect, p.mouth))?.forme : null);
        expect(all.filter((u: any) => u.group === "salles").map((u: any) => `${u.id} ${u.ways[0].form}`).sort()).toEqual(om.rooms.filter(access).map((r: any) => `${r.id} ${access(r)}`).sort());
    });

    it("has a picture for every page that shows one, and for every object lying on the map", async () => {
        const { index } = await catalogue();
        for (const e of enemies) expect(art.ART["creature/" + e.id], e.id).toHaveLength(6);
        for (const o of objets.objets.filter((o: any) => o.pret)) expect(art.ART["objet/" + o.id], o.id).toBeDefined();
        for (const p of index.powers) expect(art.ART["pouvoir/" + p.id], p.id).toBeDefined();
        for (const f of registre.formes.filter((f: any) => f.ready)) expect(art.ART["forme/" + f.id], f.id).toBeDefined();
        for (const b of objets.boutiques) expect(art.ART["boutique/" + b.id], b.id).toBeDefined();
        for (const o of ofType("om_objet")) expect(mapArt.ART["objet/" + o.props.objet], o.props.objet).toBeDefined();
        expect(art.ATLAS.startsWith("data:image/png;base64,")).toBe(true);
    });
});

function sum(list: any[], f: (x: any) => number) {
    return list.reduce((s, x) => s + f(x), 0);
}
