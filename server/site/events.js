// « Événements » (2.165, docs/online/EVENTS.md): the events of the game, scheduled here and read by the game with
// GET /events (no new game release): « Pluie d'étoiles », « Week-end bonus », « Fête saisonnière », and (2.166)
// « Éclipse » (a planet of the campaign), « Comète rare » (fragments drawn by the server), « Boss errant » (a goal of
// the community, its progress shown in the list), and (2.168) « Œuf mystère » (its egg, a companion of the game, in
// place of a cosmetic). The list (going
// on, to come, ended within 30 days), a form to schedule or edit one (each kind pre-fills its defaults, every field
// stays editable) with a preview of the game's banner, « Arrêter maintenant » and « Supprimer » after a confirmation.
// Dates are shown and typed in this browser's time; the server keeps them in UTC and checks everything again.

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { N_, num, t, tn, when } from "./i18n.js";

const HOUR = 3600 * 1000;
const DAY = 24 * HOUR;

const KINDS = {
    star_shower: N_("Pluie d'étoiles"),
    bonus_weekend: N_("Week-end bonus"),
    festival: N_("Fête saisonnière"),
    eclipse: N_("Éclipse"),
    comet: N_("Comète rare"),
    wandering_boss: N_("Boss errant"),
    mystery_egg: N_("Œuf mystère"),
};
const AMBIANCES = { "": N_("Aucune"), shooting_stars: N_("Étoiles filantes"), snow: N_("Neige"), shadows: N_("Ombres"), fireworks: N_("Feux d'artifice"), eclipse: N_("Éclipse") };
/** What the cosmetic offered takes, per kind (the others: a verified campaign run during the event). */
const COSMETIC_HINTS = {
    eclipse: N_("Gagné par chaque joueur connecté qui a une partie vérifiée d'un niveau de la planète éclipsée pendant l'événement ; gardé ensuite."),
    comet: N_("Obligatoire : gagné par chaque joueur qui réunit les fragments demandés ; gardé ensuite."),
    wandering_boss: N_("Gagné, une fois l'objectif atteint, par chaque joueur qui a au moins une victoire ; gardé ensuite."),
};
const DEFAULT_COSMETIC_HINT = N_("Gagné par chaque joueur connecté qui a une partie de la campagne vérifiée pendant l'événement ; gardé ensuite.");
/** A wandering boss's goal proposed for a new event (victories of the community). */
const DEFAULT_GOAL = 100;
const CATEGORIES = { suit: N_("Combinaison"), trail: N_("Traînée"), frame: N_("Cadre d'avatar"), title: N_("Titre"), victory: N_("Effet de victoire") };
const STATES = { active: N_("En cours"), upcoming: N_("À venir"), ended: N_("Terminé"), stopped: N_("Arrêté") };

/**
 * The banner's texts proposed for each kind, in the game's two languages (data of the event, not of this page: the
 * French one is French whatever the site's language).
 */
const TEXTS = {
    star_shower: [
        ["Pluie d'étoiles", "Star shower"],
        ["Des étoiles filantes traversent le ciel des niveaux et ton compagnon gagne deux fois plus de lumen.", "Shooting stars streak across the level skies and your companion earns double lumen."],
    ],
    bonus_weekend: [
        ["Week-end bonus", "Bonus weekend"],
        ["Lumen ×2 pour ton compagnon, et chaque défi réussi compte double pour les récompenses des défis.", "Double lumen for your companion, and every challenge you complete counts twice toward challenge rewards."],
    ],
    noel: [
        ["Noël cosmique", "Cosmic Christmas"],
        ["La neige tombe sur les niveaux : joyeux Noël cosmique !", "Snow is falling on the levels: merry cosmic Christmas!"],
    ],
    ombres: [
        ["Nuit des ombres", "Night of Shadows"],
        ["Les ombres envahissent les niveaux : oseras-tu les traverser ?", "Shadows creep over the levels: dare you cross them?"],
    ],
    nouvel_an: [
        ["Nouvel an", "New Year"],
        ["Des feux d'artifice éclatent à la sortie de chaque niveau : bonne année !", "Fireworks burst at every level exit: happy New Year!"],
    ],
    eclipse: [
        ["Éclipse", "Eclipse"],
        ["Une éclipse plonge une planète dans l'ombre : ses niveaux se jouent sous un ciel noirci.", "An eclipse plunges a planet into shadow: its levels are played under a darkened sky."],
    ],
    comet: [
        ["Comète rare", "Rare comet"],
        [
            "Une comète traverse le ciel : chaque niveau de la campagne terminé peut te donner un de ses fragments. Réunis-les pour gagner une récompense !",
            "A comet streaks across the sky: every campaign level you finish may give you one of its fragments. Collect them to win a reward!",
        ],
    ],
    wandering_boss: [
        ["Boss errant", "Wandering boss"],
        ["Un boss errant menace la galaxie : battez-le tous ensemble, chaque victoire compte pour la communauté !", "A wandering boss threatens the galaxy: defeat it together, every victory counts for the community!"],
    ],
    mystery_egg: [
        ["Œuf mystère", "Mystery egg"],
        [
            "Termine des niveaux de la campagne pendant l'événement, même déjà finis, pour recevoir un œuf mystère : un compagnon qui ne s'obtient nulle part ailleurs !",
            "Finish campaign levels during the event, even ones already finished, to receive a mystery egg: a companion you can't get anywhere else!",
        ],
    ],
};
/** The festivals: their name, their days (month from 0, day; the end at 00:00 of its day) and their ambiance. */
const FESTIVALS = {
    noel: { name: N_("Noël cosmique"), from: [11, 24], to: [0, 2], ambiance: "snow" },
    ombres: { name: N_("Nuit des ombres"), from: [9, 31], to: [10, 2], ambiance: "shadows" },
    nouvel_an: { name: N_("Nouvel an"), from: [11, 31], to: [0, 2], ambiance: "fireworks" },
};
/** How the game's banner ends: « jusqu'au <date> », in each language of the game. */
const UNTIL = { fr: ["fr-FR", "jusqu'au {0}"], en: ["en-GB", "until {0}"] };

let E = null;

const pad = (n) => String(n).padStart(2, "0");
/** An instant as the value of an <input type="datetime-local"> (this browser's time). */
function toLocalInput(ms) {
    const d = new Date(ms);
    return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}T${pad(d.getHours())}:${pad(d.getMinutes())}`;
}
/** A datetime-local value (no offset: this browser's time) as an instant; NaN when empty or invalid. */
const fromLocalInput = (v) => (v ? new Date(v).getTime() : Number.NaN);

function nextHour(now) {
    const d = new Date(now);
    d.setMinutes(0, 0, 0);
    d.setHours(d.getHours() + 1);
    return d.getTime();
}

/** The defaults of a kind (and of a festival): the dates from now, the multipliers, the ambiance, the texts. */
function defaultsOf(kind, festival, now = Date.now()) {
    if (kind === "star_shower") {
        const start = nextHour(now);
        return { start, end: start + 48 * HOUR, lumen: 2, reward: 1, ambiance: "shooting_stars", texts: TEXTS.star_shower };
    }
    if (kind === "bonus_weekend") {
        // The next Saturday 00:00 (local), to the Monday 00:00 after it.
        const s = new Date(now);
        s.setHours(0, 0, 0, 0);
        s.setDate(s.getDate() + ((6 - s.getDay() + 7) % 7 || 7));
        const e = new Date(s);
        e.setDate(e.getDate() + 2);
        return { start: s.getTime(), end: e.getTime(), lumen: 2, reward: 2, ambiance: "", texts: TEXTS.bonus_weekend };
    }
    if (TEXTS[kind]) {
        // An eclipse: 48 h; a comet, a wandering boss or an « Œuf mystère »: a week, from the next hour.
        const start = nextHour(now);
        return { start, end: start + (kind === "eclipse" ? 48 : 7 * 24) * HOUR, lumen: 1, reward: 1, ambiance: kind === "eclipse" ? "eclipse" : "", texts: TEXTS[kind] };
    }
    const f = FESTIVALS[festival] ?? FESTIVALS.noel;
    // The first one that has not ended (from last year's: a Noël going on in January); already started, it starts now.
    for (let y = new Date(now).getFullYear() - 1; ; y++) {
        const s = new Date(y, f.from[0], f.from[1]).getTime();
        const e = new Date(f.to[0] < f.from[0] ? y + 1 : y, f.to[0], f.to[1]).getTime();
        if (e > now) return { start: Math.max(s, now), end: e, lumen: 1, reward: 1, ambiance: f.ambiance, texts: TEXTS[festival] ?? TEXTS.noel };
    }
}

function say(box, text, bad = false) {
    box.textContent = text;
    box.classList.toggle("error", bad);
    box.classList.toggle("ok", !bad && !!text);
}

/** A value put by the page, not typed: kept as the field's default (a reload of the site does not wait for it). */
function put(el, value) {
    el.defaultValue = value;
    el.value = value;
}

/** Asks before an action: a modal dialog (Échap or « Annuler » cancels). */
function confirmAction(title, text, okLabel) {
    return new Promise((resolve) => {
        const ok = h("button", { type: "button", class: "button danger" }, okLabel);
        const cancel = h("button", { type: "button", class: "button ghost" }, t("Annuler"));
        const dialog = h("dialog", { class: "confirm card", "aria-labelledby": "event-confirm-title" }, h("h2", { id: "event-confirm-title" }, title), h("p", {}, text), h("div", { class: "actions" }, ok, cancel));
        let answer = false;
        ok.addEventListener("click", () => {
            answer = true;
            dialog.close();
        });
        cancel.addEventListener("click", () => dialog.close());
        dialog.addEventListener("close", () => {
            dialog.remove();
            resolve(answer);
        });
        document.body.append(dialog);
        dialog.showModal();
        cancel.focus();
    });
}

/** The name of a cosmetic of the catalogue and its category. */
function cosmeticText(c) {
    return `${tn(c.name)} (${t(CATEGORIES[c.category] ?? c.category)})`;
}

const planetName = (id) => tn(E.data.planets?.find((p) => p.id === id)?.name ?? id);
const bossOf = (ev) => E.data.bosses?.find((c) => c.boss === ev.boss && c.level_id === ev.level_id);

const multiplierOptions = (selected) =>
    [1, 2, 3].map((n) => h("option", { value: String(n), selected: n === selected }, n === 1 ? t("×1 (normal)") : `×${n}`));

// ------------------------------------------------------------------ the form

function field(id, label, control, hint) {
    return h("div", { class: "field" }, h("label", { for: id }, label), control, hint ? h("p", { class: "dim small", id: id + "-hint" }, hint) : null);
}

function renderForm() {
    const ev = E.editing;
    const d = E.data;
    const lim = d.limits;
    const now = Date.now();
    const started = !!ev && Date.parse(ev.starts_at) <= now;
    const text = (id, max) => h("input", { type: "text", id, maxlength: String(max), autocomplete: "off" });
    const kind = h("select", { id: "event-kind" }, d.kinds.map((k) => h("option", { value: k }, t(KINDS[k] ?? k))));
    const festival = h("select", { id: "event-festival" }, Object.entries(FESTIVALS).map(([k, f]) => h("option", { value: k }, t(f.name))));
    const festivalField = field("event-festival", t("Fête"), festival);
    const titleFr = text("event-title-fr", lim.title_max);
    const bodyFr = text("event-body-fr", lim.body_max);
    const titleEn = text("event-title-en", lim.title_max);
    const bodyEn = text("event-body-en", lim.body_max);
    const start = h("input", { type: "datetime-local", id: "event-start", disabled: started, "aria-describedby": started ? "event-start-hint" : null });
    const end = h("input", { type: "datetime-local", id: "event-end" });
    const duration = h("p", { class: "dim small", role: "status" });
    const lumen = h("select", { id: "event-lumen", "aria-describedby": "event-lumen-hint" });
    const reward = h("select", { id: "event-reward", "aria-describedby": "event-reward-hint" });
    const ambiance = h("select", { id: "event-ambiance" }, d.ambiances.map((a) => h("option", { value: a }, t(AMBIANCES[a] ?? a))));
    const byCategory = new Map();
    for (const c of d.cosmetics) (byCategory.get(c.category) ?? byCategory.set(c.category, []).get(c.category)).push(c);
    const cosmetic = h(
        "select",
        { id: "event-cosmetic", "aria-describedby": "event-cosmetic-hint" },
        h("option", { value: "" }, t("Aucune")),
        [...byCategory].map(([cat, items]) => h("optgroup", { label: t(CATEGORIES[cat] ?? cat) }, items.map((c) => h("option", { value: c.id, translate: "no" }, tn(c.name))))),
    );
    // 2.166: the fields of one kind.
    const integer = (id, min, max) => h("input", { type: "number", id, min: String(min), max: String(max), step: "1", inputmode: "numeric" });
    const comet = lim.comet;
    const planet = h("select", { id: "event-planet" }, (d.planets ?? []).map((p) => h("option", { value: p.id, translate: "no" }, tn(p.name))));
    const chance = integer("event-chance", Math.round(comet.drop_chance.min * 100), Math.round(comet.drop_chance.max * 100));
    const cap = integer("event-cap", comet.daily_cap.min, comet.daily_cap.max);
    const needed = integer("event-needed", comet.fragments_needed.min, comet.fragments_needed.max);
    const byPlanet = new Map();
    for (const c of d.bosses ?? []) (byPlanet.get(c.planet) ?? byPlanet.set(c.planet, []).get(c.planet)).push(c);
    const boss = h(
        "select",
        { id: "event-boss" },
        [...byPlanet].map(([p, list]) =>
            h("optgroup", { label: planetName(p) }, list.map((c) => h("option", { value: `${c.boss}|${c.level_id}`, translate: "no" }, `${tn(c.boss_name)} — ${tn(c.level_name)}`))),
        ),
    );
    const goal = integer("event-goal", 1, lim.goal_max);
    const eggLevels = integer("event-egg-levels", lim.egg_levels?.min ?? 1, lim.egg_levels?.max ?? 50);
    const eclipseGroup = h(
        "fieldset",
        { class: "field event-group" },
        h("legend", {}, t("Éclipse")),
        field("event-planet", t("Planète éclipsée"), planet, t("Le jeu assombrit les niveaux de cette planète pendant l'événement.")),
    );
    const cometGroup = h(
        "fieldset",
        { class: "field event-group", "aria-describedby": "event-comet-hint" },
        h("legend", {}, t("Comète rare")),
        h(
            "div",
            { class: "event-row" },
            field("event-chance", t("Chance par partie (%)"), chance),
            field("event-cap", t("Fragments par jour au plus"), cap),
            field("event-needed", t("Fragments pour le cosmétique"), needed),
        ),
        h(
            "p",
            { class: "dim small", id: "event-comet-hint" },
            t("Chaque partie de la campagne vérifiée reçue pendant l'événement tire un fragment sur le serveur avec cette chance ; le plafond compte par joueur et par jour UTC."),
        ),
    );
    const bossGroup = h(
        "fieldset",
        { class: "field event-group", "aria-describedby": "event-boss-hint" },
        h("legend", {}, t("Boss errant")),
        h("div", { class: "event-row" }, field("event-boss", t("Boss et niveau"), boss), field("event-goal", t("Objectif (victoires de la communauté)"), goal)),
        h(
            "p",
            { class: "dim small", id: "event-boss-hint" },
            t("Le serveur ne reçoit pas les dégâts infligés au boss : une victoire est une partie vérifiée de ce niveau reçue pendant l'événement."),
        ),
    );
    // 2.168: an « Œuf mystère » gives its egg (the server's MYSTERY_EGG), never a cosmetic.
    const eggGroup = h(
        "fieldset",
        { class: "field event-group" },
        h("legend", {}, t("Œuf mystère")),
        field("event-egg-levels", t("Niveaux différents à finir"), eggLevels, t("Pendant l'événement ; un niveau déjà fini avant compte s'il est refini.")),
        h(
            "p",
            { class: "dim small" },
            t(
                "Récompense : l'œuf du compagnon {0}, exclusif aux événements « Œuf mystère ». Gagné par chaque joueur connecté qui finit pendant l'événement ce nombre de niveaux différents de la campagne (parties vérifiées) ; gardé ensuite. Pas de cosmétique.",
                d.mystery_egg?.name ?? "—",
            ),
        ),
    );
    const preview = h("div", { class: "event-previews" });
    const cosmeticField = field("event-cosmetic", t("Cosmétique offert"), cosmetic, t(DEFAULT_COSMETIC_HINT));
    const cosmeticHint = cosmeticField.querySelector("#event-cosmetic-hint");
    const status = h("p", { class: "status-line", role: "status" });
    const submit = h("button", { type: "submit", class: "button primary" }, ev ? t("Enregistrer") : t("Programmer l'événement"));
    const cancel = ev ? h("button", { type: "button", class: "button ghost" }, t("Annuler la modification")) : null;

    /** The defaults of the kind chosen (and of its festival): a new event only. */
    const prefill = () => {
        const v = defaultsOf(kind.value, festival.value);
        put(titleFr, v.texts[0][0]);
        put(titleEn, v.texts[0][1]);
        put(bodyFr, v.texts[1][0]);
        put(bodyEn, v.texts[1][1]);
        put(start, toLocalInput(v.start));
        put(end, toLocalInput(v.end));
        lumen.value = String(v.lumen);
        reward.value = String(v.reward);
        ambiance.value = v.ambiance;
        cosmetic.value = "";
        put(chance, String(Math.round(comet.drop_chance.default * 100)));
        put(cap, String(comet.daily_cap.default));
        put(needed, String(comet.fragments_needed.default));
        put(goal, String(DEFAULT_GOAL));
        put(eggLevels, String(lim.egg_levels?.default ?? 1));
    };
    const showFestival = () => {
        festivalField.hidden = !!ev || kind.value !== "festival";
        eclipseGroup.hidden = kind.value !== "eclipse";
        cometGroup.hidden = kind.value !== "comet";
        bossGroup.hidden = kind.value !== "wandering_boss";
        eggGroup.hidden = kind.value !== "mystery_egg";
        cosmeticField.hidden = kind.value === "mystery_egg";
        cosmeticHint.textContent = t(COSMETIC_HINTS[kind.value] ?? DEFAULT_COSMETIC_HINT);
    };

    fill(lumen, multiplierOptions(ev?.lumen_multiplier ?? 1));
    fill(reward, multiplierOptions(ev?.reward_multiplier ?? 1));
    if (ev) {
        kind.value = ev.kind;
        put(titleFr, ev.title_fr);
        put(titleEn, ev.title_en);
        put(bodyFr, ev.body_fr);
        put(bodyEn, ev.body_en);
        put(start, toLocalInput(Date.parse(ev.starts_at)));
        put(end, toLocalInput(Date.parse(ev.ends_at)));
        ambiance.value = ev.ambiance;
        cosmetic.value = ev.reward_cosmetic ?? "";
        if (ev.planet) planet.value = ev.planet;
        put(chance, String(Math.round((ev.drop_chance ?? comet.drop_chance.default) * 100)));
        put(cap, String(ev.daily_cap ?? comet.daily_cap.default));
        put(needed, String(ev.fragments_needed ?? comet.fragments_needed.default));
        if (ev.boss) boss.value = `${ev.boss}|${ev.level_id}`;
        put(goal, String(ev.goal ?? DEFAULT_GOAL));
        put(eggLevels, String(ev.kind === "mystery_egg" ? (ev.egg_levels ?? 1) : (lim.egg_levels?.default ?? 1)));
    } else {
        kind.value = E.kind ?? "star_shower";
        prefill();
    }
    showFestival();

    /** The instants typed; a date left as it was keeps the server's exact value. */
    const startMs = () => (start.value === start.defaultValue && ev ? Date.parse(ev.starts_at) : fromLocalInput(start.value));
    const endMs = () => (end.value === end.defaultValue && ev ? Date.parse(ev.ends_at) : fromLocalInput(end.value));

    const update = () => {
        const s = startMs();
        const e = endMs();
        if (Number.isFinite(s) && Number.isFinite(e) && e > s) {
            const hours = Math.round((e - s) / HOUR);
            duration.textContent = hours >= 24 ? t("Durée : {0} j {1} h", Math.floor(hours / 24), hours % 24) : t("Durée : {0} h", hours);
        } else duration.textContent = "";
        const banner = (lang, title, body) => {
            const [locale, until] = UNTIL[lang];
            const date = Number.isFinite(e) ? new Intl.DateTimeFormat(locale, { weekday: "long", day: "numeric", month: "long", hour: "2-digit", minute: "2-digit" }).format(new Date(e)) : "…";
            return h(
                "figure",
                { class: "event-banner", lang },
                h("figcaption", { class: "dim small" }, lang === "fr" ? t("Jeu en français") : t("Jeu en anglais")),
                h("p", { class: "event-banner-title" }, title || "—"),
                body ? h("p", { class: "event-banner-body" }, body) : null,
                h("p", { class: "event-banner-until" }, until.replace("{0}", date)),
            );
        };
        // An English text left empty: the game shows the French one.
        fill(preview, banner("fr", titleFr.value.trim(), bodyFr.value.trim()), banner("en", titleEn.value.trim() || titleFr.value.trim(), bodyEn.value.trim() || bodyFr.value.trim()));
    };

    const form = h(
        "form",
        { class: "event-form", novalidate: true },
        h("div", { class: "event-row" }, field("event-kind", t("Type"), kind), festivalField),
        h(
            "fieldset",
            { class: "field event-group" },
            h("legend", {}, t("Bannière du jeu")),
            h("div", { class: "event-row" }, field("event-title-fr", t("Titre (français)"), titleFr), field("event-title-en", t("Titre (anglais)"), titleEn)),
            field("event-body-fr", t("Texte (français)"), bodyFr),
            field("event-body-en", t("Texte (anglais)"), bodyEn, t("Anglais vide : le jeu montre le français.")),
        ),
        h(
            "fieldset",
            { class: "field event-group" },
            h("legend", {}, t("Dates (heure de ce navigateur : {0})", Intl.DateTimeFormat().resolvedOptions().timeZone ?? "—")),
            h(
                "div",
                { class: "event-row" },
                field("event-start", t("Début"), start, started ? t("Déjà commencé : le début ne change plus.") : null),
                field("event-end", t("Fin"), end),
            ),
            duration,
        ),
        h(
            "div",
            { class: "event-row" },
            field("event-lumen", t("Lumen du compagnon"), lumen, t("Appliqué par le jeu à son compagnon.")),
            field("event-reward", t("Récompenses des défis"), reward, t("Un défi réussi pendant l'événement compte pour autant de défis (parties vérifiées par le serveur).")),
        ),
        eclipseGroup,
        cometGroup,
        bossGroup,
        eggGroup,
        field("event-ambiance", t("Ambiance des niveaux"), ambiance),
        cosmeticField,
        h("section", { class: "event-preview", "aria-labelledby": "event-preview-title" }, h("h3", { id: "event-preview-title" }, t("Aperçu de la bannière")), preview),
        h("div", { class: "actions" }, submit, cancel),
        status,
    );
    kind.addEventListener("change", () => {
        E.kind = kind.value;
        if (!ev) prefill();
        showFestival();
        update();
    });
    festival.addEventListener("change", () => {
        prefill();
        update();
    });
    form.addEventListener("input", update);
    cancel?.addEventListener("click", () => {
        E.editing = null;
        renderForm();
        E.formCard.querySelector("h2")?.focus();
    });
    /** An integer field of the kind out of its bounds, or a comet without its cosmetic: [message, field]; else null. */
    const kindProblem = () => {
        const fields = { comet: [chance, cap, needed], wandering_boss: [goal], mystery_egg: [eggLevels] }[kind.value] ?? [];
        for (const input of fields) {
            const v = Number(input.value);
            if (!input.value || !Number.isInteger(v) || v < Number(input.min) || v > Number(input.max))
                return [t("{0} : un nombre entier de {1} à {2}.", form.querySelector(`label[for="${input.id}"]`)?.textContent ?? "", Number(input.min), Number(input.max)), input];
        }
        if (kind.value === "comet" && !cosmetic.value) return [t("Une comète rare offre un cosmétique : choisis-le."), cosmetic];
        return null;
    };
    form.addEventListener("submit", async (event) => {
        event.preventDefault();
        const s = startMs();
        const e = endMs();
        const problem = !titleFr.value.trim()
            ? [t("Donne un titre en français à l'événement."), titleFr]
            : !Number.isFinite(s) || !Number.isFinite(e)
              ? [t("Choisis le début et la fin."), Number.isFinite(s) ? end : start]
              : e <= s
                ? [t("La fin doit venir après le début."), end]
                : e - s > lim.max_days * DAY
                  ? [t("Un événement dure {0} jours au plus.", lim.max_days), end]
                  : e <= Date.now()
                    ? [t("La fin est déjà passée."), end]
                    : kindProblem();
        if (problem) {
            say(status, problem[0], true);
            problem[1].focus();
            return;
        }
        const payload = {
            kind: kind.value,
            title_fr: titleFr.value.trim(),
            title_en: titleEn.value.trim(),
            body_fr: bodyFr.value.trim(),
            body_en: bodyEn.value.trim(),
            starts_at: started ? ev.starts_at : new Date(s).toISOString(),
            ends_at: new Date(e).toISOString(),
            lumen_multiplier: Number(lumen.value),
            reward_multiplier: Number(reward.value),
            ambiance: ambiance.value,
            reward_cosmetic: kind.value === "mystery_egg" ? null : cosmetic.value || null,
        };
        // The fields of the kind only (the server refuses those of another kind).
        if (kind.value === "eclipse") payload.planet = planet.value;
        if (kind.value === "comet") Object.assign(payload, { drop_chance: Number(chance.value) / 100, daily_cap: Number(cap.value), fragments_needed: Number(needed.value) });
        if (kind.value === "wandering_boss") {
            const [b, level] = boss.value.split("|");
            Object.assign(payload, { boss: b, level_id: level, goal: Number(goal.value) });
        }
        if (kind.value === "mystery_egg") payload.egg_levels = Number(eggLevels.value);
        submit.disabled = true;
        say(status, ev ? t("Enregistrement…") : t("Programmation…"));
        try {
            const res = ev ? await api("PUT", `/events/${encodeURIComponent(ev.id)}`, payload) : await api("POST", "/events", payload);
            E.editing = null;
            await reload(true);
            say(E.listStatus, ev ? t("Événement « {0} » enregistré.", res.event.title_fr) : t("Événement « {0} » programmé.", res.event.title_fr));
            E.listsBox.querySelector(`[data-event="${res.event.id}"] button`)?.focus();
        } catch (err) {
            if (err instanceof ApiError && err.sessionLost) return E.ctx.sessionLost(err);
            say(status, errorText(err), true);
        } finally {
            submit.disabled = false;
        }
    });
    fill(
        E.formCard,
        h("h2", { id: "event-form-title", tabindex: "-1" }, ev ? t("Modifier « {0} »", ev.title_fr) : t("Programmer un événement")),
        form,
    );
    update();
}

// ------------------------------------------------------------------ the lists

function itemOf(ev) {
    const actions = [];
    const act = async (button, run, done) => {
        button.disabled = true;
        try {
            await run();
            // The form keeps what is being typed, unless it was this event's.
            const wasEdited = E.editing?.id === ev.id;
            if (wasEdited) E.editing = null;
            await reload(wasEdited);
            say(E.listStatus, done);
        } catch (err) {
            if (err instanceof ApiError && err.sessionLost) return E.ctx.sessionLost(err);
            button.disabled = false;
            say(E.listStatus, errorText(err), true);
        }
    };
    if (ev.state === "active" || ev.state === "upcoming") {
        const edit = h("button", { type: "button", class: "button small", "aria-label": t("Modifier « {0} »", ev.title_fr) }, t("Modifier"));
        edit.addEventListener("click", () => {
            E.editing = ev;
            renderForm();
            E.formCard.querySelector("h2")?.focus();
        });
        actions.push(edit);
    }
    if (ev.state === "active") {
        const stop = h("button", { type: "button", class: "button small danger-outline", "aria-label": t("Arrêter « {0} » maintenant", ev.title_fr) }, t("Arrêter maintenant"));
        stop.addEventListener("click", async () => {
            const ok = await confirmAction(
                t("Arrêter « {0} » maintenant ?", ev.title_fr),
                t("L'événement se termine tout de suite pour tous les joueurs (le jeu le voit à sa prochaine lecture). Ce qui a été gagné pendant l'événement reste gagné. L'arrêt va au Journal."),
                t("Arrêter maintenant"),
            );
            if (ok) await act(stop, () => api("POST", `/events/${encodeURIComponent(ev.id)}/stop`), t("Événement « {0} » arrêté.", ev.title_fr));
        });
        actions.push(stop);
    }
    if (ev.state === "upcoming") {
        const del = h("button", { type: "button", class: "button small danger-outline", "aria-label": t("Supprimer « {0} »", ev.title_fr) }, t("Supprimer"));
        del.addEventListener("click", async () => {
            const ok = await confirmAction(t("Supprimer « {0} » ?", ev.title_fr), t("L'événement n'a pas commencé : il disparaît sans laisser de trace chez les joueurs. La suppression va au Journal."), t("Supprimer"));
            if (ok) await act(del, () => api("DELETE", `/events/${encodeURIComponent(ev.id)}`), t("Événement « {0} » supprimé.", ev.title_fr));
        });
        actions.push(del);
    }
    const facts = [
        t("Lumen ×{0}", ev.lumen_multiplier),
        t("Récompenses des défis ×{0}", ev.reward_multiplier),
        t("Ambiance : {0}", t(AMBIANCES[ev.ambiance] ?? ev.ambiance)),
        ev.reward_cosmetic ? t("Cosmétique : {0}", ev.reward ? cosmeticText(ev.reward) : ev.reward_cosmetic) : null,
        ev.planet ? t("Planète : {0}", planetName(ev.planet)) : null,
        ev.kind === "comet" ? t("{0} fragments pour le cosmétique, {1} % de chance par partie, {2} par jour au plus", ev.fragments_needed, Math.round(ev.drop_chance * 100), ev.daily_cap) : null,
        ev.boss ? t("Boss : {0} ({1})", tn(bossOf(ev)?.boss_name ?? ev.boss), tn(bossOf(ev)?.level_name ?? ev.level_id)) : null,
        ev.kind === "wandering_boss" ? t("Victoires : {0} / {1}", ev.progress ?? 0, ev.goal) : null,
        ev.kind === "mystery_egg" ? t("Œuf : {0}", E.data.mystery_egg?.name ?? "—") : null,
        ev.kind === "mystery_egg" ? t("Niveaux à finir : {0}", ev.egg_levels ?? 1) : null,
    ].filter(Boolean);
    return h(
        "li",
        { class: "event-item", dataset: { event: ev.id } },
        h(
            "p",
            { class: "event-head" },
            h("span", { class: "pill kind" }, t(KINDS[ev.kind] ?? ev.kind)),
            h("span", { class: "pill state-" + ev.state }, t(STATES[ev.state] ?? ev.state)),
            h("strong", { translate: "no" }, ev.title_fr),
        ),
        h(
            "p",
            { class: "small" },
            t("Du {0} au {1}", when(ev.starts_at), when(ev.ends_at)),
            ev.stopped_at ? h("span", { class: "warn" }, " · " + t("arrêté le {0}", when(ev.stopped_at))) : null,
        ),
        h("p", { class: "dim small" }, facts.join(" · ")),
        ev.body_fr ? h("p", { class: "dim small", translate: "no" }, ev.body_fr) : null,
        ev.created_by ? h("p", { class: "dim small" }, t("Programmé par {0}", ev.created_by.username ?? t("compte supprimé"))) : null,
        actions.length ? h("div", { class: "actions event-actions" }, actions) : null,
    );
}

function renderLists() {
    const events = E.data.events;
    const group = (title, empty, list) =>
        h(
            "section",
            { class: "card" },
            h("h2", {}, title, h("span", { class: "dim small" }, " · " + num(list.length))),
            list.length ? h("ul", { class: "event-list" }, list.map(itemOf)) : h("p", { class: "dim" }, empty),
        );
    const byStart = (a, b) => (a.starts_at < b.starts_at ? -1 : a.starts_at > b.starts_at ? 1 : 0);
    const status = h("p", { class: "status-line", role: "status" });
    E.listStatus = status;
    fill(
        E.listsBox,
        status,
        group(t("En cours"), t("Aucun événement en cours."), events.filter((e) => e.state === "active").sort(byStart)),
        group(t("À venir"), t("Aucun événement programmé."), events.filter((e) => e.state === "upcoming").sort(byStart)),
        group(
            t("Passés ({0} derniers jours)", E.data.limits.past_days),
            t("Aucun événement terminé ces {0} derniers jours.", E.data.limits.past_days),
            events.filter((e) => e.state === "ended" || e.state === "stopped"),
        ),
    );
}

// ------------------------------------------------------------------ the page

async function reload(form) {
    E.data = await api("GET", "/events");
    renderLists();
    if (form) renderForm();
}

export async function renderEvents(main, ctx) {
    E = { ctx, data: null, editing: null, kind: null };
    fill(main, h("p", { class: "dim" }, t("Chargement…")));
    E.data = await api("GET", "/events");
    E.formCard = h("section", { class: "card", "aria-labelledby": "event-form-title" });
    E.listsBox = h("div", { class: "events-lists" });
    fill(
        main,
        h(
            "section",
            { class: "events-page" },
            h("h1", {}, t("Événements")),
            h("p", { class: "dim" }, t("Programmés ici, lus par le jeu sans nouvelle version : bannière, ambiance des niveaux, lumen du compagnon, récompenses des défis et cosmétique offert. Chaque changement va au Journal.")),
            h("div", { class: "events-body" }, h("div", { class: "events-main" }, E.formCard), E.listsBox),
        ),
    );
    renderLists();
    renderForm();
}
