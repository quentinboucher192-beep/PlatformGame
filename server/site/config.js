// 2.178 Config: the secret relics that open each campaign planet and level (GET/PUT /site/config/unlocks). An empty
// field is the game's own number; the games read the changes at their next connection, with no new version.
// 2.216: two more tabs, the bosses and guardians (bosses.js) and the shop prices of L'Outremonde.

import { ApiError, api, errorText } from "./api.js";
import { renderBosses } from "./bosses.js";
import { fill, h } from "./dom.js";
import { t, tn, when } from "./i18n.js";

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

const TABS = () => [
    ["relics", t("Reliques"), async (box, ctx) => render(box, await api("GET", "/config/unlocks"), ctx)],
    ["bosses", t("Boss et gardiens"), renderBosses],
    ["prices", t("Prix des boutiques"), async (box, ctx) => renderPrices(box, await api("GET", "/config/prices"), ctx)],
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
