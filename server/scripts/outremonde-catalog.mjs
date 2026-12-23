// The wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md): everything the hidden world holds, read from the game's own
// data of this version — the world (data/outremonde/outremonde.json, written by tools/levelgen/outremonde.py), its
// objects and shops (data/outremonde/objets.json), its creatures (data/enemies, « outremonde »), the powers
// (data/powers) and the tables the game keeps in its code (src/outremondeRegistre.json, written and checked by
// tests/test_outremonde_registre.cpp). Every « where » is computed from the world, never copied from a text.
// Written to src/wikiOutremonde.generated.json (git-ignored) by site-i18n.mjs, like the campaign's wiki: every deploy
// carries the content of the version it ships. `index` is what the page loads first; `regions[id]` holds the rooms of
// one region, loaded when needed (web.ts wikiOutremonde).
import fs from "node:fs";
import path from "node:path";
import { HIDDEN_TYPES, SHOWN_TYPES } from "./outremonde-types.mjs";

/** Shown as a count under the editor's own name of the type (objectTypes.json). */
const MECHANIC_TYPES = ["spikes", "bounce_pad", "moving_platform", "door"];

/**
 * The world as the game ships it — the ONE place that knows its files and its keys (the format moves: a larger world
 * may come in several files). `origin`: the top-left corner of the Seuil's column, `cell`: the size of a room of the
 * grid; both place a room on the grid (its name on the wiki).
 */
export function readWorld(dataDir) {
    const level = JSON.parse(fs.readFileSync(path.join(dataDir, "outremonde", "outremonde.json"), "utf8"));
    const om = level.metadata?.outremonde ?? {};
    const rooms = om.rooms ?? [];
    const seuil = rooms.find((r) => r.kind === "seuil") ?? rooms[0];
    const sizes = new Map();
    for (const r of rooms) if (r.kind === "salle") sizes.set(r.rect[2] + "x" + r.rect[3], (sizes.get(r.rect[2] + "x" + r.rect[3]) ?? 0) + 1);
    const common = [...sizes].sort((a, b) => b[1] - a[1])[0]?.[0].split("x").map(Number) ?? [1152, 640];
    return {
        version: om.version ?? 0,
        revision: level.metadata?.revision ?? 0,
        bounds: level.bounds ?? [0, 0, 0, 0],
        origin: om.origine ?? [seuil?.rect[0] ?? 0, seuil?.rect[1] ?? 0],
        cell: common,
        regions: om.regions ?? [],
        rooms,
        passages: om.passages ?? [],
        objects: level.objects ?? [],
        startPowers: level.startPowers ?? [],
    };
}

const ARTICLE_FR = /^(Les |Le |La |L['’])/;
const ARTICLE_EN = /^The /;

export function outremondeCatalog(dataDir, strings, registre, objectTypes, enemyFormat, gameVersion) {
    const read = (...p) => JSON.parse(fs.readFileSync(path.join(dataDir, ...p), "utf8"));
    const missing = new Set();
    /** The English of a game's text; a text without one is listed (`missing_en`, empty in a delivered version). */
    const en = (fr) => {
        if (typeof fr !== "string" || !fr) return "";
        if (strings[fr] === undefined) missing.add(fr);
        return strings[fr] ?? fr;
    };
    const named = (o, nameKey = "name", descKey = "description") => ({ name: o[nameKey] ?? o.id, name_en: en(o[nameKey] ?? o.id), description: o[descKey] ?? "", description_en: en(o[descKey] ?? "") });
    const world = readWorld(dataDir);
    const typeName = new Map((objectTypes.types ?? []).map((t) => [t.id, t.name]));
    // The game's own words for a kind of attack and a family of creatures (enemyFormat.json, written by the game).
    const label = (table, id) => enemyFormat.labels?.[table]?.[id] ?? id;

    // ------------------------------------------------------------ regions and rooms
    const regionOf = new Map(world.regions.map((r) => [r.id, r]));
    const colLabel = (c, east, west) => (c > 0 ? east + c : c < 0 ? west + -c : "0");
    const area = (r) => r.rect[2] * r.rect[3];
    const cellOf = (r) => [Math.floor((r.rect[0] - world.origin[0]) / world.cell[0]), Math.floor((r.rect[1] - world.origin[1]) / world.cell[1])];
    // Two rooms on the same cell (a nook inside a wall): the largest keeps the cell's name, the others are its nooks.
    const byCell = new Map();
    for (const r of world.rooms) {
        const k = cellOf(r).join(",");
        byCell.set(k, [...(byCell.get(k) ?? []), r].sort((a, b) => area(b) - area(a) || a.id.localeCompare(b.id)));
    }
    const rooms = new Map();
    for (const r of world.rooms) {
        const region = regionOf.get(r.region) ?? { id: r.region, name: r.region };
        const [col, row] = cellOf(r);
        const rank = byCell.get(col + "," + row).indexOf(r);
        const nooks = byCell.get(col + "," + row).length - 1;
        const suffix = (word) => (rank === 0 ? "" : ` (${word}${nooks > 1 ? " " + rank : ""})`);
        const name = r.kind === "seuil" ? region.name : `${region.name.replace(ARTICLE_FR, "")} ${colLabel(col, "E", "O")}·${row}${suffix("recoin")}`;
        const name_en = r.kind === "seuil" ? en(region.name) : `${en(region.name).replace(ARTICLE_EN, "")} ${colLabel(col, "E", "W")}·${row}${suffix("nook")}`;
        rooms.set(r.id, {
            id: r.id, name, name_en, region: r.region, kind: r.kind, rect: r.rect, col, row,
            access: r.acces ?? null, // the form it takes to get in
            reward: r.forme ?? null, // the form its guardian gives
            creatures: [], chests: [], items: [], shops: [], beacon: null, tablets: [], gates: [], passages: [],
            shards: 0, hearts: 0, orbs: 0, guardian: null, arena: false, base: false, secret: null, signs: [], mechanics: [],
        });
    }
    /** The room a point of the world is in: the smallest that holds it (a nook lies inside a larger room's wall). */
    // … as the game does (Layout::roomAt): a « recoin » goes on under its floor, the depth of its pit (the registry).
    const pit = (r) => (r.id.startsWith("recoin_") ? (registre.recoinFosse ?? 0) : 0);
    const roomAt = (x, y) => {
        let best = null, bestArea = 0;
        for (const r of world.rooms) {
            const h = r.rect[3] + pit(r);
            if (x >= r.rect[0] && x < r.rect[0] + r.rect[2] && y >= r.rect[1] && y < r.rect[1] + h && (!best || r.rect[2] * h < bestArea)) [best, bestArea] = [r, r.rect[2] * h];
        }
        return best ? rooms.get(best.id) : null;
    };
    const overlaps = (a, b) => a[0] < b[0] + b[2] && b[0] < a[0] + a[2] && a[1] < b[1] + b[3] && b[1] < a[1] + a[3];

    // ------------------------------------------------------------ creatures (data/enemies, « outremonde »)
    const creatures = new Map();
    for (const f of fs.readdirSync(path.join(dataDir, "enemies")).filter((f) => f.endsWith(".json")).sort()) {
        const e = read("enemies", f);
        if (!e.outremonde) continue;
        const attackName = new Map((e.attacks ?? []).map((a) => [a.id, a.name ?? a.id]));
        creatures.set(e.id, {
            id: e.id, ...named(e), region: e.outremonde, family: label("family", e.family ?? "ground"), family_en: en(label("family", e.family ?? "ground")),
            hp: e.hp ?? 2, damage: e.contactDamage ?? 1, speed: e.speed ?? 40, flying: !!e.flying, size: e.size ?? null,
            guardian: !!e.boss,
            title: e.boss?.title ?? "", title_en: en(e.boss?.title ?? ""),
            enrage: e.boss?.enrageTime ?? null,
            attacks: (e.attacks ?? []).map((a) => ({
                id: a.id, name: a.name ?? a.id, name_en: en(a.name ?? a.id), type: label("attackType", a.type ?? ""), type_en: en(label("attackType", a.type ?? "")), damage: a.damage ?? 0, range: a.range ?? 0,
                telegraph: a.telegraph ?? 0, cooldown: a.cooldown ?? 0, ...(a.summonId ? { summons: a.summonId, summon_count: a.summonCount ?? 1 } : {}),
            })),
            phases: (e.boss?.phases ?? []).map((p) => ({
                name: p.name ?? "", name_en: en(p.name ?? ""), threshold: p.hpThreshold ?? 1, text: p.enterText ?? "", text_en: en(p.enterText ?? ""),
                attacks: (p.attacks ?? []).map((id) => ({ id, name: attackName.get(id) ?? id, name_en: en(attackName.get(id) ?? id) })),
            })),
            final_attacks: e.boss?.finalAttacks ?? [],
            spawns: e.deathSpawn?.id ? { id: e.deathSpawn.id, n: e.deathSpawn.count ?? 1 } : null,
            score: e.rewards?.score ?? 0,
            summoned_by: [],
            rooms: [], placed: 0,
        });
    }
    for (const c of creatures.values()) if (c.spawns && creatures.has(c.spawns.id) && !creatures.get(c.spawns.id).summoned_by.includes(c.id)) creatures.get(c.spawns.id).summoned_by.push(c.id);
    for (const c of creatures.values()) for (const a of c.attacks) if (a.summons && creatures.has(a.summons) && !creatures.get(a.summons).summoned_by.includes(c.id)) creatures.get(a.summons).summoned_by.push(c.id);

    // ------------------------------------------------------------ objects, shops, powers
    const data = read("outremonde", "objets.json");
    const objects = new Map();
    const upcoming = []; // designed, not in the game yet: never shown as something a player can get
    for (const o of data.objets ?? []) {
        if (!o.pret) {
            upcoming.push({ id: o.id, name: o.name, name_en: en(o.name), category: o.categorie, category_en: en(o.categorie) });
            continue;
        }
        objects.set(o.id, { id: o.id, ...named(o), category: o.categorie, category_en: en(o.categorie), price: o.prix ?? 0, pile: o.pile ?? 0, usage: o.usage ?? "", shops: [], chests: [], rooms: [], guardians: [] });
    }
    const shops = new Map();
    for (const b of data.boutiques ?? []) {
        const articles = (b.articles ?? []).filter((id) => objects.has(id) && objects.get(id).price > 0).map((id) => ({ id, price: objects.get(id).price }));
        shops.set(b.id, { id: b.id, ...named(b), articles, rooms: [] });
        for (const a of articles) objects.get(a.id).shops.push({ id: b.id, price: a.price });
    }
    const powers = new Map();
    const powerOf = (id) => {
        if (!powers.has(id) && fs.existsSync(path.join(dataDir, "powers", id + ".json"))) {
            const p = read("powers", id + ".json");
            powers.set(id, { id, ...named(p), energy: p.energyCost ?? 0, cooldown: p.cooldown ?? 0, tablets: [], gates: [], start: world.startPowers.includes(id) });
        }
        return powers.get(id) ?? null;
    };
    for (const id of world.startPowers) powerOf(id);

    // ------------------------------------------------------------ what each room holds
    const unknownTypes = new Set();
    const twoGuardians = [];
    const homeless = [];
    const bump = (list, key, id, n = 1, extra = {}) => {
        const e = list.find((x) => x[key] === id);
        if (e) e.n += n;
        else list.push({ [key]: id, n, ...extra });
    };
    for (const o of world.objects) {
        if (HIDDEN_TYPES.includes(o.type)) continue;
        if (!SHOWN_TYPES.includes(o.type)) {
            unknownTypes.add(o.type);
            continue;
        }
        const room = roomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] + o.rect[3] / 2);
        if (!room) {
            homeless.push(o.id);
            continue;
        }
        const p = o.props ?? {};
        if (o.type === "enemy") {
            const c = creatures.get(p.enemy);
            bump(room.creatures, "id", p.enemy);
            if (c) {
                bump(c.rooms, "id", room.id);
                c.placed++;
                // A guardian is a creature placed as one (« boss »): the game hangs the room's form and its rewards on it.
                if (p.boss) {
                    if (room.guardian && room.guardian !== c.id) twoGuardians.push(room.id);
                    room.guardian = c.id;
                }
            }
        } else if (o.type === "om_coffre") {
            const sorte = ["fer", "cristal"].includes(p.sorte) ? p.sorte : "bois"; // as the game reads it (ObjetsMonde.cpp)
            const loot = (p.butin ?? []).map(([id, n]) => ({ id, n }));
            room.chests.push({ kind: sorte, loot });
            for (const l of loot) if (objects.has(l.id)) objects.get(l.id).chests.push({ room: room.id, kind: sorte, n: l.n });
        } else if (o.type === "om_objet") {
            bump(room.items, "id", p.objet, p.n ?? 1);
            if (objects.has(p.objet)) bump(objects.get(p.objet).rooms, "room", room.id, p.n ?? 1);
        } else if (o.type === "om_marchand") {
            room.shops.push(p.boutique);
            if (shops.has(p.boutique) && !shops.get(p.boutique).rooms.includes(room.id)) shops.get(p.boutique).rooms.push(room.id);
        } else if (o.type === "checkpoint") {
            room.beacon = { label: p.label ?? "Balise", label_en: en(p.label ?? "Balise") };
        } else if (o.type === "power_unlock") {
            room.tablets.push({ power: p.power, message: p.message ?? "", message_en: en(p.message ?? "") });
            powerOf(p.power)?.tablets.push(room.id);
        } else if (o.type === "power_gate") {
            // A wall stands between two rooms: it is told in each room it touches.
            const pw = powerOf(p.power);
            for (const r of world.rooms.filter((r) => overlaps(r.rect, [o.rect[0] - 1, o.rect[1], o.rect[2] + 2, o.rect[3]]))) {
                bump(rooms.get(r.id).gates, "power", p.power);
                if (pw && !pw.gates.includes(r.id)) pw.gates.push(r.id);
            }
        } else if (o.type === "heart_container") room.hearts += p.hearts ?? 1;
        else if (o.type === "health_orb") room.orbs++;
        else if (o.type === "shard") {
            room.shards++;
        } else if (o.type === "secret_area") room.secret = { message: p.message ?? "", message_en: en(p.message ?? "") };
        else if (o.type === "combat_zone") room.arena = true;
        else if (o.type === "om_terrain") room.base = true;
        else if (o.type === "sign") room.signs.push({ text: p.text ?? "", text_en: en(p.text ?? "") });
        else if (o.type === "crevice" || o.type === "wire") {
            // The opening or the wire itself: counted with the room's passages below (metadata.outremonde.passages).
        } else if (MECHANIC_TYPES.includes(o.type)) bump(room.mechanics, "type", o.type, 1, { name: typeName.get(o.type) ?? o.type, name_en: en(typeName.get(o.type) ?? o.type) });
    }
    // A passage is told in the room it starts from (just above its mouth, on the floor) and in the room it leads to
    // (where it lies): the same room for a cage, a room and its nook otherwise.
    const nooks = new Map(); // the room a nook is reached from → its nooks
    for (const p of world.passages) {
        const from = roomAt(p.mouth[0], p.mouth[1] - 1);
        const to = roomAt(p.rect[0] + p.rect[2] / 2, p.rect[1] + p.rect[3] / 2);
        for (const r of new Set([from, to])) if (r) bump(r.passages, "kind", p.kind, 1, { form: p.forme });
        if (from && to && from !== to && to.access) nooks.set(from.id, [...(nooks.get(from.id) ?? []), to]);
    }
    // A nook is named after the room it is reached from, never after a cell of the grid it does not fill.
    for (const [fromId, list] of nooks) {
        const from = rooms.get(fromId);
        list.forEach((nook, i) => {
            nook.name = `${from.name}, recoin${list.length > 1 ? " " + (i + 1) : ""}`;
            nook.name_en = `${from.name_en}, nook${list.length > 1 ? " " + (i + 1) : ""}`;
            nook.from = from.id;
        });
    }

    // ------------------------------------------------------------ forms, armours, companions (the game's tables)
    const guardianByName = new Map([...creatures.values()].filter((c) => c.guardian).map((c) => [c.name, c.id]));
    const forms = (registre.formes ?? []).map((f) => ({
        id: f.id, name: f.name, name_en: en(f.name), opens: f.opens, opens_en: en(f.opens), limit: f.limit, limit_en: en(f.limit),
        guardian_name: f.guardian, guardian_name_en: en(f.guardian), guardian: guardianByName.get(f.guardian) ?? null,
        ready: !!f.ready, jump: !!f.jump, attack: !!f.attack, mount: !!f.mount, hurt: f.hurtFactor ?? 1,
        // Computed from the world: the lairs that give it, the rooms only it enters, the passages only it takes.
        given_in: [...rooms.values()].filter((r) => r.reward === f.id && r.guardian).map((r) => r.id),
        rooms: [...rooms.values()].filter((r) => r.access === f.id).map((r) => r.id),
        passages: Object.entries(world.passages.filter((p) => p.forme === f.id).reduce((m, p) => ((m[p.kind] = (m[p.kind] ?? 0) + 1), m), {})).map(([kind, n]) => ({ kind, n })),
    }));
    // What every guardian beaten gives (the registry): told on the objects, with the lairs of the world.
    const lairs = [...rooms.values()].filter((r) => r.guardian).map((r) => r.id);
    for (const id of registre.gardienRecompense ?? []) if (objects.has(id)) objects.get(id).guardians = lairs;
    // A form the world gives is given by the guardian the game names: an unknown one is an error, not a blank.
    const formProblems = forms.filter((f) => f.given_in.length && (!f.guardian || f.given_in.some((id) => rooms.get(id).guardian !== f.guardian))).map((f) => f.id);
    const armours = (registre.armures ?? []).map((a) => ({ id: a.id, name: a.name, name_en: en(a.name), effect: a.effect, effect_en: en(a.effect) }));
    const companions = (registre.roles ?? []).map((r) => ({
        species: r.species, companion: r.companion, kind: r.kind, kind_en: en(r.kind), role: r.id, name: r.name, name_en: en(r.name), text: r.text, text_en: en(r.text), in_service: !!r.inService,
    }));

    // ------------------------------------------------------------ regions: the open ones (the world), then the others
    const count = (list, f) => list.reduce((s, r) => s + f(r), 0);
    const regions = world.regions.map((g) => {
        const list = [...rooms.values()].filter((r) => r.region === g.id);
        const x0 = Math.min(...list.map((r) => r.rect[0])), y0 = Math.min(...list.map((r) => r.rect[1]));
        const x1 = Math.max(...list.map((r) => r.rect[0] + r.rect[2])), y1 = Math.max(...list.map((r) => r.rect[1] + r.rect[3]));
        return {
            id: g.id, name: g.name, name_en: en(g.name), color: g.color ?? "", open: true,
            bounds: list.length ? [x0, y0, x1 - x0, y1 - y0] : [0, 0, 0, 0],
            rooms: list.length, hidden: list.filter((r) => r.kind === "cachee").length,
            chests: count(list, (r) => r.chests.length), beacons: list.filter((r) => r.beacon).length, shops: count(list, (r) => r.shops.length),
            creatures: count(list, (r) => count(r.creatures, (c) => c.n)), shards: count(list, (r) => r.shards), hearts: count(list, (r) => r.hearts),
            guardian: list.find((r) => r.guardian)?.guardian ?? null,
        };
    });
    const registreName = new Map((registre.regions ?? []).map((r) => [r.id, r.name]));
    for (const id of new Set([...creatures.values()].map((c) => c.region))) {
        if (regionOf.has(id)) continue;
        const name = registreName.get(id) || id;
        // Its bestiary is in the game (the editors), its rooms are not: no room is made up for it.
        regions.push({ id, name, name_en: en(name), color: "", open: false, bounds: [0, 0, 0, 0], rooms: 0, hidden: 0, chests: 0, beacons: 0, shops: 0, creatures: 0, shards: 0, hearts: 0, guardian: [...creatures.values()].find((c) => c.region === id && c.guardian)?.id ?? null });
    }

    const index = {
        game_version: gameVersion,
        world: { version: world.version, revision: world.revision, bounds: world.bounds, origin: world.origin, cell: world.cell, rooms: rooms.size, passages: world.passages.length },
        regions,
        creatures: [...creatures.values()],
        objects: [...objects.values()],
        upcoming_objects: upcoming,
        categories: (data.categories ?? []).map((c) => ({ name: c.name, name_en: en(c.name) })),
        shops: [...shops.values()],
        // The editor's names of what a room's page counts (objectTypes.json).
        types: Object.fromEntries(SHOWN_TYPES.filter((id) => typeName.has(id)).map((id) => [id, { name: typeName.get(id), name_en: en(typeName.get(id)) }])),
        chests: (registre.coffres ?? []).map((c) => ({ kind: c.sorte, key: c.key })),
        powers: [...powers.values()],
        forms,
        armours,
        vif: registre.vif ?? {},
        companions,
        role_levels: registre.roleLevels ?? {},
    };
    const perRegion = {};
    for (const g of world.regions) perRegion[g.id] = { id: g.id, rooms: [...rooms.values()].filter((r) => r.region === g.id) };
    return { index, regions: perRegion, problems: { unknown_types: [...unknownTypes].sort(), homeless, two_guardians: twoGuardians, forms: formProblems, missing_en: [...missing].sort() } };
}
