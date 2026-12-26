// 2.178 Config: the secret relics that open each campaign planet and level (GET/PUT /site/config/unlocks). An empty
// field is the game's own number; the games read the changes at their next connection, with no new version.
// 2.216: two more tabs, the bosses and guardians (bosses.js) and the shop prices of L'Outremonde.
// 2.217: the room comments sent from the game's admin mode, with their follow-up (read-only).
// 2.219: each comment shows its steps (sent, read, being done, fixed) and draws its rooms on the map of the wiki.

import { ApiError, api, errorText } from "./api.js";
import { renderBosses } from "./bosses.js";
import { fill, h } from "./dom.js";
import { language, t, tn, when } from "./i18n.js";
import { omLoader } from "./outremonde-data.js";

function field(key, item, inputs) {
    const input = h("input", {
        type: "number",
        min: "0",
        max: "999",
        step: "1",
        inputmode: "numeric",
        class: "relics-input",
        value: item.relics ?? "",
        placeholder: String(item.default),
        "aria-label": t("Reliques pour {0} (vide : {1}, la valeur du jeu)", item.name, item.default),
    });
    inputs.push({ key, input, before: item.relics });
    return input;
}

function note(item) {
    return h(
        "span",
        { class: "dim small" },
        t("Jeu : {0}", item.default),
        item.updated_by ? " · " + t("changé par {0} le {1}", item.updated_by, when(item.updated_at)) : "",
    );
}

function render(main, data, ctx) {
    const inputs = [];
    const status = h("p", { class: "status-line", role: "status" });
    const save = h("button", { type: "submit", class: "button primary" }, t("Enregistrer"));
    const form = h(
        "form",
        { class: "config-form" },
        data.planets.map((p) =>
            h(
                "section",
                { class: "card config-planet" },
                h("h2", {}, h("label", {}, p.name, " ", field("planet:" + p.id, p, inputs), " ", t("reliques")), " ", note(p)),
                h(
                    "ul",
                    { class: "config-levels" },
                    p.levels.map((l) =>
                        h(
                            "li",
                            {},
                            h("span", { class: "config-level-name" }, l.name),
                            l.first
                                ? h("span", { class: "dim" }, t("s'ouvre avec la planète"))
                                : [h("label", {}, field("level:" + l.id, l, inputs), " ", t("reliques")), " ", note(l)],
                        ),
                    ),
                ),
            ),
        ),
        h("div", { class: "config-actions" }, save, status),
    );
    form.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const changes = {};
        for (const { key, input, before } of inputs) {
            const raw = input.value.trim();
            const now = raw === "" ? null : Number(raw);
            if (now !== null && !(Number.isInteger(now) && now >= 0 && now <= 999)) {
                status.textContent = t("Un nombre entier entre 0 et 999, ou vide pour la valeur du jeu.");
                input.focus();
                return;
            }
            if (now !== before) changes[key] = now;
        }
        if (Object.keys(changes).length === 0) {
            status.textContent = t("Rien n'a changé.");
            return;
        }
        save.disabled = true;
        status.textContent = t("Enregistrement…");
        try {
            const fresh = await api("PUT", "/config/unlocks", changes);
            render(main, fresh, ctx);
            main.querySelector(".config-actions .status-line").textContent = t("Enregistré : les jeux le liront à leur prochaine connexion.");
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            status.textContent = errorText(e);
            save.disabled = false;
        }
    });
    fill(
        main,
        h(
            "p",
            { class: "dim" },
            t("Reliques secrètes à trouver pour débloquer chaque planète et chaque niveau de la campagne (bouton « Débloquer » du jeu). Vide : la valeur du jeu. Chaque changement va au Journal."),
        ),
        form,
    );
}

// 2.216: the shop prices of L'Outremonde (GET/PUT /site/config/prices). An empty field is the world's price; every game
// takes the change at once (content stamp) and keeps it for offline play.
function renderPrices(box, data, ctx) {
    const inputs = [];
    const status = h("p", { class: "status-line", role: "status" });
    const save = h("button", { type: "submit", class: "button primary" }, t("Enregistrer"));
    const form = h(
        "form",
        { class: "config-form" },
        data.shops.map((s) =>
            h(
                "section",
                { class: "card config-planet" },
                h("h2", {}, tn(s.name)),
                h(
                    "ul",
                    { class: "config-levels" },
                    s.articles.map((a) => {
                        const input = h("input", {
                            type: "number",
                            min: "1",
                            max: "99999",
                            step: "1",
                            inputmode: "numeric",
                            class: "relics-input",
                            value: a.price ?? "",
                            placeholder: String(a.default),
                            "aria-label": t("Prix de {0} (vide : {1}, celui du monde)", tn(a.name), a.default),
                        });
                        inputs.push({ id: a.id, input, before: a.price });
                        return h(
                            "li",
                            {},
                            h("span", { class: "config-level-name" }, tn(a.name)),
                            h("label", {}, input, " ", t("éclats")),
                            " ",
                            h("span", { class: "dim small" }, t("Monde : {0}", a.default), a.updated_by ? " · " + t("changé par {0} le {1}", a.updated_by, when(a.updated_at)) : ""),
                        );
                    }),
                ),
            ),
        ),
        h("div", { class: "config-actions" }, save, status),
    );
    form.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const changes = {};
        for (const { id, input, before } of inputs) {
            const raw = input.value.trim();
            const now = raw === "" ? null : Number(raw);
            if (now !== null && !(Number.isInteger(now) && now >= 1 && now <= 99999)) {
                status.textContent = t("Un prix entier entre 1 et 99 999 éclats, ou vide pour celui du monde.");
                input.focus();
                return;
            }
            if (now !== before) changes[id] = now;
        }
        if (Object.keys(changes).length === 0) {
            status.textContent = t("Rien n'a changé.");
            return;
        }
        save.disabled = true;
        status.textContent = t("Enregistrement…");
        try {
            renderPrices(box, await api("PUT", "/config/prices", changes), ctx);
            box.querySelector(".config-actions .status-line").textContent = t("Enregistré : chaque jeu en ligne prend ces prix tout de suite et les garde hors ligne.");
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            status.textContent = errorText(e);
            save.disabled = false;
        }
    });
    fill(box, h("p", { class: "dim" }, t("Prix des boutiques de l'Outremonde, en éclats. Vide : le prix du monde. Chaque changement va au Journal.")), form);
}

// 2.217: the remarks sent from the game's admin mode, newest first, each with how far its handling went (read from the
// developer's follow-up, server/src/outremondeComments.ts). Read-only here: the remark is written in the game.
// 2.219: the steps of its handling one after the other, the one reached marked; its rooms (its own, then those of the
// same kind changed with it) drawn on the map of the world online — the wiki's, the same pictures as the game — each
// room a button that takes the map there. A map is made when its card comes into view.
const STATUS = () => ({ lu: t("Lu"), en_cours: t("En cours"), corrige: t("Corrigé"), ecarte: t("Pas retenu") });

/** The wiki's own GETs (public, /api/v1/web/…): its catalogue of L'Outremonde, kept while the site is open. */
const webGet = async (path, fresh = false) => {
    const r = await fetch("/api/v1" + path, { headers: { accept: "application/json" }, credentials: "same-origin", cache: fresh ? "reload" : "default" });
    const j = await r.json().catch(() => null);
    if (!r.ok || !j?.ok) throw new Error(j?.error?.message ?? t("Erreur {0}", r.status));
    return j.data;
};
let wiki = null;

function steps(s) {
    const order = ["envoye", "lu", "en_cours", s?.status === "ecarte" ? "ecarte" : "corrige"];
    const names = { envoye: t("Envoyé"), lu: t("Lu"), en_cours: t("En cours"), corrige: s?.version ? t("Corrigé dans la {0}", s.version) : t("Corrigé"), ecarte: t("Pas retenu") };
    const reached = order.indexOf(s ? s.status : "envoye");
    return h(
        "ol",
        { class: "cc-steps", "aria-label": t("Avancement") },
        order.map((k, i) => h("li", { class: i < reached ? "done" : i === reached ? "now" : "todo", "aria-current": i === reached ? "step" : null }, names[k])),
    );
}

/** The rooms of a comment on the map: a button per room, the map opened on the first. */
function roomsOnMap(card, ids, s) {
    const box = h("div", { class: "cc-rooms" }, h("p", { class: "dim small" }, t("Chargement de la carte…")));
    const seen = new IntersectionObserver((entries) => {
        if (!entries.some((e) => e.isIntersecting)) return;
        seen.disconnect();
        drawRooms(box, ids, s).catch((e) => fill(box, h("p", { class: "error", role: "alert" }, t("La carte n'a pas pu être chargée : {0}", e?.message ?? String(e)))));
    });
    requestAnimationFrame(() => seen.observe(card));
    return box;
}

async function drawRooms(box, ids, s) {
    wiki ??= omLoader(webGet);
    const [index, { createMap }, art] = await Promise.all([wiki.index(), import("./outremonde-carte.js"), import("./outremonde-art.js")]);
    const en = language() === "en";
    const loc = (o, k = "name") => (en && o?.[k + "_en"]) || o?.[k] || "";
    const open = index.regions.filter((g) => g.open);
    const rooms = new Map((await Promise.all(open.map((g) => wiki.rooms(g.id)))).flat().map((r) => [r.id, r]));
    const creatures = new Map(index.creatures.map((c) => [c.id, c]));
    const label = (o) => (o.t === "enemy" ? loc(creatures.get(o.id)) || o.id : loc(index.types?.[o.t]) || o.t);
    const known = ids.filter((id) => rooms.has(id));
    const where = h("p", { class: "small", "aria-live": "polite" });
    const buttons = [];
    const map = createMap({
        index,
        art,
        loc,
        label,
        load: async (id) => ({ map: await wiki.map(id), rooms: [...rooms.values()].filter((r) => r.region === id) }),
        onError: (_id, e) => fill(where, h("span", { class: "error" }, t("La carte n'a pas pu être chargée : {0}", e?.message ?? String(e)))),
        onPick: (_thing, room) => {
            for (const b of buttons) b.setAttribute("aria-pressed", room && b.dataset.room === room.id ? "true" : "false");
            fill(where, room ? [h("strong", {}, loc(room)), ` (${room.id})`] : "");
        },
    });
    buttons.push(
        ...known.map((id, i) =>
            h("button", { type: "button", class: "button ghost small", "aria-pressed": "false", dataset: { room: id }, onclick: () => map.open(rooms.get(id)) }, i === 0 ? t("{0} (la salle commentée)", id) : id),
        ),
    );
    // Whether the map shows the room fixed: the world online is the version that brings the fix, or a later one.
    const v = (x) => String(x ?? "").split(".").map(Number);
    const online = (want) => { const [a, b] = [v(index.game_version), v(want)]; for (let i = 0; i < 3; i++) if (a[i] !== b[i]) return a[i] > b[i]; return true; };
    const late = s?.status === "corrige" ? (s.version && !online(s.version) ? t("La correction arrive avec la version {0} : tant qu'elle n'est pas en ligne, la carte montre la salle d'avant.", s.version) : "")
        : s?.status === "ecarte" ? "" : t("Pas encore corrigé : la carte montre la salle telle qu'elle est aujourd'hui.");
    fill(
        box,
        h("p", { class: "small" }, t("Carte du monde en ligne (version {0}), dessinée avec les images du jeu : la salle choisie est encadrée.", index.game_version)),
        late ? h("p", { class: "small warn" }, late) : null,
        known.length < ids.length ? h("p", { class: "small dim" }, t("Pas sur la carte en ligne : {0}", ids.filter((id) => !rooms.has(id)).join(", "))) : null,
        h("div", { class: "cc-room-buttons", role: "group", "aria-label": t("Salles concernées") }, buttons),
        map.el,
        where,
        h("p", { class: "dim small" }, t("Glisser ou flèches : se déplacer ; molette ou + et − : zoomer ; un clic sur un objet dit ce que c'est.")),
    );
    if (known.length) map.open(rooms.get(known[0]));
}

function renderComments(box, data) {
    const intro = h("p", { class: "dim" }, t("Les commentaires envoyés du mode admin du jeu (pause › Carte › Mode admin › « Commenter cette salle »), avec l'avancement de leur traitement."));
    if (data.comments.length === 0) return fill(box, intro, h("p", {}, t("Aucun commentaire pour l'instant.")));
    const en = language() === "en";
    const labels = STATUS();
    fill(
        box,
        intro,
        h(
            "ul",
            { class: "config-comments" },
            data.comments.map((c) => {
                const s = c.suivi;
                const note = s ? (en && s.note.en ? s.note.en : s.note.fr || s.note.en) : "";
                const ids = [...new Set([c.room, ...(s?.rooms ?? [])])];
                const card = h(
                    "li",
                    { class: "card config-comment" },
                    h(
                        "div",
                        { class: "config-comment-head" },
                        h("strong", {}, t("Salle {0}", c.room)),
                        h("span", { class: "config-comment-status " + (s ? s.status : "envoye") }, s ? labels[s.status] : t("Envoyé, pas encore lu")),
                        h("span", { class: "dim small" }, t("par {0}, version {1}, le {2}", c.by, c.version, when(c.at))),
                    ),
                    h("p", { class: "config-comment-text" }, c.text),
                    steps(s),
                    note ? h("p", { class: "config-comment-note" }, h("strong", {}, t("Ce qui est fait :")), " ", note) : null,
                    s && s.rooms.length ? h("p", { class: "small dim" }, t("Changé aussi dans les salles du même genre : {0}", s.rooms.join(", "))) : null,
                );
                card.append(roomsOnMap(card, ids, s));
                return card;
            }),
        ),
    );
}

const TABS = () => [
    ["relics", t("Reliques"), async (box, ctx) => render(box, await api("GET", "/config/unlocks"), ctx)],
    ["bosses", t("Boss et gardiens"), renderBosses],
    ["prices", t("Prix des boutiques"), async (box, ctx) => renderPrices(box, await api("GET", "/config/prices"), ctx)],
    ["comments", t("Commentaires des salles"), async (box) => renderComments(box, await api("GET", "/config/comments"))],
];
let tab = "relics";

export async function renderConfig(main, ctx) {
    const box = h("div", { class: "config-tab" });
    const show = async (id) => {
        tab = id;
        for (const b of bar.querySelectorAll("button")) b.setAttribute("aria-selected", b.dataset.tab === id ? "true" : "false");
        fill(box, h("p", { class: "dim" }, t("Chargement…")));
        try {
            await TABS().find(([k]) => k === id)[2](box, ctx);
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            fill(box, h("p", { class: "error", role: "alert" }, errorText(e)));
        }
    };
    const bar = h(
        "div",
        { class: "config-tabs", role: "tablist" },
        TABS().map(([id, label]) => h("button", { type: "button", role: "tab", class: "button ghost", dataset: { tab: id }, onclick: () => show(id) }, label)),
    );
    fill(main, h("section", { class: "config-page" }, h("h1", {}, t("Config")), bar, box));
    await show(tab);
}
