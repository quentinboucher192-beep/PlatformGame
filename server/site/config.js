// 2.178 Config: the secret relics that open each campaign planet and level (GET/PUT /site/config/unlocks). An empty
// field is the game's own number; the games read the changes at their next connection, with no new version.

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { t, when } from "./i18n.js";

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
            "section",
            { class: "config-page" },
            h("h1", {}, t("Config")),
            h(
                "p",
                { class: "dim" },
                t("Reliques secrètes à trouver pour débloquer chaque planète et chaque niveau de la campagne (bouton « Débloquer » du jeu). Vide : la valeur du jeu. Chaque changement va au Journal."),
            ),
            form,
        ),
    );
}

export async function renderConfig(main, ctx) {
    fill(main, h("p", { class: "dim" }, t("Chargement…")));
    render(main, await api("GET", "/config/unlocks"), ctx);
}
