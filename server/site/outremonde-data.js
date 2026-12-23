// The wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md): what the page computes from the catalogue, without the
// page itself — the addresses of its pages, the check that an address leads somewhere, the search through everything.
// No DOM here: test/wikiOutremonde.test.ts runs these functions on the real catalogue.

const N_ = (s) => s;

/** The lists of the wiki: a type of thing → the section that shows it. */
export const OM_SECTIONS = { creature: "creatures", gardien: "gardiens", objet: "objets", boutique: "boutiques", pouvoir: "pouvoirs", forme: "formes", armure: "formes", compagnon: "formes" };

export const ROOM_KINDS = { seuil: N_("Seuil"), salle: N_("Salle"), cachee: N_("Salle cachée"), sanctuaire: N_("Sanctuaire"), gardien: N_("Antre du gardien") };
export const PASSAGE_KINDS = { cage: N_("Cage de pierre"), fissure: N_("Fissure"), tuyau: N_("Tuyau"), fil: N_("Fil") };
export const CHEST_KINDS = { bois: N_("Coffre en bois"), fer: N_("Coffre en fer"), cristal: N_("Coffre en cristal") };

/** Text folded for a search: lower case, without accents (dom.js fold, without the DOM). */
export const omFold = (s) => String(s ?? "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();

/** The address of a thing of the wiki. A room: in the full view of its region. */
export function omHref(type, id, region = "") {
    const e = encodeURIComponent;
    if (type === "salle") return `#/wiki/outremonde/tout/${e(region)}?salle=${e(id)}`;
    if (type === "region") return `#/wiki/outremonde/tout/${e(id)}`;
    // The forms' page holds the armours and the companions too: their lines say which they are.
    const line = type === "armure" || type === "compagnon" ? `${type}-${id}` : id;
    return `#/wiki/outremonde/${OM_SECTIONS[type] ?? ""}?voir=${e(line)}`;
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
    const m = /^#\/wiki\/outremonde(?:\/([^/?]+))?(?:\/([^/?]+))?(?:\?(.*))?$/.exec(href);
    if (!m) return false;
    const [, section = "", arg = "", qs = ""] = m;
    const params = new URLSearchParams(qs);
    const id = decodeURIComponent(arg);
    if (section === "") return true;
    if (section === "tout" || section === "salles") {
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
export function omSearch(index, rooms, query) {
    const words = omFold(query).split(/\s+/).filter(Boolean);
    if (!words.length) return [];
    const maps = omMaps(index, rooms);
    const both = (o, ...keys) => keys.map((k) => `${o?.[k] ?? ""} ${o?.[k + "_en"] ?? ""}`).join(" ");
    const hit = (text) => {
        const f = omFold(text);
        return words.every((w) => f.includes(w));
    };
    const out = [];
    for (const g of index.regions) if (hit(both(g, "name") + " " + g.id)) out.push({ type: "region", id: g.id, region: g.id, rooms: rooms.filter((r) => r.region === g.id).map((r) => r.id) });
    for (const c of index.creatures)
        if (hit([both(c, "name", "description", "title"), c.id, ...c.attacks.map((a) => both(a, "name")), ...c.phases.map((p) => both(p, "name"))].join(" ")))
            out.push({ type: omCreatureType(c), id: c.id, region: c.region, rooms: c.rooms.map((r) => r.id) });
    for (const o of index.objects)
        if (hit(both(o, "name", "description", "category") + " " + o.id))
            out.push({ type: "objet", id: o.id, region: "", rooms: [...new Set([...o.chests.map((c) => c.room), ...o.rooms.map((r) => r.room), ...o.guardians, ...o.shops.flatMap((s) => maps.boutique.get(s.id)?.rooms ?? [])])] });
    for (const s of index.shops)
        if (hit([both(s, "name", "description"), s.id, ...s.articles.map((a) => both(maps.objet.get(a.id), "name"))].join(" "))) out.push({ type: "boutique", id: s.id, region: "", rooms: s.rooms });
    for (const p of index.powers) if (hit(both(p, "name", "description") + " " + p.id)) out.push({ type: "pouvoir", id: p.id, region: "", rooms: [...new Set([...p.tablets, ...p.gates])] });
    for (const f of index.forms) if (hit(both(f, "name", "opens", "limit", "guardian_name") + " " + f.id)) out.push({ type: "forme", id: f.id, region: "", rooms: [...new Set([...f.given_in, ...f.rooms])] });
    for (const a of index.armours) if (hit(both(a, "name", "effect") + " " + a.id)) out.push({ type: "armure", id: a.id, region: "", rooms: [] });
    for (const c of index.companions) if (hit(both(c, "name", "text", "kind") + " " + c.companion)) out.push({ type: "compagnon", id: c.species, region: "", rooms: [] });
    // The rooms last: by their name, and by everything they hold.
    for (const r of rooms) {
        const text = [
            both(r, "name"), r.id, ROOM_KINDS[r.kind] ?? r.kind, both(r.beacon, "label"), both(r.secret, "message"),
            ...r.creatures.map((c) => both(maps.creature.get(c.id), "name")),
            ...r.chests.flatMap((c) => [CHEST_KINDS[c.kind] ?? c.kind, ...c.loot.map((l) => both(maps.objet.get(l.id), "name"))]),
            ...r.items.map((i) => both(maps.objet.get(i.id), "name")),
            ...r.shops.map((s) => both(maps.boutique.get(s), "name")),
            ...r.tablets.map((t) => both(maps.pouvoir.get(t.power), "name") + " " + both(t, "message")),
            ...r.gates.map((g) => both(maps.pouvoir.get(g.power), "name")),
            ...r.passages.map((p) => PASSAGE_KINDS[p.kind] ?? p.kind),
            ...r.signs.map((s) => both(s, "text")),
        ].join(" ");
        if (hit(text)) out.push({ type: "salle", id: r.id, region: r.region, rooms: [r.id] });
    }
    return out;
}
