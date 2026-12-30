// The wiki of L'Outremonde on the community site (docs/online/WIKI_OUTREMONDE.md): the tab « Outremonde » of the wiki.
// Everything shown comes from GET /web/wiki/outremonde (the index) and /web/wiki/outremonde/regions/<id> (the rooms of
// a region), made from the game's data of the version delivered. The search goes through everything; « Tout afficher »
// writes a whole region in the page, so that the browser's own search (Ctrl+F) finds any word of it.

import { h, fill } from "./dom.js";
import { t, N_, num, language, when } from "./i18n.js";

/** Simulation 57: what a blow of the attack leaves on Nova, after its kind (« · Poison 6 s »); nothing when none. */
function afflictions(a) {
    const out = [];
    if (a.poison) out.push(t("Poison {0} s", num(a.poison, 1)));
    if (a.burn) out.push(t("Brûlure {0} s", num(a.burn, 1)));
    if (a.slow) out.push(t("Ralentit {0} s", num(a.slow, 1)));
    if (a.stun) out.push(t("Paralyse {0} s", num(a.stun, 1)));
    return out.length ? " · " + out.join(" · ") : "";
}
import { omFigure, omScale, omSprite, omSpriteOf, omSpritePart, omSprites } from "./outremonde-sprites.js";
import { CHEST_KINDS, FICHE_TYPES, MAP_MARKS, MARK_LAYER, PASSAGE_KINDS, ROOM_KINDS, SECRET_WALL, omCreatureType, omEverythingHref, omHref, omListed, omLoader, omMapHref, omMaps, omNavbox, omNumbered, omPlayable, omSearch, omUnlocks, RESULT_TYPES } from "./outremonde-data.js";

const SECTIONS = [
    ["", N_("Vue d'ensemble")], ["carte", N_("Carte")], ["salles", N_("Salles")], ["creatures", N_("Créatures")], ["gardiens", N_("Gardiens")], ["objets", N_("Objets")],
    ["boutiques", N_("Boutiques")], ["pouvoirs", N_("Pouvoirs")], ["formes", N_("Formes, armures et compagnons")], ["debloquer", N_("Où tout débloquer")], ["tout", N_("Tout afficher")],
];

let data = null; // the catalogue, kept while the site is open (omLoader)
/** What the page says of a load that failed: two deliveries of the wiki that do not go together, else the site's own words. */
const failure = (e) => (e?.mixed ? t("Le wiki vient d'être mis à jour et la page mélange deux versions : recharge-la dans une minute.") : e?.message);

const loc = (o, k = "name") => (language() === "en" && o?.[k + "_en"]) || o?.[k] || "";
const label = (table, id) => (table[id] ? t(table[id]) : id);
const times = (n) => (n > 1 ? ` ×${num(n)}` : "");
/** `items` joined by commas, each a node or a text. */
const list = (items) => items.flatMap((x, i) => (i ? [", ", x] : [x]));
const orDash = (items) => (items.length ? list(items) : "—");

/**
 * The tab « Outremonde »: `rest` is what follows #/wiki/outremonde/ (the section, then a region), `params` the
 * address' own (q: the search, voir: a line to show, salle: a room to show). `ui`: the site's builders.
 */
export async function wikiOutremonde(ui, rest, params) {
    data ??= omLoader(ui.get);
    try {
        return await pageOf(ui, rest, params);
    } catch (e) {
        // The site was updated since the index came: everything was asked again, the page is made with it.
        if (e?.renewed) return wikiOutremonde(ui, rest, params);
        throw e?.mixed ? new Error(failure(e)) : e;
    }
}

async function pageOf(ui, rest, params) {
    const index = await data.index();
    const section = rest[0] === "fiche" || SECTIONS.some(([k]) => k === rest[0]) ? rest[0] : "";
    const q = (params.get("q") ?? "").trim();
    const open = index.regions.filter((g) => g.open);
    // The rooms: one region for its own pages, all of them where a « where » or the search needs their names.
    const wanted = section === "" && !q ? [] : open.map((g) => g.id);
    const rooms = (await Promise.all(wanted.map((id) => data.rooms(id)))).flat();
    const maps = omMaps(index, rooms);
    // The region shown: the one of the room asked, else the address' own, else the first with more than its Seuil.
    const asked = maps.salle.get(params.get("salle") ?? "");
    const region = section === "fiche" ? null : open.find((g) => g.id === (asked?.region ?? rest[1])) ?? (rest[1] ? null : (open.find((g) => g.rooms > 1) ?? open[0] ?? null));
    const ctx = { ui, index, rooms, maps, params, region };
    await spritesFor(ctx, section, rest);
    const regional = section === "salles" || section === "tout" || section === "carte";
    const body =
        regional && !region ? h("p", { class: "hint" }, rest[1] ? (index.regions.some((g) => g.id === rest[1] && !g.open) ? t("Cette région de l'Outremonde n'est pas encore ouverte.") : t("Cette région de l'Outremonde n'existe pas.")) : t("Aucune région de l'Outremonde n'est encore ouverte."))
        : section === "carte" ? await pageMap(ctx)
        : section === "fiche" ? rest.length > 3 ? h("p", { class: "hint" }, t("Cette page du wiki de l'Outremonde n'existe pas.")) : await pageFiche(ctx, rest[1] ?? "", rest[2] ?? "")
        : section === "debloquer" ? (rest.length > 1 ? h("p", { class: "hint" }, t("Cette page du wiki de l'Outremonde n'existe pas.")) : pageUnlocks(ctx))
        : section === "salles" ? pageRooms(ctx)
        : section === "creatures" ? pageCreatures(ctx)
        : section === "gardiens" ? pageGuardians(ctx)
        : section === "objets" ? pageObjects(ctx)
        : section === "boutiques" ? pageShops(ctx)
        : section === "pouvoirs" ? pagePowers(ctx)
        : section === "formes" ? pageForms(ctx)
        : section === "tout" ? pageEverything(ctx)
        : q ? pageSearch(ctx, q)
        : pageOverview(ctx);
    const target = section === "carte" ? "" : params.get("voir") ? `om-${section}-${params.get("voir")}` : asked ? (section === "salles" ? `om-salles-${asked.id}` : `om-salle-${asked.id}`) : "";
    if (target)
        requestAnimationFrame(() => {
            const el = document.getElementById(target);
            el?.classList.add("om-sel");
            el?.scrollIntoView({ block: "start" }); // its title first, under the site's header (scroll-margin-top)
        });
    return [
        h("p", { class: "om-warn" }, t("Cette partie du wiki dévoile tout l'Outremonde : ses salles cachées, le contenu de ses coffres, ses gardiens. Si tu veux le découvrir par toi-même, n'ouvre pas ces pages.")),
        h("nav", { class: "om-nav", "aria-label": t("Pages de l'Outremonde") }, SECTIONS.map(([k, l]) => h("a", { class: k === section ? "tag on" : "tag", href: k ? `#/wiki/outremonde/${k}` : "#/wiki/outremonde", "aria-current": k === section ? "page" : null }, t(l)))),
        regional && params.get("salle") && !asked ? h("p", { class: "om-warn", role: "alert" }, t("La salle demandée, « {0} », n'existe pas dans cette version du monde.", params.get("salle"))) : null,
        body,
        h("p", { class: "hint" }, t("Ces pages décrivent le jeu en version {0} (monde de l'Outremonde : révision {1}). Elles sont refaites à partir des données du jeu à chaque livraison.", index.game_version, num(index.world.revision))),
    ];
}

// ------------------------------------------------------------------ links and words

function link(ctx, type, id, text) {
    const o = type === "gardien" ? ctx.maps.creature.get(id) : ctx.maps[type]?.get(id);
    if (!o) return h("span", {}, text ?? id);
    const real = type === "creature" ? omCreatureType(o) : type;
    return h("a", { href: omHref(real, id) }, text ?? loc(o));
}
const roomLink = (ctx, id) => link(ctx, "salle", id);
const roomLinks = (ctx, entries) => list(entries.map((e) => [roomLink(ctx, e.id ?? e.room ?? e), times(e.n ?? 1)]));
const kindOf = (r) => label(ROOM_KINDS, r.kind);
const typeName = (ctx, type) => loc(ctx.index.types[type]) || type;
const chestKey = (ctx, kind) => ctx.index.chests.find((c) => c.kind === kind)?.key;

/** « Balise », with its own name when the world gives it one. */
const beaconText = (r) => (r.beacon.label === "Balise" ? t("Balise") : [t("Balise"), " ", quote(loc(r.beacon, "label"))]);
/** A text of the game, quoted the way of the page's language. */
const quote = (text) => t("« {0} »", text);

function chestText(ctx, c) {
    const key = chestKey(ctx, c.kind);
    return [label(CHEST_KINDS, c.kind), key ? [" (", link(ctx, "objet", key), ")"] : null, t(" : "), c.loot.length ? list(c.loot.map((l) => [num(l.n), " × ", link(ctx, "objet", l.id)])) : t("vide")];
}

/** Everything a room holds, as [title, content] lines; nothing is written for what it does not hold. */
function roomFacts(ctx, r) {
    const out = [];
    const add = (title, content) => out.push([title, content]);
    if (r.access) add(t("Pour y entrer"), [t("la forme "), link(ctx, "forme", r.access), r.from ? [t(", depuis "), roomLink(ctx, r.from)] : null]);
    if (r.secret_walls.length)
        add(r.kind === "cachee" ? t("Pour y entrer") : t(SECRET_WALL), list(r.secret_walls.map((id) => [r.kind === "cachee" ? t("un mur secret, qu'on traverse depuis ") : t("on le traverse vers "), roomLink(ctx, id)])));
    for (const s of r.secrets) add(t("À sa découverte"), quote(loc(s, "message")));
    if (r.guardian) add(t("Gardien"), [link(ctx, "creature", r.guardian), r.reward ? [t(" — le vaincre donne la forme "), link(ctx, "forme", r.reward)] : null]);
    const others = r.creatures.filter((c) => c.id !== r.guardian);
    if (others.length) add(t("Créatures"), list(others.map((c) => [link(ctx, "creature", c.id), times(c.n)])));
    if (r.chests.length) add(t("Coffres"), h("ul", { class: "om-list" }, r.chests.map((c) => h("li", {}, chestText(ctx, c)))));
    if (r.items.length) add(t("Objets posés"), list(r.items.map((i) => [num(i.n), " × ", link(ctx, "objet", i.id)])));
    if (r.shops.length) add(t("Marchands"), h("ul", { class: "om-list" }, r.shops.map((id) => h("li", {}, link(ctx, "boutique", id), t(" : "), list((ctx.maps.boutique.get(id)?.articles ?? []).map((a) => [link(ctx, "objet", a.id), " (", t("{0} éclats", num(a.price)), ")"]))))));
    if (r.beacon) add(t("Balise"), r.beacon.label === "Balise" ? t("oui") : quote(loc(r.beacon, "label")));
    if (r.tablets.length) add(typeName(ctx, "power_unlock"), list(r.tablets.map((x) => [link(ctx, "pouvoir", x.power), x.message ? [" — ", quote(loc(x, "message"))] : ""])));
    if (r.gates.length) add(typeName(ctx, "power_gate"), list(r.gates.map((g) => [link(ctx, "pouvoir", g.power), times(g.n)])));
    if (r.passages.length) add(t("Passages étroits"), list(r.passages.map((p) => [label(PASSAGE_KINDS, p.kind), times(p.n), " (", link(ctx, "forme", p.form), ")"])));
    if (r.shards) add(typeName(ctx, "shard"), num(r.shards));
    if (r.hearts) add(typeName(ctx, "heart_container"), num(r.hearts));
    if (r.orbs) add(typeName(ctx, "health_orb"), num(r.orbs));
    if (r.arena) add(typeName(ctx, "combat_zone"), t("oui"));
    if (r.base) add(t("Base"), t("Le terrain de ta base est ici."));
    if (r.mechanics.length) add(t("Mécaniques"), list(r.mechanics.map((m) => [loc(m), times(m.n)])));
    if (r.signs.length) add(typeName(ctx, "sign"), h("ul", { class: "om-list" }, r.signs.map((s) => h("li", {}, quote(loc(s, "text"))))));
    return out;
}

const regionPicker = (ctx, section) =>
    h("nav", { class: "om-nav", "aria-label": t("Régions") }, ctx.index.regions.filter((g) => g.open).map((g) => h("a", { class: g.id === ctx.region.id ? "tag on" : "tag", href: `#/wiki/outremonde/${section}/${encodeURIComponent(g.id)}` }, loc(g), " ", h("span", { class: "hint" }, num(g.rooms)))));

const row = (section, id, cells) => Object.assign(cells, { rowId: `om-${section}-${id}` });

// ------------------------------------------------------------------ animated sprites (outremonde-sprites.js)

/** Loads the sprites a page shows; without them (a load that failed) the page keeps its words and still pictures. */
async function spritesFor(ctx, section, rest) {
    const creature = section === "fiche" && rest[1] === "creature" ? ctx.maps.creature.get(rest[2] ?? "") : null;
    const parts = section === "creatures" ? ["creatures"] : section === "gardiens" ? ["gardiens"] : creature ? [omSpritePart(creature)] : [];
    if (!parts.length && !["pouvoirs", "formes", "salles", "fiche"].includes(section)) return;
    try {
        await omSprites(...parts);
    } catch {
        // The page is made without them.
    }
}

/** A sprite before its text, in a box of `slot` px (the texts of a column start at the same place), the text wrapping beside it. */
const withSprite = (sprite, slot, ...text) => (sprite ? h("div", { class: "om-who" }, h("span", { class: "om-slot", style: `width:${slot}px` }, sprite), h("div", { class: "om-who-text" }, text)) : text);

/** The cell of an attack: its clip (the warning, then the blow) over its name. */
function attackCell(ctx, c, a) {
    const key = omSpriteOf("creature/" + c.id)?.atk?.[a.id];
    const sprite = key ? omSprite(key, { max: c.guardian ? 72 : 48 }) : null;
    return [sprite ? h("div", { class: "om-atk" }, sprite) : null, h("b", {}, loc(a)), c.final_attacks.includes(a.id) ? [" ", h("span", { class: "hint" }, t("(sa dernière attaque, à la fin du combat)"))] : null];
}

// The clips of a form of Nova, as the page names them.
const FORM_CLIPS = {
    run: N_("Elle court"), attack: N_("Elle attaque"), roll: N_("Elle roule"), bounce: N_("Elle rebondit"), fly: N_("Elle vole"), dive: N_("Elle pique vers le bas"), swim: N_("Elle nage"),
    hop: N_("Elle bondit"), dig: N_("Elle creuse"), walk: N_("Elle marche"), slide: N_("Elle glisse"), charge: N_("Elle se comprime"), dash: N_("Elle fonce"),
};
// A mount ridden: what its clip shows.
const RIDE_KINDS = { runner: N_("En monture : la course"), climber: N_("En monture : l'escalade des murs"), flyer: N_("En monture : le vol"), swimmer: N_("En monture : la nage"), lava: N_("En monture : la glisse sur la lave") };
// The mechanics of a room the wiki plays (the others are told in words).
const MOVING_MECHANICS = ["geyser", "crusher", "crumble_platform", "bounce_pad", "updraft"];

/** Figures of the moving mechanics among `mechanics` ([{type, name, n}]), or null when none moves. */
function mechanicFigures(mechanics) {
    const figs = mechanics.filter((m) => MOVING_MECHANICS.includes(m.type)).map((m) => omFigure(omSpriteOf("meca/" + m.type), [loc(m), times(m.n)]));
    return figs.some(Boolean) ? h("div", { class: "om-gallery" }, figs) : null;
}

/**
 * wikiTable with columns that keep a readable width (the table scrolls sideways on a narrow screen) and an id on each
 * line made by row(): an address can show one of them.
 */
function table(ctx, cols, rows) {
    const el = ctx.ui.wikiTable(cols.map(([c, n]) => [c, n === 1]), rows);
    el.classList.add("om-table");
    // A column of lists (« w ») keeps room for them; the table scrolls sideways, by the keyboard too.
    cols.forEach(([, n], i) => n === "w" && el.querySelectorAll(`tr > :nth-child(${i + 1})`).forEach((cell) => cell.classList.add("w")));
    el.tabIndex = 0;
    el.setAttribute("role", "region");
    el.setAttribute("aria-label", t("Tableau : il défile de côté"));
    [...el.querySelectorAll("tbody tr")].forEach((tr, i) => rows[i].rowId && (tr.id = rows[i].rowId));
    return el;
}

// ------------------------------------------------------------------ pages

function pageOverview(ctx) {
    const { index, ui } = ctx;
    const open = index.regions.filter((g) => g.open);
    const sum = (k) => open.reduce((s, g) => s + g[k], 0);
    return [
        ui.wikiFigures([
            [index.world.rooms, t("salles")], [sum("hidden"), t("salles cachées")], [sum("chests"), t("coffres")], [sum("beacons"), t("balises")],
            [index.creatures.filter((c) => !c.guardian).length, t("créatures au bestiaire")], [index.creatures.filter((c) => c.guardian).length, t("gardiens au bestiaire")],
            [index.objects.length, t("objets")], [index.shops.length, t("boutiques")], [sum("shards"), t("éclats à ramasser")],
        ]),
        h("p", { class: "hint" }, t("Le champ de recherche du wiki cherche ici dans tout l'Outremonde : salles, créatures, objets, butins des coffres, boutiques, pouvoirs et formes. « Tout afficher » écrit une région entière dans la page : la recherche de ton navigateur (Ctrl+F) y trouve n'importe quel mot.")),
        ui.box(
            t("Régions"),
            table(ctx, 
                [[t("Région")], [t("État")], [t("Salles"), 1], [t("Salles cachées"), 1], [t("Coffres"), 1], [t("Balises"), 1], [t("Créatures placées"), 1], [t("Gardien")]],
                index.regions.map((g) => [
                    h("a", { href: omHref("region", g.id) }, loc(g)),
                    g.open ? t("ouverte") : t("pas encore ouverte : son bestiaire est dans le jeu, ses salles non"),
                    g.open ? num(g.rooms) : "—", g.open ? num(g.hidden) : "—", g.open ? num(g.chests) : "—", g.open ? num(g.beacons) : "—", g.open ? num(g.creatures) : "—",
                    g.guardian ? link(ctx, "creature", g.guardian) : "—",
                ]),
            ),
        ),
    ];
}

const playable = omPlayable;

function pageSearch(ctx, q) {
    const results = omSearch(ctx.index, ctx.rooms, q, t);
    if (!results.length) return h("p", { class: "hint om-wrap" }, t("Rien dans l'Outremonde ne correspond à « {0} ».", q));
    return [
        h("p", { class: "hint om-wrap" }, t("{0} {0|résultat|résultats} pour « {1} » dans tout l'Outremonde.", results.length, q)),
        table(ctx, 
            [[t("Sorte")], [t("Nom")], [t("Salles"), "w"]],
            results.map((r) => [
                label(RESULT_TYPES, r.type),
                r.type === "region" ? h("a", { href: omHref("region", r.id) }, loc(ctx.maps.region.get(r.id))) : [link(ctx, r.type, r.id), r.type === "salle" ? [" ", h("span", { class: "hint" }, kindOf(ctx.maps.salle.get(r.id)))] : null],
                r.type === "region" ? num(r.rooms.length) : r.type === "salle" ? loc(ctx.maps.region.get(r.region)) : r.rooms.length ? roomLinks(ctx, r.rooms) : "—",
            ]),
        ),
    ];
}

/** The moving mechanics of a region's rooms, each counted over the region. */
function movingBox(ctx, rooms) {
    const count = new Map();
    for (const r of rooms) for (const m of r.mechanics) if (MOVING_MECHANICS.includes(m.type)) count.set(m.type, { ...m, n: (count.get(m.type)?.n ?? 0) + m.n });
    const figs = mechanicFigures([...count.values()]);
    return figs ? ctx.ui.box(t("Mécaniques en mouvement"), h("p", { class: "hint" }, t("Ces mécaniques des salles de la région, telles que le jeu les anime.")), figs) : null;
}

function pageRooms(ctx) {
    const rooms = ctx.rooms.filter((r) => r.region === ctx.region.id);
    return [
        regionPicker(ctx, "salles"),
        movingBox(ctx, rooms),
        h("p", { class: "hint" }, t("Les salles n'ont pas de nom dans le jeu : le wiki les nomme d'après leur région et leur place, comptée depuis le Seuil — E ou O et le nombre de salles vers l'est ou l'ouest, puis l'étage en descendant.")),
        table(
            ctx,
            [[t("Salle")], [t("Sorte")], [t("Créatures")], [t("Coffres"), "w"], [t("Objets posés")], [typeName(ctx, "shard"), 1], [t("À voir"), "w"]],
            rooms.map((r) =>
                row("salles", r.id, [
                    roomLink(ctx, r.id),
                    [kindOf(r), r.access ? [" — ", t("forme "), link(ctx, "forme", r.access)] : null],
                    r.creatures.length ? list(r.creatures.map((c) => [link(ctx, "creature", c.id), times(c.n)])) : "—",
                    r.chests.length ? h("ul", { class: "om-list" }, r.chests.map((c) => h("li", {}, chestText(ctx, c)))) : "—",
                    r.items.length ? list(r.items.map((i) => [num(i.n), " × ", link(ctx, "objet", i.id)])) : "—",
                    num(r.shards),
                    orDash(
                        [
                            r.beacon ? beaconText(r) : null,
                            ...r.shops.map((s) => link(ctx, "boutique", s)),
                            ...r.tablets.map((x) => [typeName(ctx, "power_unlock"), t(" : "), link(ctx, "pouvoir", x.power)]),
                            ...r.gates.map((g) => [typeName(ctx, "power_gate"), t(" : "), link(ctx, "pouvoir", g.power), times(g.n)]),
                            ...r.passages.map((p) => [label(PASSAGE_KINDS, p.kind), times(p.n)]),
                            r.secret_walls.length ? [t(SECRET_WALL), times(r.secret_walls.length)] : null,
                            r.hearts ? [typeName(ctx, "heart_container"), times(r.hearts)] : null,
                            r.orbs ? [typeName(ctx, "health_orb"), times(r.orbs)] : null,
                            r.base ? t("Base") : null,
                        ].filter(Boolean),
                    ),
                ]),
            ),
        ),
    ];
}

const calledBy = (ctx, c) => [t("en renfort de "), list(c.summoned_by.map((id) => link(ctx, "creature", id)))];
const whereCreature = (ctx, c) => (c.rooms.length ? [roomLinks(ctx, c.rooms), c.summoned_by.length ? [" — ", calledBy(ctx, c)] : null] : ctx.maps.region.get(c.region)?.open ? (c.summoned_by.length ? calledBy(ctx, c) : t("dans aucune salle pour l'instant")) : [t("région pas encore ouverte"), c.summoned_by.length ? [" — ", calledBy(ctx, c)] : null]);

function pageCreatures(ctx) {
    const { index } = ctx;
    return index.regions
        .map((g) => [g, index.creatures.filter((c) => c.region === g.id && !c.guardian)])
        .filter(([, l]) => l.length)
        .map(([g, l]) =>
            ctx.ui.box(
                [loc(g), g.open ? "" : [" — ", t("région pas encore ouverte")]],
                table(
                    ctx,
                    [[t("Créature")], [t("Famille")], [t("Points de vie"), 1], [t("Dégâts au contact"), 1], [t("Vitesse"), 1], [t("Attaques"), "w"], [t("Placées"), 1], [t("Salles"), "w"]],
                    l.map((c) =>
                        row("creatures", c.id, [
                            withSprite(omSprite(omSpriteOf("creature/" + c.id)?.move, { max: 48 }), 48, h("b", {}, link(ctx, "creature", c.id)), h("div", { class: "hint" }, loc(c, "description"))),
                            loc(c, "family"),
                            num(c.hp), num(c.damage), num(c.speed),
                            c.attacks.length ? list(c.attacks.map((a) => `${loc(a)} (${loc(a, "type")}, ${num(a.damage)})`)) : "—",
                            num(c.placed),
                            [whereCreature(ctx, c), c.spawns ? h("div", { class: "hint" }, t("À sa défaite apparaît : "), link(ctx, "creature", c.spawns.id), times(c.spawns.n)) : null],
                        ]),
                    ),
                ),
            ),
        );
}

function pageGuardians(ctx) {
    const { index, ui } = ctx;
    return index.creatures
        .filter((c) => c.guardian)
        .map((c) => {
            const form = index.forms.find((f) => f.guardian === c.id);
            const g = ctx.maps.region.get(c.region);
            return h(
                "section",
                { class: "box", id: `om-gardiens-${c.id}` },
                h("h3", {}, loc(c), " — ", loc(g), " ", h("a", { class: "om-onmap", href: omHref("creature", c.id) }, t("Lire sa fiche"))),
                h(
                    "div",
                    { class: "in om-stack" },
                    withSprite(omSprite(omSpriteOf("creature/" + c.id)?.move, { max: 96, label: loc(c) }), 96, h("p", { class: "om-p" }, loc(c, "description"))),
                    ui.wikiFigures([[c.hp, t("points de vie")], [c.damage, t("dégâts au contact")], [c.phases.length, t("phases")], [c.attacks.length, t("attaques")]]),
                    h(
                        "p",
                        {},
                        h("b", {}, t("Où : ")), whereCreature(ctx, c),
                        form ? [" · ", h("b", {}, t("Forme donnée : ")), link(ctx, "forme", form.id), playable(form) ? "" : [" (", t("pas encore jouable"), ")"]] : null,
                        c.enrage ? [" · ", t("Entre en rage après {0} s de combat.", num(c.enrage))] : null,
                    ),
                    table(ctx, 
                        [[t("Phase")], [t("À partir de"), 1], [t("Attaques"), "w"], [t("Ce que dit le jeu"), "w"]],
                        c.phases.map((p) => [h("b", {}, loc(p)), t("{0} % des points de vie", num(Math.round(p.threshold * 100))), list(p.attacks.map((a) => loc(a))), loc(p, "text") ? quote(loc(p, "text")) : "—"]),
                    ),
                    table(ctx, 
                        [[t("Attaque")], [t("Sorte")], [t("Dégâts"), 1], [t("Portée"), 1], [t("Préparation (s)"), 1], [t("Recharge (s)"), 1], [t("Appelle")]],
                        c.attacks.map((a) => [attackCell(ctx, c, a), [loc(a, "type"), afflictions(a)], num(a.damage), num(a.range), num(a.telegraph, 2), num(a.cooldown, 1), a.summons ? [link(ctx, "creature", a.summons), times(a.summon_count)] : "—"]),
                    ),
                ),
            );
        });
}

function whereObject(ctx, o) {
    const parts = [
        ...o.shops.map((s) => [link(ctx, "boutique", s.id), " (", t("{0} éclats", num(s.price)), ")"]),
        ...o.chests.map((c) => [label(CHEST_KINDS, c.kind), t(" : "), roomLink(ctx, c.room), times(c.n)]),
        ...o.rooms.map((r) => [t("dans une salle : "), roomLink(ctx, r.room), times(r.n)]),
        ...o.guardians.map((id) => [t("donné par le gardien vaincu : "), roomLink(ctx, id)]),
    ];
    return parts.length ? h("ul", { class: "om-list" }, parts.map((p) => h("li", {}, p))) : t("nulle part dans le monde pour l'instant");
}

function pageObjects(ctx) {
    const { index, ui } = ctx;
    return [
        index.categories
            .map((c) => [c, index.objects.filter((o) => o.category === c.name)])
            .filter(([, l]) => l.length)
            .map(([c, l]) =>
                ui.box(
                    loc(c),
                    table(
                        ctx,
                        [[t("Objet")], [t("Effet")], [t("Prix en boutique"), 1], [t("Par case du sac"), 1], [t("Où le trouver"), "w"]],
                        l.map((o) => row("objets", o.id, [h("b", {}, link(ctx, "objet", o.id)), loc(o, "description"), o.shops.length ? t("{0} éclats", num(o.price)) : "—", o.pile ? num(o.pile) : "—", whereObject(ctx, o)])),
                    ),
                ),
            ),
        index.upcoming_objects.length
            ? ui.box(
                  t("Pas encore en jeu"),
                  h("p", { class: "hint" }, t("Ces objets sont prévus, mais le jeu ne les donne nulle part dans cette version.")),
                  h("p", {}, list(index.upcoming_objects.map((o) => loc(o)))),
              )
            : null,
    ];
}

function pageShops(ctx) {
    return ctx.index.shops.map((s) =>
        h(
            "section",
            { class: "box", id: `om-boutiques-${s.id}` },
            h("h3", {}, loc(s), " ", h("a", { class: "om-onmap", href: omHref("boutique", s.id) }, t("Lire sa fiche"))),
            h(
                "div",
                { class: "in om-stack" },
                h("p", {}, loc(s, "description")),
                h("p", {}, h("b", {}, t("Où : ")), s.rooms.length ? roomLinks(ctx, s.rooms) : t("nulle part dans le monde pour l'instant")),
                table(ctx, [[t("Article")], [t("Effet")], [t("Prix"), 1]], s.articles.map((a) => [link(ctx, "objet", a.id), loc(ctx.maps.objet.get(a.id), "description"), t("{0} éclats", num(a.price))])),
            ),
        ),
    );
}

/** What Nova does with a power, and what it throws: side by side. */
function powerSprites(id, max) {
    const keys = omSpriteOf("pouvoir/" + id) ?? [];
    const sprites = keys.map((k) => omSprite(k, { max, scale: omScale(keys[0], max) })).filter(Boolean);
    return sprites.length ? h("span", { class: "om-sprites" }, sprites) : null;
}

function pagePowers(ctx) {
    return [
        h("p", { class: "hint" }, t("Les pouvoirs que l'Outremonde donne : chacun attend sur une tablette, dans une salle.")),
        table(
            ctx,
            [[t("Pouvoir")], [t("Effet")], [t("Énergie"), 1], [t("Recharge (s)"), 1], [t("Où l'obtenir")], [t("Salles qui le demandent"), "w"]],
            ctx.index.powers.map((p) =>
                row("pouvoirs", p.id, [
                    withSprite(powerSprites(p.id, 32), 68, h("b", {}, link(ctx, "pouvoir", p.id))), loc(p, "description"), num(p.energy), num(p.cooldown, 2),
                    p.tablets.length ? roomLinks(ctx, p.tablets) : p.start ? t("dès l'arrivée") : "—",
                    p.gates.length ? roomLinks(ctx, p.gates) : "—",
                ]),
            ),
        ),
    ];
}

/** 2.244: where an armour belongs, the plan that teaches it and what its forge takes from the bag. */
function armourRecipe(ctx, a) {
    const g = a.region ? ctx.maps.region.get(a.region) : null;
    const where = !a.region ? t("dès le départ") : g ? (g.open ? link(ctx, "region", a.region) : [loc(g), " (", t("région pas encore ouverte"), ")"]) : a.region;
    return [
        where,
        a.plan ? [" — ", t("plan :"), " ", link(ctx, "objet", a.plan)] : "",
        a.materials?.length ? [" — ", list(a.materials.map((m) => [link(ctx, "objet", m.id), times(m.n)]))] : "",
    ];
}

function pageForms(ctx) {
    const { index, ui } = ctx;
    const v = index.vif;
    return [
        ui.box(
            t("Formes de Nova"),
            table(
                ctx,
                [[t("Forme de Nova")], [t("Ce qu'elle permet")], [t("Ses limites")], [t("Qui la donne")], [t("Ce qu'elle ouvre dans le monde"), "w"], [t("État")]],
                index.forms.map((f) =>
                    row("formes", f.id, [
                        withSprite(omSprite(omSpriteOf("forme/" + f.id)?.[0]?.[0], { max: 48 }), 48, h("b", {}, link(ctx, "forme", f.id))), loc(f, "opens"), loc(f, "limit") || "—",
                        f.guardian ? [link(ctx, "creature", f.guardian), f.given_in.length ? [" — ", roomLinks(ctx, f.given_in)] : [" (", t("région pas encore ouverte"), ")"]] : loc(f, "guardian_name") ? [loc(f, "guardian_name"), " (", t("pas encore dans le jeu"), ")"] : "—",
                        f.passages.length || f.rooms.length
                            ? list([...f.passages.map((p) => [label(PASSAGE_KINDS, p.kind), times(p.n)]), ...(f.rooms.length ? [[t("salles : "), roomLinks(ctx, f.rooms)]] : [])])
                            : "—",
                        playable(f) ? t("jouable") : t("pas encore jouable"),
                    ]),
                ),
            ),
        ),
        ui.box(
            t("Armures"),
            h("p", { class: "hint" }, t("Les armures se forgent avec des vifs, gagnés en explorant et en battant des créatures : {0} points pour entrer dans une salle nouvelle, {1} pour une espèce battue la première fois ; le premier vif vient à {2} points. La première armure coûte {3} vifs, une autre {4} ; la deuxième plaque {5} vifs, la troisième {6} ; réparer une plaque, {7}.", num(v.pointsSalle), num(v.pointsEspece), num(v.premierVif), num(v.premiereArmure), num(v.armure), num(v.plaque2), num(v.plaque3), num(v.reparer))),
            h("p", { class: "hint" }, t("Une armure d'une région se forge près d'une balise, une fois son plan trouvé dans un détour de sa région, avec ses matériaux dans le sac.")),
            table(ctx, [[t("Armure")], [t("Effet")], [t("Pour la forger")]], index.armours.map((a) => row("formes", "armure-" + a.id, [h("b", {}, loc(a)), loc(a, "effect"), armourRecipe(ctx, a)]))),
        ),
        ui.box(
            t("Compagnons"),
            h("p", { class: "hint" }, t("Le compagnon qui suit Nova prend un rôle dans l'Outremonde. Chaque friandise stellaire mangée le fait progresser, jusqu'au niveau {0} ({1} friandises en tout).", num(index.role_levels.max), num(index.role_levels.treats?.at(-1) ?? 0))),
            table(
                ctx,
                [[t("Compagnon")], [t("Rôle")], [t("Ce qu'il fait")], [t("État")]],
                index.companions.map((c) => row("formes", "compagnon-" + c.species, [[h("b", {}, c.companion), " ", h("span", { class: "hint" }, loc(c, "kind"))], loc(c), loc(c, "text"), c.in_service ? t("en service") : t("pas encore en service")])),
            ),
        ),
    ];
}

function pageEverything(ctx) {
    const rooms = ctx.rooms.filter((r) => r.region === ctx.region.id);
    return [
        regionPicker(ctx, "tout"),
        h("p", { class: "hint" }, t("Toute la région, salle par salle, écrite dans la page : cherche un mot avec la recherche de ton navigateur (Ctrl+F).")),
        rooms.map((r) => {
            const facts = roomFacts(ctx, r);
            return h(
                "section",
                { class: "box", id: `om-salle-${r.id}` },
                h("h3", {}, loc(r), r.kind === "seuil" ? null : [" — ", kindOf(r)], " ", h("a", { class: "om-onmap", href: mapHref(r) }, t("Voir sur la carte"))),
                h("div", { class: "in" }, facts.length ? h("dl", { class: "om-facts" }, facts.map(([k, v]) => [h("dt", {}, k), h("dd", {}, v)])) : h("p", { class: "hint" }, t("Rien à ramasser ni à combattre ici."))),
            );
        }),
    ];
}

// ------------------------------------------------------------------ the map

const mapHref = omMapHref;
const MARKS = [
    ["", N_("Rien")], ["coffre", N_("Coffres")], ["objet", N_("Objets posés")], ["balise", N_("Balises")], ["boutique", N_("Marchands")], ["tablette", N_("Tablettes de pouvoir")],
    ["mur", N_("Murs de pouvoir")], ["gardien", N_("Gardiens")], ["creature", N_("Créatures")], ["coeur", N_("Cœurs de cristal")], ["passage", N_("Passages étroits")], ["secret", N_("Murs secrets")],
];
const LAYERS = [["creatures", N_("Créatures")], ["tresors", N_("Coffres, objets et cœurs")], ["eclats", N_("Éclats et orbes")], ["decor", N_("Décor et lumières")], ["noms", N_("Noms des salles")]];

/** The short name of a thing of the map: what the pointer says over it, the title of its detail. */
function thingName(ctx, o) {
    const named = (type, id) => loc(ctx.maps[type]?.get(id)) || id;
    return o.t === "enemy" ? named("creature", o.id)
        : o.t === "om_coffre" ? label(CHEST_KINDS, o.kind)
        : o.t === "om_objet" ? named("objet", o.id)
        : o.t === "om_marchand" ? named("boutique", o.id)
        : o.t === "checkpoint" ? (o.text === "Balise" ? t("Balise") : loc(o, "text"))
        : o.t === "power_unlock" || o.t === "power_gate" ? t("{0} : {1}", typeName(ctx, o.t), named("pouvoir", o.id))
        : o.t === "passage" ? label(PASSAGE_KINDS, o.kind)
        : o.t === "faux_mur" ? t(SECRET_WALL)
        : o.t === "om_terrain" ? t("Terrain de ta base")
        : o.t === "player_start" ? t("Ton arrivée dans l'Outremonde")
        : typeName(ctx, o.t);
}

/** What the page says of a thing of the map once chosen, and when it is not there at first. */
function thingDetail(ctx, o) {
    const what = thingText(ctx, o);
    const hidden = o.hidden ? (o.after === "boss" ? t("Il n'apparaît qu'une fois le gardien de la salle vaincu.") : t("Caché à ton arrivée.")) : null;
    return what && hidden ? [what, " ", hidden] : (what ?? hidden);
}
function thingText(ctx, o) {
    const c = o.t === "enemy" ? ctx.maps.creature.get(o.id) : null;
    const object = o.t === "om_objet" ? ctx.maps.objet.get(o.id) : null;
    const shop = o.t === "om_marchand" ? ctx.maps.boutique.get(o.id) : null;
    return o.t === "enemy" ? [link(ctx, "creature", o.id), o.boss ? [" — ", t("gardien de la salle")] : null, c ? [t(" : "), t("{0} points de vie, {1} de dégâts au contact", num(c.hp), num(c.damage)), c.description ? [". ", loc(c, "description")] : null] : null]
        : o.t === "om_coffre" ? chestText(ctx, o)
        : o.t === "om_objet" ? [num(o.n), " × ", link(ctx, "objet", o.id), object?.description ? [t(" : "), loc(object, "description")] : null]
        : o.t === "om_marchand" ? [link(ctx, "boutique", o.id), t(" : "), orDash((shop?.articles ?? []).map((a) => [link(ctx, "objet", a.id), " (", t("{0} éclats", num(a.price)), ")"]))]
        : o.t === "checkpoint" ? t("Une balise : elle garde ton chemin.")
        : o.t === "power_unlock" ? [t("Donne le pouvoir "), link(ctx, "pouvoir", o.id), o.text ? [" — ", quote(loc(o, "text"))] : null]
        : o.t === "power_gate" ? [t("S'ouvre avec le pouvoir "), link(ctx, "pouvoir", o.id), "."]
        : o.t === "sign" ? quote(loc(o, "text"))
        : o.t === "passage" ? [t("Passage étroit : seule la forme "), link(ctx, "forme", o.form), t(" s'y glisse.")]
        : o.t === "faux_mur" ? [t("Mur secret : on le traverse."), o.rooms ? [" ", t("Il sépare "), o.rooms.flatMap((id, i) => [i ? t(" et ") : null, roomLink(ctx, id)]), "."] : null]
        : o.t === "om_terrain" ? t("Le terrain de ta base. Le cadre montre sa plus grande taille : il commence plus petit et s'agrandit.")
        : o.t === "player_start" ? t("Le portail te dépose ici la première fois. Ensuite, tu reviens à ta dernière balise, au lit de ta base si tu y dors, ou à ta balise portable si tu en as posé une.")
        : o.t === "door" ? [o.arena ? [t("La porte de l'arène du gardien."), " "] : null, o.open ? t("Elle est ouverte à ton arrivée.") : t("Elle est fermée à ton arrivée.")]
        : o.t === "shard" ? t("Un éclat pour ta bourse : c'est la monnaie des marchands.")
        : o.t === "health_orb" ? t("Rend {0} {0|cœur|cœurs}. Si tes cœurs sont pleins, elle reste là pour plus tard.", o.n)
        : o.t === "heart_container" ? t("Ajoute {0} {0|cœur|cœurs} à ta vie maximale.", o.n)
        : o.t === "spikes" ? t("S'y piquer coûte {0} {0|cœur|cœurs}.", o.n)
        : o.t === "bounce_pad" ? t("Saute dessus : il te lance dans les airs.")
        : o.t === "moving_platform" ? t("Elle va et vient sur {0} tuiles, le long du trait en pointillés.", Math.round(Math.hypot(o.dx, o.dy) / 16))
        : null;
}

/** A sample of the legend: a picture of the map's own sheet, at most 28 px. */
function sample(art, key, cols = 1) {
    const a = art.ART[key];
    if (!a) return h("span", { class: "om-swatch" });
    const w = a[2] / cols, k = Math.min(1, 28 / Math.max(w, a[3]));
    const c = h("canvas", { width: Math.round(w), height: a[3], class: "om-ico", "aria-hidden": "true" });
    c.style.width = Math.round(w * k) + "px";
    c.style.height = Math.round(a[3] * k) + "px";
    const img = new Image();
    img.onload = () => c.getContext("2d").drawImage(img, a[0], a[1], w, a[3], 0, 0, w, a[3]);
    img.src = art.ATLAS;
    return c;
}

async function pageMap(ctx) {
    const [{ createMap, PLAN_DOTS, DONE, NOVA }, art] = await Promise.all([import("./outremonde-carte.js"), import("./outremonde-art.js")]);
    const panel = h("div", { class: "om-panel", "aria-live": "polite" });
    // A region whose map did not come: said aloud, with a way to ask again — never an endless « Chargement… ».
    const trouble = h("div", { class: "om-trouble", role: "alert" });
    const failedRegions = new Map(); // region id → why
    const sayTrouble = () =>
        fill(
            trouble,
            failedRegions.size
                ? h("p", { class: "om-p" }, t("La carte de cette région n'a pas pu être chargée : {0}.", [...failedRegions.keys()].map((id) => loc(ctx.maps.region.get(id))).join(", ")), " ", [...failedRegions.values()].find((e) => e?.mixed) ? [failure({ mixed: true }), " "] : null,
                      h("button", { type: "button", class: "btn sm", onclick: () => (failedRegions.clear(), sayTrouble(), map.retry()) }, t("Réessayer")))
                : null,
        );
    const map = createMap({
        index: ctx.index,
        art,
        loc,
        label: (o) => thingName(ctx, o),
        load: async (id) => ({ map: await data.map(id), rooms: ctx.rooms.filter((r) => r.region === id) }),
        // The site was updated since the page was made: made again with the new catalogue (the address says where it is).
        onError: (id, e) => (e?.renewed ? map.el.isConnected && dispatchEvent(new HashChangeEvent("hashchange")) : (failedRegions.set(id, e), sayTrouble())),
        onPick: (thing, room, byHand) => {
            // The address follows the room chosen: it can be shared, and « back » leaves the map as it was found.
            if (byHand) history.replaceState(null, "", room ? mapHref(room) : "#/wiki/outremonde/carte");
            describe(thing, room);
        },
    });
    function describe(thing, room, focus = false) {
        const detail = thing && thingDetail(ctx, thing);
        const facts = room ? roomFacts(ctx, room) : [];
        const things = room ? map.thingsOf(room).filter(omListed) : [];
        const names = omNumbered(things.map((o) => thingName(ctx, o)));
        fill(
            panel,
            thing ? h("section", { class: "box" }, h("h3", {}, thingName(ctx, thing)), h("div", { class: "in" }, detail ? h("p", { class: "om-p" }, detail) : h("p", { class: "om-p hint" }, typeName(ctx, thing.t)))) : null,
            room
                ? h(
                      "section",
                      { class: "box" },
                      h("h3", {}, loc(room), room.kind === "seuil" ? null : [" — ", kindOf(room)]),
                      h(
                          "div",
                          { class: "in om-stack" },
                          facts.length ? h("dl", { class: "om-facts" }, facts.map(([k, v]) => [h("dt", {}, k), h("dd", {}, v)])) : h("p", { class: "hint" }, t("Rien à ramasser ni à combattre ici.")),
                          things.length
                              ? [
                                    h("p", { class: "hint" }, t("Montrer sur la carte :")),
                                    h("div", { class: "om-things" }, things.map((o, i) => h("button", { type: "button", class: o === thing ? "btn sm on" : "btn sm", onclick: () => (map.show(o, room), describe(o, room, true), map.el.scrollIntoView({ block: "nearest" })) }, names[i]))),
                                ]
                              : null,
                          h("p", {}, h("a", { href: omHref("salle", room.id) }, t("La fiche de cette salle"))),
                      ),
                  )
                : null,
            !thing && !room ? h("p", { class: "hint" }, t("Clique sur une salle, une créature, un coffre, une balise… pour lire ce que c'est et ce que la salle contient.")) : null,
        );
        // The panel was written again: the keyboard stays on the button it pressed.
        if (focus) panel.querySelectorAll(".om-things button")[things.indexOf(thing)]?.focus();
    }
    describe(null, null);
    const asked = ctx.maps.salle.get(ctx.params.get("salle") ?? "");
    // On a narrow screen the whole world is a thin strip: the map opens on the Seuil, where a visit starts.
    const first = asked ?? (window.innerWidth < 700 ? ctx.rooms.find((r) => r.kind === "seuil") : null);
    if (first) map.open({ id: first.id, region: first.region });
    // A shared « ?salle= » or « Voir sur la carte »: the page arrives ON the map, not above it (a phone shows little else).
    if (asked) requestAnimationFrame(() => map.el.scrollIntoView({ block: "start" }));
    const boxes = {};
    const check = ([key, text]) => h("label", { class: "om-check" }, (boxes[key] = h("input", { type: "checkbox", checked: map.shown(key), onchange: (e) => map.setShown(key, e.target.checked) })), " ", t(text));
    const mark = (key) => {
        // What one asks to highlight is shown again when its box had hidden it.
        const layer = MARK_LAYER[key];
        if (layer && !map.shown(layer)) (map.setShown(layer, true), (boxes[layer].checked = true));
        map.setMark(key);
    };
    // « Ma progression » (2.200): what the game last sent for the signed-in player, read again every 10 s while the page
    // is in view (GET /players/me/outremonde: the player's own, nobody else's).
    const mine = h("p", { class: "hint om-mine", "aria-live": "polite" });
    const mineBox = h("input", { type: "checkbox", checked: ctx.ui.signedIn?.() ?? false, onchange: () => (mineBox.checked ? readMine() : (map.setProgress(null), fill(mine))) });
    let placed = false; // the page is built before it is shown: only a map that was shown and is gone stops the reading
    async function readMine() {
        if (!map.el.isConnected) return placed && clearInterval(mineTimer);
        placed = true;
        if (!mineBox.checked || document.visibilityState !== "visible") return;
        try {
            const p = (await ctx.ui.get("/players/me/outremonde", true)).progress;
            if (!mineBox.checked) return;
            map.setProgress(p);
            fill(
                mine,
                p
                    ? t("{0} {0|salle visitée|salles visitées} sur {1}, {2} {2|réussie|réussies}. Le jeu l'a envoyée le {3}.", p.visited.length, ctx.rooms.length, p.done.length, when(p.updated_at))
                    : t("Rien de reçu du jeu pour l'instant : il envoie ta progression à partir de la version 2.200.0, quand tu joues connecté à ton compte."),
            );
        } catch (e) {
            map.setProgress(null);
            fill(mine, e?.status === 401 ? t("Connecte-toi avec ton compte du jeu pour voir ta progression sur la carte.") : t("Ta progression n'a pas pu être lue : {0}", e?.message ?? ""));
        }
    }
    const mineTimer = setInterval(readMine, 10000);
    if (mineBox.checked) setTimeout(readMine, 0);
    const marks = h("select", { class: "om-select", onchange: (e) => mark(e.target.value) }, MARKS.filter(([k]) => !k || MAP_MARKS[k]).map(([k, text]) => h("option", { value: k }, t(text))));
    const legend = [
        [sample(art, "creature/" + (ctx.index.art.creatures[0] ?? "")), t("Créature (clique pour sa fiche)")],
        ...ctx.index.art.chests.map((k) => [sample(art, "coffre/" + k), label(CHEST_KINDS, k)]),
        [sample(art, "boutique/" + (ctx.index.art.shops[0] ?? "")), t("Marchand")],
        [sample(art, "balise"), t("Balise")],
        [sample(art, "tablette/" + (ctx.index.art.powers[0] ?? "")), typeName(ctx, "power_unlock")],
        [sample(art, "panneau"), typeName(ctx, "sign")],
        ...ctx.index.art.gates.map((p) => [sample(art, "mur/" + p), t("{0} : {1}", typeName(ctx, "power_gate"), loc(ctx.maps.pouvoir.get(p)))]),
        ...ctx.index.powers.filter((p) => p.gates.length && !ctx.index.art.gates.includes(p.id)).map((p) => [h("span", { class: "om-swatch mur" }), t("{0} : {1}", typeName(ctx, "power_gate"), loc(p))]),
        [sample(art, "eclat"), typeName(ctx, "shard")],
        [sample(art, "orbe"), typeName(ctx, "health_orb")],
        [sample(art, "coeur"), typeName(ctx, "heart_container")],
        [sample(art, "pics", 2), typeName(ctx, "spikes")],
        [sample(art, "rebond"), typeName(ctx, "bounce_pad")],
        [sample(art, "plateforme"), typeName(ctx, "moving_platform")],
        [h("span", { class: "om-swatch objet" }), t("Objet posé")],
        // Seen from afar the map is a plan: one dot per thing, in these colours.
        ...[["boss", t("Gardien")], ["om_coffre", t("Coffre")], ["checkpoint", t("Balise")], ["om_marchand", t("Marchand")], ["power_unlock", typeName(ctx, "power_unlock")], ["power_gate", typeName(ctx, "power_gate")],
            ["heart_container", typeName(ctx, "heart_container")], ["om_objet", t("Objet posé")], ["passage", t("Passage étroit")]]
            .filter(([k]) => /^#[0-9a-f]{6}$/i.test(PLAN_DOTS[k] ?? "")).map(([k, name]) => [h("span", { class: "om-dot", style: `background:${PLAN_DOTS[k]}` }), t("Vue de loin, un point : {0}", name)]),
        [h("span", { class: "om-swatch passage" }), t("Passage étroit (cadre en pointillés)")],
        [h("span", { class: "om-swatch secret" }), t("Mur secret, qu'on traverse (cadre en pointillés sur la roche)")],
        [h("span", { class: "om-swatch cachee" }), t("Salle cachée (bord en pointillés)")],
        [h("span", { class: "om-swatch base" }), t("Terrain de ta base")],
        [h("span", { class: "om-swatch", style: "background:rgba(2,5,4,.62)" }), t("Ma progression : salle où tu n'es pas encore entré")],
        [h("span", { class: "om-swatch", style: `border:2px solid ${DONE}` }), t("Ma progression : salle réussie")],
        [h("span", { class: "om-dot", style: `background:${NOVA}` }), t("Ma progression : Nova, là où le jeu l'a vue en dernier")],
    ];
    return [
        h("p", { class: "hint" }, t("Le monde tel qu'il est dans le jeu, chaque chose à sa vraie place. Fais glisser pour te promener, zoome à la molette ou en écartant deux doigts, clique sur ce que tu vois. Au clavier : les flèches pour avancer, + et − pour zoomer, 0 pour tout voir, Entrée pour choisir ce qui est sous la croix.")),
        h("p", { class: "hint" }, t("La recherche de ton navigateur (Ctrl+F) ne lit pas la carte. Pour trouver un mot : "), h("a", { href: `#/wiki/outremonde/tout/${encodeURIComponent(ctx.region.id)}` }, t("Tout afficher")), t(", ou "), h("a", { href: "#/wiki/outremonde" }, t("la recherche du wiki")), "."),
        h(
            "div",
            { class: "om-tools" },
            h(
                "div",
                { class: "om-zoom", role: "group", "aria-label": t("Zoom de la carte") },
                h("button", { type: "button", class: "btn sm", title: t("Zoomer"), "aria-label": t("Zoomer"), onclick: () => map.zoom(1.5) }, "+"),
                h("button", { type: "button", class: "btn sm", title: t("Dézoomer"), "aria-label": t("Dézoomer"), onclick: () => map.zoom(1 / 1.5) }, "−"),
                h("button", { type: "button", class: "btn sm", onclick: () => map.fitAll() }, t("Tout voir")),
            ),
            h("label", { class: "om-check" }, t("Mettre en évidence :"), " ", marks),
            LAYERS.map(check),
            h("label", { class: "om-check" }, mineBox, " ", t("Ma progression")),
        ),
        mine,
        trouble,
        h("div", { class: "om-carte" }, map.el, panel),
        h("details", { class: "om-legend" }, h("summary", {}, t("Légende")), h("p", { class: "hint" }, t("Le sol, le décor et les choses sont les images du jeu. Les cadres en pointillés, les points et les traits sont des symboles de la carte. Les lumières ne sont qu'esquissées ; le ciel, la pénombre, les particules et les animations du jeu ne sont pas montrés.")), h("ul", { class: "om-legend-list" }, legend.map(([pic, text]) => h("li", {}, h("span", { class: "om-leg" }, pic), h("span", {}, text))))),
    ];
}

// ------------------------------------------------------------------ the pages (« fiches »)
// An encyclopedia's page for each thing: its title, a box of facts on the side with its picture, a summary, sections
// with tables, links to everything it names, and at its foot the box of everything of the same sort. The look is
// the site's own.

const FICHE_KINDS = { creature: N_("Créature"), objet: N_("Objet"), boutique: N_("Boutique"), pouvoir: N_("Pouvoir"), forme: N_("Forme de Nova"), region: N_("Région"), salle: N_("Salle") };
const yesNo = (b) => (b ? t("oui") : t("non"));

/** The picture of a page, from the pages' own sheet, enlarged by whole pixels (pixel art stays sharp). */
function fichePicture(art, key, name) {
    const a = art?.ART[key];
    if (!a) return null;
    const k = Math.max(1, Math.min(5, Math.floor(168 / Math.max(a[2], a[3]))));
    const c = h("canvas", { width: a[2], height: a[3], class: "om-ico om-fiche-pic", role: "img", "aria-label": name });
    c.style.width = a[2] * k + "px";
    c.style.height = a[3] * k + "px";
    const img = new Image();
    img.onload = () => c.getContext("2d").drawImage(img, a[0], a[1], a[2], a[3], 0, 0, a[2], a[3]);
    img.src = art.ATLAS;
    return c;
}

/**
 * The model of a page: {name, kind, picture, lead, facts: [[label, value]], sections: [[title, content]]} — only what
 * the catalogue holds; a section with nothing to say is not written.
 */
function ficheOf(ctx, type, id) {
    const { index, maps } = ctx;
    const o = maps[type].get(id);
    const sections = [];
    const add = (title, content) => content && sections.push([title, content]);
    const rows = (cols, lines) => (lines.length ? table(ctx, cols, lines) : null);
    // « Nombre » only when the catalogue counts (a list of room ids says where, not how many).
    const roomRows = (entries) => {
        const counted = entries.some((e) => typeof e === "object" && e.n !== undefined);
        return rows([[t("Salle")], [t("Région")], [t("Sorte")], ...(counted ? [[t("Nombre"), 1]] : [])], entries.map((e) => {
            const r = maps.salle.get(e.id ?? e.room ?? e);
            return [roomLink(ctx, r.id), link(ctx, "region", r.region), kindOf(r), ...(counted ? [num(e.n ?? 1)] : [])];
        }));
    };
    if (type === "creature") {
        const region = maps.region.get(o.region);
        const lair = ctx.rooms.find((r) => r.guardian === o.id);
        const form = index.forms.find((f) => f.guardian === o.id);
        const prizes = index.objects.filter((x) => lair && x.guardians.includes(lair.id));
        add(t("Emplacements"), [
            o.rooms.length ? roomRows(o.rooms) : h("p", { class: "om-p" }, region?.open ? t("Dans aucune salle pour l'instant.") : t("Sa région n'est pas encore ouverte : aucune salle ne l'abrite pour l'instant.")),
            o.summoned_by.length ? h("p", { class: "om-p" }, t("Aussi : "), calledBy(ctx, o), ".") : null,
        ]);
        add(t("Attaques"), rows(
            [[t("Attaque")], [t("Sorte")], [t("Dégâts"), 1], [t("Portée"), 1], [t("Préparation (s)"), 1], [t("Recharge (s)"), 1], [t("Appelle")]],
            o.attacks.map((a) => [attackCell(ctx, o, a), [loc(a, "type"), afflictions(a)], num(a.damage), num(a.range), num(a.telegraph, 2), num(a.cooldown, 1), a.summons ? [link(ctx, "creature", a.summons), times(a.summon_count)] : "—"]),
        ));
        add(t("Phases du combat"), rows(
            [[t("Phase")], [t("À partir de"), 1], [t("Attaques"), "w"], [t("Ce que dit le jeu"), "w"]],
            o.phases.map((p) => [h("b", {}, loc(p)), t("{0} % des points de vie", num(Math.round(p.threshold * 100))), list(p.attacks.map((a) => loc(a))), loc(p, "text") ? quote(loc(p, "text")) : "—"]),
        ));
        // Only what the WORLD gives: without a lair nothing is promised (the form's own page says it is not given yet).
        const given = lair && form?.given_in.includes(lair.id) ? form : null;
        if (lair && (given || prizes.length || lair.hearts))
            add(t("Ce que donne sa défaite"), h("ul", { class: "om-list" },
                given ? h("li", {}, t("la forme "), link(ctx, "forme", given.id), omPlayable(given) ? "" : [" (", t("pas encore jouable"), ")"]) : null,
                lair.hearts ? h("li", {}, typeName(ctx, "heart_container"), times(lair.hearts)) : null,
                prizes.map((x) => h("li", {}, link(ctx, "objet", x.id))),
            ));
        const sp = omSpriteOf("creature/" + o.id);
        if (sp?.ride) add(t("En monture"), h("div", { class: "om-gallery" }, omFigure(sp.ride, label(RIDE_KINDS, sp.rideKind), { max: 96 })));
        if (o.spawns) add(t("À sa défaite"), h("p", { class: "om-p" }, t("Vaincue, elle laisse : "), link(ctx, "creature", o.spawns.id), times(o.spawns.n)));
        return {
            name: loc(o), kind: o.guardian ? t("Gardien") : t("Créature"), picture: "creature/" + o.id, moving: omSpriteOf("creature/" + o.id)?.move, lead: [o.title ? h("i", {}, loc(o, "title"), ". ") : null, loc(o, "description")],
            facts: [
                [t("Région"), link(ctx, "region", o.region)], [t("Famille"), loc(o, "family")], [t("Points de vie"), num(o.hp)], [t("Dégâts au contact"), num(o.damage)], [t("Vitesse"), num(o.speed)],
                [t("Vole"), yesNo(o.flying)], o.size ? [t("Taille"), t("{0} × {1} pixels", num(o.size[0]), num(o.size[1]))] : null, [t("Placées dans le monde"), num(o.placed)],
                o.enrage ? [t("Rage"), t("après {0} s de combat", num(o.enrage))] : null,
            ],
            sections,
        };
    }
    if (type === "objet") {
        const chestOf = index.chests.filter((c) => c.key === o.id);
        add(t("Emplacements"), [
            !o.shops.length && !o.chests.length && !o.rooms.length && !o.guardians.length ? h("p", { class: "om-p" }, t("Nulle part dans le monde pour l'instant.")) : null,
            o.shops.length ? [h("h4", {}, t("En boutique")), rows([[t("Boutique")], [t("Prix"), 1], [t("Salles"), "w"]], o.shops.map((s) => [link(ctx, "boutique", s.id), t("{0} éclats", num(s.price)), orDash((maps.boutique.get(s.id)?.rooms ?? []).map((r) => roomLink(ctx, r)))]))] : null,
            o.chests.length ? [h("h4", {}, t("Dans les coffres")), rows([[t("Salle")], [t("Coffre")], [t("Nombre"), 1]], o.chests.map((c) => [roomLink(ctx, c.room), label(CHEST_KINDS, c.kind), num(c.n)]))] : null,
            o.rooms.length ? [h("h4", {}, t("Posé dans une salle")), roomRows(o.rooms)] : null,
            o.guardians.length ? [h("h4", {}, t("Donné par un gardien vaincu")), roomRows(o.guardians)] : null,
        ]);
        if (o.id === "recep" && maps.objet.has("frecep")) add(t("Voir aussi"), h("p", { class: "om-p" }, link(ctx, "objet", "frecep")));
        if (chestOf.length) add(t("Ouvre"), h("p", { class: "om-p" }, list(chestOf.map((c) => label(CHEST_KINDS, c.kind))), "."));
        return {
            name: loc(o), kind: t("Objet"), picture: "objet/" + o.id, lead: loc(o, "description"),
            facts: [[t("Catégorie"), loc(o, "category")], [t("Prix"), o.shops.length ? t("{0} éclats", num(o.price)) : t("ne se vend pas")], o.pile ? [t("Par case du sac"), num(o.pile)] : null],
            sections,
        };
    }
    if (type === "boutique") {
        add(t("Étal"), rows([[t("Objet")], [t("Catégorie")], [t("Prix"), 1], [t("Ce qu'il fait"), "w"]], o.articles.map((a) => [link(ctx, "objet", a.id), loc(maps.objet.get(a.id), "category"), t("{0} éclats", num(a.price)), loc(maps.objet.get(a.id), "description")])));
        add(t("Emplacements"), o.rooms.length ? roomRows(o.rooms) : h("p", { class: "om-p" }, t("Nulle part dans le monde pour l'instant.")));
        return { name: loc(o), kind: t("Boutique"), picture: "boutique/" + o.id, lead: loc(o, "description"), facts: [[t("Articles"), num(o.articles.length)], [t("Salles"), orDash(o.rooms.map((r) => roomLink(ctx, r)))]], sections };
    }
    if (type === "pouvoir") {
        add(t("Où l'obtenir"), [o.start ? h("p", { class: "om-p" }, t("Nova l'a dès son arrivée dans l'Outremonde.")) : null, o.tablets.length ? roomRows(o.tablets) : o.start ? null : h("p", { class: "om-p" }, t("Aucune tablette du monde ne le donne pour l'instant."))]);
        add(t("Utilité"), o.gates.length ? [h("p", { class: "om-p" }, t("Ces salles ont un obstacle que ce pouvoir ouvre :")), roomRows(o.gates)] : null);
        const acts = omSpriteOf("pouvoir/" + o.id) ?? [];
        add(t("En action"), acts.length ? h("div", { class: "om-gallery" }, acts.map((k, i) => omFigure(k, i ? t("Ce que le pouvoir lance") : t("Le geste de Nova"), { max: 96, scale: omScale(acts[0], 96) }))) : null);
        return { name: loc(o), kind: t("Pouvoir"), picture: "pouvoir/" + o.id, lead: loc(o, "description"), facts: [[t("Énergie"), num(o.energy)], [t("Recharge"), t("{0} s", num(o.cooldown, 2))], [t("Dès l'arrivée"), yesNo(o.start)]], sections };
    }
    if (type === "forme") {
        add(t("Où l'obtenir"), o.id === "nova" ? h("p", { class: "om-p" }, t("C'est Nova elle-même.")) : o.given_in.length ? [o.guardian ? h("p", { class: "om-p" }, t("Vaincs "), link(ctx, "creature", o.guardian), t(" dans son antre :")) : null, roomRows(o.given_in)] : h("p", { class: "om-p" }, t("Cette forme n'est pas encore jouable : aucun gardien du monde ne la donne.")));
        add(t("Salles où elle seule entre"), o.rooms.length ? roomRows(o.rooms) : null);
        const clips = omSpriteOf("forme/" + o.id) ?? [];
        add(t("En action"), clips.length ? h("div", { class: "om-gallery" }, clips.map(([k, c]) => omFigure(k, label(FORM_CLIPS, c), { max: 96 }))) : null);
        add(t("Passages qu'elle seule prend"), o.passages.length ? h("ul", { class: "om-list" }, o.passages.map((p) => h("li", {}, label(PASSAGE_KINDS, p.kind), times(p.n)))) : null);
        return {
            name: loc(o), kind: t("Forme de Nova"), picture: "forme/" + o.id, moving: omSpriteOf("forme/" + o.id)?.[0]?.[0], lead: [loc(o, "opens"), loc(o, "limit") ? [" ", loc(o, "limit")] : null],
            facts: [[t("Jouable"), yesNo(omPlayable(o))], o.guardian ? [t("Gardien"), link(ctx, "creature", o.guardian)] : o.guardian_name ? [t("Gardien"), loc(o, "guardian_name")] : null, [t("Peut sauter"), yesNo(o.jump)], [t("Peut attaquer"), yesNo(o.attack)], [t("Monte un compagnon"), yesNo(o.mount)], [t("Dégâts reçus"), `× ${num(o.hurt, 2)}`]],
            sections,
        };
    }
    if (type === "region") {
        const beasts = index.creatures.filter((c) => c.region === o.id);
        const rooms = ctx.rooms.filter((r) => r.region === o.id);
        add(t("Bestiaire"), rows([[t("Créature")], [t("Sorte")], [t("Points de vie"), 1], [t("Placées"), 1]], beasts.map((c) => [link(ctx, "creature", c.id), c.guardian ? t("Gardien") : loc(c, "family"), num(c.hp), num(c.placed)])));
        add(t("Salles"), o.open ? [
            h("p", { class: "om-p" }, h("a", { href: `#/wiki/outremonde/salles/${encodeURIComponent(o.id)}` }, t("Le tableau de ses salles")), " · ", h("a", { href: `#/wiki/outremonde/tout/${encodeURIComponent(o.id)}` }, t("Toute la région dans une page")), rooms[0] ? [" · ", h("a", { href: mapHref(rooms.find((r) => r.kind === "seuil") ?? rooms[0]) }, t("Voir sur la carte"))] : null),
            h("p", { class: "om-p om-navlinks" }, rooms.map((r) => roomLink(ctx, r.id))),
        ] : h("p", { class: "om-p" }, t("Cette région n'est pas encore ouverte : son bestiaire est dans le jeu, ses salles non.")));
        return {
            name: loc(o), kind: t("Région"), picture: null, color: o.color, lead: o.open ? t("Une région ouverte de l'Outremonde.") : t("Une région de l'Outremonde qui n'est pas encore ouverte."),
            facts: o.open ? [[t("Salles"), num(o.rooms)], [t("Salles cachées"), num(o.hidden)], [t("Coffres"), num(o.chests)], [t("Balises"), num(o.beacons)], [t("Boutiques"), num(o.shops)], [t("Créatures placées"), num(o.creatures)], [typeName(ctx, "shard"), num(o.shards)], [typeName(ctx, "heart_container"), num(o.hearts)], o.guardian ? [t("Gardien"), link(ctx, "creature", o.guardian)] : null] : [[t("État"), t("pas encore ouverte")], o.guardian ? [t("Gardien"), link(ctx, "creature", o.guardian)] : null],
            sections,
        };
    }
    // A room.
    const facts = roomFacts(ctx, o);
    add(t("Ce qu'elle contient"), facts.length ? h("dl", { class: "om-facts" }, facts.map(([k, v]) => [h("dt", {}, k), h("dd", {}, v)])) : h("p", { class: "om-p" }, t("Rien à ramasser ni à combattre ici.")));
    add(t("En mouvement"), mechanicFigures(o.mechanics));
    add(t("La voir"), h("p", { class: "om-p" }, h("a", { href: mapHref(o) }, t("Voir sur la carte")), " · ", h("a", { href: omEverythingHref(o) }, t("Cette salle dans « Tout afficher »"))));
    return {
        name: loc(o), kind: kindOf(o), picture: null, color: maps.region.get(o.region)?.color, lead: o.kind === "seuil" ? t("La première salle de l'Outremonde : celle où le portail te dépose la première fois.") : t("Une salle de cette région : {0}.", loc(maps.region.get(o.region))),
        facts: [[t("Région"), link(ctx, "region", o.region)], [t("Sorte"), kindOf(o)], [t("Taille"), t("{0} × {1} pixels", num(o.rect[2]), num(o.rect[3]))]],
        sections,
    };
}

async function pageFiche(ctx, type, id) {
    if (!FICHE_TYPES.includes(type) || !ctx.maps[type].has(id)) return h("p", { class: "hint" }, t("Cette page du wiki de l'Outremonde n'existe pas."));
    const art = ["region", "salle"].includes(type) ? null : await import("./outremonde-fiches-art.js");
    const f = ficheOf(ctx, type, id);
    const heads = f.sections.map(([title], i) => [title, `om-fiche-s${i}`]);
    const jump = (target) => (e) => {
        // A link inside the page: the address stays the page's own (the site's addresses live in the « # »).
        e.preventDefault();
        document.getElementById(target)?.scrollIntoView({ block: "start" });
        document.getElementById(target)?.focus();
    };
    const nav = omNavbox(type, id, ctx.index, ctx.rooms);
    // A creature or a form plays its clip (its still picture when reduced motion is asked is the clip's first frame).
    const picture = (f.moving && omSprite(f.moving, { max: 168, label: f.name })) || (f.picture ? fichePicture(art, f.picture, f.name) : null);
    return h(
        "article",
        { class: "om-fiche" },
        h("header", { class: "om-fiche-head" }, h("h2", {}, f.name), h("p", { class: "hint" }, t("{0} · wiki de l'Outremonde", f.kind))),
        h(
            "aside",
            { class: "om-infobox box", "aria-label": t("En bref") },
            h("h3", {}, f.name),
            h(
                "div",
                { class: "in om-stack" },
                picture ? h("div", { class: "om-fiche-frame" }, picture) : f.color ? h("div", { class: "om-fiche-frame" }, h("span", { class: "om-fiche-color", style: `background:${/^#[0-9a-f]{6}$/i.test(f.color) ? f.color : "#8fa3c4"}` })) : null,
                h("dl", { class: "om-facts" }, f.facts.filter(Boolean).map(([k, v]) => [h("dt", {}, k), h("dd", {}, v)])),
            ),
        ),
        h(
            "div",
            { class: "om-fiche-body om-stack" },
            h("p", { class: "om-lead" }, f.lead),
            heads.length > 1 ? h("nav", { class: "om-toc box", "aria-label": t("Sommaire") }, h("h3", {}, t("Sommaire")), h("ol", { class: "in" }, heads.map(([title, target]) => h("li", {}, h("a", { href: location.hash, onclick: jump(target) }, title))))) : null,
            f.sections.map(([title, content], i) => h("section", { class: "om-stack", id: heads[i][1], tabindex: "-1" }, h("h3", { class: "om-h" }, title), content)),
        ),
        nav.length
            ? h(
                  "nav",
                  { class: "om-navbox box", "aria-label": t("Pages de la même sorte") },
                  h("h3", {}, label(FICHE_KINDS, type), " — ", t("toutes les pages")),
                  h("dl", { class: "in om-facts" }, nav.map((g) => [h("dt", {}, g.title_en !== undefined ? loc({ name: g.title, name_en: g.title_en }) : t(g.title)), h("dd", { class: "om-navlinks" }, g.items.map((x) => (x.id === id ? h("b", {}, loc(ctx.maps[x.type].get(x.id))) : link(ctx, x.type, x.id))))])),
              )
            : null,
    );
}

// ------------------------------------------------------------------ « Où tout débloquer »

const UNLOCK_GROUPS = [["formes", N_("Formes de Nova")], ["pouvoirs", N_("Pouvoirs")], ["coeurs", N_("Cœurs de cristal")], ["salles", N_("Salles où seule une forme entre")], ["objets", N_("Objets")]];

function pageUnlocks(ctx) {
    const all = omUnlocks(ctx.index, ctx.rooms);
    // The room is not said twice on a line that is the room's own (a heart, a hidden room).
    const way = (w, u) =>
        w.how === "depart" ? t("dès ton arrivée dans l'Outremonde")
        : w.how === "gardien" ? [t("vaincs "), w.creature ? link(ctx, "creature", w.creature) : t("le gardien"), u.id === w.room ? null : [t(" : "), roomLink(ctx, w.room)], times(w.n ?? 1)]
        : w.how === "pose" && u.id === w.room ? [t("posé dans la salle"), times(w.n ?? 1)]
        : w.how === "tablette" ? [typeName(ctx, "power_unlock"), t(" : "), roomLink(ctx, w.room)]
        : w.how === "boutique" ? [link(ctx, "boutique", w.shop), " (", t("{0} éclats", num(w.price)), ")"]
        : w.how === "coffre" ? [label(CHEST_KINDS, w.kind), t(" : "), roomLink(ctx, w.room), times(w.n)]
        : w.how === "pose" ? [t("posé : "), roomLink(ctx, w.room), times(w.n ?? 1)]
        : [t("prends la forme "), link(ctx, "forme", w.form)];
    return [
        h("p", { class: "hint" }, t("Tout ce que tu peux obtenir ou ouvrir dans l'Outremonde, avec chaque endroit où le monde le donne. Ces listes sont calculées à partir du monde du jeu, à chaque livraison.")),
        UNLOCK_GROUPS.map(([key, title]) => {
            const lines = all.filter((u) => u.group === key);
            if (!lines.length) return null;
            return ctx.ui.box(t(title), table(ctx, [[key === "coeurs" || key === "salles" ? t("Salle") : t("Quoi")], [key === "salles" ? t("Comment y entrer") : t("Comment l'obtenir"), "w"]], lines.map((u) => [h("b", {}, link(ctx, u.type, u.id)), u.ways.length ? h("ul", { class: "om-list" }, u.ways.map((w) => h("li", {}, way(w, u)))) : t("nulle part dans le monde pour l'instant")])));
        }),
    ];
}
