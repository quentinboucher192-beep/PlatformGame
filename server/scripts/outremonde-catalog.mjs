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
import { createHash } from "node:crypto";
import { GATE_PICTURES, HIDDEN_TYPES, SHOWN_TYPES } from "./outremonde-types.mjs";

/** Shown as a count under the editor's own name of the type (objectTypes.json). */

/**
 * The world as the game ships it — the ONE place that knows its files and its keys (the format moves: a larger world
 * may come in several files). `origin`: the top-left corner of the Seuil's column, `cell`: the size of a room of the
 * grid; both place a room on the grid (its name on the wiki).
 */
export function readWorld(dataDir) {
    // Grand monde step 5: monde.json names the files (one frame, the same corner); the first one holds the world's head.
    const index = path.join(dataDir, "outremonde", "monde.json");
    const names = fs.existsSync(index) ? JSON.parse(fs.readFileSync(index, "utf8")).fichiers.map((f) => f.fichier) : ["outremonde/outremonde.json"];
    const files = names.map((n) => JSON.parse(fs.readFileSync(path.join(dataDir, n), "utf8")));
    const level = files[0];
    const om = level.metadata?.outremonde ?? {};
    const all = (pick) => files.flatMap((f) => pick(f) ?? []);
    const rooms = all((f) => f.metadata?.outremonde?.rooms);
    const seuil = rooms.find((r) => r.kind === "seuil") ?? rooms[0];
    const sizes = new Map();
    for (const r of rooms) if (r.kind === "salle") sizes.set(r.rect[2] + "x" + r.rect[3], (sizes.get(r.rect[2] + "x" + r.rect[3]) ?? 0) + 1);
    const common = [...sizes].sort((a, b) => b[1] - a[1])[0]?.[0].split("x").map(Number) ?? [1152, 640];
    return {
        version: om.version ?? 0,
        revision: level.metadata?.revision ?? 0,
        bounds: files.map((f) => f.bounds ?? [0, 0, 0, 0]).reduce((a, b) => {
            const x = Math.min(a[0], b[0]), y = Math.min(a[1], b[1]);
            return [x, y, Math.max(a[0] + a[2], b[0] + b[2]) - x, Math.max(a[1] + a[3], b[1] + b[3]) - y];
        }),
        // Rooms are named from the Seuil, whatever the file's corner: the names hold when the grid grows west or up.
        origin: [seuil?.rect[0] ?? 0, seuil?.rect[1] ?? 0],
        // Grand monde: where the file's corner sits in the world (world = file + origine); 0, 0 before it.
        offset: om.origine ?? [0, 0],
        cell: common,
        regions: om.regions ?? [],
        rooms,
        // Les passages cachés: a nook of a form (« secret »: 1) is the player's to find — never in the public catalogue,
        // nor what is camouflaged as rock (« camoufle »: the game draws it as the rock of its room until its form finds it).
        passages: all((f) => f.metadata?.outremonde?.passages).filter((p) => !p.secret),
        // ... yet the form that takes a player into a hidden room by such a nook (its mouth outside the room) is told on the
        // room's page, as every hidden room's is (2.243: the world leaves « acces » out of the rooms its nooks open).
        entrances: all((f) => f.metadata?.outremonde?.passages).filter((p) => p.secret && p.salle),
        objects: all((f) => f.objects).filter((o) => !o.props?.camoufle),
        events: all((f) => f.events),
        // 2.228: the rooms touched up in the game's editor, room -> number of the touch-up (tools/levelgen/retouches)
        retouches: Object.assign({}, ...files.map((f) => f.metadata?.outremonde?.retouches ?? {})),
        startPowers: level.startPowers ?? [],
        planet: level.planet ?? "",
        background: level.backgroundColor ?? "#000000",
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
    const inside = ([x, y, w, h], [px, py]) => px >= x && px < x + w && py >= y && py < y + h;
    const entrance = (r) => world.entrances.find((p) => p.salle === r.id && !inside(r.rect, p.mouth))?.forme;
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
            access: r.acces ?? (r.kind === "cachee" ? entrance(r) : null) ?? null, // the form it takes to get in
            reward: r.forme ?? null, // the form its guardian gives
            creatures: [], chests: [], items: [], shops: [], beacon: null, tablets: [], gates: [], passages: [], secret_walls: [],
            shards: 0, hearts: 0, orbs: 0, guardian: null, arena: false, base: false, secrets: [], signs: [], mechanics: [],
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
    /** The rooms a wall stands between: those it touches on its two faces (a standing wall: its sides; a lying one: above and under). */
    // A wall across the edge of two rooms (2.244: the façade of a nook that leads into a hidden room) parts the rooms at its ends.
    const between = ([x, y, w, h]) => {
        const at = (points) => [...new Set(points.map(([px, py]) => roomAt(px, py)?.id).filter(Boolean))];
        const faces = at(w > h ? [[x + w / 2, y - 2], [x + w / 2, y + h + 2]] : [[x - 2, y + h / 2], [x + w + 2, y + h / 2]]);
        const ends = at(w > h ? [[x + 1, y + h / 2], [x + w - 1, y + h / 2]] : [[x + w / 2, y + 1], [x + w / 2, y + h - 1]]);
        return faces.length === 1 && ends.length === 2 ? ends : faces;
    };
    /** … told on the map's thing when they are several: each of these rooms offers to show it. */
    const shared = (ids) => (new Set(ids).size > 1 ? { rooms: [...new Set(ids)] } : {});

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
                // Simulation 57: what a blow of it leaves on Nova (seconds; absent: none).
                ...(a.slow > 0 ? { slow: a.slowDuration ?? 1.5 } : {}), ...(a.stun > 0 ? { stun: a.stun } : {}),
                ...(a.poison > 0 ? { poison: a.poison } : {}), ...(a.burn > 0 ? { burn: a.burn } : {}),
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
            powers.set(id, { id, ...named(p), icon: p.icon ?? 0, energy: p.energyCost ?? 0, cooldown: p.cooldown ?? 0, tablets: [], gates: [], start: world.startPowers.includes(id) });
        }
        return powers.get(id) ?? null;
    };
    for (const id of world.startPowers) powerOf(id);

    // ------------------------------------------------------------ the map: the world as it is built, region by region
    // (docs/online/WIKI_OUTREMONDE.md, « La carte »). The ground, the branches, the decor and the lights are what the
    // page draws; `things` is what a player meets, each at its real place, each with what the page says when clicked.
    const regionBounds = new Map();
    for (const r of world.rooms) {
        const b = regionBounds.get(r.region) ?? [Infinity, Infinity, -Infinity, -Infinity];
        regionBounds.set(r.region, [Math.min(b[0], r.rect[0]), Math.min(b[1], r.rect[1]), Math.max(b[2], r.rect[0] + r.rect[2]), Math.max(b[3], r.rect[1] + r.rect[3])]);
    }
    /** The region a piece of the world is drawn with: its room's, else the nearest region's (the rock between rooms). */
    const regionAt = (rect) => {
        const x = rect[0] + rect[2] / 2, y = rect[1] + rect[3] / 2;
        const room = roomAt(x, y);
        if (room) return room.region;
        let best = world.regions[0]?.id ?? "", bestD = Infinity;
        for (const [id, b] of regionBounds) {
            const d = Math.hypot(Math.max(b[0] - x, 0, x - b[2]), Math.max(b[1] - y, 0, y - b[3])) + (b[2] - b[0]) * (b[3] - b[1]) * 1e-12;
            if (d < bestD) [best, bestD] = [id, d];
        }
        return best;
    };
    const maps = new Map(world.regions.map((g) => [g.id, { id: g.id, materials: [], solids: [], styles: [], plats: [], sprites: [], decor: [], lights: [], things: [] }]));
    const art = { materials: new Set(), platforms: new Set(), decor: new Set(), creatures: new Set(), chests: new Set(), shops: new Set(), powers: new Set(), objects: new Set(), gates: new Set() };
    const mapTypes = new Set();
    const slot = (list, v) => (list.includes(v) ? list.indexOf(v) : list.push(v) - 1);
    const ints = (rect) => rect.map((v) => Math.round(v));
    const arenaDoors = new Set(world.objects.filter((o) => o.type === "combat_zone").flatMap((o) => String(o.props?.doors ?? "").split(",").map((x) => x.trim())));
    const bossSpawns = new Set(world.events.filter((e) => e.trigger === "bossDefeated").flatMap((e) => (e.actions ?? []).filter((a) => a.type === "spawn").map((a) => a.target)));
    const THING = {
        enemy: (p) => ({ id: p.enemy, ...(p.boss ? { boss: true } : {}), ...(p.faceLeft ? { left: true } : {}) }),
        om_coffre: (p) => ({ kind: ["fer", "cristal"].includes(p.sorte) ? p.sorte : "bois", loot: (p.butin ?? []).map(([id, n]) => ({ id, n })) }),
        om_objet: (p) => ({ id: p.objet, n: p.n ?? 1 }),
        om_marchand: (p) => ({ id: p.boutique }),
        checkpoint: (p) => ({ text: p.label ?? "Balise", text_en: en(p.label ?? "Balise") }),
        power_unlock: (p) => ({ id: p.power, text: p.message ?? "", text_en: en(p.message ?? "") }),
        power_gate: (p, o) => ({ id: p.power, ...shared(between(o.rect)) }),
        heart_container: (p) => ({ n: p.hearts ?? 1 }),
        health_orb: (p) => ({ n: p.amount ?? 1 }),
        shard: (p) => ({ n: p.value ?? 0 }),
        sign: (p) => ({ text: p.text ?? "", text_en: en(p.text ?? "") }),
        spikes: (p) => ({ n: p.damage ?? 1 }),
        bounce_pad: () => ({}),
        moving_platform: (p) => ({ dx: p.dx ?? 0, dy: p.dy ?? 0 }),
        door: (p, o) => ({ open: !!p.open, ...(arenaDoors.has(o.id) ? { arena: true } : {}) }),
        om_terrain: () => ({}),
        player_start: () => ({}),
    };
    const mapObject = (o) => {
        const map = maps.get(regionAt(o.rect));
        if (!map) return;
        const p = o.props ?? {};
        if (o.type === "solid") {
            const m = p.material ?? "ruin_stone";
            art.materials.add(m);
            map.solids.push([...ints(o.rect), slot(map.materials, m), p.decorTop === false ? 0 : 1]);
            // A secret wall (« Mur secret (traversable) » of the editor): drawn as rock by the game, walked through.
            if (p.secret && p.collision === false) map.things.push({ t: "faux_mur", r: ints(o.rect), room: roomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] + o.rect[3] / 2)?.id ?? null, ...shared(between(o.rect)) });
        } else if (o.type === "oneway") {
            const st = p.style ?? "ruin_bridge";
            art.platforms.add(st);
            map.plats.push([...ints(o.rect), slot(map.styles, st)]);
        } else if (o.type === "decor") {
            // A tinted piece has a picture of its own, its tint baked in: « sprite@rrggbb ».
            const sprite = p.sprite + (/^#(?!ffffff)[0-9a-f]{6}$/i.test(p.tint ?? "") ? "@" + p.tint.slice(1).toLowerCase() : "");
            art.decor.add(sprite);
            map.decor.push([...ints(o.rect), slot(map.sprites, sprite), Math.round((p.alpha ?? 1) * 100), o.flipX ? 1 : 0, o.layer === "fg_decor" ? 1 : 0]);
        } else if (o.type === "light") map.lights.push([Math.round(o.rect[0] + o.rect[2] / 2), Math.round(o.rect[1] + o.rect[3] / 2), p.radius ?? 100, p.color ?? "#ffffff"]);
        else if (THING[o.type]) {
            const room = roomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] + o.rect[3] / 2);
            const thing = { t: o.type, r: ints(o.rect), room: room?.id ?? null, ...THING[o.type](p, o) };
            // Hidden at first: said so, with what brings it (the world's own events) when it is a guardian's defeat.
            if (p.hidden) Object.assign(thing, { hidden: true }, bossSpawns.has(o.id) ? { after: "boss" } : {});
            map.things.push(thing);
            mapTypes.add(o.type);
            if (o.type === "enemy") art.creatures.add(p.enemy);
            if (o.type === "om_coffre") art.chests.add(thing.kind);
            if (o.type === "om_objet") art.objects.add(p.objet);
            if (o.type === "om_marchand") art.shops.add(p.boutique);
            if (o.type === "power_unlock") art.powers.add(p.power);
            if (o.type === "power_gate" && GATE_PICTURES.includes(p.power)) art.gates.add(p.power);
        }
    };
    // A narrow passage (a cage, a crack, a pipe, a wire): where it lies, the form that takes it, its mouth.
    for (const p of world.passages) {
        const map = maps.get(regionAt(p.rect));
        const to = roomAt(p.rect[0] + p.rect[2] / 2, p.rect[1] + p.rect[3] / 2), from = roomAt(p.mouth[0], p.mouth[1] - 1);
        map?.things.push({ t: "passage", r: ints(p.rect), room: to?.id ?? null, ...shared([to, from].filter(Boolean).map((r) => r.id)), kind: p.kind, form: p.forme, mouth: ints(p.mouth), dir: p.dir });
    }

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
        mapObject(o);
        if (o.type === "solid" && o.props?.secret && o.props.collision === false) {
            const ids = between(o.rect);
            for (const id of ids) rooms.get(id).secret_walls.push(...ids.filter((x) => x !== id));
        }
        if (HIDDEN_TYPES.includes(o.type)) continue;
        if (!SHOWN_TYPES.includes(o.type)) {
            unknownTypes.add(o.type);
            continue;
        }
        // In the thickness of a floor with no room below (the sap of « La montée » sleeps there, 2.208): the room above.
        const room = roomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] + o.rect[3] / 2) ?? roomAt(o.rect[0] + o.rect[2] / 2, o.rect[1] - 32);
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
            for (const id of between(o.rect)) {
                bump(rooms.get(id).gates, "power", p.power);
                if (pw && !pw.gates.includes(id)) pw.gates.push(id);
            }
        } else if (o.type === "heart_container") {
            // A crystal heart IS a heart receptacle lying in the room: the object's « where » says so.
            room.hearts += p.hearts ?? 1;
            if (objects.has("recep")) bump(objects.get("recep").rooms, "room", room.id, p.hearts ?? 1);
        }
        else if (o.type === "health_orb") room.orbs++;
        else if (o.type === "shard") {
            room.shards++;
            if (objects.has("eclat")) bump(objects.get("eclat").rooms, "room", room.id, 1);
        } else if (o.type === "secret_area") room.secrets.push({ message: p.message ?? "", message_en: en(p.message ?? "") }); // 2.221: a nook beside a recoin
        else if (o.type === "combat_zone") room.arena = true;
        else if (o.type === "om_terrain") room.base = true;
        else if (o.type === "sign") room.signs.push({ text: p.text ?? "", text_en: en(p.text ?? "") });
        else if (o.type === "crevice" || o.type === "wire") {
            // The opening or the wire itself: counted with the room's passages below (metadata.outremonde.passages).
        } else bump( // every other type the wiki shows is a mechanic of the room: a new one is never silently dropped
            room.mechanics, "type", o.type, 1, { name: typeName.get(o.type) ?? o.type, name_en: en(typeName.get(o.type) ?? o.type) });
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
    // 2.244: its region, the plan found there (an object, its rooms computed from the world) and what the forge takes.
    const armours = (registre.armures ?? []).map((a) => ({
        id: a.id, name: a.name, name_en: en(a.name), effect: a.effect, effect_en: en(a.effect), region: a.region ?? "",
        plan: a.plan && objects.has(a.plan) ? a.plan : null,
        materials: (a.materials ?? []).filter((m) => objects.has(m.id)).map((m) => ({ id: m.id, n: m.n })),
    }));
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
        world: { version: world.version, revision: world.revision, background: world.background, bounds: world.bounds, origin: world.origin, offset: world.offset, cell: world.cell, rooms: rooms.size, passages: world.passages.length, retouches: world.retouches },
        regions,
        creatures: [...creatures.values()],
        objects: [...objects.values()],
        upcoming_objects: upcoming,
        categories: (data.categories ?? []).map((c) => ({ name: c.name, name_en: en(c.name) })),
        shops: [...shops.values()],
        // The editor's names of what a room's page counts (objectTypes.json).
        types: Object.fromEntries([...new Set([...SHOWN_TYPES, ...mapTypes])].filter((id) => typeName.has(id)).map((id) => [id, { name: typeName.get(id), name_en: en(typeName.get(id)) }])),
        // The pictures the map needs (tools/site/outremonde_art.py cuts them from the game's sheets).
        art: {
            ...Object.fromEntries(Object.entries(art).map(([k, v]) => [k, [...v].sort()])),
            // … and those of the pages (« fiches »): every creature, every object in the game, every power, the forms one can play.
            fiches: { creatures: [...creatures.keys()].sort(), objects: [...objects.keys()].sort(), powers: Object.fromEntries([...powers.values()].map((p) => [p.id, p.icon])), forms: (registre.formes ?? []).filter((f) => f.ready).map((f) => f.id), shops: [...shops.keys()].sort() },
        },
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
    // One seal on the three answers (the game's version, the world's revision, the print of all the data): the page
    // loads them at different moments, and must never draw the map of one delivery over the rooms of another.
    const seal = `${gameVersion}-${world.revision}-${createHash("sha256").update(JSON.stringify([index, perRegion, [...maps.values()]])).digest("hex").slice(0, 12)}`;
    for (const part of [index, ...Object.values(perRegion), ...maps.values()]) part.seal = seal;
    return { index, regions: perRegion, maps: Object.fromEntries(maps), problems: { unknown_types: [...unknownTypes].sort(), homeless, two_guardians: twoGuardians, forms: formProblems, missing_en: [...missing].sort() } };
}
