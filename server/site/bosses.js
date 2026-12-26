// 2.216 Config › Boss et gardiens: a boss's life, its contact damage, each attack's damage and cooldown, and per phase
// the attacks it may use and how often (cooldown multiplier). Opened on its revision online, else on the game's own
// definition (GET /site/editor/enemy); sent as a publication request of the entity, as the editor does: the
// administrator's game publishes it (enemy revisions, checked again there), and every game takes it at its next safe
// moment (back to the menu), the Outremonde included.

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { t, tn, when } from "./i18n.js";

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
    const phaseList = phases.map((p, i) =>
        h(
            "section",
            { class: "card boss-part" },
            h("h3", {}, t("Phase {0} : {1}", i + 1, tn(p.name ?? ""))),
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
    return [general, attackList, ...phaseList];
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
    const catalog = await api("GET", "/editor/catalog");
    const bosses = catalog.enemies.filter((e) => e.boss).sort((a, b) => tn(a.name).localeCompare(tn(b.name)));
    const state = { id: null, doc: null, saved: "", base: 0, records: null, sending: false, publications: [], message: "", error: "" };
    const pick = h(
        "select",
        { id: "boss-pick", "aria-label": t("Boss ou gardien à régler") },
        h("option", { value: "" }, t("Choisis un boss ou un gardien…")),
        bosses.map((b) => h("option", { value: b.id }, tn(b.name))),
    );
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

    pick.addEventListener("change", async () => {
        const id = pick.value;
        if (state.doc && JSON.stringify(state.doc) !== state.saved && !window.confirm(t("Abandonner les changements non publiés ?"))) {
            pick.value = state.id ?? "";
            return;
        }
        Object.assign(state, { id: id || null, doc: null, saved: "", records: null, message: "", error: "" });
        if (!id) return refresh();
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
    });

    fill(
        box,
        h("p", { class: "dim" }, t("Règle un boss ou un gardien pour le retester tout de suite : ses points de vie, ses dégâts, et à chaque phase les attaques qu'il peut lancer et leur fréquence.")),
        h("label", { class: "boss-field" }, h("span", {}, t("Boss ou gardien")), pick),
        body,
    );
}
