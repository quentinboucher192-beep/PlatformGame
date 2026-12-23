// The wiki of L'Outremonde on the community site (docs/online/WIKI_OUTREMONDE.md): the tab « Outremonde » of the wiki.
// Everything shown comes from GET /web/wiki/outremonde (the index) and /web/wiki/outremonde/regions/<id> (the rooms of
// a region), made from the game's data of the version delivered. The search goes through everything; « Tout afficher »
// writes a whole region in the page, so that the browser's own search (Ctrl+F) finds any word of it.

import { h, fill } from "./dom.js";
import { t, N_, num, language } from "./i18n.js";
import { CHEST_KINDS, MAP_MARKS, PASSAGE_KINDS, ROOM_KINDS, omCreatureType, omHref, omMaps, omSearch } from "./outremonde-data.js";

const SECTIONS = [
    ["", N_("Vue d'ensemble")], ["carte", N_("Carte")], ["salles", N_("Salles")], ["creatures", N_("Créatures")], ["gardiens", N_("Gardiens")], ["objets", N_("Objets")],
    ["boutiques", N_("Boutiques")], ["pouvoirs", N_("Pouvoirs")], ["formes", N_("Formes, armures et compagnons")], ["tout", N_("Tout afficher")],
];
const RESULT_TYPES = {
    region: N_("Région"), salle: N_("Salle"), creature: N_("Créature"), gardien: N_("Gardien"), objet: N_("Objet"), boutique: N_("Boutique"),
    pouvoir: N_("Pouvoir"), forme: N_("Forme de Nova"), armure: N_("Armure"), compagnon: N_("Compagnon"),
};

let index = null;
const regionData = new Map(); // region id → its rooms, once loaded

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
    index ??= await ui.get("/web/wiki/outremonde");
    const section = SECTIONS.some(([k]) => k === rest[0]) ? rest[0] : "";
    const q = (params.get("q") ?? "").trim();
    const open = index.regions.filter((g) => g.open);
    // The rooms: one region for its own pages, all of them where a « where » or the search needs their names.
    const wanted = section === "" && !q ? [] : open.map((g) => g.id);
    await Promise.all(wanted.filter((id) => !regionData.has(id)).map(async (id) => regionData.set(id, (await ui.get(`/web/wiki/outremonde/regions/${encodeURIComponent(id)}`)).rooms)));
    const rooms = open.flatMap((g) => regionData.get(g.id) ?? []);
    const maps = omMaps(index, rooms);
    // The region shown: the one of the room asked, else the address' own, else the first with more than its Seuil.
    const asked = maps.salle.get(params.get("salle") ?? "");
    const region = open.find((g) => g.id === (asked?.region ?? rest[1])) ?? (rest[1] ? null : (open.find((g) => g.rooms > 1) ?? open[0] ?? null));
    const ctx = { ui, index, rooms, maps, params, region };
    const regional = section === "salles" || section === "tout" || section === "carte";
    const body =
        regional && !region ? h("p", { class: "hint" }, rest[1] ? t("Cette région de l'Outremonde n'existe pas.") : t("Aucune région de l'Outremonde n'est encore ouverte."))
        : section === "carte" ? await pageMap(ctx)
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
        body,
        h("p", { class: "hint" }, t("Ces pages décrivent le jeu en version {0} (monde de l'Outremonde : révision {1}). Elles sont refaites à partir des données du jeu à chaque livraison.", index.game_version, num(index.world.revision))),
    ];
}

// ------------------------------------------------------------------ links and words

function link(ctx, type, id, text) {
    const o = type === "gardien" ? ctx.maps.creature.get(id) : ctx.maps[type]?.get(id);
    if (!o) return h("span", {}, text ?? id);
    const real = type === "creature" ? omCreatureType(o) : type;
    return h("a", { href: omHref(real, id, o.region) }, text ?? loc(o));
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
    if (r.secret) add(t("À sa découverte"), quote(loc(r.secret, "message")));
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
            [index.creatures.filter((c) => !c.guardian).length, t("créatures")], [index.creatures.filter((c) => c.guardian).length, t("gardiens")],
            [index.objects.length, t("objets")], [index.shops.length, t("boutiques")], [sum("shards"), t("éclats à ramasser")],
        ]),
        h("p", { class: "hint" }, t("Le champ de recherche du wiki cherche ici dans tout l'Outremonde : salles, créatures, objets, butins des coffres, boutiques, pouvoirs et formes. « Tout afficher » écrit une région entière dans la page : la recherche de ton navigateur (Ctrl+F) y trouve n'importe quel mot.")),
        ui.box(
            t("Régions"),
            table(ctx, 
                [[t("Région")], [t("État")], [t("Salles"), 1], [t("Salles cachées"), 1], [t("Coffres"), 1], [t("Balises"), 1], [t("Créatures placées"), 1], [t("Gardien")]],
                index.regions.map((g) => [
                    g.open ? h("a", { href: omHref("region", g.id) }, loc(g)) : loc(g),
                    g.open ? t("ouverte") : t("pas encore ouverte : son bestiaire est dans le jeu, ses salles non"),
                    g.open ? num(g.rooms) : "—", g.open ? num(g.hidden) : "—", g.open ? num(g.chests) : "—", g.open ? num(g.beacons) : "—", g.open ? num(g.creatures) : "—",
                    g.guardian ? link(ctx, "creature", g.guardian) : "—",
                ]),
            ),
        ),
    ];
}

function pageSearch(ctx, q) {
    const results = omSearch(ctx.index, ctx.rooms, q);
    if (!results.length) return h("p", { class: "hint" }, t("Rien dans l'Outremonde ne correspond à « {0} ».", q));
    return [
        h("p", { class: "hint" }, t("{0} {0|résultat|résultats} pour « {1} » dans tout l'Outremonde.", results.length, q)),
        table(ctx, 
            [[t("Sorte")], [t("Nom")], [t("Salles"), "w"]],
            results.map((r) => [
                label(RESULT_TYPES, r.type),
                r.type === "region" ? (ctx.maps.region.get(r.id).open ? h("a", { href: omHref("region", r.id) }, loc(ctx.maps.region.get(r.id))) : loc(ctx.maps.region.get(r.id))) : [link(ctx, r.type, r.id), r.type === "salle" ? [" ", h("span", { class: "hint" }, kindOf(ctx.maps.salle.get(r.id)))] : null],
                r.type === "region" ? num(r.rooms.length) : r.type === "salle" ? loc(ctx.maps.region.get(r.region)) : r.rooms.length ? roomLinks(ctx, r.rooms) : "—",
            ]),
        ),
    ];
}

function pageRooms(ctx) {
    const rooms = ctx.rooms.filter((r) => r.region === ctx.region.id);
    return [
        regionPicker(ctx, "salles"),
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

const calledBy = (ctx, c) => [t("amenée par "), list(c.summoned_by.map((id) => link(ctx, "creature", id)))];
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
                            [h("b", {}, loc(c)), h("div", { class: "hint" }, loc(c, "description"))],
                            loc(c, "family"),
                            num(c.hp), num(c.damage), num(c.speed),
                            c.attacks.length ? list(c.attacks.map((a) => `${loc(a)} (${loc(a, "type")}, ${num(a.damage)})`)) : "—",
                            num(c.placed),
                            [whereCreature(ctx, c), c.spawns ? h("div", { class: "hint" }, t("Vaincue, elle laisse : "), link(ctx, "creature", c.spawns.id), times(c.spawns.n)) : null],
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
                h("h3", {}, loc(c), " — ", loc(g)),
                h(
                    "div",
                    { class: "in om-stack" },
                    h("p", {}, loc(c, "description")),
                    ui.wikiFigures([[c.hp, t("points de vie")], [c.damage, t("dégâts au contact")], [c.phases.length, t("phases")], [c.attacks.length, t("attaques")]]),
                    h(
                        "p",
                        {},
                        h("b", {}, t("Où : ")), whereCreature(ctx, c),
                        form ? [" · ", h("b", {}, t("Forme donnée : ")), link(ctx, "forme", form.id), form.ready ? "" : [" (", t("pas encore jouable"), ")"]] : null,
                        c.enrage ? [" · ", t("Entre en rage après {0} s de combat.", num(c.enrage))] : null,
                    ),
                    table(ctx, 
                        [[t("Phase")], [t("À partir de"), 1], [t("Attaques"), "w"], [t("Ce que dit le jeu"), "w"]],
                        c.phases.map((p) => [h("b", {}, loc(p)), t("{0} % des points de vie", num(Math.round(p.threshold * 100))), list(p.attacks.map((a) => loc(a))), loc(p, "text") ? quote(loc(p, "text")) : "—"]),
                    ),
                    table(ctx, 
                        [[t("Attaque")], [t("Sorte")], [t("Dégâts"), 1], [t("Portée"), 1], [t("Préparation (s)"), 1], [t("Recharge (s)"), 1], [t("Appelle")]],
                        c.attacks.map((a) => [[h("b", {}, loc(a)), c.final_attacks.includes(a.id) ? [" ", h("span", { class: "hint" }, t("(sa dernière attaque, à la fin du combat)"))] : null], loc(a, "type"), num(a.damage), num(a.range), num(a.telegraph, 2), num(a.cooldown, 1), a.summons ? [link(ctx, "creature", a.summons), times(a.summon_count)] : "—"]),
                    ),
                ),
            );
        });
}

function whereObject(ctx, o) {
    const parts = [
        ...o.shops.map((s) => [link(ctx, "boutique", s.id), " (", t("{0} éclats", num(s.price)), ")"]),
        ...o.chests.map((c) => [label(CHEST_KINDS, c.kind), t(" : "), roomLink(ctx, c.room), times(c.n)]),
        ...o.rooms.map((r) => [t("posé : "), roomLink(ctx, r.room), times(r.n)]),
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
                        l.map((o) => row("objets", o.id, [h("b", {}, loc(o)), loc(o, "description"), o.shops.length ? t("{0} éclats", num(o.price)) : "—", o.pile ? num(o.pile) : "—", whereObject(ctx, o)])),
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
            h("h3", {}, loc(s)),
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

function pagePowers(ctx) {
    return [
        h("p", { class: "hint" }, t("Les pouvoirs que l'Outremonde donne : chacun attend sur une tablette, dans une salle.")),
        table(
            ctx,
            [[t("Pouvoir")], [t("Effet")], [t("Énergie"), 1], [t("Recharge (s)"), 1], [t("Où l'obtenir")], [t("Salles qui le demandent"), "w"]],
            ctx.index.powers.map((p) =>
                row("pouvoirs", p.id, [
                    h("b", {}, loc(p)), loc(p, "description"), num(p.energy), num(p.cooldown, 2),
                    p.tablets.length ? roomLinks(ctx, p.tablets) : p.start ? t("dès l'arrivée") : "—",
                    p.gates.length ? roomLinks(ctx, p.gates) : "—",
                ]),
            ),
        ),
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
                        h("b", {}, loc(f)), loc(f, "opens"), loc(f, "limit") || "—",
                        f.guardian ? [link(ctx, "creature", f.guardian), f.given_in.length ? [" — ", roomLinks(ctx, f.given_in)] : [" (", t("région pas encore ouverte"), ")"]] : loc(f, "guardian_name") ? [loc(f, "guardian_name"), " (", t("pas encore dans le jeu"), ")"] : "—",
                        f.passages.length || f.rooms.length
                            ? list([...f.passages.map((p) => [label(PASSAGE_KINDS, p.kind), times(p.n)]), ...(f.rooms.length ? [[t("salles : "), roomLinks(ctx, f.rooms)]] : [])])
                            : "—",
                        f.ready ? t("jouable") : t("pas encore jouable"),
                    ]),
                ),
            ),
        ),
        ui.box(
            t("Armures"),
            h("p", { class: "hint" }, t("Les armures se forgent avec des vifs, gagnés en explorant et en battant des créatures : {0} points pour entrer dans une salle nouvelle, {1} pour une espèce battue la première fois ; le premier vif vient à {2} points. La première armure coûte {3} vifs, une autre {4} ; la deuxième plaque {5} vifs, la troisième {6} ; réparer une plaque, {7}.", num(v.pointsSalle), num(v.pointsEspece), num(v.premierVif), num(v.premiereArmure), num(v.armure), num(v.plaque2), num(v.plaque3), num(v.reparer))),
            table(ctx, [[t("Armure")], [t("Effet")]], index.armours.map((a) => row("formes", "armure-" + a.id, [h("b", {}, loc(a)), loc(a, "effect")]))),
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

const mapHref = (room) => `#/wiki/outremonde/carte?salle=${encodeURIComponent(room.id)}`;
const MARKS = [
    ["", N_("Rien")], ["coffre", N_("Coffres")], ["objet", N_("Objets posés")], ["balise", N_("Balises")], ["boutique", N_("Marchands")], ["tablette", N_("Tablettes de pouvoir")],
    ["mur", N_("Murs de pouvoir")], ["gardien", N_("Gardiens")], ["creature", N_("Créatures")], ["coeur", N_("Cœurs de cristal")], ["passage", N_("Passages étroits")],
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
        : o.t === "om_terrain" ? t("Terrain de ta base")
        : o.t === "player_start" ? t("Ton arrivée dans l'Outremonde")
        : typeName(ctx, o.t);
}

/** What the page says of a thing of the map once chosen. */
function thingDetail(ctx, o) {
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
        : o.t === "om_terrain" ? t("Le terrain de ta base est ici.")
        : o.t === "player_start" ? t("C'est ici que le portail te dépose.")
        : o.t === "door" && o.arena ? t("La porte de l'arène du gardien.")
        : o.hidden ? (o.after === "boss" ? t("Il n'apparaît qu'une fois le gardien de la salle vaincu.") : t("Caché à ton arrivée."))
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
    const [{ createMap }, art] = await Promise.all([import("./outremonde-carte.js"), import("./outremonde-art.js")]);
    const panel = h("div", { class: "om-panel", "aria-live": "polite" });
    const mapData = new Map();
    const map = createMap({
        index: ctx.index,
        art,
        loc,
        label: (o) => thingName(ctx, o),
        load: async (id) => {
            if (!mapData.has(id)) mapData.set(id, await ctx.ui.get(`/web/wiki/outremonde/regions/${encodeURIComponent(id)}/carte`));
            return { map: mapData.get(id), rooms: ctx.rooms.filter((r) => r.region === id) };
        },
        onPick: (thing, room, byHand) => {
            // The address follows the room chosen: it can be shared, and « back » leaves the map as it was found.
            if (byHand) history.replaceState(null, "", room ? mapHref(room) : "#/wiki/outremonde/carte");
            describe(thing, room);
        },
    });
    /** What a room's list offers to show on the map: all but the shards and the orbs (counted above). */
    const listed = (o) => o.t !== "shard" && o.t !== "health_orb";
    function describe(thing, room, focus = false) {
        const detail = thing && thingDetail(ctx, thing);
        const facts = room ? roomFacts(ctx, room) : [];
        const things = room ? map.thingsOf(room).filter(listed) : [];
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
                                    h("div", { class: "om-things" }, things.map((o) => h("button", { type: "button", class: o === thing ? "btn sm on" : "btn sm", onclick: () => (map.show(o, room), describe(o, room, true)) }, thingName(ctx, o)))),
                                ]
                              : null,
                          h("p", {}, h("a", { href: omHref("salle", room.id, room.region) }, t("Cette salle dans « Tout afficher »"))),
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
    const check = ([key, text]) => h("label", { class: "om-check" }, h("input", { type: "checkbox", checked: map.shown(key), onchange: (e) => map.setShown(key, e.target.checked) }), " ", t(text));
    const marks = h("select", { class: "om-select", onchange: (e) => map.setMark(e.target.value) }, MARKS.filter(([k]) => !k || MAP_MARKS[k]).map(([k, text]) => h("option", { value: k }, t(text))));
    const legend = [
        [sample(art, "creature/" + (ctx.index.art.creatures[0] ?? "")), t("Créature (clique pour sa fiche)")],
        ...ctx.index.art.chests.map((k) => [sample(art, "coffre/" + k), label(CHEST_KINDS, k)]),
        [sample(art, "boutique/" + (ctx.index.art.shops[0] ?? "")), t("Marchand")],
        [sample(art, "balise"), t("Balise")],
        [sample(art, "tablette/" + (ctx.index.art.powers[0] ?? "")), typeName(ctx, "power_unlock")],
        [sample(art, "mur"), typeName(ctx, "power_gate")],
        [sample(art, "eclat"), typeName(ctx, "shard")],
        [sample(art, "orbe"), typeName(ctx, "health_orb")],
        [sample(art, "coeur"), typeName(ctx, "heart_container")],
        [sample(art, "pics", 2), typeName(ctx, "spikes")],
        [sample(art, "rebond"), typeName(ctx, "bounce_pad")],
        [sample(art, "plateforme"), typeName(ctx, "moving_platform")],
        [h("span", { class: "om-swatch objet" }), t("Objet posé")],
        [h("span", { class: "om-swatch passage" }), t("Passage étroit (cadre en pointillés)")],
        [h("span", { class: "om-swatch cachee" }), t("Salle cachée (bord en pointillés)")],
        [h("span", { class: "om-swatch base" }), t("Terrain de ta base")],
    ];
    return [
        h("p", { class: "hint" }, t("Le monde tel qu'il est dans le jeu, chaque chose à sa vraie place. Fais glisser pour te promener, zoome à la molette ou en écartant deux doigts, clique sur ce que tu vois. Au clavier : les flèches pour avancer, + et − pour zoomer, 0 pour tout voir, Entrée pour choisir ce qui est sous la croix.")),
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
        ),
        h("div", { class: "om-carte" }, map.el, panel),
        h("details", { class: "om-legend" }, h("summary", {}, t("Légende")), h("ul", { class: "om-legend-list" }, legend.map(([pic, text]) => h("li", {}, h("span", { class: "om-leg" }, pic), h("span", {}, text))))),
    ];
}
