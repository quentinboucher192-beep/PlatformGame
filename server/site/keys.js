// « Clés API et outil » (2.151, docs/online/API_KEYS.md): the account's API keys — created with a name, rights and
// an expiry, the key shown once (only its fingerprint stays on the server), listed, revoked after a confirmation —
// how to link one to an assistant without pasting it in a chat, and the command-line tool cosmic-assets.exe
// (downloaded from the server when the latest game version brought it, its commands).

import { ApiError, api, errorText, toolUrl } from "./api.js";
import { fill, h } from "./dom.js";
import { N_, bytes, language, t, when } from "./i18n.js";

/** The rights, in the server's order (apiKeys.ts RIGHTS), with their labels and their short names. */
const RIGHTS = {
    read: [N_("Lire et télécharger les assets"), N_("Lire")],
    comment: [N_("Commenter (donner un avis)"), N_("Commenter")],
    propose: [N_("Proposer une nouvelle version"), N_("Proposer")],
    publish: [N_("Publier pour tous les joueurs"), N_("Publier")],
};
const EXPIRIES = { 30: N_("30 jours"), 90: N_("90 jours"), 365: N_("1 an") };
/** The key of « Lier une clé à Claude »: read and comment, nothing more. */
const ASSISTANT_KEY = { name: N_("Claude — avis automatique"), rights: ["read", "comment"], days: 90 };

let K = null;

const rightsText = (rights) => rights.map((r) => t(RIGHTS[r]?.[1] ?? r)).join(" · ");

function day(iso) {
    const d = new Date(iso);
    return Number.isNaN(d.getTime()) ? "—" : new Intl.DateTimeFormat(language() === "en" ? "en-GB" : "fr-FR", { dateStyle: "short" }).format(d);
}

/** Asks before revoking: a modal dialog (Échap or « Annuler » cancels). */
function confirmRevoke(key) {
    return new Promise((resolve) => {
        const ok = h("button", { type: "button", class: "button danger" }, t("Révoquer"));
        const cancel = h("button", { type: "button", class: "button ghost" }, t("Annuler"));
        const dialog = h(
            "dialog",
            { class: "confirm card", "aria-labelledby": "revoke-title" },
            h("h2", { id: "revoke-title" }, t("Révoquer la clé « {0} » ?", key.name)),
            h("p", {}, t("Elle cesse de marcher tout de suite, pour tous les outils qui s'en servent. La révocation va au Journal ; une clé révoquée ne revient jamais.")),
            h("div", { class: "actions" }, ok, cancel),
        );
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

function say(box, text, bad = false) {
    box.textContent = text;
    box.classList.toggle("error", bad);
    box.classList.toggle("ok", !bad && !!text);
}

// ------------------------------------------------------------------ create

function renderCreate() {
    const d = K.data;
    const name = h("input", { type: "text", id: "key-name", maxlength: String(d.name_max ?? 60), required: true, autocomplete: "off", spellcheck: "false" });
    const boxes = d.rights.map((r) => {
        const allowed = d.rights_allowed.includes(r);
        const input = h("input", { type: "checkbox", id: "key-right-" + r, value: r, disabled: !allowed });
        return h(
            "label",
            { class: "check-row" + (allowed ? "" : " dim"), for: "key-right-" + r },
            input,
            h("span", {}, t(RIGHTS[r]?.[0] ?? r)),
            allowed ? null : h("span", { class: "small" }, " · " + t("ton rôle ne le permet pas")),
        );
    });
    const expiry = h(
        "select",
        { id: "key-expiry" },
        d.expiries.map((days) => h("option", { value: String(days), selected: days === 90 }, t(EXPIRIES[days] ?? "{0} jours", days))),
    );
    const status = h("p", { class: "status-line", role: "status" });
    const submit = h("button", { type: "submit", class: "button primary" }, t("Créer la clé"));
    const form = h(
        "form",
        { class: "key-form", novalidate: true },
        h("div", { class: "field" }, h("label", { for: "key-name" }, t("Nom")), name),
        h("fieldset", { class: "field rights" }, h("legend", {}, t("Droits")), boxes),
        h("div", { class: "field" }, h("label", { for: "key-expiry" }, t("Expire dans")), expiry),
        h("div", { class: "actions" }, submit),
        status,
    );
    K.prefill = (preset) => {
        name.value = t(preset.name);
        for (const b of form.querySelectorAll('input[type="checkbox"]')) b.checked = !b.disabled && preset.rights.includes(b.value);
        expiry.value = String(preset.days);
        say(status, t("Formulaire prêt : vérifie-le, puis « Créer la clé »."));
        K.createCard.scrollIntoView({ block: "start" });
        name.focus();
    };
    form.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        const rights = [...form.querySelectorAll('input[type="checkbox"]:checked')].map((b) => b.value);
        const label = name.value.trim();
        if (!label) {
            say(status, t("Donne un nom à la clé (où elle servira)."), true);
            name.focus();
            return;
        }
        if (!rights.length) {
            say(status, t("Coche au moins un droit."), true);
            form.querySelector('input[type="checkbox"]:not(:disabled)')?.focus();
            return;
        }
        submit.disabled = true;
        say(status, t("Création…"));
        try {
            const res = await api("POST", "/keys", { name: label, rights, expires_in_days: Number(expiry.value) });
            K.created = { key: res.key, item: res.api_key, shown: false };
            name.value = "";
            for (const b of form.querySelectorAll('input[type="checkbox"]')) b.checked = false;
            say(status, "");
            await reload();
            K.createdBox.querySelector("button")?.focus();
        } catch (e) {
            if (e instanceof ApiError && e.sessionLost) return K.ctx.sessionLost(e);
            say(status, errorText(e), true);
        } finally {
            submit.disabled = false;
        }
    });
    fill(K.createCard, h("h2", { id: "create-title" }, t("Créer une clé")), form);
}

/** The key just created: shown masked, copied in one click, revealed on demand; never again after this page. */
function renderCreated() {
    const c = K.created;
    if (!c) {
        fill(K.createdBox);
        K.createdBox.hidden = true;
        return;
    }
    K.createdBox.hidden = false;
    const masked = "cpk_" + "•".repeat(24) + c.key.slice(-4);
    const status = h("p", { class: "status-line", role: "status" });
    const field = h("input", { type: "text", class: "key-value", readonly: true, value: c.shown ? c.key : masked, "aria-label": t("La clé"), spellcheck: "false" });
    const copy = h("button", { type: "button", class: "button primary" }, t("Copier"));
    copy.addEventListener("click", async () => {
        try {
            await navigator.clipboard.writeText(c.key);
            say(status, t("Clé copiée. Colle-la là où elle sert, jamais dans un chat."));
        } catch {
            // The browser refused the clipboard: the key is shown, selected, for a manual copy.
            c.shown = true;
            field.value = c.key;
            field.select();
            show.setAttribute("aria-pressed", "true");
            show.textContent = t("Masquer");
            say(status, t("Le navigateur refuse la copie : la clé est affichée et sélectionnée, copie-la toi-même (Ctrl+C)."), true);
        }
    });
    const show = h("button", { type: "button", class: "button ghost", "aria-pressed": c.shown ? "true" : "false" }, c.shown ? t("Masquer") : t("Afficher"));
    show.addEventListener("click", () => {
        c.shown = !c.shown;
        field.value = c.shown ? c.key : masked;
        show.textContent = c.shown ? t("Masquer") : t("Afficher");
        show.setAttribute("aria-pressed", c.shown ? "true" : "false");
        if (c.shown) field.select();
    });
    const done = h("button", { type: "button", class: "button ghost" }, t("J'ai copié la clé"));
    done.addEventListener("click", () => {
        K.created = null;
        renderCreated();
        K.listCard.querySelector("h2")?.focus();
    });
    fill(
        K.createdBox,
        h("h2", { id: "created-title" }, t("Copie-la maintenant : elle ne sera plus affichée")),
        h("p", { class: "dim small" }, t("Clé « {0} » · {1} · expire le {2}", c.item.name, rightsText(c.item.rights), day(c.item.expires_at))),
        h("div", { class: "key-row" }, field, copy, show),
        status,
        h("p", { class: "dim small" }, t("Le serveur n'en garde qu'une empreinte : une clé perdue se révoque et se recrée.")),
        h("div", { class: "actions" }, done),
    );
}

// ------------------------------------------------------------------ list

function renderList() {
    const keys = K.data.keys;
    const status = h("p", { class: "status-line", role: "status" });
    const rows = keys.map((k) => {
        const revoke = h("button", { type: "button", class: "button small danger-outline", "aria-label": t("Révoquer la clé « {0} »", k.name) }, t("Révoquer"));
        revoke.addEventListener("click", async () => {
            if (!(await confirmRevoke(k))) return;
            revoke.disabled = true;
            try {
                await api("POST", "/keys/revoke", { id: k.id });
                if (K.created?.item.id === k.id) K.created = null;
                await reload();
                say(K.listStatus(), t("Clé « {0} » révoquée.", k.name));
            } catch (e) {
                if (e instanceof ApiError && e.sessionLost) return K.ctx.sessionLost(e);
                revoke.disabled = false;
                say(status, errorText(e), true);
            }
        });
        const expired = k.state === "expired";
        return h(
            "tr",
            {},
            h("td", { class: "who", translate: "no" }, k.name, h("span", { class: "dim small key-last4" }, " · " + k.masked)),
            h("td", {}, rightsText(k.rights)),
            h("td", { class: "when" }, k.last_used_at ? when(k.last_used_at) : t("jamais")),
            h("td", { class: "when" }, day(k.expires_at), expired ? h("span", { class: "pill state-rejected" }, t("expirée")) : null),
            h("td", {}, revoke),
        );
    });
    K.listStatus = () => status;
    fill(
        K.listCard,
        h("h2", { id: "list-title", tabindex: "-1" }, t("Tes clés")),
        keys.length
            ? h(
                  "div",
                  { class: "table-wrap" },
                  h(
                      "table",
                      { class: "log keys" },
                      h(
                          "thead",
                          {},
                          h(
                              "tr",
                              {},
                              h("th", { scope: "col" }, t("Nom")),
                              h("th", { scope: "col" }, t("Droits")),
                              h("th", { scope: "col" }, t("Dernière utilisation")),
                              h("th", { scope: "col" }, t("Expire")),
                              h("th", { scope: "col" }, h("span", { class: "sr-only" }, t("Action"))),
                          ),
                      ),
                      h("tbody", {}, rows),
                  ),
              )
            : h("p", { class: "dim" }, t("Aucune clé pour l'instant.")),
        status,
        h("p", { class: "dim small note" }, t("Chaque création, utilisation refusée et révocation va au Journal. Une clé ne peut jamais faire plus que son rôle admin.")),
    );
}

// ------------------------------------------------------------------ an assistant, the tool

function renderAssistant() {
    const prepare = h("button", { type: "button", class: "button" }, t("Préparer cette clé"));
    prepare.addEventListener("click", () => K.prefill(ASSISTANT_KEY));
    fill(
        K.assistantCard,
        h("h2", {}, t("Lier une clé à Claude")),
        h(
            "ol",
            { class: "steps" },
            h("li", {}, t("Crée une clé « Lire + Commenter »."), " ", prepare),
            h("li", {}, t("Dans ta session Claude, je t'ouvre le formulaire sécurisé : tu y colles la clé, jamais dans le chat. Elle est ajoutée à mes requêtes vers ton serveur, je ne la vois pas.")),
            h("li", {}, t("Une tâche planifiée relève les nouvelles propositions toutes les heures et publie mon avis sous l'asset, avec des captures en jeu.")),
        ),
    );
}

/** The tool's commands, each with what it does. */
const COMMANDS = [
    ["cosmic-assets login", N_("demande la clé, la garde chiffrée sur ce PC")],
    ['cosmic-assets list "Personnages/Nova"', N_("les assets d'un dossier du site")],
    ["cosmic-assets get sprites/player/nova.png", N_("télécharge le fichier (la version publiée)")],
    ["cosmic-assets template sprites/player/nova.png", N_("fiche pour IA d'images")],
    ["cosmic-assets propose sprites/player/nova.png --file nova_v3.png", N_("propose une nouvelle version, vérifiée par le serveur")],
    ['cosmic-assets comment sprites/player/nova.png --text "…" --image capture.png', N_("donne un avis, avec des captures")],
];

async function renderTool() {
    const status = h("p", { class: "status-line dim", role: "status" }, t("Chargement…"));
    const button = h("a", { class: "button primary", href: toolUrl(), download: "cosmic-assets.exe", "aria-disabled": "true", hidden: true }, t("Télécharger cosmic-assets.exe (Windows)"));
    const lines = COMMANDS.map(([cmd, what]) => h("li", {}, h("code", { translate: "no" }, cmd), h("span", { class: "dim small" }, "# " + t(what))));
    fill(
        K.toolCard,
        h("h2", {}, t("Outil en ligne de commande")),
        h("p", {}, t("Pour toi et les agents qui exécutent des commandes. Les IA d'images, elles, partent de la fiche (gabarit) de l'asset.")),
        h("div", { class: "actions" }, button),
        status,
        h("ul", { class: "commands" }, lines),
        h("p", { class: "dim small note" }, t("Aussi installé avec le jeu, à côté de CosmicPlatformer.exe. « cosmic-assets --help » liste tout ; sous Linux, la clé est gardée dans un fichier lisible par toi seul (droits 0600), pas chiffrée.")),
    );
    try {
        const info = (await api("GET", "/tools")).cosmic_assets;
        if (info.available) {
            button.hidden = false;
            button.removeAttribute("aria-disabled");
            say(status, t("Version {0} du jeu · {1}", info.version, bytes(info.bytes)));
            status.classList.add("dim");
        } else {
            say(
                status,
                info.version
                    ? t("cosmic-assets.exe n'est pas encore en ligne pour la version {0} : il arrive avec la publication de cette version.", info.version)
                    : t("Aucune version du jeu n'est encore publiée : cosmic-assets.exe arrive avec la première."),
            );
            status.classList.add("warn");
        }
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) return K.ctx.sessionLost(e);
        say(status, errorText(e), true);
    }
}

// ------------------------------------------------------------------ the page

async function reload() {
    K.data = await api("GET", "/keys");
    renderCreated();
    renderList();
}

export async function renderKeys(main, ctx) {
    K = { ctx, data: null, created: null };
    fill(main, h("p", { class: "dim" }, t("Chargement…")));
    K.data = await api("GET", "/keys");
    K.createCard = h("section", { class: "card", "aria-labelledby": "create-title" });
    K.createdBox = h("section", { class: "card key-created", "aria-labelledby": "created-title", hidden: true });
    K.listCard = h("section", { class: "card", "aria-labelledby": "list-title" });
    K.assistantCard = h("section", { class: "card" });
    K.toolCard = h("section", { class: "card" });
    fill(
        main,
        h(
            "section",
            { class: "keys-page" },
            h("p", { class: "fiche-back" }, h("a", { class: "button ghost small", href: "#/assets" }, "← " + t("Assets"))),
            h("h1", {}, t("Clés API et outil en ligne de commande")),
            h(
                "div",
                { class: "keys-body" },
                h("div", { class: "keys-main" }, K.createCard, K.createdBox, K.listCard),
                h("div", { class: "keys-side" }, K.assistantCard, K.toolCard),
            ),
        ),
    );
    renderCreate();
    renderCreated();
    renderList();
    renderAssistant();
    await renderTool();
}
