// Site communautaire of COSMIC PLATFORMER (/site/communaute.html), for every player: the online levels (cards, sheet,
// leaderboard, comments, ratings, favourites), « Envoyer au jeu » (the game of the same account downloads the level
// into « Envoyés depuis le site »), the creators, the profiles, the forum, the notifications and the privacy settings.
// The session is the game's account: its password, or the single-use link « Ouvrir mon compte sur le site » made by
// the game (#web=…). The server keeps it in an HttpOnly cookie limited to the site's routes; every change sends the
// x-cosmic-site header (CSRF). Everything shown comes from the API; an empty list says so.

import { h, fill, fold } from "./dom.js";
import { initI18n, switchLanguage, t, tn, N_, num, when, translatePage, language } from "./i18n.js";
import { SPRITES, IMG } from "./communaute-art.js";
import { wikiOutremonde } from "./outremonde.js";

const API = "/api/v1";
const app = document.getElementById("app");
const PLANETS = { sylvanox: "#39f0d8", pyralis: "#ff8a3d", glacior: "#a8e0ff", noyau: "#ffd98a", confins: "#ff7a6a", drakonys: "#ffb04a", aethra: "#c9a2ff" };
const PLANET_NAMES = { sylvanox: "Sylvanox", pyralis: "Pyralis", glacior: "Glacior", noyau: "Noyau stellaire", confins: "Les Confins", drakonys: "Drakonys", aethra: "Aethra" };
const CREATURE = { sylvanox: ["sporeflower", 1.5], pyralis: ["dragonnet_braise", 1.5], glacior: ["dragonnet_givre", 1.5], aethra: ["dragonnet_orage", 1.5], drakonys: ["drake", 0.7], confins: ["dragonnet_abysse", 1.5], noyau: ["dragonnet_ronce", 1.5] };
// The planets' names are the game's (names.en.json gives their English through tn()).
const REACTIONS = [["like", "👍"], ["love", "❤️"], ["funny", "😄"], ["impressive", "🤩"], ["not_useful", "👎"]];
const COMMENT_REPORTS = [["spam", N_("Publicité ou spam")], ["harassment", N_("Harcèlement")], ["inappropriate", N_("Contenu inapproprié")], ["spoiler", N_("Divulgâcheur")], ["other", N_("Autre")]];
const CATEGORIES = {
    annonces: ["📣", N_("Annonces"), N_("Les nouvelles du jeu, par l'équipe.")],
    niveaux: ["🪐", N_("Vos niveaux"), N_("Présentez vos créations, demandez des avis.")],
    speedrun: ["⏱", N_("Speedrun"), N_("Routes, astuces et records.")],
    editeur: ["🛠", N_("Éditeur"), N_("Construire des niveaux : questions et techniques.")],
    entraide: ["🤝", N_("Entraide"), N_("Bloqué quelque part ? On vous aide.")],
    idees: ["💡", N_("Idées"), N_("Vos propositions pour le jeu.")],
    coop: ["👥", N_("Coop et raids"), N_("Trouver des partenaires.")],
    "hors-sujet": ["☕", N_("Hors-sujet"), N_("Tout le reste, dans la bonne humeur.")],
};

let me = null; // {player, game_online, queue_waiting} once connected
let unread = 0;

// ------------------------------------------------------------------ API

class ApiError extends Error {
    constructor(status, code, message) {
        super(message);
        this.status = status;
        this.code = code;
    }
}

async function api(method, path, body, cache = "default") {
    const headers = { accept: "application/json" };
    if (method !== "GET") headers["x-cosmic-site"] = "1";
    if (body !== undefined) headers["content-type"] = "application/json";
    let r;
    try {
        r = await fetch(API + path, { method, headers, body: body === undefined ? undefined : JSON.stringify(body), credentials: "same-origin", cache });
    } catch {
        throw new ApiError(0, "NETWORK", t("Le serveur ne répond pas pour l'instant."));
    }
    const json = await r.json().catch(() => null);
    if (!r.ok || !json?.ok) {
        const code = json?.error?.code ?? `HTTP_${r.status}`;
        if (code === "WEB_SESSION_EXPIRED" && me) {
            me = null;
            renderTop();
        }
        throw new ApiError(r.status, code, json?.error?.message ?? t("Erreur {0}", r.status));
    }
    return { data: json.data, meta: json.meta };
}
/** `fresh`: past the browser's own cache. */
const get = async (path, fresh = false) => (await api("GET", path, undefined, fresh ? "reload" : "default")).data;

// ------------------------------------------------------------------ small pieces

/** An animated sprite of the game (its strip: the class .sp-<key> of communaute-art.css). */
const spr = (key, scale = 2, cls = "") => (SPRITES.has(key) ? h("i", { class: `spr sp-${key} ${cls}`, style: `--s:${scale}`, "aria-hidden": "true" }) : null);

function hue(s) {
    let x = 0;
    for (const c of String(s)) x = (x * 31 + c.charCodeAt(0)) % 360;
    return x;
}

/** The player's picture: their uploaded avatar, else their suit's sprite (profile), else their initial. */
function avatar(p, size = "", suit = null) {
    const name = p?.username ?? "?";
    const box = h("span", { class: `avatar ${size}`, style: `--h:${hue(name)}`, "aria-hidden": "true" });
    if (p?.avatar_url?.startsWith("/api/")) box.append(h("img", { src: p.avatar_url, alt: "", loading: "lazy" }));
    else if (suit && SPRITES.has("suit_" + suit)) box.append(spr("suit_" + suit, size === "lg" ? 3.4 : 2));
    else box.append(name.slice(0, 1).toUpperCase());
    return box;
}

function flag(cc) {
    if (!/^[A-Z]{2}$/.test(cc ?? "")) return null;
    return h("span", { class: "flag", title: cc, "aria-label": cc }, String.fromCodePoint(...[...cc].map((c) => 0x1f1a5 + c.charCodeAt(0))));
}

const userLink = (p) => (p ? h("span", {}, h("a", { href: `#/joueur/${encodeURIComponent(p.id)}` }, p.username), " ", flag(p.country_code)) : h("span", { class: "hint" }, t("Joueur masqué")));

function time(ms) {
    if (typeof ms !== "number" || !Number.isFinite(ms)) return "—";
    const m = Math.floor(ms / 60000), s = Math.floor((ms % 60000) / 1000), c = Math.floor((ms % 1000) / 10);
    return `${m}:${String(s).padStart(2, "0")}.${String(c).padStart(2, "0")}`;
}

const stars = (r) => (r == null ? "☆☆☆☆☆" : "★★★★★".slice(0, Math.round(r)) + "☆☆☆☆☆".slice(0, 5 - Math.round(r)));
const planetName = (p) => tn(PLANET_NAMES[p] ?? p ?? "");
const banner = (p) => IMG["banner_" + p] ?? IMG.banner_noyau;

function toast(msg) {
    const el = h("div", { class: "toast", role: "status" }, spr("orb", 2), msg);
    document.getElementById("toasts").append(el);
    setTimeout(() => el.remove(), 4000);
}

function empty(msg, sprite = "nova_glide") {
    return h("div", { class: "empty" }, spr(sprite, 3), h("p", {}, msg));
}

function failed(e) {
    if (e?.status === 401 && !me) {
        const box = empty(t("Connectez-vous avec votre compte du jeu pour voir cette page."));
        box.append(btn(t("Se connecter"), () => openLogin(), "pri"));
        return box;
    }
    return empty(e?.message ?? t("Le serveur ne répond pas pour l'instant."), "orb");
}

function box(title, ...content) {
    return h("section", { class: "box" }, h("h3", {}, title), h("div", { class: "in" }, ...content));
}

/** Runs `fn` when connected, else opens the login window. */
function needLogin(fn) {
    return (...a) => (me ? fn(...a) : openLogin(t("Connectez-vous avec votre compte du jeu pour continuer.")));
}

function btn(label, onclick, cls = "") {
    return h("button", { class: `btn ${cls}`, type: "button", onclick }, label);
}

// ------------------------------------------------------------------ modal

const modalBg = document.getElementById("modalBg");
const modal = document.getElementById("modal");
let lastFocus = null;

function openModal(title, content, footer = []) {
    lastFocus = document.activeElement;
    fill(modal, h("header", {}, h("h2", { id: "modalTitle" }, title), btn("✕", closeModal, "ghost sm")), h("div", { class: "mc" }, content), footer.length ? h("footer", {}, footer) : null);
    modal.setAttribute("aria-labelledby", "modalTitle");
    modalBg.classList.add("open");
    modal.querySelector("input,textarea,select,button.pri")?.focus();
}

function closeModal() {
    modalBg.classList.remove("open");
    fill(modal);
    lastFocus?.focus?.();
}

modalBg.addEventListener("click", (e) => e.target === modalBg && closeModal());
document.addEventListener("keydown", (e) => e.key === "Escape" && modalBg.classList.contains("open") && closeModal());

function field(label, input, hint) {
    const id = "f" + Math.random().toString(36).slice(2);
    input.id = id;
    return h("div", { class: "field" }, h("label", { for: id }, label), input, hint ? h("span", { class: "hint" }, hint) : null);
}

function openLogin(why = "") {
    const user = h("input", { type: "text", autocomplete: "username", maxlength: 32, required: true });
    const pass = h("input", { type: "password", autocomplete: "current-password", maxlength: 200, required: true });
    const err = h("p", { class: "err", role: "alert" });
    const send = async (e) => {
        e?.preventDefault();
        err.textContent = "";
        try {
            me = (await api("POST", "/web/login", { username: user.value.trim(), password: pass.value })).data;
            closeModal();
            renderTop();
            toast(t("Bienvenue, {0} !", me.player.username));
            route();
        } catch (x) {
            err.textContent = x.message;
        }
    };
    openModal(
        t("Se connecter"),
        h(
            "form",
            { onsubmit: send, class: "mc", style: "padding:0" },
            why ? h("p", { class: "hint" }, why) : null,
            field(t("Pseudo du jeu"), user),
            field(t("Mot de passe du jeu"), pass),
            err,
            h("button", { class: "btn pri", type: "submit" }, t("Se connecter")),
            h("p", { class: "hint" }, t("Sans mot de passe ? Dans le jeu, ouvrez « Niveaux en ligne » puis « Ouvrir mon compte sur le site » : le site s'ouvre déjà connecté, avec un lien valable 5 minutes et une seule fois.")),
            h("p", { class: "hint" }, t("Le site ne connaît que votre compte du jeu ; il n'enregistre aucune adresse ni position précise.")),
        ),
    );
}

// ------------------------------------------------------------------ top bar

function renderTop() {
    const end = document.getElementById("topEnd");
    const other = language() === "fr" ? "en" : "fr";
    const lang = h("button", { class: "btn ghost sm", type: "button", lang: other, onclick: switchLanguage }, other.toUpperCase());
    if (!me) {
        fill(end, lang, btn(t("Se connecter"), () => openLogin(), "pri"));
        return;
    }
    const menu = h(
        "div",
        { class: "menu", role: "menu" },
        h("a", { href: "#/moi", role: "menuitem" }, "🎮 ", t("Mon espace")),
        h("a", { href: `#/joueur/${encodeURIComponent(me.player.id)}`, role: "menuitem" }, "👤 ", t("Mon profil")),
        h("a", { href: "#/moi/confidentialite", role: "menuitem" }, "🔒 ", t("Confidentialité")),
        // 2.180, one site: the administration, for an administrator's account only (the server checks it again).
        me.player.role === "admin" ? h("a", { href: "admin", role: "menuitem" }, "⚙ ", t("Administration")) : null,
        h("button", { type: "button", role: "menuitem", onclick: logout }, "⎋ ", t("site|Déconnexion")),
    );
    const acct = h(
        "button",
        { class: "acct", type: "button", "aria-haspopup": "menu", "aria-expanded": "false", style: "background:none;border:0" },
        avatar(me.player, "md"),
        h("b", {}, me.player.username),
    );
    acct.addEventListener("click", (e) => {
        e.stopPropagation();
        const open = menu.classList.toggle("open");
        acct.setAttribute("aria-expanded", String(open));
    });
    document.addEventListener("click", () => menu.classList.remove("open"));
    fill(
        end,
        h(
            "span",
            { class: "sync" + (me.game_online ? "" : " off"), title: t("Le jeu reçoit les niveaux envoyés quand il est ouvert et connecté.") },
            h("span", { class: "dot" }),
            me.game_online ? t("Jeu connecté") : t("Jeu hors ligne"),
        ),
        h("a", { class: "btn ghost sm", href: "#/moi", id: "queueBtn" }, spr("portal", 0.35), t("À jouer"), me.queue_waiting ? h("span", { class: "badge" }, String(me.queue_waiting)) : null),
        h("a", { class: "btn ghost sm", href: "#/moi/notifications", "aria-label": t("Notifications") }, "🔔", unread ? h("span", { class: "badge" }, String(unread)) : null),
        me.player.role === "admin" ? h("a", { class: "btn ghost sm", href: "admin" }, "⚙ ", t("Administration")) : null,
        lang,
        h("div", { style: "position:relative" }, acct, menu),
    );
}

async function logout() {
    try {
        await api("POST", "/web/logout", {});
    } catch {
        // The cookie is cleared by the server; a failure leaves it to expire.
    }
    me = null;
    renderTop();
    location.hash = "#/";
}

async function refreshMe() {
    try {
        const r = await get("/web/me");
        me = r.player ? r : null;
    } catch {
        me = null;
    }
    if (me) {
        try {
            unread = (await get("/notifications/unread")).unread ?? 0;
        } catch {
            unread = 0;
        }
    }
    renderTop();
}

// ------------------------------------------------------------------ level cards

function levelCard(l) {
    const crit = CREATURE[l.planet];
    return h(
        "a",
        { class: "lcard", href: `#/niveau/${encodeURIComponent(l.id)}`, style: `--c:${PLANETS[l.planet] ?? "#39f0d8"}` },
        h(
            "div",
            { class: "thumb", style: `background-image:url(${l.thumbnail_url}),url(${banner(l.planet)})` },
            h("span", { class: "rt" }, l.extreme ? h("span", { class: "pill ext" }, t("EXTRÊME")) : null, l.verified ? h("span", { class: "pill ver" }, t("Vérifié")) : null),
            crit ? h("span", { class: "crit" }, spr(crit[0], crit[1])) : null,
            h("span", { class: "dash" }, spr("nova_run", 1.2)),
            h("span", { class: "ov" }, h("span", { class: "pill" }, planetName(l.planet)), l.best ? h("span", { class: "pill time" }, "⏱ ", time(l.best.time_ms)) : null),
        ),
        h(
            "div",
            { class: "body" },
            h("span", { class: "t", title: l.title }, l.title),
            h("span", { class: "a" }, t("par {0}", l.author?.username ?? "—"), " ", flag(l.author?.country_code)),
            h(
                "span",
                { class: "stats" },
                h("span", { class: "stars", "aria-label": l.rating?.average == null ? t("Pas encore noté") : t("{0} sur 5", num(l.rating.average, 1)) }, stars(l.rating?.average)),
                h("span", {}, "⬇ ", num(l.downloads ?? 0)),
                h("span", {}, "🏁 ", num(l.completions ?? 0)),
                h("span", {}, "💬 ", num(l.comments ?? 0)),
            ),
        ),
    );
}

function levelRow(l) {
    return h(
        "a",
        { class: "frow", href: `#/niveau/${encodeURIComponent(l.id)}` },
        h("span", { class: "mini", style: `background-image:url(${l.thumbnail_url}),url(${banner(l.planet)})` }),
        h("span", { class: "ellip" }, h("b", {}, l.title), h("br"), h("span", { class: "hint" }, t("par {0}", l.author?.username ?? "—"), " · ", planetName(l.planet))),
        h("span", { class: "num" }, h("b", {}, l.rating?.average == null ? "—" : num(l.rating.average, 1)), t("note")),
        h("span", { class: "num" }, h("b", {}, num(l.downloads ?? 0)), t("téléchargements")),
        h("span", { class: "num" }, h("b", {}, l.best ? time(l.best.time_ms) : "—"), t("record")),
    );
}

// ------------------------------------------------------------------ home

async function pageHome() {
    const stage = h(
        "div",
        { class: "stage", "aria-hidden": "true" },
        h("span", { class: "flag" }, spr("checkpoint", 1)),
        h("span", { class: "pickup", style: "left:22%" }, spr("shard", 2)),
        h("span", { class: "pickup", style: "left:55%;animation-delay:.4s" }, spr("shard", 2)),
        h("span", { class: "pickup", style: "left:71%;animation-delay:.8s" }, spr("relic", 1.2)),
        h("span", { class: "portal" }, spr("portal", 1.1)),
        h("span", { class: "chaser" }, spr("dragonnet_braise", 1.6, "flip")),
        h("span", { class: "runner" }, h("span", { class: "hop" }, spr("nova_run", 2))),
    );
    const statsEl = h("div", { class: "hstats" });
    const hero = h(
        "section",
        { class: "wide-hero", style: "padding-bottom:100px" },
        h("h1", {}, t("La communauté de COSMIC PLATFORMER")),
        h("p", {}, t("Les niveaux des joueurs, leurs records vérifiés, le forum. Envoyez un niveau au jeu d'un clic : il vous attend dans « Envoyés depuis le site »."), " "),
        h("div", { class: "actions", style: "margin:14px 0 0" }, h("a", { class: "btn pri", href: "#/niveaux" }, t("Parcourir les niveaux")), h("a", { class: "btn", href: "#/forum" }, t("Forum")), me ? null : btn(t("Se connecter"), () => openLogin())),
        statsEl,
        stage,
    );
    const popular = h("div", { class: "grid" }, h("p", { class: "hint" }, t("Chargement…")));
    const recent = h("div", { class: "grid" }, h("p", { class: "hint" }, t("Chargement…")));
    const feed = h("div", { class: "feed" }, h("p", { class: "hint", style: "padding:10px 14px" }, t("Chargement…")));
    const topics = h("div", { class: "feed" });
    render(
        "right",
        h("div", { class: "main" }, hero, h("h2", {}, t("Les plus populaires")), popular, h("h2", {}, t("Nouveautés")), recent),
        h("aside", { class: "aside" }, h("section", { class: "box" }, h("h3", {}, t("En direct")), feed), h("section", { class: "box" }, h("h3", {}, t("Sur le forum")), topics)),
    );
    const fillGrid = async (el, sort) => {
        try {
            const levels = (await get(`/community/levels?sort=${sort}&limit=8`)).levels;
            fill(el, levels.length ? levels.map(levelCard) : empty(t("Aucun niveau publié pour l'instant.")));
        } catch (e) {
            fill(el, failed(e));
        }
    };
    fillGrid(popular, "popular");
    fillGrid(recent, "recent");
    get("/web/stats")
        .then((s) =>
            fill(
                statsEl,
                [
                    [s.levels, t("niveaux publiés")],
                    [s.players, t("joueurs")],
                    [s.verified_times, t("temps vérifiés")],
                    [s.comments, t("messages")],
                    [s.playing_now, t("en jeu en ce moment")],
                ].map(([n, l]) => h("div", {}, h("b", {}, num(n)), h("span", {}, l))),
            ),
        )
        .catch(() => fill(statsEl));
    get("/web/activity")
        .then(({ events }) =>
            fill(
                feed,
                events.length
                    ? events.map((e) =>
                          h(
                              "div",
                              { class: "it" },
                              h("span", { "aria-hidden": "true" }, e.kind === "publish" ? "🪐" : e.kind === "comment" ? "💬" : "🗨"),
                              h(
                                  "span",
                                  {},
                                  e.kind === "publish" ? t("{0} a publié la version {1} de", e.username, e.version) : e.kind === "comment" ? t("{0} a commenté", e.username) : t("{0} a ouvert le sujet", e.username),
                                  " ",
                                  h("a", { href: e.level_id ? `#/niveau/${encodeURIComponent(e.level_id)}` : `#/sujet/${encodeURIComponent(e.topic_id)}` }, e.title),
                                  h("br"),
                                  h("span", { class: "w" }, when(e.at)),
                              ),
                          ),
                      )
                    : h("p", { class: "hint", style: "padding:10px 14px" }, t("Rien de nouveau pour l'instant.")),
            ),
        )
        .catch((e) => fill(feed, failed(e)));
    get("/forum")
        .then(({ categories }) => {
            const last = categories.filter((c) => c.last).map((c) => c.last);
            fill(topics, last.length ? last.map((tp) => h("div", { class: "it" }, h("span", { "aria-hidden": "true" }, CATEGORIES[tp.category]?.[0] ?? "🗨"), h("span", { class: "ellip" }, h("a", { href: `#/sujet/${tp.id}` }, tp.title), h("br"), h("span", { class: "w" }, tp.author?.username ?? "", " · ", when(tp.last_post_at))))) : h("p", { class: "hint", style: "padding:10px 14px" }, t("Aucun sujet pour l'instant.")));
        })
        .catch((e) => fill(topics, failed(e)));
}

// ------------------------------------------------------------------ levels

async function pageLevels(params) {
    const sort = params.get("sort") ?? "popular";
    const q = params.get("q") ?? "";
    const planet = params.get("planet") ?? "";
    const extreme = params.get("extreme") === "1";
    const view = params.get("view") === "list" ? "list" : "grid";
    const go = (changes) => {
        const p = new URLSearchParams(params);
        for (const [k, v] of Object.entries(changes)) v ? p.set(k, v) : p.delete(k);
        location.hash = "#/niveaux?" + p.toString();
    };
    const sorts = [["popular", t("Populaires")], ["recent", t("Récents")], ["top", t("Mieux notés")], ["hardest", t("Les plus durs")]];
    if (me) sorts.push(["friends", t("De mes amis")], ["mine", t("Mes niveaux")]);
    const sortSel = h("select", { onchange: (e) => go({ sort: e.target.value }) }, sorts.map(([v, l]) => h("option", { value: v, selected: v === sort }, l)));
    const planetSel = h("select", { onchange: (e) => go({ planet: e.target.value }) }, h("option", { value: "" }, t("Toutes")), Object.keys(PLANETS).map((p) => h("option", { value: p, selected: p === planet }, planetName(p))));
    const qIn = h("input", { type: "search", value: q, maxlength: 60 });
    qIn.addEventListener("change", () => go({ q: qIn.value.trim() }));
    const ext = h("input", { type: "checkbox", checked: extreme, onchange: (e) => go({ extreme: e.target.checked ? "1" : "" }) });
    const side = h(
        "aside",
        { class: "side" },
        box(
            t("Filtres"),
            field(t("Rechercher"), qIn),
            field(t("Trier par"), sortSel),
            field(t("Planète"), planetSel),
            h("label", { class: "tag" + (extreme ? " ext" : "") }, ext, " ", t("EXTRÊME seulement")),
        ),
        box(t("Envoyer au jeu"), h("p", { class: "hint" }, t("Sur la page d'un niveau, « Envoyer au jeu » le met dans votre file « À jouer » : le jeu connecté au même compte le télécharge et l'installe tout seul.")), spr("portal", 1)),
    );
    const list = h("div", { class: view }, h("p", { class: "hint" }, t("Chargement…")));
    const count = h("span", { class: "hint" });
    const more = h("div", { class: "more" });
    render(
        "two",
        side,
        h(
            "div",
            { class: "main" },
            h("div", { class: "crumbs" }, h("a", { href: "#/" }, t("Accueil")), " › ", t("Niveaux")),
            h(
                "div",
                { class: "toolbar" },
                h("h1", {}, t("Niveaux de la communauté")),
                h("span", { class: "seg", role: "group", "aria-label": t("Affichage") }, btn(t("Grille"), () => go({ view: "" }), view === "grid" ? "on" : ""), btn(t("Liste"), () => go({ view: "list" }), view === "list" ? "on" : "")),
            ),
            count,
            list,
            more,
        ),
    );
    let first = true;
    const load = async (offset) => {
        const p = new URLSearchParams({ sort, limit: "24", offset: String(offset) });
        if (q) p.set("q", q);
        if (planet) p.set("planet", planet);
        if (extreme) p.set("extreme", "1");
        try {
            const { data, meta } = await api("GET", "/community/levels?" + p);
            if (first) fill(list, view === "list" && data.levels.length ? h("div", { class: "frow head" }, h("span", {}), h("span", {}, t("Niveau")), h("span", {}, t("Note")), h("span", {}, t("Téléchargements")), h("span", {}, t("Record"))) : null);
            first = false;
            if (!data.levels.length && offset === 0) fill(list, empty(t("Aucun niveau ne correspond à ces filtres.")));
            list.append(...data.levels.map(view === "list" ? levelRow : levelCard));
            count.textContent = t("{0} {0|niveau|niveaux}", meta?.total ?? data.levels.length);
            fill(more, meta?.next_offset != null ? btn(t("Voir plus"), () => load(meta.next_offset)) : null);
        } catch (e) {
            fill(list, failed(e));
        }
    };
    load(0);
}

async function sendToGame(level, from) {
    try {
        await api("POST", "/web/queue", { level_id: level.id });
        me.queue_waiting = (await get("/web/me")).queue_waiting ?? me.queue_waiting; // sent again: still one in the queue
        flyTo(from);
        renderTop();
        toast(me.game_online ? t("« {0} » part vers le jeu : il apparaîtra dans « Envoyés depuis le site ».", level.title) : t("« {0} » attend dans votre file : le jeu le téléchargera à sa prochaine connexion.", level.title));
    } catch (e) {
        toast(e.message);
    }
}

/** A shard flies from the button to the « À jouer » badge. */
function flyTo(from) {
    const target = document.getElementById("queueBtn");
    if (!from || !target || matchMedia("(prefers-reduced-motion: reduce)").matches) return;
    const a = from.getBoundingClientRect(), b = target.getBoundingClientRect();
    const f = h("span", { class: "flyer", style: `left:${a.left + a.width / 2}px;top:${a.top}px` }, spr("shard", 2.5));
    document.body.append(f);
    requestAnimationFrame(() => requestAnimationFrame(() => Object.assign(f.style, { left: `${b.left + 12}px`, top: `${b.top + 8}px`, opacity: "0" })));
    setTimeout(() => f.remove(), 1200);
}

// ------------------------------------------------------------------ one level

async function pageLevel(id, tab) {
    let data;
    try {
        data = await get(`/community/levels/${encodeURIComponent(id)}`);
    } catch (e) {
        render("one", h("div", { class: "main" }, failed(e)));
        return;
    }
    const l = data.level;
    const mine = me && l.author?.id === me.player.id;
    const color = PLANETS[l.planet] ?? "#39f0d8";
    const favBtn = btn(l.my_favorite ? "★ " + t("En favori") : "☆ " + t("Favori"), needLogin(async () => {
        try {
            await api(l.my_favorite ? "DELETE" : "POST", `/community/levels/${encodeURIComponent(l.id)}/favorite`, l.my_favorite ? undefined : {});
            l.my_favorite = !l.my_favorite;
            favBtn.textContent = l.my_favorite ? "★ " + t("En favori") : "☆ " + t("Favori");
            favBtn.classList.toggle("on", l.my_favorite);
        } catch (e) {
            toast(e.message);
        }
    }), l.my_favorite ? "on" : "");
    const sendBtn = h("button", { class: "btn pri", type: "button" }, spr("shard", 1.5), t("Envoyer au jeu"));
    sendBtn.addEventListener("click", needLogin(() => sendToGame(l, sendBtn)));
    const crit = CREATURE[l.planet];
    const hero = h(
        "section",
        { class: "hero", style: `background-image:url(${l.thumbnail_url}),url(${banner(l.planet)});--c:${color}` },
        h(
            "div",
            { class: "hc" },
            crit ? spr(crit[0], crit[1] * 1.6) : null,
            h(
                "div",
                { style: "min-width:0" },
                h("span", { class: "rt", style: "display:flex;gap:4px" }, h("span", { class: "pill", style: `border-color:${color}` }, planetName(l.planet)), l.extreme ? h("span", { class: "pill ext" }, t("EXTRÊME")) : null, l.verified ? h("span", { class: "pill ver" }, t("Vérifié")) : null, h("span", { class: "pill" }, t("version {0}", l.version))),
                h("h1", {}, l.title),
                h("span", { class: "by" }, t("par"), " ", userLink(l.author), " · ", t("mis à jour le {0}", when(l.updated_at))),
            ),
            h(
                "div",
                { class: "actions" },
                sendBtn,
                h("a", { class: "btn", href: `${API}/community/levels/${encodeURIComponent(l.id)}/package`, download: `${l.id}-v${l.version}.cplanet` }, "⬇ ", t("Télécharger (.cplanet)")),
                favBtn,
                mine ? btn("✎ " + t("Modifier la fiche"), () => openSheet(l)) : null,
                !mine ? h("button", { class: "btn ghost", type: "button", "aria-label": t("Signaler ce niveau"), title: t("Signaler ce niveau"), onclick: needLogin(() => openReport(t("Signaler ce niveau"), `/community/levels/${encodeURIComponent(l.id)}/report`, null)) }, "⚑") : null,
            ),
        ),
    );
    const kpis = h(
        "div",
        { class: "kpis" },
        [
            [l.difficulty == null ? "—" : num(l.difficulty, 1) + " / 5", t("difficulté")],
            [l.rating?.average == null ? "—" : num(l.rating.average, 1), t("{0} {0|vote|votes}", l.rating?.count ?? 0)],
            [num(l.downloads ?? 0), t("téléchargements")],
            [num(l.completions ?? 0), t("arrivées")],
            [num(l.favorites ?? 0), t("favoris")],
            [l.best ? time(l.best.time_ms) : "—", l.best?.player ? t("record de {0}", l.best.player) : t("record")],
        ].map(([v, s]) => h("div", { class: "kpi" }, h("b", {}, v), h("span", {}, s))),
    );
    const rate = h("div", { class: "rate", role: "group", "aria-label": t("Votre note") });
    const drawRate = () =>
        fill(
            rate,
            [1, 2, 3, 4, 5].map((n) =>
                h(
                    "button",
                    {
                        type: "button",
                        class: (l.my_rating ?? 0) >= n ? "on" : "",
                        "aria-label": t("{0} {0|étoile|étoiles}", n),
                        "aria-pressed": String(l.my_rating === n),
                        onclick: needLogin(async () => {
                            try {
                                const r = (await api("POST", `/community/levels/${encodeURIComponent(l.id)}/rate`, { stars: n })).data;
                                l.my_rating = n;
                                l.rating = r.rating;
                                drawRate();
                                toast(t("Merci pour votre note !"));
                            } catch (e) {
                                toast(e.message);
                            }
                        }),
                    },
                    "★",
                ),
            ),
        );
    drawRate();
    const tabs = [["classement", t("Classement")], ["commentaires", t("Commentaires ({0})", l.comments ?? 0)], ["versions", t("Versions ({0})", data.versions.length)]];
    const current = tabs.some(([k]) => k === tab) ? tab : "classement";
    const tabBar = h("div", { class: "tabs", role: "tablist" }, tabs.map(([k, label]) => h("button", { type: "button", role: "tab", class: k === current ? "on" : "", "aria-selected": String(k === current), onclick: () => (location.hash = `#/niveau/${encodeURIComponent(l.id)}/${k}`) }, label)));
    const panel = h("div", { role: "tabpanel" });
    if (current === "classement") fill(panel, leaderboard(data.leaderboard));
    else if (current === "versions")
        fill(
            panel,
            h(
                "div",
                { class: "lb" },
                data.versions.map((v) => h("div", { class: "lbr", style: "grid-template-columns:90px minmax(0,1fr) 140px" }, h("b", {}, t("version {0}", v.version)), h("span", { class: "hint" }, v.published_at ? t("publiée le {0}", when(v.published_at)) : t("en préparation")), h("span", { class: "hint" }, v.completion_ms ? t("arrivée de l'auteur : {0}", time(v.completion_ms)) : ""))),
            ),
        );
    else commentsBlock(panel, `/community/levels/${encodeURIComponent(l.id)}/comments`, t("Votre commentaire sur ce niveau…"));
    const desc = h("p", { class: "txt", style: "white-space:pre-wrap;margin:0" }, l.description || t("L'auteur n'a pas encore écrit de description."));
    render(
        "right",
        h(
            "div",
            { class: "main" },
            h("div", { class: "crumbs" }, h("a", { href: "#/" }, t("Accueil")), " › ", h("a", { href: "#/niveaux" }, t("Niveaux")), " › ", l.title),
            hero,
            kpis,
            tabBar,
            panel,
        ),
        h(
            "aside",
            { class: "aside" },
            box(t("Description"), desc),
            box(t("Votre note"), mine ? h("p", { class: "hint" }, t("On ne note pas son propre niveau.")) : rate, h("p", { class: "hint" }, t("La note compte une fois par joueur ; vous pouvez la changer."))),
            box(t("Créateur"), h("div", { style: "display:flex;gap:10px;align-items:center" }, avatar(l.author, "md"), userLink(l.author)), h("p", {}, h("a", { href: `#/joueur/${encodeURIComponent(l.author?.id ?? "")}` }, t("Voir ses niveaux")))),
        ),
    );
}

/** The top three on their steps, then every row. `value(e)`: the big figure; `gap(e)`, `note(e)`: small columns;
 * `who(e, size)`: [its picture, its name] (a player, or a team's players). */
const soloWho = (e, size) => [avatar(e.player, size), userLink(e.player)];
const teamWho = (e, size) => [h("span", { class: "team" }, (e.players ?? []).map((p) => avatar(p, size))), h("span", {}, (e.players ?? []).flatMap((p, i) => [i ? " · " : null, userLink(p)]))];

function ranking(entries, { value, gap = () => "", note = () => "", who = soloWho }) {
    const podium = h(
        "ol",
        { class: "podium", "aria-label": t("Podium"), style: "list-style:none;padding:0" },
        [entries[1], entries[0], entries[2]].filter(Boolean).map((e) =>
            h("li", { class: `step s${e.rank}` }, e.rank === 1 ? spr("relic", 1.4, "crown") : null, h("span", { class: "medal" }, String(e.rank)), ...who(e, "md"), h("span", { class: "time" }, value(e)), h("span", { class: "pl", "aria-hidden": "true" })),
        ),
    );
    const rows = h(
        "div",
        { class: "lb" },
        entries.map((e) => {
            const [pic, name] = who(e, "");
            return h("div", { class: "lbr" + (e.me ? " me" : "") }, h("span", { class: "rk" }, String(e.rank)), pic, h("span", { class: "ellip" }, name), h("span", { class: "time" }, value(e)), h("span", { class: "gap" }, gap(e)), h("span", { class: "hint" }, note(e)));
        }),
    );
    return [podium, rows];
}

const timeGap = (entries) => (e) => (e.rank > 1 && entries[0] ? "+" + time(e.time_ms - entries[0].time_ms) : "");

function leaderboard(b) {
    if (!b?.entries?.length) return empty(t("Personne n'a encore de temps vérifié sur cette version."), "nova_idle");
    return [
        ...ranking(b.entries, { value: (e) => time(e.time_ms), gap: timeGap(b.entries), note: (e) => t("{0} {0|mort|morts}", e.deaths ?? 0) }),
        b.me && !b.entries.some((e) => e.me) ? h("p", { class: "hint" }, t("Votre meilleur temps : {0} (n° {1}).", time(b.me.time_ms), b.me.rank)) : null,
        h("p", { class: "hint" }, t("Seuls les temps dont le replay a été vérifié par le serveur sont classés.")),
    ];
}

function openSheet(l) {
    const title = h("input", { type: "text", value: l.title, minlength: 3, maxlength: 60, required: true });
    const desc = h("textarea", { maxlength: 500 }, l.description ?? "");
    const diff = h("select", {}, h("option", { value: "" }, t("Non précisée")), [0.5, 1, 1.5, 2, 2.5, 3, 3.5, 4, 4.5, 5].map((d) => h("option", { value: d, selected: l.difficulty === d }, num(d, 1) + " / 5")));
    const err = h("p", { class: "err", role: "alert" });
    openModal(
        t("Modifier la fiche"),
        [field(t("Titre"), title, t("De 3 à 60 caractères.")), field(t("Description"), desc, t("500 caractères au plus.")), field(t("Difficulté annoncée"), diff), err, h("p", { class: "hint" }, t("La fiche change sans nouvelle version : le niveau, ses records et ses notes restent les mêmes."))],
        [
            btn(t("Annuler"), closeModal, "ghost"),
            btn(t("Enregistrer"), async () => {
                try {
                    await api("PATCH", `/community/levels/${encodeURIComponent(l.id)}`, { title: title.value.trim(), description: desc.value, difficulty: diff.value === "" ? null : Number(diff.value) });
                    closeModal();
                    toast(t("Fiche enregistrée."));
                    route();
                } catch (e) {
                    err.textContent = e.message;
                }
            }, "pri"),
        ],
    );
}

/** `reasons`: the choices the server accepts (comments), or null for a free text (levels). */
function openReport(title, path, reasons) {
    const input = reasons ? h("select", {}, reasons.map(([v, l]) => h("option", { value: v }, t(l)))) : h("textarea", { maxlength: 200 });
    const err = h("p", { class: "err", role: "alert" });
    openModal(title, [field(reasons ? t("Motif") : t("Que se passe-t-il ?"), input), err, h("p", { class: "hint" }, t("Les modérateurs lisent chaque signalement ; l'auteur ne sait pas qui l'a envoyé."))], [
        btn(t("Annuler"), closeModal, "ghost"),
        btn(t("Signaler"), async () => {
            try {
                await api("POST", path, { reason: input.value });
                closeModal();
                toast(t("Merci, le signalement est envoyé."));
            } catch (e) {
                err.textContent = e.message;
            }
        }, "danger"),
    ]);
}

// ------------------------------------------------------------------ comments and forum posts

/** The comments of a thread (`path`: its comments route), with replies, reactions, editing and reports. */
function commentsBlock(root, path, placeholder, closed = false) {
    const list = h("div", { style: "display:flex;flex-direction:column;gap:10px" });
    const more = h("div", { class: "more" });
    const sortSel = h("select", { "aria-label": t("Trier les commentaires") }, [["recent", t("Récents")], ["popular", t("Populaires")], ["oldest", t("Anciens")]].map(([v, l]) => h("option", { value: v, selected: path.startsWith("/forum") ? v === "oldest" : v === "recent" }, l)));
    const load = async (offset) => {
        try {
            const { data, meta } = await api("GET", `${path}?sort=${sortSel.value}&limit=20&offset=${offset}`);
            if (offset === 0) fill(list, data.comments.length ? null : empty(t("Pas encore de message. Lancez la discussion !"), "nova_idle"));
            list.append(...data.comments.map((c) => commentView(c, path)));
            fill(more, meta?.next_offset != null ? btn(t("Voir plus"), () => load(meta.next_offset)) : null);
        } catch (e) {
            fill(list, failed(e));
        }
    };
    sortSel.addEventListener("change", () => load(0));
    fill(root, h("div", { class: "toolbar" }, h("span"), sortSel), closed ? h("p", { class: "hint" }, t("Cette discussion est fermée.")) : composer(path, placeholder, null, () => load(0)), list, more);
    load(0);
}

function composer(path, placeholder, parentId, done) {
    const area = h("textarea", { maxlength: 2000, placeholder, "aria-label": placeholder });
    const err = h("p", { class: "err", role: "alert", style: "margin:0" });
    const send = needLogin(async () => {
        if (!area.value.trim()) return;
        try {
            await api("POST", path, parentId ? { body: area.value, parent_id: parentId } : { body: area.value });
            area.value = "";
            err.textContent = "";
            done();
        } catch (e) {
            err.textContent = e.message;
        }
    });
    area.addEventListener("keydown", (e) => e.key === "Enter" && (e.ctrlKey || e.metaKey) && send());
    return h("div", { class: "composer" }, area, h("div", { class: "ft" }, me ? h("span", { class: "hint" }, t("Ctrl+Entrée pour envoyer · 2 000 caractères au plus")) : h("span", { class: "hint" }, t("Connectez-vous pour participer.")), err, btn(t("Publier"), send, "pri sm")));
}

function commentView(c, path, isReply = false) {
    const body = h("div", { class: "txt" }, c.deleted ? h("i", { class: "hint" }, t("Message supprimé.")) : c.body);
    const reacts = h("div", { class: "reacts" });
    const drawReacts = () =>
        fill(
            reacts,
            REACTIONS.map(([k, icon]) =>
                h(
                    "button",
                    {
                        type: "button",
                        class: "react" + (c.my_reaction === k ? " on" : ""),
                        "aria-pressed": String(c.my_reaction === k),
                        "aria-label": t("Réagir"),
                        disabled: c.deleted,
                        onclick: needLogin(async () => {
                            const off = c.my_reaction === k;
                            try {
                                await api(off ? "DELETE" : "PUT", `/community/comments/${c.id}/reaction`, off ? undefined : { kind: k });
                                if (c.my_reaction) c.reactions[c.my_reaction]--;
                                c.my_reaction = off ? null : k;
                                if (!off) c.reactions[k]++;
                                drawReacts();
                            } catch (e) {
                                toast(e.message);
                            }
                        }),
                    },
                    icon,
                    " ",
                    num(c.reactions?.[k] ?? 0),
                ),
            ),
        );
    drawReacts();
    const replies = h("div", { style: "display:flex;flex-direction:column;gap:10px" });
    const tools = h("div", { class: "reacts" });
    if (!c.deleted && !isReply) {
        tools.append(
            btn(t("Répondre"), needLogin(() => {
                if (!replies.querySelector(".composer")) replies.prepend(composer(path, t("Votre réponse…"), c.id, () => loadReplies()));
                replies.querySelector("textarea")?.focus();
            }), "ghost sm"),
        );
    }
    if (c.reply_count > 0 && !isReply) tools.append(btn(t("{0} {0|réponse|réponses}", c.reply_count), () => loadReplies(), "ghost sm"));
    if (c.can_edit)
        tools.append(
            btn(t("Modifier"), () => {
                const area = h("textarea", { maxlength: 2000, "aria-label": t("Modifier") }, c.body);
                fill(body, area, h("div", { class: "reacts" }, btn(t("Enregistrer"), async () => {
                    try {
                        await api("PATCH", `/community/comments/${c.id}`, { body: area.value });
                        c.body = area.value;
                        fill(body, c.body);
                    } catch (e) {
                        toast(e.message);
                    }
                }, "pri sm"), btn(t("Annuler"), () => fill(body, c.body), "ghost sm")));
                area.focus();
            }, "ghost sm"),
            btn(t("Supprimer"), async () => {
                if (!confirm(t("Supprimer ce message ?"))) return;
                try {
                    await api("DELETE", `/community/comments/${c.id}`);
                    fill(body, h("i", { class: "hint" }, t("Message supprimé.")));
                } catch (e) {
                    toast(e.message);
                }
            }, "ghost sm danger"),
        );
    else if (!c.deleted && !c.reported) tools.append(btn("⚑ " + t("Signaler"), needLogin(() => openReport(t("Signaler ce message"), `/community/comments/${c.id}/report`, COMMENT_REPORTS)), "ghost sm"));
    async function loadReplies() {
        try {
            const { replies: list } = await get(`/community/comments/${c.id}/replies?limit=50`);
            const comp = replies.querySelector(".composer");
            fill(replies, comp, list.map((r) => commentView(r, path, true)));
        } catch (e) {
            toast(e.message);
        }
    }
    return h(
        "div",
        {},
        h(
            "article",
            { class: "post" + (c.pinned ? " pinned" : "") + (isReply ? " reply" : "") },
            h("div", { class: "pa" }, avatar(c.author, "md"), c.author ? h("b", {}, h("a", { href: `#/joueur/${encodeURIComponent(c.author.id)}` }, c.author.username)) : h("b", {}, "—"), flag(c.author?.country_code), c.level_author ? h("span", { class: "role author" }, t("Auteur")) : c.creator ? h("span", { class: "role" }, t("Créateur")) : null),
            h("div", { class: "pb" }, h("div", { class: "meta" }, h("span", {}, when(c.created_at), c.edited_at ? " · " + t("modifié") : ""), c.pinned ? h("span", {}, "📌 ", t("Épinglé")) : null), body, reacts, tools),
        ),
        replies,
    );
}

// ------------------------------------------------------------------ creators and profiles

async function pageCreators(params) {
    const sort = params.get("sort") ?? "followers";
    const q = params.get("q") ?? "";
    const list = h("div", { class: "rows" }, h("p", { class: "hint", style: "padding:12px" }, t("Chargement…")));
    const qIn = h("input", { type: "search", value: q, maxlength: 32, "aria-label": t("Rechercher un créateur") });
    qIn.addEventListener("change", () => (location.hash = `#/createurs?sort=${sort}&q=${encodeURIComponent(qIn.value.trim())}`));
    const sorts = [["followers", t("Abonnés")], ["levels", t("Niveaux")], ["downloads", t("Téléchargements")], ["recent", t("Dernière publication")]];
    render(
        "one",
        h(
            "div",
            { class: "main" },
            h("div", { class: "toolbar" }, h("h1", {}, t("Créateurs")), h("label", { class: "search", style: "max-width:320px" }, "🔍", qIn)),
            h("div", { class: "seg", role: "group", "aria-label": t("Trier par") }, sorts.map(([v, l]) => btn(l, () => (location.hash = `#/createurs?sort=${v}&q=${encodeURIComponent(q)}`), v === sort ? "on" : ""))),
            list,
        ),
    );
    try {
        const { creators } = await get(`/creators?sort=${sort}&limit=50${q ? "&q=" + encodeURIComponent(q) : ""}`);
        fill(
            list,
            creators.length
                ? creators.map((c) =>
                      h(
                          "div",
                          { class: "frow", style: "grid-template-columns:44px minmax(0,1fr) 110px 110px 150px;cursor:default" },
                          avatar(c, "md"),
                          h("span", { class: "ellip" }, userLink(c)),
                          h("span", { class: "num" }, h("b", {}, num(c.levels)), t("niveaux")),
                          h("span", { class: "num" }, h("b", {}, num(c.followers)), t("abonnés")),
                          me && c.id !== me.player.id ? followButton(c.id, c.following) : h("span", { class: "num" }, h("b", {}, num(c.downloads)), t("téléchargements")),
                      ),
                  )
                : empty(t("Aucun créateur trouvé.")),
        );
    } catch (e) {
        fill(list, failed(e));
    }
}

function followButton(id, following) {
    const b = btn(following ? t("Suivi") + " ✓" : t("+ Suivre"), async () => {
        try {
            await api(following ? "DELETE" : "POST", `/players/${encodeURIComponent(id)}/follow`, following ? undefined : {});
            following = !following;
            b.textContent = following ? t("Suivi") + " ✓" : t("+ Suivre");
            b.classList.toggle("on", following);
        } catch (e) {
            toast(e.message);
        }
    }, following ? "sm on" : "sm");
    return b;
}

async function pageProfile(id) {
    let p;
    try {
        p = await get(`/players/${encodeURIComponent(id)}`);
    } catch (e) {
        render("one", h("div", { class: "main" }, failed(e)));
        return;
    }
    const pl = p.player;
    const itsMe = me?.player.id === pl.id;
    const creations = h("div", { class: "grid" }, h("p", { class: "hint" }, t("Chargement…")));
    const s = p.statistics;
    const cr = p.creator;
    render(
        "right",
        h(
            "div",
            { class: "main" },
            h(
                "section",
                { class: "wide-hero", style: "display:flex;gap:20px;align-items:center;flex-wrap:wrap" },
                avatar(pl, "lg", p.cosmetics?.suit?.look),
                h(
                    "div",
                    { style: "min-width:0;flex:1" },
                    h("h1", {}, pl.username, " ", flag(pl.country_code)),
                    p.clan ? h("p", {}, t("Clan {0}", `[${p.clan.tag}] ${p.clan.name}`)) : null,
                    pl.created_at ? h("p", { class: "hint" }, t("Joueur depuis le {0}", when(pl.created_at))) : null,
                    pl.hidden ? h("p", { class: "hint" }, t("Ce profil est privé : seuls ses niveaux publiés sont visibles.")) : null,
                ),
                h("div", { class: "actions" }, me && !itsMe ? followButton(pl.id, p.follow?.following) : null, itsMe ? h("a", { class: "btn", href: "#/moi/confidentialite" }, t("Confidentialité")) : null),
            ),
            h(
                "div",
                { class: "kpis" },
                [
                    [cr?.levels_published ?? 0, t("niveaux publiés")],
                    [cr?.downloads ?? 0, t("téléchargements")],
                    [cr?.followers ?? 0, t("abonnés")],
                    s ? [s.verified_records, t("records vérifiés")] : null,
                    s ? [s.levels_completed, t("niveaux finis")] : null,
                    s ? [s.first_places, t("premières places")] : null,
                ]
                    .filter(Boolean)
                    .map(([v, l]) => h("div", { class: "kpi" }, h("b", {}, num(v)), h("span", {}, l))),
            ),
            h("h2", {}, t("Niveaux publiés")),
            creations,
        ),
        h(
            "aside",
            { class: "aside" },
            s?.planets?.length
                ? box(
                      t("Campagne"),
                      s.planets.map((x) => h("div", { style: "margin-bottom:8px" }, h("div", { class: "toolbar" }, h("b", { style: `color:${PLANETS[x.planet_id] ?? "inherit"}` }, planetName(x.planet_id)), h("span", { class: "hint" }, `${num(x.completed_levels)} / ${num(x.levels)}`)), h("div", { class: "prog" }, h("i", { style: `width:${x.levels ? (100 * x.completed_levels) / x.levels : 0}%` })))),
                  )
                : null,
            cr?.rating ? box(t("Note moyenne de ses niveaux"), h("span", { class: "stars" }, stars(cr.rating.average)), " ", num(cr.rating.average, 1), h("p", { class: "hint" }, t("{0} {0|vote|votes}", cr.rating.count))) : null,
        ),
    );
    try {
        const { creations: list } = await get(`/players/${encodeURIComponent(pl.id)}/creations?limit=24`);
        const shown = list.filter((l) => l.status === "published");
        fill(creations, shown.length ? shown.map((l) => levelCard({ ...l, author: pl })) : empty(t("Aucun niveau publié.")));
    } catch (e) {
        fill(creations, failed(e));
    }
}

// ------------------------------------------------------------------ forum

async function pageForum() {
    const list = h("div", { class: "rows" }, h("p", { class: "hint", style: "padding:12px" }, t("Chargement…")));
    render("one", h("div", { class: "main" }, h("div", { class: "toolbar" }, h("h1", {}, t("Forum")), h("span", { class: "hint" }, t("Soyez bienveillants : les messages signalés sont relus par les modérateurs."))), list));
    try {
        const { categories } = await get("/forum");
        fill(
            list,
            h("div", { class: "cat frow head", style: "cursor:default" }, h("span"), h("span", {}, t("Catégorie")), h("span", {}, t("Sujets")), h("span", {}, t("Messages")), h("span", {}, t("Dernière activité"))),
            categories.map((c) => {
                const [icon, name, about] = CATEGORIES[c.id] ?? ["🗨", c.id, ""];
                return h(
                    "a",
                    { class: "cat", href: `#/forum/${c.id}` },
                    h("span", { class: "ic", style: `background:hsl(${hue(c.id)} 60% 25%)`, "aria-hidden": "true" }, icon),
                    h("span", { class: "ellip" }, h("b", {}, t(name)), h("br"), h("span", { class: "hint" }, t(about))),
                    h("span", { class: "num" }, h("b", {}, num(c.topics))),
                    h("span", { class: "num" }, h("b", {}, num(c.posts))),
                    h("span", { class: "last ellip" }, c.last ? [c.last.title, h("br"), c.last.author?.username ?? "", " · ", when(c.last.last_post_at)] : t("Aucun sujet")),
                );
            }),
        );
    } catch (e) {
        fill(list, failed(e));
    }
}

async function pageCategory(cat) {
    const [icon, name] = CATEGORIES[cat] ?? ["🗨", cat];
    const list = h("div", { class: "rows" }, h("p", { class: "hint", style: "padding:12px" }, t("Chargement…")));
    const more = h("div", { class: "more" });
    const adminOnly = cat === "annonces";
    const canPost = !adminOnly || me?.player.role === "admin";
    render(
        "one",
        h(
            "div",
            { class: "main" },
            h("div", { class: "crumbs" }, h("a", { href: "#/forum" }, t("Forum")), " › ", t(name)),
            h("div", { class: "toolbar" }, h("h1", {}, icon, " ", t(name)), canPost ? btn(t("+ Nouveau sujet"), needLogin(() => openTopic(cat)), "pri") : h("span", { class: "hint" }, t("Seule l'équipe publie ici."))),
            list,
            more,
        ),
    );
    const load = async (offset) => {
        try {
            const { data, meta } = await api("GET", `/forum/categories/${encodeURIComponent(cat)}?limit=30&offset=${offset}`);
            if (offset === 0) fill(list, data.topics.length ? h("div", { class: "frow head" }, h("span"), h("span", {}, t("Sujet")), h("span", {}, t("Messages")), h("span", {}, t("Ouvert le")), h("span", {}, t("Dernier message"))) : empty(t("Aucun sujet pour l'instant.")));
            list.append(
                ...data.topics.map((tp) =>
                    h(
                        "a",
                        { class: "frow", href: `#/sujet/${tp.id}`, style: "grid-template-columns:44px minmax(0,1fr) 110px 110px 150px" },
                        avatar(tp.author, "md"),
                        h("span", { class: "ellip" }, h("b", {}, tp.title), h("br"), h("span", { class: "hint" }, t("par {0}", tp.author?.username ?? "—"))),
                        h("span", { class: "num" }, h("b", {}, num(tp.posts))),
                        h("span", { class: "num" }, when(tp.created_at)),
                        h("span", { class: "num" }, when(tp.last_post_at)),
                    ),
                ),
            );
            fill(more, meta?.next_offset != null ? btn(t("Voir plus"), () => load(meta.next_offset)) : null);
        } catch (e) {
            fill(list, failed(e));
        }
    };
    load(0);
}

function openTopic(cat) {
    const title = h("input", { type: "text", minlength: 4, maxlength: 90, required: true });
    const body = h("textarea", { maxlength: 2000 });
    const err = h("p", { class: "err", role: "alert" });
    openModal(t("Nouveau sujet"), [field(t("Titre"), title, t("De 4 à 90 caractères.")), field(t("Message"), body, t("2 000 caractères au plus.")), err], [
        btn(t("Annuler"), closeModal, "ghost"),
        btn(t("Publier"), async () => {
            try {
                const { id } = (await api("POST", `/forum/categories/${encodeURIComponent(cat)}/topics`, { title: title.value.trim(), body: body.value })).data;
                closeModal();
                location.hash = `#/sujet/${id}`;
            } catch (e) {
                err.textContent = e.message;
            }
        }, "pri"),
    ]);
}

async function pageTopic(id) {
    let tp;
    try {
        tp = (await get(`/forum/topics/${encodeURIComponent(id)}`)).topic;
    } catch (e) {
        render("one", h("div", { class: "main" }, failed(e)));
        return;
    }
    const [, name] = CATEGORIES[tp.category] ?? ["", tp.category];
    const posts = h("div");
    render(
        "one",
        h(
            "div",
            { class: "main" },
            h("div", { class: "crumbs" }, h("a", { href: "#/forum" }, t("Forum")), " › ", h("a", { href: `#/forum/${tp.category}` }, t(name)), " › ", tp.title),
            h(
                "div",
                { class: "toolbar" },
                h("h1", {}, tp.title),
                tp.can_close
                    ? btn(t("Fermer le sujet"), async () => {
                          if (!confirm(t("Fermer ce sujet ? Il disparaîtra des listes."))) return;
                          try {
                              await api("DELETE", `/forum/topics/${tp.id}`);
                              location.hash = `#/forum/${tp.category}`;
                          } catch (e) {
                              toast(e.message);
                          }
                      }, "ghost sm danger")
                    : null,
            ),
            h("span", { class: "hint" }, t("Ouvert par {0} le {1}", tp.author?.username ?? "—", when(tp.created_at))),
            posts,
        ),
    );
    commentsBlock(posts, `/forum/topics/${encodeURIComponent(tp.id)}/posts`, t("Votre réponse…"), !tp.open);
}

// ------------------------------------------------------------------ my space

async function pageMe(tab) {
    if (!me) {
        render("one", h("div", { class: "main" }, empty(t("Connectez-vous avec votre compte du jeu pour voir votre file « À jouer », vos notifications et vos réglages."), "nova_idle"), h("div", { class: "more" }, btn(t("Se connecter"), () => openLogin(), "pri"))));
        return;
    }
    const tabs = [["", t("À jouer")], ["notifications", t("Notifications")], ["confidentialite", t("Confidentialité")]];
    const current = tabs.some(([k]) => k === tab) ? tab : "";
    const panel = h("div", { role: "tabpanel" }, h("p", { class: "hint" }, t("Chargement…")));
    render(
        "one",
        h(
            "div",
            { class: "main" },
            h("div", { class: "toolbar" }, h("h1", {}, t("Mon espace")), h("span", { class: "sync" + (me.game_online ? "" : " off") }, h("span", { class: "dot" }), me.game_online ? t("Jeu connecté") : t("Jeu hors ligne"))),
            h("div", { class: "tabs", role: "tablist" }, tabs.map(([k, l]) => h("button", { type: "button", role: "tab", class: k === current ? "on" : "", "aria-selected": String(k === current), onclick: () => (location.hash = k ? `#/moi/${k}` : "#/moi") }, l))),
            panel,
        ),
    );
    if (current === "") return queuePanel(panel);
    if (current === "notifications") return notificationsPanel(panel);
    return privacyPanel(panel);
}

async function queuePanel(panel) {
    try {
        const { queue } = await get("/web/queue");
        me.queue_waiting = queue.filter((q) => !q.delivered_at).length;
        renderTop();
        fill(
            panel,
            h("p", { class: "hint" }, t("Le jeu connecté à votre compte télécharge ces niveaux tout seul et les range dans « Envoyés depuis le site ». Il vérifie toutes les 30 secondes quand il est ouvert.")),
            queue.length
                ? h(
                      "div",
                      { class: "rows" },
                      queue.map((q) =>
                          h(
                              "div",
                              { class: "queue" },
                              h("span", { class: "mini", style: `aspect-ratio:16/9;border-radius:6px;background:center/cover url(${q.thumbnail_url}),center/cover url(${banner(q.planet)})` }),
                              h("span", { class: "ellip" }, h("a", { href: `#/niveau/${encodeURIComponent(q.level_id)}` }, h("b", {}, q.title)), h("br"), h("span", { class: "hint" }, t("envoyé le {0}", when(q.sent_at)))),
                              q.delivered_at
                                  ? h("span", { class: "state ok" }, spr("portal", 0.3), t("Installé le {0}", when(q.delivered_at)))
                                  : !q.available
                                    ? h("span", { class: "state wait" }, t("Retiré par son auteur"))
                                    : h("span", { class: "state wait" }, t("En attente du jeu")),
                              btn(t("Retirer"), async () => {
                                  try {
                                      await api("DELETE", `/web/queue/${encodeURIComponent(q.level_id)}`);
                                      queuePanel(panel);
                                  } catch (e) {
                                      toast(e.message);
                                  }
                              }, "ghost sm"),
                          ),
                      ),
                  )
                : empty(t("Votre file est vide : ouvrez un niveau et choisissez « Envoyer au jeu »."), "portal"),
        );
    } catch (e) {
        fill(panel, failed(e));
    }
}

async function notificationsPanel(panel) {
    try {
        const { notifications } = await get("/notifications?limit=50");
        fill(
            panel,
            h(
                "div",
                { class: "toolbar" },
                h("span"),
                btn(t("Tout marquer comme lu"), async () => {
                    try {
                        await api("POST", "/notifications/read-all", {});
                        unread = 0;
                        renderTop();
                        notificationsPanel(panel);
                    } catch (e) {
                        toast(e.message);
                    }
                }, "sm"),
            ),
            notifications.length
                ? h(
                      "div",
                      { class: "box" },
                      notifications.map((n) => {
                          // Forum: its topic; a community level's comments (their notifications carry no campaign thread).
                          const href = n.data?.topic_id ? `#/sujet/${encodeURIComponent(n.data.topic_id)}` : n.level_id && !n.data?.thread ? `#/niveau/${encodeURIComponent(n.level_id)}/commentaires` : null;
                          return h(
                              "div",
                              { class: "notif" + (n.read ? "" : " unread") },
                              avatar(n.actor ?? { username: "✦" }),
                              h("div", { class: "grow" }, href ? h("a", { href }, n.text) : n.text, h("br"), h("span", { class: "hint" }, when(n.created_at))),
                              n.read
                                  ? null
                                  : btn(t("Lu"), async () => {
                                        try {
                                            await api("POST", `/notifications/${encodeURIComponent(n.id)}/read`, {});
                                            unread = Math.max(0, unread - 1);
                                            renderTop();
                                            notificationsPanel(panel);
                                        } catch (e) {
                                            toast(e.message);
                                        }
                                    }, "ghost sm"),
                          );
                      }),
                  )
                : empty(t("Aucune notification."), "nova_idle"),
        );
    } catch (e) {
        fill(panel, failed(e));
    }
}

function privacyPanel(panel) {
    const p = me.player;
    const row = (label, sub, control) => h("div", { class: "setrow" }, h("div", {}, label, h("small", {}, sub)), control);
    const save = async (patch) => {
        try {
            const r = (await api("PATCH", "/players/me", patch)).data;
            Object.assign(me.player, r.player ?? patch);
            toast(t("Réglage enregistré : le jeu l'utilise aussi."));
        } catch (e) {
            toast(e.message);
            privacyPanel(panel);
        }
    };
    const select = (key, options) => h("select", { onchange: (e) => save({ [key]: e.target.value }), "aria-label": key }, options.map(([v, l]) => h("option", { value: v, selected: p[key] === v }, l)));
    const toggle = (key) => {
        const b = h("button", { type: "button", class: "switch" + (p[key] ? " on" : ""), role: "switch", "aria-checked": String(!!p[key]) });
        b.addEventListener("click", () => {
            const v = !b.classList.contains("on");
            b.classList.toggle("on", v);
            b.setAttribute("aria-checked", String(v));
            save({ [key]: v });
        });
        return b;
    };
    fill(
        panel,
        h(
            "div",
            { class: "box" },
            row(t("Pays affiché"), t("Seul le pays (jamais une position précise) ; masqué, il reste masqué pour tout le monde."), select("location_visibility", [["public", t("Visible")], ["friends", t("Amis seulement")], ["hidden", t("Masqué")]])),
            row(t("Profil"), t("Privé : seuls vos niveaux publiés restent visibles."), select("profile_visibility", [["public", t("Public")], ["friends", t("Amis seulement")], ["private", t("Privé")]])),
            row(t("Demandes d'ami"), t("Autoriser les autres joueurs à vous demander en ami."), toggle("allow_friend_requests")),
            row(t("Présence"), t("Montrer à vos amis que vous êtes en jeu."), toggle("presence_visible")),
            row(t("Spectateurs"), t("Autoriser vos amis à regarder vos parties."), toggle("spectate_allowed")),
        ),
        h("p", { class: "hint" }, t("Ces réglages sont ceux de votre compte : le jeu affiche les mêmes. L'export et la suppression du compte se font dans le jeu.")),
    );
}

// ------------------------------------------------------------------ rankings

const RANK_TABS = [
    ["campagne", N_("Campagne"), N_("Meilleur temps de chaque joueur sur la version actuelle du niveau.")],
    ["joueurs", N_("Joueurs"), N_("Chaque niveau rapporte jusqu'à 1 000 points : le record du monde vaut 1 000, les autres temps en proportion.")],
    ["duo", N_("Duo"), N_("Meilleur temps de chaque équipe de deux dont tous les joueurs ont confirmé la partie, version actuelle du niveau.")],
    ["trio", N_("Trio"), N_("Meilleur temps de chaque équipe de trois dont tous les joueurs ont confirmé la partie, version actuelle du niveau.")],
    ["extreme", N_("EXTRÊME"), N_("Classé à la progression calculée par le serveur depuis le replay : parcours, boss, vagues. 100 % : niveau terminé.")],
    ["en-ligne", N_("Niveaux en ligne"), N_("Temps dont le replay a été vérifié par le serveur, version actuelle du niveau.")],
];
let rankMeta = null;

/** The levels a tab ranks, as [group, [{key, title, kind, id}]]: the campaign's planets and/or the online levels. */
async function rankLevels(tab) {
    const extreme = tab === "extreme";
    const official = tab === "en-ligne" ? [] : (rankMeta ??= await get("/meta")).levels.filter((l) => l.ranking_enabled && !!l.extreme === extreme);
    const online = tab === "campagne" ? [] : (await get(`/community/levels?sort=popular&limit=24${extreme ? "&extreme=1" : ""}`)).levels.filter((l) => !!l.extreme === extreme);
    const planets = Object.keys(PLANETS).filter((p) => official.some((l) => l.planet_id === p));
    for (const l of official) if (!planets.includes(l.planet_id)) planets.push(l.planet_id);
    const groups = planets.map((p) => [planetName(p), official.filter((l) => l.planet_id === p).sort((a, b) => a.order - b.order).map((l) => ({ key: "o:" + l.id, title: tn(l.name), kind: "official", id: l.id, planet: p }))]);
    if (online.length) groups.push([t("Niveaux en ligne"), online.map((l) => ({ key: "c:" + l.id, title: l.title, kind: "community", id: l.id, author: l.author }))]);
    return groups;
}

async function pageRankings(tab, params) {
    const def = RANK_TABS.find((x) => x[0] === tab) ?? RANK_TABS[0];
    tab = def[0];
    const size = ["2", "3"].includes(params.get("size")) ? Number(params.get("size")) : tab === "duo" ? 2 : tab === "trio" ? 3 : 1;
    const go = (t2, changes = {}) => {
        const p = new URLSearchParams(t2 === tab ? params : "");
        for (const [k, v] of Object.entries(changes)) v ? p.set(k, v) : p.delete(k);
        location.hash = `#/classements/${t2}` + (p.toString() ? "?" + p : "");
    };
    const picker = h("div", { class: "toolbar" });
    const head = h("div");
    const board = h("div", {}, h("p", { class: "hint" }, t("Chargement…")));
    render(
        "two",
        h(
            "aside",
            { class: "side" },
            box(t("Classements"), h("nav", { class: "vlist", "aria-label": t("Classements") }, RANK_TABS.map(([k, label]) => h("a", { href: `#/classements/${k}`, class: k === tab ? "on" : "", "aria-current": k === tab ? "page" : null }, t(label))))),
            box(t("Comment c'est classé"), h("p", { class: "hint" }, t(def[2])), h("p", { class: "hint" }, t("Seuls les temps dont le replay a été vérifié par le serveur sont classés.")), spr("relic", 2)),
        ),
        h(
            "div",
            { class: "main" },
            h("div", { class: "crumbs" }, h("a", { href: "#/" }, t("Accueil")), " › ", t("Classements")),
            h(
                "div",
                { class: "toolbar" },
                h("h1", {}, t("Classements")),
                h("span", { class: "seg", role: "group", "aria-label": t("Classements") }, RANK_TABS.map(([k, label]) => btn(t(label), () => go(k), k === tab ? "on" : ""))),
            ),
            picker,
            h("section", { class: "box" }, h("div", { class: "in" }, head, board)),
        ),
    );
    const title = (text, kicker, color) => fill(head, h("p", { class: "hint", style: color ? `color:${color}` : "" }, kicker ?? ""), h("h2", {}, text));
    try {
        if (tab === "joueurs") {
            title(t("Points cosmiques"), t("Tous les niveaux classés"), PLANETS.noyau);
            const { entries } = await get("/leaderboards/global?limit=50");
            return fill(board, entries.length ? ranking(entries, { value: (e) => t("{0} pts", e.points), note: (e) => t("{0} niveaux · {1}", e.levels_completed, time(e.total_time_ms)) }) : empty(t("Personne n'est encore classé ici.")));
        }
        const groups = await rankLevels(tab);
        const all = groups.flatMap((g) => g[1]);
        const level = all.find((l) => l.key === params.get("level")) ?? all[0];
        const sel = h("select", { "aria-label": t("Niveau"), onchange: (e) => go(tab, { level: e.target.value }) }, groups.map(([g, ls]) => h("optgroup", { label: g }, ls.map((l) => h("option", { value: l.key, selected: l === level }, l.title)))));
        fill(
            picker,
            all.length ? field(t("Niveau"), sel) : null,
            tab === "extreme" ? h("span", { class: "seg", role: "group", "aria-label": t("Joueurs") }, [[1, t("Solo")], [2, t("Duo")], [3, t("Trio")]].map(([n, l]) => btn(l, () => go(tab, { size: n > 1 ? String(n) : "" }), n === size ? "on" : ""))) : null,
        );
        if (!level) {
            title(t(def[1]));
            return fill(board, empty(tab === "extreme" ? t("Aucun niveau EXTRÊME publié pour l'instant.") : tab === "en-ligne" ? t("Aucun niveau en ligne publié pour l'instant.") : t("Aucun niveau classé pour l'instant.")));
        }
        const kicker = level.planet ? planetName(level.planet) : t("Niveau en ligne · par {0}", level.author?.username ?? "?");
        const color = level.planet ? PLANETS[level.planet] : null;
        const q = `kind=${level.kind}&level_id=${encodeURIComponent(level.id)}`;
        title(level.title, (tab === "duo" || tab === "trio" || size > 1 ? (size === 3 ? t("Trio") : t("Duo")) + " · " : "") + kicker, color);
        const none = () => empty(t("Personne n'est encore classé ici."), "nova_idle");
        if (tab === "campagne") {
            const { entries } = await get(`/leaderboards/level/${encodeURIComponent(level.id)}?limit=50`);
            return fill(board, entries.length ? ranking(entries, { value: (e) => time(e.time_ms), gap: timeGap(entries), note: (e) => (e.achieved_at ? when(e.achieved_at) : "") }) : none());
        }
        if (tab === "en-ligne") return fill(board, leaderboard(await get(`/community/levels/${encodeURIComponent(level.id)}/leaderboard`)));
        if (tab === "duo" || tab === "trio") {
            const { ranking: rows } = await get(`/coop/times/board?${q}&size=${size}`);
            return fill(board, rows.length ? ranking(rows, { value: (e) => time(e.time_ms), gap: timeGap(rows), note: (e) => t("{0} {0|réanimation|réanimations}", e.revives ?? 0), who: teamWho }) : none());
        }
        const score = (e) => `${num(e.score, 1)} %`;
        const progress = (e) => (e.finished ? t("Terminé en {0}", time(e.time_ms)) : "");
        if (size > 1) {
            const { ranking: rows } = await get(`/coop/board?${q}&size=${size}`);
            return fill(board, rows.length ? ranking(rows, { value: score, note: progress, who: teamWho }) : none());
        }
        const data = await get(`/races/board?${q}`);
        return fill(
            board,
            h("p", { class: "hint" }, t("{0} participants", data.race.participants), " · ", data.verifier?.player ? t("Vérifié par {0}", data.verifier.player.username) : t("Personne ne l'a encore terminé")),
            data.ranking.length ? ranking(data.ranking, { value: score, note: (e) => progress(e) || t("{0} boss vaincus", e.bosses_beaten ?? 0) }) : none(),
        );
    } catch (e) {
        fill(board, failed(e));
    }
}

// ------------------------------------------------------------------ wiki (2.178)

const WIKI_TABS = [["", N_("Campagne")], ["ennemis", N_("Ennemis et boss")], ["pouvoirs", N_("Pouvoirs")], ["mecaniques", N_("Mécaniques")], ["succes", N_("Succès")], ["outremonde", N_("Outremonde")]];
let wikiData = null;
/** The game's text in the site's language (the English of the game's dictionary when there is one). */
const loc = (o, k = "name") => (language() === "en" && o[k + "_en"]) || o[k] || "";
const sec = (s) => (typeof s === "number" ? time(s * 1000) : "—");
const pct = (n, total) => (total > 0 ? `${Math.round((100 * n) / total)} %` : "—");

/** A table (its own horizontal scroll on narrow screens): `cols` [[title, numeric?]], `rows` arrays of cells. */
function wikiTable(cols, rows) {
    return h(
        "div",
        { class: "wiki-scroll" },
        h(
            "table",
            { class: "wiki-table" },
            h("thead", {}, h("tr", {}, cols.map(([c, n]) => h("th", { scope: "col", class: n ? "n" : "" }, c)))),
            h("tbody", {}, rows.map((r) => h("tr", {}, r.map((c, i) => h("td", { class: cols[i]?.[1] ? "n" : "" }, c))))),
        ),
    );
}

function wikiFigures(list) {
    return h("div", { class: "wiki-figures" }, list.map(([n, l]) => h("div", { class: "wiki-fig" }, h("b", {}, num(n)), h("span", {}, l))));
}

function wikiCampaign(w, q) {
    const levelsOf = (p) => w.levels.filter((l) => l.planet === p.id && (!q || fold(loc(l)).includes(q)));
    const levelName = new Map(w.levels.map((l) => [l.id, loc(l)]));
    const enemyName = new Map(w.enemies.map((e) => [e.id, loc(e)]));
    const relics = w.levels.reduce((s, l) => s + l.relics, 0);
    return [
        wikiFigures([
            [w.players, t("joueurs")],
            [w.planets.length, t("planètes")],
            [w.levels.length, t("niveaux")],
            [relics, t("reliques secrètes")],
            [w.levels.reduce((s, l) => s + l.live.verified_runs, 0), t("parties vérifiées")],
        ]),
        h("p", { class: "hint" }, t("Chaque planète et chaque niveau s'ouvrent avec un nombre de reliques secrètes trouvées dans toute la campagne, puis le bouton « Débloquer » du jeu. Records et moyennes : meilleurs temps vérifiés de la version actuelle de chaque niveau.")),
        w.planets
            .filter((p) => levelsOf(p).length)
            .map((p) =>
                box(
                    [loc(p), " — ", loc(p, "subtitle"), " · ", p.relics ? t("{0} reliques pour débloquer", p.relics) : t("ouverte dès le début")],
                    wikiTable(
                        [[t("Niveau")], [t("Reliques demandées"), 1], [t("Reliques"), 1], [t("Éclats"), 1], [t("Ennemis"), 1], [t("Boss")], [t("Points de passage"), 1], [t("Or"), 1], [t("Platine"), 1], [t("Joueurs à l'arrivée"), 1], [t("Record"), 1], [t("Moyenne"), 1]],
                        levelsOf(p).map((l) => [
                            h("span", { title: loc(l, "description") }, `${l.order}. ${levelName.get(l.id)}`),
                            l.order === 1 ? t("avec la planète") : num(l.relics_needed),
                            num(l.relics),
                            num(l.shards),
                            num(l.enemies),
                            l.bosses.map((b) => enemyName.get(b) ?? b).join(", ") || "—",
                            num(l.checkpoints),
                            sec(l.medals.gold),
                            sec(l.medals.platinum),
                            num(l.live.players),
                            l.live.best_ms != null ? [time(l.live.best_ms), " ", h("span", { class: "hint" }, l.live.best_by)] : "—",
                            time(l.live.average_ms),
                        ]),
                    ),
                ),
            ),
    ];
}

function wikiEnemies(w, q, sort) {
    const levelName = new Map(w.levels.map((l) => [l.id, loc(l)]));
    const by = { pv: (a, b) => b.hp - a.hp, degats: (a, b) => b.damage - a.damage, presence: (a, b) => b.placed - a.placed };
    const list = w.enemies.filter((e) => !q || fold(loc(e)).includes(q)).sort(by[sort] ?? ((a, b) => loc(a).localeCompare(loc(b))));
    const sorts = [["", t("Nom")], ["pv", t("Points de vie")], ["degats", t("Dégâts")], ["presence", t("Présence")]];
    return [
        wikiFigures([[w.enemies.length, t("ennemis")], [w.enemies.filter((e) => e.boss).length, t("boss")], [w.enemies.filter((e) => e.flying).length, t("volants")]]),
        h("div", { class: "seg", role: "group", "aria-label": t("Trier par") }, sorts.map(([v, l]) => btn(l, () => (location.hash = `#/wiki/ennemis?tri=${v}&q=${encodeURIComponent(q)}`), v === sort ? "on" : ""))),
        wikiTable(
            [[t("Ennemi")], [t("Type")], [t("Points de vie"), 1], [t("Dégâts au contact"), 1], [t("Vitesse"), 1], [t("Attaques")], [t("Placés"), 1], [t("Niveaux")]],
            list.map((e) => [
                h("span", { title: loc(e, "description") }, loc(e), e.boss ? h("span", { class: "tag wiki-boss" }, t("BOSS")) : null),
                e.flying ? t("volant") : t("au sol"),
                num(e.hp),
                num(e.damage),
                num(e.speed),
                e.attacks.map((a) => loc(a)).join(", ") || "—",
                num(e.placed),
                e.levels.map((id) => levelName.get(id) ?? id).join(", ") || t("raids et événements"),
            ]),
        ),
    ];
}

function wikiPowers(w, q) {
    const levelName = new Map(w.levels.map((l) => [l.id, loc(l)]));
    return wikiTable(
        [[t("Pouvoir")], [t("Effet")], [t("Énergie"), 1], [t("Recharge (s)"), 1], [t("Obtenu dans")]],
        w.powers
            .filter((p) => !q || fold(loc(p)).includes(q))
            .map((p) => [h("b", {}, loc(p)), loc(p, "description"), num(p.energy), num(p.cooldown), p.levels.map((id) => levelName.get(id) ?? id).join(", ") || "—"]),
    );
}

function wikiMechanics(w, q) {
    return [
        h("p", { class: "hint" }, t("Les objets de l'éditeur de niveaux et leur place dans la campagne.")),
        wikiTable(
            [[t("Mécanique")], [t("Famille")], [t("Rôle")], [t("Niveaux"), 1], [t("Placés"), 1]],
            w.mechanics
                .filter((m) => !q || fold(tn(m.name)).includes(q))
                .sort((a, b) => b.placed - a.placed)
                .map((m) => [h("b", {}, tn(m.name)), tn(m.category), tn(m.help), num(m.levels), num(m.placed)]),
        ),
    ];
}

function wikiAchievements(w, q) {
    const list = w.achievements.filter((a) => !q || fold(loc(a)).includes(q) || fold(loc(a, "description")).includes(q));
    return [
        wikiFigures([[w.achievements.length, t("succès")], [w.achievements.reduce((s, a) => s + a.stars, 0), t("étoiles")]]),
        w.achievement_categories
            .map((c) => [c, list.filter((a) => a.category === c.id)])
            .filter(([, l]) => l.length)
            .map(([c, l]) =>
                box(
                    loc(c),
                    wikiTable(
                        [[t("Succès")], [t("Condition")], [t("Étoiles"), 1], [t("Joueurs"), 1]],
                        l.map((a) => [h("b", {}, loc(a)), loc(a, "description"), "★".repeat(a.stars), [num(a.holders), " ", h("span", { class: "hint" }, pct(a.holders, w.players))]]),
                    ),
                ),
            ),
    ];
}

async function pageWiki(tab = "", params, rest = []) {
    const current = WIKI_TABS.some(([k]) => k === tab) ? tab : "";
    const q = params.get("q") ?? "";
    const body = h("div", { class: "main" }, h("p", { class: "hint" }, t("Chargement…")));
    const qIn = h("input", { type: "search", value: q, maxlength: 40, "aria-label": t("Rechercher dans le wiki") });
    qIn.addEventListener("change", () => (location.hash = `#/wiki${current ? "/" + current : ""}?q=${encodeURIComponent(qIn.value.trim())}`));
    render(
        "one",
        h(
            "div",
            { class: "main" },
            h("div", { class: "toolbar" }, h("h1", {}, t("Wiki")), h("label", { class: "search", style: "max-width:320px" }, "🔍", qIn)),
            h("div", { class: "tabs", role: "tablist" }, WIKI_TABS.map(([k, l]) => h("button", { type: "button", role: "tab", class: k === current ? "on" : "", "aria-selected": String(k === current), onclick: () => (location.hash = k ? `#/wiki/${k}` : "#/wiki") }, t(l)))),
            body,
        ),
    );
    try {
        // L'Outremonde has its own pages and its own data (outremonde.js); the search field searches all of it.
        if (current === "outremonde") return fill(body, await wikiOutremonde({ get, box, wikiTable, wikiFigures, signedIn: () => !!me }, rest, params));
        wikiData ??= await get("/web/wiki");
        const f = fold(q);
        const w = wikiData;
        fill(
            body,
            current === "ennemis" ? wikiEnemies(w, f, params.get("tri") ?? "")
            : current === "pouvoirs" ? wikiPowers(w, f)
            : current === "mecaniques" ? wikiMechanics(w, f)
            : current === "succes" ? wikiAchievements(w, f)
            : wikiCampaign(w, f),
        );
    } catch (e) {
        fill(body, failed(e));
    }
}

// ------------------------------------------------------------------ router

/** `layout`: "one" (a column), "two" (filters, then the page) or "right" (the page, then a column on the right). */
function render(layout, ...parts) {
    app.className = "page " + layout;
    fill(app, parts);
}

function navOn(r) {
    for (const a of document.querySelectorAll("#nav a")) a.classList.toggle("on", a.dataset.r === r);
}

async function route() {
    const [path, qs] = location.hash.replace(/^#\/?/, "").split("?");
    const parts = path.split("/").filter(Boolean).map(decodeURIComponent);
    const params = new URLSearchParams(qs ?? "");
    navOn(parts[0] ?? "");
    window.scrollTo(0, 0);
    switch (parts[0]) {
        case "niveaux":
            return pageLevels(params);
        case "niveau":
            return pageLevel(parts[1], parts[2]);
        case "classements":
            return pageRankings(parts[1], params);
        case "createurs":
            return pageCreators(params);
        case "joueur":
            return pageProfile(parts[1]);
        case "forum":
            return parts[1] ? pageCategory(parts[1]) : pageForum();
        case "sujet":
            return pageTopic(parts[1]);
        case "moi":
            return pageMe(parts[1] ?? "");
        case "wiki":
            return pageWiki(parts[1] ?? "", params, parts.slice(2));
        default:
            return pageHome();
    }
}

async function start() {
    await initI18n();
    translatePage();
    document.getElementById("logoSpr").append(spr("relic", 1));
    const foot = document.getElementById("footRun");
    foot.append(h("span", { class: "chaser" }, spr("dragonnet_givre", 1, "flip")), h("span", { class: "runner" }, spr("nova_run", 1.1)));
    const q = document.getElementById("q");
    q.addEventListener("keydown", (e) => e.key === "Enter" && (location.hash = "#/niveaux?q=" + encodeURIComponent(q.value.trim())));
    // The game's link « Ouvrir mon compte sur le site »: #web=<single-use token>, swapped for the site's session.
    const link = location.hash.match(/^#web=([A-Za-z0-9_-]{20,64})$/);
    if (link) {
        history.replaceState(null, "", location.pathname + "#/moi");
        try {
            me = (await api("POST", "/web/session", { token: link[1] })).data;
            toast(t("Connecté depuis le jeu : bienvenue, {0} !", me.player.username));
        } catch (e) {
            toast(e.message);
        }
    }
    await refreshMe();
    window.addEventListener("hashchange", route);
    route();
    // The game's state and the counters stay fresh while the page is open.
    setInterval(() => document.visibilityState === "visible" && me && refreshMe(), 60000);
}

start();
