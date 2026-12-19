// Public rankings of COSMIC PLATFORMER (/site/classements.html): no account, read only. The campaign's levels (best
// verified times), the players (cosmic points), the EXTRÊME levels (the server's race score) and the online levels
// (verified replays). Every number comes from the public API of this origin; nothing is invented when it is empty.

import { h, fill } from "./dom.js";
import { initI18n, switchLanguage, t, tn, num, when, translatePage, language } from "./i18n.js";

const API = "/api/v1";
// shortcut: the campaign's planet order is copied from data/planets (their « unlock » chain); a new planet falls
// at the end, alphabetically, until /meta gives an order of its own.
const PLANETS = ["sylvanox", "pyralis", "glacior", "noyau", "confins", "drakonys", "aethra"];
const COLORS = { sylvanox: "#39f0d8", pyralis: "#ff8a3d", glacior: "#a8e0ff", noyau: "#ffd98a", confins: "#ff7a6a", drakonys: "#ffb04a", aethra: "#c9a2ff" };

const picker = document.getElementById("picker");
const board = document.getElementById("board");
let meta = null;

async function get(path) {
    const r = await fetch(API + path, { headers: { accept: "application/json" } });
    const body = await r.json().catch(() => null);
    if (!r.ok || !body?.ok) throw new Error(body?.error?.message ?? `HTTP ${r.status}`);
    return body.data;
}

const levels = async () => (meta ??= await get("/meta")).levels.filter((l) => l.ranking_enabled);

function time(ms) {
    if (typeof ms !== "number" || !Number.isFinite(ms)) return "—";
    const m = Math.floor(ms / 60000), s = Math.floor((ms % 60000) / 1000), c = Math.floor((ms % 1000) / 10);
    return `${m}:${String(s).padStart(2, "0")}.${String(c).padStart(2, "0")}`;
}

/** A country code as its flag (never a place more precise than the country, and only when the player shows it). */
function flag(cc) {
    if (!/^[A-Z]{2}$/.test(cc ?? "")) return null;
    return h("span", { class: "flag", title: cc, "aria-label": cc }, String.fromCodePoint(...[...cc].map((c) => 0x1f1a5 + c.charCodeAt(0))));
}

function hue(s) {
    let x = 0;
    for (const c of String(s)) x = (x * 31 + c.charCodeAt(0)) % 360;
    return x;
}

function avatar(p, big = false) {
    const cls = big ? "av big" : "av";
    if (p?.avatar_url?.startsWith("/api/")) return h("img", { class: cls, src: p.avatar_url, alt: "", loading: "lazy" });
    const name = p?.username ?? "?";
    return h("span", { class: cls, style: `--h:${hue(name)}`, "aria-hidden": "true" }, name.slice(0, 1).toUpperCase());
}

/** The top three on their steps (2, 1, 3), the rest in rows. `value(e)`: the big number, `extra(e)`: a small line. */
function ranking(entries, value, extra = () => null, empty = t("Personne n'est encore classé ici.")) {
    if (!entries.length) return h("div", { class: "empty" }, h("span", { class: "empty-ico", "aria-hidden": "true" }, "✧"), h("p", {}, empty));
    const top = entries.slice(0, 3);
    const steps = [top[1], top[0], top[2]].filter(Boolean);
    const podium = h(
        "ol",
        { class: "podium", "aria-label": t("Podium") },
        steps.map((e) =>
            h(
                "li",
                { class: `step r${e.rank}`, value: e.rank },
                h("span", { class: "medal", "aria-hidden": "true" }, String(e.rank)),
                avatar(e.player, true),
                h("span", { class: "who" }, e.player?.username ?? t("Joueur masqué"), " ", flag(e.player?.country_code)),
                h("strong", { class: "val" }, value(e)),
                extra(e) ? h("span", { class: "sub" }, extra(e)) : null,
                h("span", { class: "plinth", "aria-hidden": "true" }),
            ),
        ),
    );
    const rest = entries.slice(3);
    return [
        podium,
        rest.length
            ? h(
                  "ol",
                  { class: "rows", start: 4 },
                  rest.map((e) =>
                      h(
                          "li",
                          { class: "row", value: e.rank },
                          h("span", { class: "rank" }, String(e.rank)),
                          avatar(e.player),
                          h("span", { class: "who" }, e.player?.username ?? t("Joueur masqué"), " ", flag(e.player?.country_code)),
                          h("span", { class: "sub" }, extra(e) ?? ""),
                          h("strong", { class: "val" }, value(e)),
                      ),
                  ),
              )
            : null,
    ];
}

function head(title, kicker, color, note) {
    return h(
        "header",
        { class: "board-head", style: color ? `--c:${color}` : null },
        kicker ? h("span", { class: "kicker" }, kicker) : null,
        h("h2", {}, title),
        note ? h("p", { class: "dim small" }, note) : null,
    );
}

function chip(label, active, href, color, sub) {
    return h(
        "a",
        { class: "chip" + (active ? " on" : ""), href, style: color ? `--c:${color}` : null, "aria-current": active ? "true" : null },
        h("span", { class: "chip-label" }, label),
        sub ? h("span", { class: "chip-sub" }, sub) : null,
    );
}

function failed(e) {
    fill(board, h("div", { class: "empty" }, h("span", { class: "empty-ico", "aria-hidden": "true" }, "⚠"), h("p", {}, t("Le serveur ne répond pas pour l'instant."), " ", h("span", { class: "dim small" }, e.message))));
}

// ---------------------------------------------------------------- campaign

async function campaign(id) {
    const list = (await levels()).filter((l) => !l.extreme);
    const planets = [...new Set(list.map((l) => l.planet_id))].sort((a, b) => (PLANETS.indexOf(a) + 1 || 99) - (PLANETS.indexOf(b) + 1 || 99) || a.localeCompare(b));
    const level = list.find((l) => l.id === id) ?? list[0];
    if (!level) return fill(picker), fill(board, ranking([], () => "", null, t("Aucun niveau classé pour l'instant.")));
    fill(
        picker,
        planets.map((p) => {
            const ofPlanet = list.filter((l) => l.planet_id === p).sort((a, b) => a.order - b.order);
            return h(
                "div",
                { class: "planet", style: `--c:${COLORS[p] ?? "#8ca0b9"}` },
                h("span", { class: "planet-name" }, h("span", { class: "orb", "aria-hidden": "true" }), tn(ofPlanet[0].planet_name || p)),
                h("div", { class: "chips" }, ofPlanet.map((l) => chip(tn(l.name), l.id === level.id, `#/campagne/${l.id}`, COLORS[p]))),
            );
        }),
    );
    const data = await get(`/leaderboards/level/${encodeURIComponent(level.id)}?limit=50`);
    fill(
        board,
        head(tn(level.name), tn(level.planet_name || level.planet_id), COLORS[level.planet_id], t("Meilleur temps de chaque joueur sur la version actuelle du niveau.")),
        ranking(data.entries, (e) => time(e.time_ms), (e) => (e.achieved_at ? when(e.achieved_at) : null)),
    );
}

// ---------------------------------------------------------------- players

async function players() {
    fill(picker);
    const data = await get("/leaderboards/global?limit=50");
    fill(
        board,
        head(t("Points cosmiques"), t("Tous les niveaux classés"), "#ffd98a", t("Chaque niveau rapporte jusqu'à 1 000 points : le record du monde vaut 1 000, les autres temps en proportion.")),
        ranking(data.entries, (e) => t("{0} pts", e.points), (e) => t("{0} niveaux · {1}", e.levels_completed, time(e.total_time_ms))),
    );
}

// ---------------------------------------------------------------- EXTRÊME

async function extreme(key) {
    const [official, online] = await Promise.all([levels().then((l) => l.filter((x) => x.extreme)), get("/community/levels?sort=popular&extreme=1&limit=50").then((d) => d.levels)]);
    const items = [
        ...official.map((l) => ({ key: `o:${l.id}`, kind: "official", id: l.id, title: tn(l.name), sub: tn(l.planet_name || l.planet_id), color: COLORS[l.planet_id] })),
        ...online.map((l) => ({ key: `c:${l.id}`, kind: "community", id: l.id, title: l.title, sub: t("par {0}", l.author?.username ?? "?"), color: "#ff4d6d" })),
    ];
    const item = items.find((i) => i.key === key) ?? items[0];
    fill(picker, items.length ? h("div", { class: "chips wide" }, items.map((i) => chip(i.title, i === item, `#/extreme/${i.key}`, i.color, i.sub))) : null);
    if (!item) return fill(board, ranking([], () => "", null, t("Aucun niveau EXTRÊME publié pour l'instant.")));
    const data = await get(`/races/board?kind=${item.kind}&level_id=${encodeURIComponent(item.id)}`);
    const v = data.verifier;
    fill(
        board,
        head(item.title, t("EXTRÊME · une seule vie"), item.color, t("Classé à la progression calculée par le serveur depuis le replay : parcours, boss, vagues. 100 % : niveau terminé.")),
        h(
            "div",
            { class: "facts" },
            h("span", {}, t("{0} participants", data.race.participants)),
            v?.player ? h("span", { class: "gold" }, t("Vérifié par {0}", v.player.username), " · ", when(v.at)) : h("span", {}, t("Personne ne l'a encore terminé")),
        ),
        ranking(data.ranking, (e) => `${num(e.score, 1)} %`, (e) => (e.finished ? t("Terminé en {0}", time(e.time_ms)) : t("{0} boss vaincus", e.bosses_beaten ?? 0))),
    );
}

// ---------------------------------------------------------------- online

async function online(id) {
    const list = (await get("/community/levels?sort=popular&limit=24")).levels.filter((l) => !l.extreme);
    const level = list.find((l) => l.id === id) ?? list[0];
    fill(
        picker,
        list.length
            ? h(
                  "div",
                  { class: "cards" },
                  list.map((l) =>
                      h(
                          "a",
                          { class: "card" + (l === level ? " on" : ""), href: `#/en-ligne/${l.id}`, "aria-current": l === level ? "true" : null },
                          h("img", { src: l.thumbnail_url, alt: "", loading: "lazy" }),
                          h("span", { class: "card-title" }, l.title),
                          h("span", { class: "card-sub" }, t("par {0}", l.author?.username ?? "?"), l.rating?.average ? ` · ★ ${num(l.rating.average, 1)}` : ""),
                      ),
                  ),
              )
            : null,
    );
    if (!level) return fill(board, ranking([], () => "", null, t("Aucun niveau en ligne publié pour l'instant.")));
    const data = await get(`/community/levels/${encodeURIComponent(level.id)}/leaderboard`);
    fill(
        board,
        head(level.title, t("Niveau en ligne · par {0}", level.author?.username ?? "?"), "#39f0d8", t("Temps dont le replay a été vérifié par le serveur, version actuelle du niveau.")),
        ranking(data.entries, (e) => time(e.time_ms), (e) => (e.deaths ? t("{0} chutes", e.deaths) : t("sans chute"))),
    );
}

// ---------------------------------------------------------------- routing

const TABS = { campagne: campaign, joueurs: players, extreme, "en-ligne": online };

async function route() {
    const [, tab = "campagne", ...rest] = location.hash.split("/");
    const name = TABS[tab] ? tab : "campagne";
    for (const a of document.querySelectorAll("#tabs a")) a.setAttribute("aria-current", a.dataset.tab === name ? "page" : "false");
    board.classList.add("loading");
    try {
        await TABS[name](decodeURIComponent(rest.join("/")));
    } catch (e) {
        failed(e);
    } finally {
        board.classList.remove("loading");
    }
}

await initI18n();
translatePage();
document.title = t("COSMIC PLATFORMER · Classements");
const langButton = document.getElementById("lang");
langButton.textContent = language() === "fr" ? "EN" : "FR";
langButton.lang = language() === "fr" ? "en" : "fr";
langButton.setAttribute("aria-label", language() === "fr" ? "English" : "Français");
langButton.addEventListener("click", switchLanguage);
addEventListener("hashchange", route);
route();
