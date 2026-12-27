// 2.216 Config › Boss et gardiens: a boss's life, its contact damage, each attack's damage and cooldown, and per phase
// the attacks it may use and how often (cooldown multiplier). Opened on its revision online, else on the game's own
// definition (GET /site/editor/enemy); sent as a publication request of the entity, as the editor does: the
// administrator's game publishes it (enemy revisions, checked again there), and every game takes it at its next safe
// moment (back to the menu), the Outremonde included.

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { language, t, tn, when } from "./i18n.js";

// 2.219: the list sorted where a player meets each boss (bosses-art.js, written by tools/site/boss_art.py from the
// game's data), each with its picture, and a search by name. A boss of the catalogue that file does not know yet (added
// since) is under « Autres ».
const CATEGORIES = () => ({ Campagne: t("Campagne"), "Arènes des Échos": t("Arènes des Échos"), Raids: t("Raids"), Outremonde: t("Outremonde"), Autres: t("Autres") });
const fold = (s) => String(s ?? "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().replace(/œ/g, "oe");

/** The boss's picture, centred in a box of 40 × 40 (the atlas: --bp-atlas, set once on the tab). */
function icon(art, id) {
    const a = art.ART[id];
    const box = h("span", { class: "bp-icon", "aria-hidden": "true" });
    if (a) box.append(h("span", { style: `width:${a[2]}px;height:${a[3]}px;background-position:${-a[0]}px ${-a[1]}px` }));
    return box;
}

/**
 * The chooser: a search, then each category (folded) and its places, each boss a button with its picture. 2.223: also
 * the creatures' (config.js), with their own pictures and words (`words`: icon(id), search, empty).
 */
export function picker(art, bosses, onChoose, words = {}) {
    const iconOf = words.icon ?? ((id) => icon(art, id));
    const byId = new Map(bosses.map((b) => [b.id, b]));
    const known = new Set(art.GROUPS.flatMap((g) => g.subs.flatMap((s) => s.ids)));
    const groups = art.GROUPS.map((g) => ({ name: g.name, subs: g.subs.map((s) => ({ name: s.name, ids: s.ids.filter((id) => byId.has(id)) })).filter((s) => s.ids.length) }));
    const others = bosses.filter((b) => !known.has(b.id)).map((b) => b.id);
    if (others.length) groups.push({ name: "Autres", subs: [{ name: "Autres", ids: others }] });
    const labels = CATEGORIES();
    const sorter = new Intl.Collator(language() === "en" ? "en" : "fr");
    const buttons = new Map(); // id → its button
    const where = new Map(); // id → « Catégorie › Lieu »
    const cats = groups.filter((g) => g.subs.length).map((g) => {
        const subs = g.subs.map((s) => {
            const ids = [...s.ids].sort((a, b) => sorter.compare(tn(byId.get(a).name), tn(byId.get(b).name)));
            for (const id of ids) {
                where.set(id, g.name === "Autres" ? labels.Autres : `${labels[g.name] ?? g.name} › ${tn(s.name)}`);
                buttons.set(id, h("button", { type: "button", class: "bp-choice", "aria-pressed": "false", dataset: { id, find: fold(`${tn(byId.get(id).name)} ${byId.get(id).name} ${id}`) }, onclick: () => onChoose(id) }, iconOf(id), h("span", { class: "bp-name" }, tn(byId.get(id).name))));
            }
            return h("div", { class: "bp-sub" }, g.subs.length > 1 || s.name !== g.name ? h("h4", {}, tn(s.name), " ", h("span", { class: "dim small" }, `(${ids.length})`)) : null, h("div", { class: "bp-grid" }, ids.map((id) => buttons.get(id))));
        });
        const count = g.subs.reduce((n, s) => n + s.ids.length, 0);
        return h("details", { class: "bp-cat" }, h("summary", {}, labels[g.name] ?? g.name, " ", h("span", { class: "dim small" }, `(${count})`)), subs);
    });
    const empty = h("p", { class: "dim small", hidden: true }, words.empty ?? t("Aucun boss ne porte ce nom."));
    const search = h("input", {
        type: "search",
        class: "bp-search",
        placeholder: words.search ?? t("Chercher un boss par son nom…"),
        "aria-label": words.search ?? t("Chercher un boss par son nom"),
        oninput: () => {
            const q = fold(search.value.trim());
            let any = false;
            for (const d of cats) {
                let shown = 0;
                for (const sub of d.querySelectorAll(".bp-sub")) {
                    let n = 0;
                    for (const b of sub.querySelectorAll(".bp-choice")) {
                        b.hidden = !!q && !b.dataset.find.includes(q);
                        if (!b.hidden) n++;
                    }
                    sub.hidden = n === 0;
                    shown += n;
                }
                d.hidden = shown === 0;
                if (q) d.open = shown > 0;
                any ||= shown > 0;
            }
            empty.hidden = any;
        },
    });
    const box = h("div", { class: "bp" }, search, empty, cats);
    return {
        el: box,
        where: (id) => where.get(id) ?? "",
        icon: iconOf,
        /** Marks the boss chosen, its category opened. */
        mark(id) {
            for (const [k, b] of buttons) b.setAttribute("aria-pressed", k === id ? "true" : "false");
            const b = buttons.get(id);
            if (b) b.closest("details").open = true;
        },
    };
}

const STATUS = () => ({
    pending: t("En attente de ton jeu (connecté avec ce compte)"),
    working: t("Ton jeu la publie…"),
    done: t("Publiée"),
    failed: t("Échec"),
    cancelled: t("Annulée"),
});

/** A number field bound to obj[key]; `scale` shows a ratio as a percentage. Out of [min, max] it is refused. */
function num(obj, key, { min, max, step = "any", scale = 1, label, onchange }) {
    const input = h("input", {
        type: "number",
        class: "num",
        min: String(min * scale),
        max: String(max * scale),
        step: String(step),
        value: obj[key] === undefined ? "" : String(Math.round(obj[key] * scale * 1000) / 1000),
        "aria-label": label,
        onchange: (ev) => {
            const v = Number(ev.target.value) / scale;
            const ok = ev.target.value !== "" && Number.isFinite(v) && v >= min && v <= max;
            ev.target.setAttribute("aria-invalid", ok ? "false" : "true");
            if (ok) {
                obj[key] = v;
                onchange();
            }
        },
    });
    return input;
}

function labelled(text, input, hint) {
    return h("label", { class: "boss-field" }, h("span", {}, text), input, hint ? h("span", { class: "dim small" }, hint) : null);
}

function form(state, refresh) {
    const d = state.doc;
    const changed = () => refresh(false);
    const attacks = Array.isArray(d.attacks) ? d.attacks : [];
    const phases = Array.isArray(d.boss?.phases) ? d.boss.phases : [];
    const general = h(
        "section",
        { class: "card boss-part" },
        h("h3", {}, t("Le boss")),
        h(
            "div",
            { class: "boss-row" },
            labelled(t("Points de vie"), num(d, "hp", { min: 1, max: 100000, step: 1, label: t("Points de vie"), onchange: changed })),
            labelled(t("Dégâts au contact"), num(d, "contactDamage", { min: 0, max: 99, step: 1, label: t("Dégâts au contact"), onchange: changed })),
        ),
    );
    const attackList = h(
        "section",
        { class: "card boss-part" },
        h("h3", {}, t("Attaques")),
        h("p", { class: "dim small" }, t("Recharge : secondes entre deux usages de l'attaque ; annonce : le temps du signal avant le coup.")),
        h(
            "ul",
            { class: "boss-attacks" },
            attacks.map((a) =>
                h(
                    "li",
                    {},
                    h("strong", { class: "boss-name" }, tn(a.name ?? a.id)),
                    h("span", { class: "dim small" }, a.type ?? ""),
                    labelled(t("Dégâts"), num(a, "damage", { min: 0, max: 99, step: 1, label: t("Dégâts de {0}", tn(a.name ?? a.id)), onchange: changed })),
                    labelled(t("Recharge (s)"), num(a, "cooldown", { min: 0.1, max: 120, step: 0.1, label: t("Recharge de {0}", tn(a.name ?? a.id)), onchange: changed })),
                    labelled(t("Annonce (s)"), num(a, "telegraph", { min: 0, max: 10, step: 0.05, label: t("Annonce de {0}", tn(a.name ?? a.id)), onchange: changed })),
                ),
            ),
        ),
    );
    // 2.219: phases added or taken away as in the game's editor (any number: the game sorts them by their threshold), one
    // at least. A new one starts under the lowest, with every attack.
    const addPhase = () => {
        const low = Math.min(1, ...phases.map((x) => (typeof x.hpThreshold === "number" ? x.hpThreshold : 1)));
        d.boss.phases = [...phases, { name: `Phase ${phases.length + 1}`, hpThreshold: Math.max(0.05, Math.round((low - 0.33) * 100) / 100), attacks: attacks.map((a) => a.id), speedMultiplier: 1, cooldownMultiplier: 1, combo: 1, telegraphMultiplier: 1 }];
        refresh(true);
        document.querySelector(".boss-phase-add button")?.focus();
    };
    const phaseList = phases.map((p, i) =>
        h(
            "section",
            { class: "card boss-part" },
            h(
                "div",
                { class: "boss-phase-head" },
                h("h3", {}, t("Phase {0} : {1}", i + 1, tn(p.name ?? ""))),
                h(
                    "button",
                    {
                        type: "button",
                        class: "button small danger-outline",
                        disabled: phases.length < 2,
                        title: phases.length < 2 ? t("Un boss garde au moins une phase.") : "",
                        onclick: () => ((d.boss.phases = phases.filter((x) => x !== p)), refresh(true), document.querySelector(".boss-phase-add button")?.focus()),
                    },
                    t("Retirer cette phase"),
                ),
            ),
            h(
                "div",
                { class: "boss-row" },
                labelled(t("Dès (% de PV)"), num(p, "hpThreshold", { min: 0, max: 1, step: 1, scale: 100, label: t("Phase {0} : dès ce pourcentage de PV", i + 1), onchange: changed })),
                labelled(
                    t("Recharge ×"),
                    num(p, "cooldownMultiplier", { min: 0.1, max: 5, step: 0.05, label: t("Phase {0} : multiplicateur de recharge", i + 1), onchange: changed }),
                    t("moins de 1 : il attaque plus souvent"),
                ),
                labelled(t("Vitesse ×"), num(p, "speedMultiplier", { min: 0.1, max: 5, step: 0.05, label: t("Phase {0} : multiplicateur de vitesse", i + 1), onchange: changed })),
                labelled(t("Combo"), num(p, "combo", { min: 1, max: 6, step: 1, label: t("Phase {0} : attaques enchaînées", i + 1), onchange: changed })),
            ),
            h(
                "fieldset",
                { class: "boss-uses" },
                h("legend", {}, t("Attaques de cette phase")),
                attacks.map((a) =>
                    h(
                        "label",
                        {},
                        h("input", {
                            type: "checkbox",
                            checked: Array.isArray(p.attacks) && p.attacks.includes(a.id),
                            onchange: (ev) => {
                                const set = new Set(Array.isArray(p.attacks) ? p.attacks : []);
                                if (ev.target.checked) set.add(a.id);
                                else set.delete(a.id);
                                p.attacks = attacks.map((x) => x.id).filter((id) => set.has(id));
                                changed();
                            },
                        }),
                        " ",
                        tn(a.name ?? a.id),
                    ),
                ),
            ),
        ),
    );
    const more = d.boss
        ? h(
              "p",
              { class: "boss-phase-add" },
              h("button", { type: "button", class: "button ghost small", onclick: addPhase }, t("Ajouter une phase")),
              h("span", { class: "dim small" }, t("Le jeu range les phases par leur seuil de PV, du plus haut au plus bas.")),
          )
        : null;
    return [general, attackList, ...phaseList, more];
}

function problems(doc) {
    for (const [i, p] of (doc.boss?.phases ?? []).entries())
        if (!Array.isArray(p.attacks) || p.attacks.length === 0) return t("La phase {0} n'a aucune attaque.", i + 1);
    return "";
}

function publications(state) {
    const mine = state.publications.filter((p) => p.kind === "enemy" && p.target_id === state.id).slice(0, 5);
    if (!mine.length) return h("p", { class: "dim small" }, t("Aucune publication demandée depuis le site."));
    return h(
        "ul",
        { class: "editor-pubs" },
        mine.map((p) =>
            h(
                "li",
                {},
                h("span", { class: "dim" }, `${p.by} · ${when(p.created_at)} · `),
                h(
                    "span",
                    { class: p.status === "done" ? "ok" : p.status === "failed" ? "error" : p.status === "cancelled" ? "dim" : "warn" },
                    STATUS()[p.status] + (p.status === "done" && p.result_version ? " · " + t("révision {0}", p.result_version) : "") + (p.error ? " : " + p.error : ""),
                ),
            ),
        ),
    );
}

export async function renderBosses(box, ctx) {
    fill(box, h("p", { class: "dim" }, t("Chargement…")));
    const [catalog, art] = await Promise.all([api("GET", "/editor/catalog"), import("./bosses-art.js")]);
    const bosses = catalog.enemies.filter((e) => e.boss);
    const state = { id: null, doc: null, saved: "", base: 0, records: null, sending: false, publications: [], message: "", error: "" };
    box.style.setProperty("--bp-atlas", `url("${art.ATLAS}")`);
    const pick = picker(art, bosses, (id) => choose(id));
    const chosen = h("p", { class: "bp-chosen", "aria-live": "polite" }, t("Choisis un boss ou un gardien dans la liste."));
    const body = h("div", { class: "boss-body" });
    let timer = 0;

    async function loadPublications() {
        try {
            state.publications = (await api("GET", "/editor/publications")).publications;
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
        }
        clearTimeout(timer);
        if (box.isConnected && state.publications.some((p) => p.mine && (p.status === "pending" || p.status === "working")))
            timer = setTimeout(() => loadPublications().then(() => refresh(false)), 5000);
    }

    function refresh(whole = true) {
        if (!state.doc) return fill(body);
        const changed = JSON.stringify(state.doc) !== state.saved;
        const why = problems(state.doc);
        const choice = (value, label, help) =>
            h(
                "label",
                { class: "choice" },
                h("input", { type: "radio", name: "boss-records", value, checked: state.records === value, onchange: () => ((state.records = value), refresh(false)) }),
                h("span", {}, h("strong", {}, label), h("br"), h("span", { class: "dim small" }, help)),
            );
        const actions = h(
            "section",
            { class: "card boss-part", id: "boss-actions" },
            h("fieldset", { class: "field" }, h("legend", {}, t("Les records (choix obligatoire)")),
                choice("keep", t("Garder les records"), t("Changement mineur (décor, textes, réglages sans effet sur le parcours) : les meilleurs temps sont reportés sur la nouvelle révision.")),
                choice("reset", t("Réinitialiser les records"), t("Changement qui touche le parcours : les classements repartent de zéro ; les anciens records restent archivés avec la révision précédente.")),
            ),
            h(
                "div",
                { class: "config-actions" },
                h("button", { type: "button", class: "button primary", disabled: !changed || !state.records || !!why || state.sending, onclick: publish }, t("Publier sur le jeu")),
                h("p", { class: why || state.error ? "error" : "status-line", role: "status" }, why || state.error || state.message || (changed ? "" : t("Rien n'a changé."))),
            ),
            h("p", { class: "dim small" }, t("Ton jeu, ouvert et connecté avec ce compte, publie la demande ; chaque jeu prend la nouvelle version au retour au menu.")),
            h("h3", {}, t("Publications demandées")),
            publications(state),
        );
        if (whole) fill(body, form(state, refresh), actions);
        else body.querySelector("#boss-actions")?.replaceWith(actions);
    }

    async function publish() {
        if (!state.records || state.sending) return;
        state.sending = true;
        state.error = state.message = "";
        refresh(false);
        try {
            await api("POST", "/editor/publications", { kind: "enemy", target_id: state.id, base_version: state.base, records: state.records, file: JSON.stringify(state.doc, null, 1) + "\n" });
            state.saved = JSON.stringify(state.doc);
            state.records = null;
            state.message = t("Demande envoyée.");
            await loadPublications();
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            state.error = errorText(e) + (Array.isArray(e.details) ? " · " + e.details.map((d) => (typeof d === "string" ? d : `${d.field} : ${d.message}`)).join(" · ") : "");
        } finally {
            state.sending = false;
            refresh(false);
        }
    }

    async function choose(id) {
        if (id === state.id) return;
        if (state.doc && JSON.stringify(state.doc) !== state.saved && !window.confirm(t("Abandonner les changements non publiés ?"))) return;
        Object.assign(state, { id, doc: null, saved: "", records: null, message: "", error: "" });
        pick.mark(id);
        const b = bosses.find((x) => x.id === id);
        fill(chosen, pick.icon(id), h("span", {}, h("strong", {}, tn(b?.name ?? id)), h("br"), h("span", { class: "dim small" }, pick.where(id))));
        fill(body, h("p", { class: "dim" }, t("Chargement…")));
        try {
            const r = await api("GET", `/editor/enemy?id=${encodeURIComponent(id)}`);
            state.doc = JSON.parse(r.text);
            state.saved = JSON.stringify(state.doc);
            state.base = r.revision;
            await loadPublications();
            refresh();
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return ctx.sessionLost(e);
            fill(body, h("p", { class: "error", role: "alert" }, errorText(e)));
        }
    }

    fill(
        box,
        h("p", { class: "dim" }, t("Règle un boss ou un gardien pour le retester tout de suite : ses points de vie, ses dégâts, et à chaque phase les attaques qu'il peut lancer et leur fréquence.")),
        h("section", { class: "card boss-part", "aria-label": t("Boss ou gardien à régler") }, h("h3", {}, t("Boss ou gardien")), pick.el),
        h("div", { class: "card bp-current" }, chosen),
        body,
    );
}
