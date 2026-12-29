// 2.178 Config: the secret relics that open each campaign planet and level (GET/PUT /site/config/unlocks). An empty
// field is the game's own number; the games read the changes at their next connection, with no new version.
// 2.216: two more tabs, the bosses and guardians (bosses.js) and the shop prices of L'Outremonde.
// 2.220: one more, the force of L'Outremonde's creatures by distance from the Seuil.
// 2.235: one more, the settings of Nova's forms (every number of each form, with its origin).
// 2.223: the creatures with their pictures, the attacks lent by another creature, the preview of each attack.
// 2.217: the room comments sent from the game's admin mode, with their follow-up (read-only).
// 2.219: each comment shows its steps (sent, read, being done, fixed) and draws its rooms on the map of the wiki.

import { ApiError, api, errorText } from "./api.js";
import { attackIcon, showPreview } from "./attack-preview.js";
import { picker, renderBosses } from "./bosses.js";
import { fill, h } from "./dom.js";
import { N_, language, t, tn, when } from "./i18n.js";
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

// 2.220: the force of L'Outremonde's creatures by their distance from the Seuil (GET/PUT /site/config/forces), by band
// of 20 rooms. An empty field is the world's percent; every game takes the change at its next visit built and keeps it
// for offline play. The bosses are set apart (« Boss et gardiens »).
function renderForces(box, data, ctx) {
    const inputs = [];
    const status = h("p", { class: "status-line", role: "status" });
    const save = h("button", { type: "submit", class: "button primary" }, t("Enregistrer"));
    const where = (b) => (b.to === null ? t("À {0} salles ou plus du Seuil", b.from) : t("À {0} à {1} salles du Seuil", b.from, b.to));
    const form = h(
        "form",
        { class: "config-form" },
        h(
            "section",
            { class: "card config-planet" },
            h("h2", {}, t("Créatures ordinaires")),
            h(
                "ul",
                { class: "config-levels" },
                data.bands.map((b) => {
                    const input = h("input", {
                        type: "number",
                        min: "0",
                        max: "300",
                        step: "1",
                        inputmode: "numeric",
                        class: "relics-input",
                        value: b.percent ?? "",
                        placeholder: String(b.default),
                        "aria-label": t("{0} : PV et coups en plus, en % (vide : {1}, celui du monde)", where(b), b.default),
                    });
                    inputs.push({ band: String(b.band), input, before: b.percent });
                    return h(
                        "li",
                        {},
                        h("span", { class: "config-level-name" }, where(b)),
                        h("label", {}, "+", input, " ", "%"),
                        " ",
                        h("span", { class: "dim small" }, t("Monde : +{0} %", b.default), b.updated_by ? " · " + t("changé par {0} le {1}", b.updated_by, when(b.updated_at)) : ""),
                    );
                }),
            ),
        ),
        h("div", { class: "config-actions" }, save, status),
    );
    form.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const changes = {};
        for (const { band, input, before } of inputs) {
            const raw = input.value.trim();
            const now = raw === "" ? null : Number(raw);
            if (now !== null && !(Number.isInteger(now) && now >= 0 && now <= 300)) {
                status.textContent = t("Un pourcentage entier entre 0 et 300, ou vide pour celui du monde.");
                input.focus();
                return;
            }
            if (now !== before) changes[band] = now;
        }
        if (Object.keys(changes).length === 0) {
            status.textContent = t("Rien n'a changé.");
            return;
        }
        save.disabled = true;
        status.textContent = t("Enregistrement…");
        try {
            renderForces(box, await api("PUT", "/config/forces", changes), ctx);
            box.querySelector(".config-actions .status-line").textContent = t("Enregistré : chaque jeu en ligne le prend à sa prochaine entrée dans l'Outremonde (ou après une chute) et le garde hors ligne.");
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            status.textContent = errorText(e);
            save.disabled = false;
        }
    });
    fill(
        box,
        h("p", { class: "dim" }, t("Plus une salle est loin du Seuil, plus ses créatures ont de PV et frappent fort : le pourcentage choisi s'ajoute aux deux, et elles attaquent moitié autant plus souvent (+50 % : attaques 25 % plus fréquentes). Vide : la valeur du monde. Les boss se règlent dans « Boss et gardiens ». Chaque changement va au Journal.")),
        form,
    );
}

// 2.235: the settings of Nova's forms in L'Outremonde (GET/PUT /site/config/formes, server/src/outremondeFormes.ts), one
// section a form, each setting with its French name and unit (below: the server gives the ids, origins and bounds), its
// value of origin and a button that gives it back. An empty field is the origin; every game takes the change at its
// next visit built and keeps it for offline play.
const FORME_NOMS = { mini: N_("Mini"), foreuse: N_("Foreuse"), boule: N_("Boule"), geante: N_("Géante"), poisson: N_("Poisson"), ressort: N_("Ressort"), ombre: N_("Ombre"), helico: N_("Hélicoptère") };
const U_NOVA = N_("× la valeur de Nova");
const U_FOIS = "×";
const U_GRAV = N_("× la gravité");
const COEURS = N_("cœurs");
const COEUR = N_("cœur");
/** The unit after a value: « 1 cœur », « 2 cœurs » (French and English take the singular below 2). */
const uniteApres = (unite, n) => (unite === COEURS && Math.abs(n) < 2 ? t(COEUR) : unite ? t(unite) : "");
const FORME_REGLAGES = {
    "mini.largeur": [N_("Largeur de la boîte"), "px"],
    "mini.hauteur": [N_("Hauteur de la boîte"), "px"],
    "mini.saut": [N_("Hauteur du saut"), "px"],
    "mini.vitesse": [N_("Vitesse (course et marche)"), U_NOVA],
    "mini.mur_x": [N_("Élan du saut de mur"), U_NOVA],
    "mini.attaque_x": [N_("Portée de l'attaque en largeur"), "px"],
    "mini.attaque_y": [N_("Portée de l'attaque en hauteur"), "px"],
    "mini.recul_x": [N_("Recul d'un coup, à l'horizontale"), U_NOVA],
    "mini.recul_y": [N_("Recul d'un coup, à la verticale"), U_NOVA],
    "mini.coups": [N_("Cœurs perdus par coup"), COEURS],
    "foreuse.largeur": [N_("Largeur de la boîte"), "px"],
    "foreuse.hauteur": [N_("Hauteur de la boîte"), "px"],
    "foreuse.vitesse": [N_("Vitesse hors de la terre"), "px/s"],
    "foreuse.marche": [N_("Vitesse au pas hors de la terre"), "px/s"],
    "foreuse.air": [N_("Contrôle en l'air"), U_NOVA],
    "foreuse.recul": [N_("Recul d'un coup"), U_NOVA],
    "foreuse.creuse": [N_("Vitesse dans la terre meuble"), "px/s"],
    "foreuse.creuse_elan": [N_("Accélération dans la terre meuble"), "px/s²"],
    "foreuse.coups": [N_("Cœurs perdus par coup"), COEURS],
    "boule.largeur": [N_("Largeur de la boîte"), "px"],
    "boule.hauteur": [N_("Hauteur de la boîte"), "px"],
    "boule.vitesse": [N_("Vitesse de pointe"), U_NOVA],
    "boule.saut": [N_("Hauteur du saut"), "px"],
    "boule.elan": [N_("Accélération (élan)"), "px/s²"],
    "boule.roule": [N_("Ralentissement en roue libre"), "px/s²"],
    "boule.frein": [N_("Freinage (poussée à l'envers)"), "px/s²"],
    "boule.air_pousse": [N_("Élan en l'air, poussée (part de celui au sol)"), U_FOIS],
    "boule.air_libre": [N_("Ralentissement en l'air sans poussée (part de celui au sol)"), U_FOIS],
    "boule.rebond_min": [N_("Vitesse minimale pour rebondir sur un mur"), "px/s"],
    "boule.rebond_garde": [N_("Part de la vitesse gardée après un rebond"), U_FOIS],
    "boule.gouttiere_poids": [N_("Poids dans une gouttière"), U_GRAV],
    "boule.gouttiere_pousse": [N_("Poussée dans une gouttière"), "px/s²"],
    "boule.gouttiere_prise": [N_("Distance à laquelle une gouttière la prend"), "px"],
    "boule.gouttiere_max": [N_("Vitesse maximale dans une gouttière (part de sa vitesse de pointe)"), U_FOIS],
    "boule.gouttiere_choc": [N_("Part de la vitesse gardée contre un obstacle dans une gouttière"), U_FOIS],
    "boule.battant": [N_("Vitesse pour ouvrir un battant"), "px/s"],
    "boule.coups": [N_("Cœurs perdus par coup"), COEURS],
    "geante.taille": [N_("Taille"), U_NOVA],
    "geante.vitesse": [N_("Vitesse (course et marche)"), U_NOVA],
    "geante.elan": [N_("Accélération"), U_NOVA],
    "geante.virage": [N_("Demi-tour"), U_NOVA],
    "geante.saut": [N_("Hauteur du saut"), "px"],
    "geante.mur_x": [N_("Élan du saut de mur"), U_NOVA],
    "geante.grimpe": [N_("Vitesse à l'échelle"), U_NOVA],
    "geante.nage": [N_("Vitesse de nage"), U_NOVA],
    "geante.attaque": [N_("Portée de l'attaque"), U_NOVA],
    "geante.degats": [N_("Dégâts de l'attaque"), U_NOVA],
    "geante.recul": [N_("Recul d'un coup"), U_NOVA],
    "geante.ecrase": [N_("Hauteur des créatures qu'elle écrase (part de la sienne)"), U_FOIS],
    "geante.brise": [N_("Portée de son poids sur les murs fissurés"), "px"],
    "geante.coups": [N_("Cœurs perdus par coup"), COEURS],
    "poisson.largeur": [N_("Largeur de la boîte"), "px"],
    "poisson.hauteur": [N_("Hauteur de la boîte"), "px"],
    "poisson.bond": [N_("Hauteur d'un bond hors de l'eau"), "px"],
    "poisson.vitesse": [N_("Vitesse hors de l'eau"), U_NOVA],
    "poisson.mur_x": [N_("Élan du saut de mur"), U_NOVA],
    "poisson.grimpe": [N_("Vitesse à l'échelle"), U_NOVA],
    "poisson.nage": [N_("Vitesse de nage"), "px/s"],
    "poisson.courant": [N_("Part d'un courant qui l'emporte"), U_FOIS],
    "poisson.brasse": [N_("Accélération d'une brasse"), "px/s²"],
    "poisson.arret": [N_("Freinage de l'eau"), "px/s²"],
    "poisson.surface": [N_("Part de son corps sous la surface"), U_FOIS],
    "poisson.coups": [N_("Cœurs perdus par coup"), COEURS],
    "ressort.largeur": [N_("Largeur de la boîte"), "px"],
    "ressort.hauteur": [N_("Hauteur de la boîte"), "px"],
    "ressort.foulee": [N_("Vitesse d'un bond"), "px/s"],
    "ressort.grimpe": [N_("Vitesse à l'échelle"), U_NOVA],
    "ressort.pas": [N_("Hauteur d'un pas"), "px"],
    "ressort.saut_court": [N_("Saut sans charge"), "px"],
    "ressort.saut_charge": [N_("Saut chargé à fond"), "px"],
    "ressort.charge": [N_("Temps d'une charge complète"), "s"],
    "ressort.mur": [N_("Hauteur d'un rebond de mur"), "px"],
    "ressort.mur_libre": [N_("Temps sans contrôle après un rebond de mur"), "s"],
    "ressort.mur_vitesse": [N_("Vitesse minimale pour rebondir sur un mur"), "px/s"],
    "ressort.mega": [N_("Hauteur du méga-rebond (Saut au moment où elle touche le sol)"), "px"],
    "ressort.mega_avant": [N_("Fenêtre du méga-rebond avant le contact"), "s"],
    "ressort.mega_apres": [N_("Fenêtre du méga-rebond après le contact"), "s"],
    "ressort.coups": [N_("Cœurs perdus par coup"), COEURS],
    "ombre.discrete": [N_("Vitesse sous laquelle les créatures ne la voient pas"), "px/s"],
    "ombre.fond": [N_("Temps avant de fondre à la lumière"), "s"],
    "ombre.coups": [N_("Cœurs perdus par coup"), COEURS],
    "helico.largeur": [N_("Largeur de la boîte"), "px"],
    "helico.hauteur": [N_("Hauteur de la boîte"), "px"],
    "helico.vitesse": [N_("Vitesse"), "px/s"],
    "helico.montee": [N_("Vitesse de montée"), "px/s"],
    "helico.montee_elan": [N_("Accélération de la montée"), U_GRAV],
    "helico.rotor": [N_("Durée de vol du rotor"), "s"],
    "helico.repos": [N_("Recharge du rotor au sol, par seconde"), "s"],
    "helico.souffle": [N_("Portée du souffle sur la poussière"), "px"],
    "helico.souffle_temps": [N_("Temps pour chasser un nuage de poussière"), "s"],
    "helico.coups": [N_("Cœurs perdus par coup"), COEURS],
};

/** A number as the site shows it (no trailing zeros, the language's decimal mark). */
function nombre(n) {
    return Number(n).toLocaleString(language(), { maximumFractionDigits: 4 });
}

function renderFormes(box, data, ctx) {
    const inputs = [];
    const status = h("p", { class: "status-line", role: "status" });
    const save = h("button", { type: "submit", class: "button primary" }, t("Enregistrer"));
    const form = h(
        "form",
        { class: "config-form" },
        data.formes.map((f) =>
            h(
                "section",
                { class: "card config-planet" },
                h("h2", {}, t(FORME_NOMS[f.forme] ?? f.forme)),
                h(
                    "ul",
                    { class: "config-levels" },
                    f.reglages.map((r) => {
                        const [nom, unite] = FORME_REGLAGES[r.id] ?? [r.id, ""];
                        const u = unite ? t(unite) : "";
                        const uo = uniteApres(unite, r.origine);
                        const input = h("input", {
                            type: "number",
                            min: String(r.min),
                            max: String(r.max),
                            step: r.entier ? "1" : "any",
                            inputmode: r.entier ? "numeric" : "decimal",
                            class: "relics-input",
                            value: r.value ?? "",
                            placeholder: String(r.origine),
                            "aria-label": t("{0} : {1} (vide : {2}, la valeur d'origine)", t(FORME_NOMS[f.forme] ?? f.forme), t(nom), nombre(r.origine)),
                        });
                        inputs.push({ id: r.id, r, input, before: r.value });
                        const reset = h(
                            "button",
                            {
                                type: "button",
                                class: "button ghost small",
                                onclick: () => {
                                    input.value = "";
                                    input.focus();
                                },
                            },
                            t("Valeur d'origine"),
                        );
                        return h(
                            "li",
                            {},
                            h("span", { class: "config-level-name" }, t(nom)),
                            h("label", {}, input, u ? " " + u : ""),
                            reset,
                            h(
                                "span",
                                { class: "dim small" },
                                t("Origine : {0}", nombre(r.origine) + (uo ? " " + uo : "")),
                                " · ",
                                t("de {0} à {1}", nombre(r.min), nombre(r.max)),
                                r.updated_by ? " · " + t("changé par {0} le {1}", r.updated_by, when(r.updated_at)) : "",
                            ),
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
        for (const { id, r, input, before } of inputs) {
            const raw = input.value.trim().replace(",", ".");
            const now = raw === "" ? null : Number(raw);
            if (now !== null && !(Number.isFinite(now) && now >= r.min && now <= r.max && (!r.entier || Number.isInteger(now)))) {
                status.textContent = r.entier
                    ? t("Un nombre entier entre {0} et {1}, ou vide pour la valeur d'origine.", nombre(r.min), nombre(r.max))
                    : t("Un nombre entre {0} et {1}, ou vide pour la valeur d'origine.", nombre(r.min), nombre(r.max));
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
            renderFormes(box, await api("PUT", "/config/formes", changes), ctx);
            box.querySelector(".config-actions .status-line").textContent = t("Enregistré : chaque jeu en ligne le prend à sa prochaine entrée dans l'Outremonde (ou après une chute) et le garde hors ligne.");
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            status.textContent = errorText(e);
            save.disabled = false;
        }
    });
    fill(
        box,
        h("p", { class: "dim" }, t("Chaque nombre qui règle une forme de Nova dans l'Outremonde : sa taille, ses vitesses, ses sauts, ce qu'un coup lui coûte… Vide : la valeur d'origine. « × la valeur de Nova » multiplie celle de Nova elle-même. Chaque changement va au Journal.")),
        form,
    );
}

// 2.217: the remarks sent from the game's admin mode, newest first, each with how far its handling went (read from the
// developer's follow-up, server/src/outremondeComments.ts). Read-only here: the remark is written in the game.
// 2.219: the steps of its handling one after the other, the one reached marked; its rooms (its own, then those of the
// same kind changed with it) drawn on the map of the world online — the wiki's, the same pictures as the game — each
// room a button that takes the map there. A map is made when its card comes into view.
// 2.222: each ordinary creature of L'Outremonde by its distance from the Seuil (GET/PUT /site/config/creatures): for
// each band of 20 rooms, its health and blows added (empty: the band's, « Force selon la distance », else the world's)
// and the attacks it may use (as the world opens them: those of « outremondeDes » ≤ the band). Bosses are set apart.
const REGIONS = () => ({ racines: t("Les Racines suspendues"), lacs: t("Les Lacs du dessous"), conduits: t("Les Conduits"), sables: t("Les Sables creux"), forge: t("La Forge noyée") });
let creatureChosen = "";

// 2.223: each creature with its picture (the wiki's, outremonde-fiches-art.js, scaled into its box), chosen as a boss
// is (bosses.js); each attack with its picture (its projectile's first frame, else the creature's attack); in each band,
// the attacks of another creature to check (« creature:attack », lent to this one: Enemy::keepAttacks), and a preview
// of any attack played from the game's own sheets (the pack's files), with its numbers.
const ATTACK_MAX = 24; // in one band (outremondeCreatures.ts)
/** The atlas's size, read from its PNG header (its IHDR): the pictures are scaled with it. */
function atlasSize(atlas) {
    const at = atlas.indexOf(",") + 1;
    const b = atob(atlas.slice(at, at + 32));
    const n = (i) => ((b.charCodeAt(i) << 24) | (b.charCodeAt(i + 1) << 16) | (b.charCodeAt(i + 2) << 8) | b.charCodeAt(i + 3)) >>> 0;
    return [n(16), n(20)];
}

/** The creature's picture, scaled down to fit a box of px × px (the atlas: --bp-atlas, set on the tab). */
function creatureIcon(art, id, px = 40) {
    const a = art.ART[`creature/${id}`];
    const box = h("span", { class: "bp-icon", "aria-hidden": "true", style: `width:${px}px;height:${px}px` });
    if (!a) return box;
    const k = Math.min(1, px / Math.max(a[2], a[3]));
    box.append(h("span", { style: `width:${a[2] * k}px;height:${a[3] * k}px;background-size:${art.size[0] * k}px ${art.size[1] * k}px;background-position:${-a[0] * k}px ${-a[1] * k}px` }));
    return box;
}

function renderCreatures(box, data, ctx, art) {
    const regions = REGIONS();
    const byId = new Map(data.creatures.map((c) => [c.id, c]));
    if (!byId.has(creatureChosen)) creatureChosen = data.creatures[0]?.id ?? "";
    box.style.setProperty("--bp-atlas", `url("${art.ATLAS}")`);
    const groups = Object.keys(regions)
        .map((r) => ({ name: regions[r], subs: [{ name: regions[r], ids: data.creatures.filter((c) => c.region === r).map((c) => c.id) }] }))
        .filter((g) => g.subs[0].ids.length);
    const editor = h("div", { class: "config-creature" });
    const pick = picker({ ART: {}, GROUPS: groups }, data.creatures, (id) => {
        creatureChosen = id;
        pick.mark(id);
        show();
    }, { icon: (id) => creatureIcon(art, id), search: t("Chercher une créature par son nom…"), empty: t("Aucune créature ne porte ce nom.") });
    /** « creature:attack » → {a, from}, or null when the catalogue has no such attack. */
    const lent = (key) => {
        const [from, id] = key.split(":");
        const a = byId.get(from)?.attacks.find((x) => x.id === id);
        return a ? { a, from: byId.get(from) } : null;
    };
    const where = (b) => (b.to === null ? t("À {0} salles ou plus du Seuil", b.from) : t("À {0} à {1} salles du Seuil", b.from, b.to));
    const show = () => {
        const c = byId.get(creatureChosen);
        if (!c) return fill(editor, h("p", { class: "dim" }, t("Aucune créature.")));
        const rows = [];
        const status = h("p", { class: "status-line", role: "status" });
        const save = h("button", { type: "submit", class: "button primary" }, t("Enregistrer"));
        const panel = h("section", { class: "card attack-panel", hidden: true, "aria-live": "polite" });
        const preview = (a, from) => () => showPreview(panel, c, a, from, data.types);
        const attackRow = (a, from, input, extra) =>
            h(
                "div",
                { class: "config-attack" },
                h("label", { class: "small" }, input, attackIcon(a, from), h("span", {}, tn(a.name), extra)),
                h("button", { type: "button", class: "button ghost small", onclick: preview(a, from), "aria-label": t("Aperçu de « {0} »", tn(a.name)) }, t("Aperçu")),
            );
        const others = Object.keys(regions)
            .map((r) => [r, data.creatures.filter((o) => o.region === r && o.id !== c.id && o.attacks.length)])
            .filter(([, list]) => list.length);
        const form = h(
            "form",
            { class: "config-form" },
            h(
                "section",
                { class: "card config-planet" },
                h("h2", { class: "bp-chosen" }, creatureIcon(art, c.id), h("span", {}, tn(c.name), " ", h("span", { class: "dim small" }, regions[c.region] ?? c.region))),
                c.attacks.length === 0 ? h("p", { class: "dim small" }, t("Cette créature n'attaque qu'au contact : coche « Choisir les attaques » pour lui en donner d'une autre.")) : null,
                h(
                    "ul",
                    { class: "config-levels" },
                    data.bands.map((b) => {
                        const set = c.set[String(b.band)] ?? null;
                        const field = (value, label) =>
                            h("input", { type: "number", min: "0", max: "300", step: "1", inputmode: "numeric", class: "relics-input", value: value ?? "", placeholder: String(b.default), "aria-label": label });
                        const pv = field(set?.pv, t("{0} : PV en plus, en % (vide : celui du palier)", where(b)));
                        const coups = field(set?.coups, t("{0} : coups en plus, en % (vide : celui du palier)", where(b)));
                        const open = (a) => (set?.attaques ? set.attaques.includes(a.id) : a.des <= b.band);
                        const boxes = c.attacks.map((a) => ({ a, input: h("input", { type: "checkbox", checked: open(a) }) }));
                        const custom = h("input", { type: "checkbox", checked: !!set?.attaques });
                        // The attacks lent by others: kept in the order checked; unchecked, a row stays (to check again).
                        const heir = new Set((set?.attaques ?? []).filter((k) => k.includes(":") && lent(k)));
                        const heirRows = new Map();
                        const sourceInputs = new Map();
                        const count = h("span", { class: "dim small" });
                        const heirList = h("div", { class: "config-heir-list" });
                        const none = h("p", { class: "dim small" }, t("Aucune attaque héritée."));
                        const setHeir = (key, on) => {
                            if (on) heir.add(key);
                            else heir.delete(key);
                            if (on && !heirRows.has(key)) {
                                const { a, from } = lent(key);
                                const input = h("input", { type: "checkbox", checked: true, onchange: () => setHeir(key, input.checked) });
                                heirRows.set(key, input);
                                heirList.append(attackRow(a, from, input, h("span", { class: "dim" }, " · " + tn(from.name))));
                            }
                            if (heirRows.has(key)) heirRows.get(key).checked = on;
                            if (sourceInputs.has(key)) sourceInputs.get(key).checked = on;
                            none.hidden = heirRows.size > 0;
                            count.textContent = `(${heir.size})`;
                        };
                        heirList.append(none);
                        for (const k of [...heir]) setHeir(k, true);
                        const sourceList = h("div", { class: "config-heir-source" });
                        const source = h(
                            "select",
                            { "aria-label": t("{0} : créature dont hériter des attaques", where(b)) },
                            h("option", { value: "" }, t("Choisir une créature…")),
                            others.map(([r, list]) => h("optgroup", { label: regions[r] }, list.map((o) => h("option", { value: o.id }, tn(o.name))))),
                        );
                        source.addEventListener("change", () => {
                            sourceInputs.clear();
                            const o = byId.get(source.value);
                            fill(
                                sourceList,
                                o
                                    ? o.attacks.map((a) => {
                                          const key = `${o.id}:${a.id}`;
                                          const input = h("input", { type: "checkbox", checked: heir.has(key), disabled: !custom.checked, onchange: () => setHeir(key, input.checked) });
                                          sourceInputs.set(key, input);
                                          return attackRow(a, o, input);
                                      })
                                    : null,
                            );
                        });
                        const sync = () => {
                            for (const x of boxes) x.input.disabled = !custom.checked;
                            for (const input of [...heirRows.values(), ...sourceInputs.values(), source]) input.disabled = !custom.checked;
                            if (!custom.checked) for (const x of boxes) x.input.checked = x.a.des <= b.band;
                        };
                        custom.addEventListener("change", sync);
                        sync();
                        rows.push({ band: String(b.band), pv, coups, custom, boxes, heir, before: set });
                        return h(
                            "li",
                            {},
                            h("span", { class: "config-level-name" }, where(b)),
                            h("label", {}, t("PV"), " +", pv, " %"),
                            " ",
                            h("label", {}, t("Coups"), " +", coups, " %"),
                            h(
                                "fieldset",
                                { class: "config-attacks" },
                                h("legend", { class: "small" }, h("label", {}, custom, " ", t("Choisir les attaques (sinon : celles du monde)"))),
                                boxes.map(({ a, input }) => attackRow(a, c, input, a.des > 0 ? h("span", { class: "dim" }, " · " + t("débloquée dès {0} salles", a.des * 20)) : null)),
                                h(
                                    "details",
                                    { class: "config-heir", open: heir.size > 0 },
                                    h("summary", { class: "small" }, t("Hériter d'une autre créature"), " ", count),
                                    h("p", { class: "dim small" }, t("Une attaque d'une autre créature, lancée par celle-ci avec ses propres animations. Coche d'abord « Choisir les attaques ».")),
                                    heirList,
                                    h("label", { class: "small config-heir-choice" }, t("Chez"), " ", source),
                                    sourceList,
                                ),
                            ),
                            set?.updated_by ? h("span", { class: "dim small" }, t("changé par {0} le {1}", set.updated_by, when(set.updated_at))) : null,
                        );
                    }),
                ),
            ),
            panel,
            h("div", { class: "config-actions" }, save, status),
        );
        form.addEventListener("submit", async (ev) => {
            ev.preventDefault();
            const bands = {};
            for (const r of rows) {
                const val = (input) => (input.value.trim() === "" ? null : Number(input.value.trim()));
                const pv = val(r.pv), coups = val(r.coups);
                for (const [n, input] of [[pv, r.pv], [coups, r.coups]])
                    if (n !== null && !(Number.isInteger(n) && n >= 0 && n <= 300)) {
                        status.textContent = t("Un pourcentage entier entre 0 et 300, ou vide pour celui du monde.");
                        input.focus();
                        return;
                    }
                const attaques = r.custom.checked ? [...r.boxes.filter((x) => x.input.checked).map((x) => x.a.id), ...r.heir] : null;
                if (attaques && attaques.length > ATTACK_MAX) {
                    status.textContent = t("Au plus {0} attaques par palier.", ATTACK_MAX);
                    r.custom.focus();
                    return;
                }
                const was = r.before ?? { pv: null, coups: null, attaques: null };
                const same = pv === was.pv && coups === was.coups && JSON.stringify(attaques) === JSON.stringify(was.attaques ?? null);
                if (!same) bands[r.band] = pv === null && coups === null && attaques === null ? null : { pv, coups, attaques };
            }
            if (Object.keys(bands).length === 0) {
                status.textContent = t("Rien n'a changé.");
                return;
            }
            save.disabled = true;
            status.textContent = t("Enregistrement…");
            try {
                renderCreatures(box, await api("PUT", "/config/creatures", { enemy: c.id, bands }), ctx, art);
                box.querySelector(".config-actions .status-line").textContent = t("Enregistré : chaque jeu en ligne le prend à sa prochaine entrée dans l'Outremonde (ou après une chute) et le garde hors ligne.");
            } catch (e) {
                if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
                status.textContent = errorText(e);
                save.disabled = false;
            }
        });
        fill(editor, form);
    };
    pick.mark(creatureChosen);
    show();
    fill(
        box,
        h("p", { class: "dim" }, t("Pour chaque créature et chaque palier de distance au Seuil : ses PV et ses coups en plus (vide : le pourcentage du palier, « Force selon la distance »), et les attaques qu'elle peut lancer, les siennes ou celles d'une autre créature. Sans choix, le monde ouvre ses attaques plus fortes à mesure qu'on s'éloigne. « Aperçu » joue une attaque avec ses chiffres. Les boss se règlent dans « Boss et gardiens ». Chaque changement va au Journal.")),
        pick.el,
        editor,
    );
}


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

/** 2.219: the rooms being changed, as the version being made has them (R2, put there by the developer); null: none. */
let apercu = null;
const loadApercu = () =>
    (apercu ??= fetch("/api/v1/site/config/comments/apercu", { headers: { accept: "application/json" }, credentials: "same-origin", cache: "no-cache" })
        .then((r) => (r.ok ? r.json() : null))
        .catch(() => null));
/** Whether version a comes after version b ("2.219.0" > "2.218.0"). */
const after = (a, b) => {
    const [x, y] = [String(a).split(".").map(Number), String(b).split(".").map(Number)];
    for (let i = 0; i < 3; i++) if (x[i] !== y[i]) return x[i] > y[i];
    return false;
};

async function drawRooms(box, ids, s) {
    wiki ??= omLoader(webGet);
    const [index, preview, { createMap }, art] = await Promise.all([wiki.index(), loadApercu(), import("./outremonde-carte.js"), import("./outremonde-art.js")]);
    const en = language() === "en";
    const loc = (o, k = "name") => (en && o?.[k + "_en"]) || o?.[k] || "";
    const open = index.regions.filter((g) => g.open);
    const sources = {
        online: { index, version: index.game_version, rooms: new Map((await Promise.all(open.map((g) => wiki.rooms(g.id)))).flat().map((r) => [r.id, r])), map: (id) => wiki.map(id) },
    };
    // The rooms being changed: shown first while their version is not online, for a comment not set aside.
    if (preview?.version && after(preview.version, index.game_version) && s?.status !== "ecarte" && ids.some((id) => preview.rooms?.includes(id))) {
        sources.preview = {
            index: preview.index,
            version: preview.version,
            rooms: new Map(Object.values(preview.regions).flatMap((g) => g.rooms).map((r) => [r.id, r])),
            map: async (id) => {
                if (!preview.regions[id]) throw new Error(t("Cette région n'est pas dans l'aperçu."));
                return preview.regions[id].map;
            },
        };
    }
    let shown = sources.preview ? "preview" : "online";
    let current = null; // the room chosen, kept when the version shown changes
    let map = null;
    const say = h("p", { class: "small" });
    const warn = h("p", { class: "small warn", hidden: true });
    const missing = h("p", { class: "small dim", hidden: true });
    const slot = h("div", { class: "cc-map-slot" });
    const where = h("p", { class: "small", "aria-live": "polite" });
    const buttons = ids.map((id, i) =>
        h("button", { type: "button", class: "button ghost small", "aria-pressed": "false", dataset: { room: id }, onclick: () => map.open(sources[shown].rooms.get(id)) }, i === 0 ? t("{0} (la salle commentée)", id) : id),
    );
    const toggles = sources.preview
        ? [
              h("button", { type: "button", class: "button ghost small", dataset: { src: "preview" }, onclick: () => show("preview") }, t("En cours : version {0}", sources.preview.version)),
              h("button", { type: "button", class: "button ghost small", dataset: { src: "online" }, onclick: () => show("online") }, t("En ligne aujourd'hui : version {0}", index.game_version)),
          ]
        : [];
    // Whether the room online is the fixed one: the world online is the version that brings the fix, or a later one.
    const late = () =>
        s?.status === "corrige"
            ? s.version && after(s.version, index.game_version) ? t("La correction arrive avec la version {0} : tant qu'elle n'est pas en ligne, la carte montre la salle d'avant.", s.version) : ""
            : s?.status === "ecarte" ? "" : t("Pas encore corrigé : la carte montre la salle telle qu'elle est aujourd'hui.");
    function show(which) {
        shown = which;
        const src = sources[which];
        const creatures = new Map(src.index.creatures.map((c) => [c.id, c]));
        map = createMap({
            index: src.index,
            art,
            loc,
            label: (o) => (o.t === "enemy" ? loc(creatures.get(o.id)) || o.id : loc(src.index.types?.[o.t]) || o.t),
            load: async (id) => ({ map: await src.map(id), rooms: [...src.rooms.values()].filter((r) => r.region === id) }),
            onError: (_id, e) => fill(where, h("span", { class: "error" }, t("La carte n'a pas pu être chargée : {0}", e?.message ?? String(e)))),
            onPick: (_thing, room) => {
                if (room) current = room.id;
                for (const b of buttons) b.setAttribute("aria-pressed", room && b.dataset.room === room.id ? "true" : "false");
                fill(where, room ? [h("strong", {}, loc(room)), ` (${room.id})`] : "");
            },
        });
        fill(slot, map.el);
        for (const b of toggles) b.setAttribute("aria-pressed", b.dataset.src === which ? "true" : "false");
        for (const b of buttons) b.disabled = !src.rooms.has(b.dataset.room);
        fill(
            say,
            which === "preview"
                ? t("Aperçu des salles en cours de travail, telles qu'elles seront dans la version {0} (pas encore en ligne), dessinées avec les images du jeu : la salle choisie est encadrée.", src.version)
                : t("Carte du monde en ligne (version {0}), dessinée avec les images du jeu : la salle choisie est encadrée.", src.version),
        );
        const w = which === "online" ? late() : "";
        warn.hidden = !w;
        fill(warn, w);
        const absent = ids.filter((id) => !src.rooms.has(id));
        missing.hidden = absent.length === 0;
        fill(missing, which === "preview" ? t("Pas dans l'aperçu : {0}", absent.join(", ")) : t("Pas sur la carte en ligne : {0}", absent.join(", ")));
        const first = [current, ...ids].find((id) => id && src.rooms.has(id));
        if (first) map.open(src.rooms.get(first));
    }
    fill(
        box,
        toggles.length ? h("div", { class: "cc-room-buttons", role: "group", "aria-label": t("Version montrée") }, toggles) : null,
        say,
        warn,
        missing,
        h("div", { class: "cc-room-buttons", role: "group", "aria-label": t("Salles concernées") }, buttons),
        slot,
        where,
        h("p", { class: "dim small" }, t("Glisser ou flèches : se déplacer ; molette ou + et − : zoomer ; un clic sur un objet dit ce que c'est.")),
    );
    show(shown);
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

// ------------------------------------------------------------------ 2.228: the rooms touched up in the game's editor

/** One object of a touch-up in the map's own form (scripts/outremonde-catalog.mjs, mapObject): what the map draws. */
function retoucheThing(o, room, map) {
    const p = o.props ?? {};
    const r = o.rect.map((v) => Math.round(v));
    const slot = (list, v) => (list.includes(v) ? list.indexOf(v) : list.push(v) - 1);
    if (o.type === "solid") return void map.solids.push([...r, slot(map.materials, p.material ?? "ruin_stone"), p.decorTop === false ? 0 : 1]);
    if (o.type === "oneway") return void map.plats.push([...r, slot(map.styles, p.style ?? "ruin_bridge")]);
    if (o.type === "decor") {
        const sprite = p.sprite + (/^#(?!ffffff)[0-9a-f]{6}$/i.test(p.tint ?? "") ? "@" + p.tint.slice(1).toLowerCase() : "");
        return void map.decor.push([...r, slot(map.sprites, sprite), Math.round((p.alpha ?? 1) * 100), o.flipX ? 1 : 0, o.layer === "fg_decor" ? 1 : 0]);
    }
    if (o.type === "light") return void map.lights.push([Math.round(r[0] + r[2] / 2), Math.round(r[1] + r[3] / 2), p.radius ?? 100, p.color ?? "#ffffff"]);
    const extra = {
        enemy: () => ({ id: p.enemy, ...(p.boss ? { boss: true } : {}), ...(p.faceLeft ? { left: true } : {}) }),
        om_coffre: () => ({ kind: ["fer", "cristal"].includes(p.sorte) ? p.sorte : "bois", loot: (p.butin ?? []).map(([id, n]) => ({ id, n })) }),
        om_objet: () => ({ id: p.objet, n: p.n ?? 1 }),
        om_marchand: () => ({ id: p.boutique }),
        checkpoint: () => ({ text: p.label ?? "Balise" }),
        power_unlock: () => ({ id: p.power, text: p.message ?? "" }),
        power_gate: () => ({ id: p.power }),
        heart_container: () => ({ n: p.hearts ?? 1 }),
        health_orb: () => ({ n: p.amount ?? 1 }),
        shard: () => ({ n: p.value ?? 0 }),
        sign: () => ({ text: p.text ?? "" }),
        spikes: () => ({ n: p.damage ?? 1 }),
        moving_platform: () => ({ dx: p.dx ?? 0, dy: p.dy ?? 0 }),
        door: () => ({ open: !!p.open }),
    }[o.type];
    if (extra || ["bounce_pad", "om_terrain", "player_start"].includes(o.type)) map.things.push({ t: o.type, r, room, ...(extra ? extra() : {}), ...(p.hidden ? { hidden: true } : {}) });
}

/** The region's map with the room as the touch-up has it: what is in the room taken out, the touch-up's put in. */
function withRetouche(map, rt) {
    const [x, y, w, hh] = rt.rect;
    const inRoom = (r) => { const cx = r[0] + r[2] / 2, cy = r[1] + r[3] / 2; return x <= cx && cx < x + w && y <= cy && cy < y + hh; };
    const out = {
        ...map,
        materials: [...map.materials], styles: [...map.styles], sprites: [...map.sprites],
        solids: map.solids.filter((s) => !inRoom(s)),
        plats: map.plats.filter((s) => !inRoom(s)),
        decor: map.decor.filter((s) => !inRoom(s)),
        lights: map.lights.filter(([cx, cy]) => !(x <= cx && cx < x + w && y <= cy && cy < y + hh)),
        things: map.things.filter((th) => th.room !== rt.room && !(th.room == null && inRoom(th.r))),
    };
    for (const o of rt.objects) retoucheThing(o, rt.room, out);
    return out;
}

async function drawRetouche(box, r) {
    wiki ??= omLoader(webGet);
    const res = await fetch(`/api/v1/site/config/retouches/${r.id}`, { headers: { accept: "application/json" }, credentials: "same-origin", cache: "no-cache" });
    if (!res.ok) throw new Error(t("Retouche introuvable."));
    const [rt, index, { createMap }, art] = await Promise.all([res.json(), wiki.index(), import("./outremonde-carte.js"), import("./outremonde-art.js")]);
    const rooms = await wiki.rooms(r.region);
    const room = rooms.find((x) => x.id === r.room);
    if (!room) return fill(box, h("p", { class: "small dim" }, t("Cette salle n'est pas sur la carte en ligne.")));
    const en = language() === "en";
    const loc = (o, k = "name") => (en && o?.[k + "_en"]) || o?.[k] || "";
    const creatures = new Map(index.creatures.map((c) => [c.id, c]));
    const slot = h("div", { class: "cc-map-slot" });
    const where = h("p", { class: "small", "aria-live": "polite" });
    const say = h("p", { class: "small" });
    let shown = "after";
    const show = (which) => {
        shown = which;
        const map = createMap({
            index, art, loc,
            label: (o) => (o.t === "enemy" ? loc(creatures.get(o.id)) || o.id : loc(index.types?.[o.t]) || o.t),
            load: async (id) => {
                const m = await wiki.map(id);
                return { map: which === "after" && id === r.region ? withRetouche(m, rt) : m, rooms: id === r.region ? rooms : await wiki.rooms(id) };
            },
            onError: (_id, e) => fill(where, h("span", { class: "error" }, t("La carte n'a pas pu être chargée : {0}", e?.message ?? String(e)))),
            onPick: (_thing, picked) => fill(where, picked ? [h("strong", {}, loc(picked)), ` (${picked.id})`] : ""),
        });
        fill(slot, map.el);
        for (const b of toggles) b.setAttribute("aria-pressed", b.dataset.v === which ? "true" : "false");
        fill(say, which === "after"
            ? t("Après : la salle telle que la retouche la fait, dessinée avec les images du jeu ; autour, le monde en ligne.")
            : t("Avant : la salle dans le monde en ligne (version {0}).", index.game_version));
        map.open(room);
    };
    const toggles = [
        h("button", { type: "button", class: "button ghost small", dataset: { v: "after" }, onclick: () => show("after") }, t("Après la retouche")),
        h("button", { type: "button", class: "button ghost small", dataset: { v: "before" }, onclick: () => show("before") }, t("Avant (en ligne)")),
    ];
    fill(box, h("div", { class: "cc-room-buttons", role: "group", "aria-label": t("Version montrée") }, toggles), say, slot, where,
        h("p", { class: "dim small" }, t("Glisser ou flèches : se déplacer ; molette ou + et − : zoomer ; un clic sur un objet dit ce que c'est.")));
    show(shown);
}

function renderRetouches(box, data) {
    const intro = h("p", { class: "dim" }, t("Les salles retouchées dans l'éditeur du jeu (pause › Carte › Mode admin › « Éditer cette salle »). Une retouche entre dans le monde à la prochaine mise à jour du monde ; la plus récente d'une salle remplace les autres."));
    if (data.retouches.length === 0) return fill(box, intro, h("p", {}, t("Aucune retouche pour l'instant.")));
    const etats = { appliquee: t("Dans le monde"), remplacee: t("Remplacée par une plus récente"), en_attente: t("En attente de la prochaine mise à jour du monde") };
    const css = { appliquee: "corrige", remplacee: "", en_attente: "en_cours" };
    fill(box, intro, h("ul", { class: "config-comments" }, data.retouches.map((r) => {
        const card = h("li", { class: "card config-comment" },
            h("div", { class: "config-comment-head" },
                h("strong", {}, t("Salle {0}", r.room)),
                h("span", { class: "config-comment-status " + css[r.etat] }, etats[r.etat]),
                h("span", { class: "dim small" }, t("par {0}, version {1}, le {2}", r.by, r.version, when(r.at)))),
            h("p", { class: "small" }, t("{0} objets, {1} événements", r.objects, r.events)));
        const map = h("div", { class: "cc-rooms" }, h("p", { class: "dim small" }, t("Chargement de la carte…")));
        card.append(map);
        if (r.region) {
            const seen = new IntersectionObserver((entries) => {
                if (!entries.some((e) => e.isIntersecting)) return;
                seen.disconnect();
                drawRetouche(map, r).catch((e) => fill(map, h("p", { class: "error", role: "alert" }, t("La carte n'a pas pu être chargée : {0}", e?.message ?? String(e)))));
            });
            requestAnimationFrame(() => seen.observe(card));
        } else fill(map, h("p", { class: "small dim" }, t("Cette salle n'est pas sur la carte en ligne.")));
        return card;
    })));
}

const TABS = () => [
    ["relics", t("Reliques"), async (box, ctx) => render(box, await api("GET", "/config/unlocks"), ctx)],
    ["bosses", t("Boss et gardiens"), renderBosses],
    ["prices", t("Prix des boutiques"), async (box, ctx) => renderPrices(box, await api("GET", "/config/prices"), ctx)],
    ["forces", t("Force selon la distance"), async (box, ctx) => renderForces(box, await api("GET", "/config/forces"), ctx)],
    ["formes", t("Formes de Nova"), async (box, ctx) => renderFormes(box, await api("GET", "/config/formes"), ctx)],
    [
        "creatures",
        t("Créatures selon la distance"),
        async (box, ctx) => {
            const [data, m] = await Promise.all([api("GET", "/config/creatures"), import("./outremonde-fiches-art.js")]);
            renderCreatures(box, data, ctx, { ATLAS: m.ATLAS, ART: m.ART, size: atlasSize(m.ATLAS) });
        },
    ],
    ["comments", t("Commentaires des salles"), async (box) => renderComments(box, await api("GET", "/config/comments"))],
    ["retouches", t("Retouches des salles"), async (box) => renderRetouches(box, await api("GET", "/config/retouches"))],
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
