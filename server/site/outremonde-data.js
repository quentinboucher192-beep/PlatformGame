// The wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md): what the page computes from the catalogue, without the
// page itself — the addresses of its pages, the check that an address leads somewhere, the search through everything.
// No DOM here: test/wikiOutremonde.test.ts runs these functions on the real catalogue.

const N_ = (s) => s;

/** The lists of the wiki: a type of thing → the section that shows it. */
export const OM_SECTIONS = { creature: "creatures", gardien: "gardiens", objet: "objets", boutique: "boutiques", pouvoir: "pouvoirs", forme: "formes", armure: "formes", compagnon: "formes" };

export const ROOM_KINDS = { seuil: N_("Seuil"), salle: N_("Salle"), cachee: N_("Salle cachée"), sanctuaire: N_("Sanctuaire"), gardien: N_("Antre du gardien") };
export const PASSAGE_KINDS = { cage: N_("Cage de pierre"), fissure: N_("Fissure"), tuyau: N_("Tuyau"), fil: N_("Fil") };
export const CHEST_KINDS = { bois: N_("Coffre en bois"), fer: N_("Coffre en fer"), cristal: N_("Coffre en cristal") };

/** A wall of rock one walks through: the only way into some hidden rooms. */
export const SECRET_WALL = N_("Mur secret");

/** Text folded for a search: lower case, without accents (dom.js fold, without the DOM). */
export const omFold = (s) => String(s ?? "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().replace(/œ/g, "oe").replace(/æ/g, "ae");

/** What has an encyclopedia page of its own (« fiche »): #/wiki/outremonde/fiche/<type>/<id>. A guardian is a creature. */
export const FICHE_TYPES = ["creature", "objet", "boutique", "pouvoir", "forme", "region", "salle"];

/** The address of a thing of the wiki: its own page; an armour or a companion: its line of the forms' page. */
export function omHref(type, id) {
    const e = encodeURIComponent;
    if (type === "armure" || type === "compagnon") return `#/wiki/outremonde/formes?voir=${e(`${type}-${id}`)}`;
    return `#/wiki/outremonde/fiche/${type === "gardien" ? "creature" : type}/${e(id)}`;
}
/** A room in « Tout afficher » (the whole region written in the page), a line of a list. */
export const omEverythingHref = (room) => `#/wiki/outremonde/tout/${encodeURIComponent(room.region)}?salle=${encodeURIComponent(room.id)}`;
export const omMapHref = (room) => `#/wiki/outremonde/carte?salle=${encodeURIComponent(room.id)}`;

/**
 * The catalogue as the page asks for it: the index first, then the rooms and the map of a region when needed, each kept.
 * The three carry one seal (outremonde-catalog.mjs). A part of another delivery than the index: everything is asked
 * again, once, past the browser's cache, and an error with `renewed` says that the page must be made again; still two
 * deliveries after that: an error with `mixed`, for the page to say. `get(path, fresh)`: the site's own.
 */
export function omLoader(get) {
    const INDEX = "/web/wiki/outremonde";
    let index = null, renewing = null;
    const kept = new Map();
    const fail = (key) => Object.assign(new Error(key), { [key]: true });
    async function part(path) {
        const before = index, renewal = renewing;
        if (!kept.has(path)) {
            const data = await get(path, !!renewal);
            if (index !== before) throw fail("renewed"); // the index was asked again meanwhile, by another part
            if (data.seal !== index.seal) {
                if (renewal) throw fail("mixed");
                renewing ??= get(INDEX, true).then((fresh) => ((index = fresh), kept.clear()), (e) => ((renewing = null), Promise.reject(e)));
                await renewing;
                throw fail("renewed");
            }
            kept.set(path, data);
        }
        return kept.get(path);
    }
    const region = (id) => `${INDEX}/regions/${encodeURIComponent(id)}`;
    return {
        index: async () => (index ??= await get(INDEX)),
        rooms: async (id) => (await part(region(id))).rooms,
        map: (id) => part(region(id) + "/carte"),
    };
}

/** Maps of the catalogue by id. `rooms`: the rooms of the regions loaded. */
export function omMaps(index, rooms = []) {
    const by = (list, key = "id") => new Map((list ?? []).map((x) => [x[key], x]));
    return {
        region: by(index.regions), creature: by(index.creatures), objet: by(index.objects), boutique: by(index.shops), pouvoir: by(index.powers),
        forme: by(index.forms), armure: by(index.armours), compagnon: by(index.companions, "species"), salle: by(rooms),
    };
}

/** True when an address of the wiki leads to something the catalogue holds. */
export function omResolve(href, maps) {
    const m = /^#\/wiki\/outremonde(?:\/([^/?]+))?(?:\/([^/?]+))?(?:\/([^/?]+))?(?:\?(.*))?$/.exec(href);
    if (!m) return false;
    const [, section = "", arg = "", arg2 = "", qs = ""] = m;
    if (section === "fiche") {
        const what = decodeURIComponent(arg2);
        // A page for everything the catalogue holds — a region not open yet has one too (its bestiary is in the game).
        return FICHE_TYPES.includes(arg) && !!what && maps[arg].has(what);
    }
    if (arg2) return false;
    if (section === "debloquer") return !arg;
    const params = new URLSearchParams(qs);
    const id = decodeURIComponent(arg);
    if (section === "") return true;
    if (section === "carte" && id) return false; // the map is one page: its room is in ?salle=
    if (section === "tout" || section === "salles" || section === "carte") {
        if (id && !maps.region.get(id)?.open) return false;
        const room = params.get("salle");
        // A room is shown in its own region, whatever the address names besides.
        return room === null || (maps.salle.has(room) && (!id || maps.salle.get(room).region === id));
    }
    const seen = params.get("voir");
    if (seen === null) return Object.values(OM_SECTIONS).includes(section);
    if (section === "creatures") return maps.creature.has(seen) && !maps.creature.get(seen).guardian;
    if (section === "gardiens") return !!maps.creature.get(seen)?.guardian;
    if (section === "objets") return maps.objet.has(seen);
    if (section === "boutiques") return maps.boutique.has(seen);
    if (section === "pouvoirs") return maps.pouvoir.has(seen);
    if (section === "formes") return seen.startsWith("armure-") ? maps.armure.has(seen.slice(7)) : seen.startsWith("compagnon-") ? maps.compagnon.has(seen.slice(10)) : maps.forme.has(seen);
    return false;
}

/** Every address a room's content points to: [type, id, region?]. */
export function omRoomLinks(room) {
    const out = [["region", room.region]];
    for (const c of room.creatures) out.push(["creature", c.id]);
    for (const c of room.chests) for (const l of c.loot) out.push(["objet", l.id]);
    for (const i of room.items) out.push(["objet", i.id]);
    for (const s of room.shops) out.push(["boutique", s]);
    for (const t of room.tablets) out.push(["pouvoir", t.power]);
    for (const g of room.gates) out.push(["pouvoir", g.power]);
    for (const p of room.passages) out.push(["forme", p.form]);
    for (const id of room.secret_walls) out.push(["salle", id]);
    if (room.access) out.push(["forme", room.access]);
    if (room.reward) out.push(["forme", room.reward]);
    return out;
}

/** The type of a creature's page: a guardian has its own list. */
export const omCreatureType = (c) => (c?.guardian ? "gardien" : "creature");

/**
 * Everything that answers `query` (every word of it, accents and case apart, in French or in English): rooms by what
 * they hold, creatures, objects, shops, powers, forms, armours, companions, regions (the pages first, then the rooms). Each result: {type, id, region,
 * rooms}: `rooms` are the rooms to light on the map.
 */
/** A form one can really have: ready in the game AND given by a guardian of the world (Nova herself apart). */
export const omPlayable = (f) => !!f.ready && (f.id === "nova" || f.given_in.length > 0);

/** The word of each sort of result: searched too (« gardien » finds the guardians). */
export const RESULT_TYPES = {
    region: N_("Région"), salle: N_("Salle"), creature: N_("Créature"), gardien: N_("Gardien"), objet: N_("Objet"), boutique: N_("Boutique"),
    pouvoir: N_("Pouvoir"), forme: N_("Forme de Nova"), armure: N_("Armure"), compagnon: N_("Compagnon"),
};

/** `tr`: the site's translator — the words the page shows are found in both languages. */
export function omSearch(index, rooms, query, tr = (s) => s) {
    const words = omFold(query).split(/\s+/).filter(Boolean);
    if (!words.length) return [];
    const maps = omMaps(index, rooms);
    const both = (o, ...keys) => keys.map((k) => `${o?.[k] ?? ""} ${o?.[k + "_en"] ?? ""}`).join(" ");
    const word = (table, k) => (table[k] ? `${table[k]} ${tr(table[k])}` : String(k ?? ""));
    const type = (id) => both(index.types?.[id], "name");
    const hitAs = (sort, text) => {
        const f = omFold(text + " " + word(RESULT_TYPES, sort));
        return words.every((w) => f.includes(w));
    };
    const out = [];
    for (const g of index.regions) if (hitAs("region", both(g, "name") + " " + g.id)) out.push({ type: "region", id: g.id, region: g.id, rooms: rooms.filter((r) => r.region === g.id).map((r) => r.id) });
    for (const c of index.creatures)
        if (hitAs(omCreatureType(c), [both(c, "name", "description", "title"), c.id, ...c.attacks.map((a) => both(a, "name")), ...c.phases.map((p) => both(p, "name"))].join(" ")))
            out.push({ type: omCreatureType(c), id: c.id, region: c.region, rooms: c.rooms.map((r) => r.id) });
    for (const o of index.objects)
        if (hitAs("objet", both(o, "name", "description", "category") + " " + o.id))
            out.push({ type: "objet", id: o.id, region: "", rooms: [...new Set([...o.chests.map((c) => c.room), ...o.rooms.map((r) => r.room), ...o.guardians, ...o.shops.flatMap((s) => maps.boutique.get(s.id)?.rooms ?? [])])] });
    for (const s of index.shops)
        if (hitAs("boutique", [both(s, "name", "description"), s.id, ...s.articles.map((a) => both(maps.objet.get(a.id), "name"))].join(" "))) out.push({ type: "boutique", id: s.id, region: "", rooms: s.rooms });
    for (const p of index.powers) if (hitAs("pouvoir", both(p, "name", "description") + " " + p.id)) out.push({ type: "pouvoir", id: p.id, region: "", rooms: [...new Set([...p.tablets, ...p.gates])] });
    for (const f of index.forms) if (hitAs("forme", both(f, "name", "opens", "limit", "guardian_name") + " " + f.id)) out.push({ type: "forme", id: f.id, region: "", rooms: [...new Set([...f.given_in, ...f.rooms])] });
    for (const a of index.armours) if (hitAs("armure", both(a, "name", "effect") + " " + a.id)) out.push({ type: "armure", id: a.id, region: "", rooms: [] });
    for (const c of index.companions) if (hitAs("compagnon", both(c, "name", "text", "kind") + " " + c.companion)) out.push({ type: "compagnon", id: c.species, region: "", rooms: [] });
    // The rooms last: by their name, and by everything they hold.
    for (const r of rooms) {
        const text = [
            both(r, "name"), r.id, word(ROOM_KINDS, r.kind), both(r.beacon, "label"), ...r.secrets.map((s) => both(s, "message")),
            ...r.creatures.map((c) => both(maps.creature.get(c.id), "name")),
            ...r.chests.flatMap((c) => [word(CHEST_KINDS, c.kind), ...c.loot.map((l) => both(maps.objet.get(l.id), "name"))]),
            ...r.items.map((i) => both(maps.objet.get(i.id), "name")),
            ...r.shops.map((s) => both(maps.boutique.get(s), "name")),
            ...r.tablets.map((t) => both(maps.pouvoir.get(t.power), "name") + " " + both(t, "message")),
            ...r.gates.map((g) => both(maps.pouvoir.get(g.power), "name")),
            ...r.passages.map((p) => word(PASSAGE_KINDS, p.kind)),
            ...r.signs.map((s) => both(s, "text")),
            // … and the words of what its page counts: hearts, orbs, shards, tablets, walls, arena, base, mechanics.
            r.hearts ? type("heart_container") : "", r.orbs ? type("health_orb") : "", r.shards ? type("shard") : "", r.beacon ? type("checkpoint") : "",
            r.tablets.length ? type("power_unlock") : "", r.gates.length ? type("power_gate") : "", r.arena ? type("combat_zone") : "", r.shops.length ? type("om_marchand") : "",
            r.base ? `Base ${type("om_terrain")}` : "", r.guardian ? word(RESULT_TYPES, "gardien") : "",
            r.secret_walls.length ? word({ faux_mur: SECRET_WALL }, "faux_mur") : "",
            ...r.mechanics.map((m) => both(m, "name")),
        ].join(" ");
        if (hitAs("salle", text)) out.push({ type: "salle", id: r.id, region: r.region, rooms: [r.id] });
    }
    return out;
}

// ------------------------------------------------------------------ the pages (« fiches »)

/**
 * The box at the foot of a page: everything of the same sort, in groups — the creatures by region (guardians apart),
 * the objects by category, the rooms of the same region. Each group: {title, title_en, items: [{type, id}]}.
 */
export function omNavbox(type, id, index, rooms = []) {
    const items = (list, t = type, key = "id") => list.map((x) => ({ type: t, id: x[key] }));
    if (type === "creature")
        return [
            ...index.regions.map((g) => ({ title: g.name, title_en: g.name_en, items: items(index.creatures.filter((c) => c.region === g.id && !c.guardian)) })),
            { title: "Gardiens", items: items(index.creatures.filter((c) => c.guardian)) },
        ].filter((g) => g.items.length);
    if (type === "objet") return index.categories.map((c) => ({ title: c.name, title_en: c.name_en, items: items(index.objects.filter((o) => o.category === c.name)) })).filter((g) => g.items.length);
    if (type === "boutique") return [{ title: "Boutiques", items: items(index.shops) }];
    if (type === "pouvoir") return [{ title: "Pouvoirs", items: items(index.powers) }];
    if (type === "forme") return [{ title: "Formes de Nova", items: items(index.forms) }];
    if (type === "region") return [{ title: "Régions", items: items(index.regions) }];
    if (type === "salle") {
        const region = rooms.find((r) => r.id === id)?.region;
        const g = index.regions.find((x) => x.id === region);
        return g ? [{ title: g.name, title_en: g.name_en, items: items(rooms.filter((r) => r.region === region)) }] : [];
    }
    return [];
}

/**
 * « Où tout débloquer »: everything a player can get or open, each with every way the WORLD gives it — computed from
 * the catalogue, never from a hand-written text. Each line: {group, type, id, ways: [{how, room?, creature?, shop?,
 * price?, kind?, n?, form?}]}; `ways` empty: nowhere in the world for now (said so, never hidden).
 */
export function omUnlocks(index, rooms) {
    const out = [];
    const room = new Map(rooms.map((r) => [r.id, r]));
    for (const f of index.forms) {
        if (!f.ready) continue; // not playable yet: the forms' own page says so, nothing to unlock
        const ways = f.given_in.map((id) => ({ how: "gardien", room: id, creature: room.get(id)?.guardian ?? f.guardian }));
        out.push({ group: "formes", type: "forme", id: f.id, ways: f.id === "nova" ? [{ how: "depart" }] : ways });
    }
    for (const p of index.powers) out.push({ group: "pouvoirs", type: "pouvoir", id: p.id, ways: [...(p.start ? [{ how: "depart" }] : []), ...p.tablets.map((id) => ({ how: "tablette", room: id }))] });
    for (const o of index.objects)
        out.push({
            group: "objets", type: "objet", id: o.id,
            ways: [
                ...o.shops.map((s) => ({ how: "boutique", shop: s.id, price: s.price })),
                ...o.chests.map((c) => ({ how: "coffre", room: c.room, kind: c.kind, n: c.n })),
                ...o.rooms.map((r) => ({ how: "pose", room: r.room, n: r.n })),
                ...o.guardians.map((id) => ({ how: "gardien", room: id, creature: room.get(id)?.guardian ?? null })),
            ],
        });
    for (const r of rooms) {
        if (r.hearts) out.push({ group: "coeurs", type: "salle", id: r.id, ways: [{ how: r.guardian ? "gardien" : "pose", room: r.id, creature: r.guardian, n: r.hearts }] });
        if (r.access) out.push({ group: "salles", type: "salle", id: r.id, ways: [{ how: "forme", form: r.access }] });
    }
    return out;
}

// ------------------------------------------------------------------ the map (outremonde-carte.js)

/** What « Mettre en évidence » rings on the map: a key → the things of the map it keeps. */
export const MAP_MARKS = {
    coffre: (o) => o.t === "om_coffre",
    objet: (o) => o.t === "om_objet",
    balise: (o) => o.t === "checkpoint",
    boutique: (o) => o.t === "om_marchand",
    tablette: (o) => o.t === "power_unlock",
    mur: (o) => o.t === "power_gate",
    gardien: (o) => o.t === "enemy" && !!o.boss,
    creature: (o) => o.t === "enemy",
    coeur: (o) => o.t === "heart_container",
    passage: (o) => o.t === "passage",
    secret: (o) => o.t === "faux_mur",
};
/** The box of the map that hides the things of a highlight: choosing the highlight ticks it again. */
export const MARK_LAYER = { gardien: "creatures", creature: "creatures", coffre: "tresors", objet: "tresors", coeur: "tresors" };

/** What a room's panel offers to show on the map, one button each: not what lies there by the dozen (its count is told above). */
export const omListed = (o) => !["shard", "health_orb", "spikes", "bounce_pad"].includes(o.t);
/** The names of a list, those met several times numbered: « Tablette ancienne 2/5 ». */
export function omNumbered(names) {
    const total = new Map(), seen = new Map();
    for (const n of names) total.set(n, (total.get(n) ?? 0) + 1);
    return names.map((n) => (total.get(n) === 1 ? n : (seen.set(n, (seen.get(n) ?? 0) + 1), `${n} ${seen.get(n)}/${total.get(n)}`)));
}

const hits = (a, b) => a[0] < b[0] + b[2] && b[0] < a[0] + a[2] && a[1] < b[1] + b[3] && b[1] < a[1] + a[3];

/** The view that shows the whole of `rect` in a canvas of `size`, with a margin: {scale, x, y} (x, y: the world's point at the top-left corner). */
export function omFitView(rect, size, margin = 0) {
    const scale = Math.min((size[0] - 2 * margin) / rect[2], (size[1] - 2 * margin) / rect[3]);
    return { scale, x: rect[0] - (size[0] / scale - rect[2]) / 2, y: rect[1] - (size[1] / scale - rect[3]) / 2 };
}

/** `view` zoomed by `factor` around the canvas' point (px, py), which keeps its place in the world. */
export function omZoomAt(view, factor, px, py, min, max) {
    const scale = Math.min(max, Math.max(min, view.scale * factor));
    return { scale, x: view.x + px / view.scale - px / scale, y: view.y + py / view.scale - py / scale };
}

/** `view` kept over the world: its centre never leaves `rect` (one cannot lose the map). */
export function omClampView(view, rect, size) {
    const cx = Math.min(rect[0] + rect[2], Math.max(rect[0], view.x + size[0] / view.scale / 2));
    const cy = Math.min(rect[1] + rect[3], Math.max(rect[1], view.y + size[1] / view.scale / 2));
    return { scale: view.scale, x: cx - size[0] / view.scale / 2, y: cy - size[1] / view.scale / 2 };
}

/** The things (anything with a rectangle `r`, `rect`, or a [x, y, w, h…] array) that touch a rectangle of the world. */
export const omVisible = (list, viewRect) => list.filter((o) => hits(o.r ?? o.rect ?? o, viewRect));

/** The room at a point of the world: the smallest that holds it (a nook lies inside a larger room's wall). */
export function omRoomAt(rooms, x, y) {
    let best = null;
    for (const r of rooms) if (x >= r.rect[0] && x < r.rect[0] + r.rect[2] && y >= r.rect[1] && y < r.rect[1] + r.rect[3] && (!best || r.rect[2] * r.rect[3] < best.rect[2] * best.rect[3])) best = r;
    return best;
}

/**
 * The thing of the map under a point, within `reach` world pixels (small things are hard to hit): the smallest one,
 * then the nearest centre — a shard in front of a merchant's stall is still the shard.
 */
export function omThingAt(things, x, y, reach = 0) {
    let best = null, bestKey = [Infinity, Infinity];
    for (const o of things) {
        const [ox, oy, w, h] = o.r;
        if (x < ox - reach || x > ox + w + reach || y < oy - reach || y > oy + h + reach) continue;
        const key = [w * h, Math.hypot(x - (ox + w / 2), y - (oy + h / 2))];
        if (key[0] < bestKey[0] || (key[0] === bestKey[0] && key[1] < bestKey[1])) [best, bestKey] = [o, key];
    }
    return best;
}

/** The game's own hash of a tile (engine/core/Random.h hash2): the same variants of the ground as in the game. */
export function omHash2(x, y, seed = 0) {
    let h = (Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(seed, 2246822519)) >>> 0;
    h = Math.imul(h ^ (h >>> 13), 1274126177) >>> 0;
    return (h ^ (h >>> 16)) >>> 0;
}

/**
 * The tiles the game draws for the cell (tx, ty) of a ground (game/levels/TerrainRenderer.cpp drawTiles): a list of
 * [column, row, dy] in the material's sheet. `at(tx, ty)`: the material there (0: none); `deco(tx, ty)`: whether its
 * top is dressed; `ts`: the sheet's own numbers (TILES of outremonde-art.js).
 */
export function omTiles(at, deco, ts, tx, ty) {
    const m = at(tx, ty);
    if (!m) return [];
    const out = [];
    const mask = (at(tx, ty - 1) === m ? 1 : 0) | (at(tx + 1, ty) === m ? 2 : 0) | (at(tx, ty + 1) === m ? 4 : 0) | (at(tx - 1, ty) === m ? 8 : 0);
    if (mask === 15) {
        const h = omHash2(tx, ty, 7);
        out.push([h % 100 < 70 ? h % 4 : (h >>> 8) % ts.variantCount, ts.variantRow, 0]);
        if (at(tx - 1, ty - 1) !== m) out.push([0, ts.innerCornerRow, 0]);
        if (at(tx + 1, ty - 1) !== m) out.push([1, ts.innerCornerRow, 0]);
        if (at(tx - 1, ty + 1) !== m) out.push([2, ts.innerCornerRow, 0]);
        if (at(tx + 1, ty + 1) !== m) out.push([3, ts.innerCornerRow, 0]);
    } else out.push([mask, ts.maskRow, 0]);
    if (!at(tx, ty - 1) && deco(tx, ty)) {
        const h = omHash2(tx, ty, 99);
        if (h % 10 >= 2) out.push([(h >>> 4) % ts.topDecorCount, ts.topDecorRow, ts.topDecorOffsetY]);
    }
    return out;
}
